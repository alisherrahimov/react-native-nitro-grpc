import { NitroModules } from 'react-native-nitro-modules'
import type { GrpcClient } from './specs/nitro-grpc.nitro'

export type {
  GrpcClient,
  GrpcStatusResponse,
  GrpcUnaryResponse,
} from './specs/nitro-grpc.nitro'

/**
 * Create a gRPC client connected to the specified server.
 *
 * @param target - Server address like "localhost:50051" or "api.example.com:443"
 * @param useTls - Whether to use TLS encryption (default: true)
 * @returns A GrpcClient instance ready to make RPC calls
 *
 * @example
 * ```ts
 * import { createGrpcClient } from 'react-native-nitro-grpc'
 *
 * const client = createGrpcClient('api.example.com:443')
 *
 * // Use with protobufjs or @bufbuild/protobuf for encoding/decoding
 * const requestBytes = MyRequest.encode({ name: 'hello' }).finish()
 * const response = await client.unaryCall(
 *   '/mypackage.MyService/SayHello',
 *   requestBytes.buffer
 * )
 * const result = MyResponse.decode(new Uint8Array(response.data))
 * ```
 */
export function createGrpcClient(
  target: string,
  useTls: boolean = true
): GrpcClient {
  const client = NitroModules.createHybridObject<GrpcClient>('GrpcClient')
  client.createChannel(target, useTls)
  return client
}
