import { type HybridObject } from 'react-native-nitro-modules'

/**
 * gRPC status response from the server.
 */
export interface GrpcStatusResponse {
  code: number
  message: string
}

/**
 * Response from a unary gRPC call.
 */
export interface GrpcUnaryResponse {
  data: ArrayBuffer
  statusCode: number
  statusMessage: string
}

/**
 * Main gRPC client - creates channels and makes RPC calls.
 * Uses gRPC C++ GenericStub under the hood.
 *
 * Proto files are NOT needed at the C++ level.
 * Protobuf serialization/deserialization is handled in JS.
 */
export interface GrpcClient extends HybridObject<{
  ios: 'c++'
  android: 'c++'
}> {
  /**
   * Create a gRPC channel to a server.
   * @param target - Server address like "localhost:50051" or "api.example.com:443"
   * @param useTls - Whether to use TLS (SSL) encryption
   */
  createChannel(target: string, useTls: boolean): void

  /**
   * Close the gRPC channel and free resources.
   */
  closeChannel(): void

  /**
   * Make a unary (request-response) gRPC call.
   * @param method - Full method path like "/package.Service/Method"
   * @param requestData - Serialized protobuf request bytes
   * @returns Promise resolving to the response
   */
  unaryCall(
    method: string,
    requestData: ArrayBuffer
  ): Promise<GrpcUnaryResponse>

  /**
   * Start a server streaming gRPC call.
   * @param method - Full method path like "/package.Service/Method"
   * @param requestData - Serialized protobuf request bytes
   * @param onData - Callback invoked for each streamed response message
   * @param onEnd - Callback invoked when stream ends with status
   * @returns Stream ID that can be used to cancel the stream
   */
  serverStreamingCall(
    method: string,
    requestData: ArrayBuffer,
    onData: (data: ArrayBuffer) => void,
    onEnd: (statusCode: number, statusMessage: string) => void
  ): string

  /**
   * Cancel an ongoing streaming call.
   * @param streamId - The stream ID returned from serverStreamingCall
   */
  cancelStream(streamId: string): void
}
