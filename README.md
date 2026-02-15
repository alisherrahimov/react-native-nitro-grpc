# react-native-nitro-grpc

A high-performance gRPC client for React Native, built with [Nitro Modules](https://nitro.margelo.com/) and shared C++ code for iOS and Android.

## Features

- 🚀 **Pure C++ gRPC** — Full gRPC C++ library shared across both platforms
- 📡 **Unary & Streaming** — Support for unary calls and server streaming RPCs
- 🔌 **Proto-agnostic** — Works with any `.proto` definitions; protobuf handled in JS
- 🔒 **TLS Support** — Secure connections with SSL/TLS out of the box
- ⚡ **Synchronous Bridge** — Direct JSI-based calls via Nitro Modules, no async bridge overhead

## Installation

```sh
npm install react-native-nitro-grpc react-native-nitro-modules
cd ios && pod install
```

## Quick Start

### 1. Generate TypeScript types from your `.proto` files

Use [buf](https://buf.build/), [ts-proto](https://github.com/stephenh/ts-proto), or [protobufjs](https://github.com/protobufjs/protobuf.js) to generate TypeScript encode/decode functions:

```sh
npx buf generate
```

### 2. Use the gRPC client

```typescript
import { createGrpcClient } from 'react-native-nitro-grpc'
import { MyRequest, MyResponse } from './generated/my_service'

// Create a client connected to your gRPC server
const client = createGrpcClient('api.example.com:443') // TLS enabled by default

// Make a unary call
const requestBytes = MyRequest.encode({ name: 'World' }).finish()
const response = await client.unaryCall(
  '/mypackage.MyService/SayHello',
  requestBytes.buffer
)

if (response.statusCode === 0) {
  // Status 0 = OK
  const result = MyResponse.decode(new Uint8Array(response.data))
  console.log(result.message) // "Hello, World!"
}

// Server streaming
client.serverStreamingCall(
  '/mypackage.MyService/StreamUpdates',
  requestBytes.buffer,
  (data) => {
    // Called for each streamed message
    const update = MyUpdate.decode(new Uint8Array(data))
    console.log('Update:', update)
  },
  (statusCode, statusMessage) => {
    // Called when the stream ends
    console.log('Stream ended:', statusCode, statusMessage)
  }
)
```

### 3. Local development (no TLS)

```typescript
const client = createGrpcClient('localhost:50051', false)
```

## API Reference

### `createGrpcClient(target, useTls?)`

Creates a new gRPC client.

| Parameter | Type      | Default | Description                   |
| --------- | --------- | ------- | ----------------------------- |
| `target`  | `string`  | —       | Server address `"host:port"`  |
| `useTls`  | `boolean` | `true`  | Whether to use TLS encryption |

### `client.unaryCall(method, requestData)`

Makes a unary (request/response) RPC call.

| Parameter     | Type          | Description                                  |
| ------------- | ------------- | -------------------------------------------- |
| `method`      | `string`      | Full method path `"/package.Service/Method"` |
| `requestData` | `ArrayBuffer` | Serialized protobuf request bytes            |

Returns `Promise<GrpcUnaryResponse>`:

- `data: ArrayBuffer` — Serialized protobuf response bytes
- `statusCode: number` — gRPC status code (0 = OK)
- `statusMessage: string` — Status description

### `client.serverStreamingCall(method, requestData, onData, onEnd)`

Starts a server streaming RPC.

Returns a `string` stream ID that can be passed to `cancelStream()`.

### `client.cancelStream(streamId)`

Cancels an active streaming call.

### `client.closeChannel()`

Closes the gRPC channel and frees resources.

## gRPC Status Codes

| Code | Name                | Description           |
| ---- | ------------------- | --------------------- |
| 0    | `OK`                | Success               |
| 1    | `CANCELLED`         | Cancelled by client   |
| 2    | `UNKNOWN`           | Unknown error         |
| 3    | `INVALID_ARGUMENT`  | Invalid request       |
| 4    | `DEADLINE_EXCEEDED` | Timeout               |
| 5    | `NOT_FOUND`         | Not found             |
| 13   | `INTERNAL`          | Internal server error |
| 14   | `UNAVAILABLE`       | Server unavailable    |

## How It Works

```
┌─────────────────────┐
│   Your React Native │
│   App (TypeScript)  │
│                     │
│  protobufjs encode  │──── serialized bytes ────┐
│  protobufjs decode  │◄─── serialized bytes ────┤
└─────────────────────┘                          │
         │  JSI (Nitro Modules)                  │
┌────────▼────────────┐                          │
│  C++ HybridObject   │                          │
│  (GenericStub)      │                          │
│                     │                          │
│  gRPC C++ Client    │──── HTTP/2 + Proto ──────┤
│  (shared code)      │◄─── HTTP/2 + Proto ──────┘
└─────────────────────┘
         │
┌────────▼────────────┐
│  gRPC Backend       │
│  (any language)     │
└─────────────────────┘
```

The C++ layer uses gRPC's `GenericStub` API, which means it **never needs to know about your `.proto` definitions**. It simply transports raw bytes. All protobuf encoding/decoding happens in JavaScript using your preferred library.

## License

MIT
