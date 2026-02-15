#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <atomic>

#include "HybridGrpcClientSpec.hpp"

#include <grpcpp/grpcpp.h>
#include <grpcpp/generic/generic_stub.h>

namespace margelo::nitro::nitrogrpc {

/**
 * C++ implementation of the GrpcClient HybridObject.
 * Uses gRPC C++ GenericStub to make arbitrary gRPC calls
 * without needing generated proto stubs.
 */
class HybridGrpcClient : public HybridGrpcClientSpec {
public:
    HybridGrpcClient() : HybridObject(TAG), HybridGrpcClientSpec() {}
    ~HybridGrpcClient() override;

    // Channel management
    void createChannel(const std::string& target, bool useTls) override;
    void closeChannel() override;

    // Unary RPC
    std::shared_ptr<Promise<GrpcUnaryResponse>> unaryCall(
        const std::string& method,
        const std::shared_ptr<ArrayBuffer>& requestData) override;

    // Server streaming RPC
    std::string serverStreamingCall(
        const std::string& method,
        const std::shared_ptr<ArrayBuffer>& requestData,
        const std::function<void(const std::shared_ptr<ArrayBuffer>&)>& onData,
        const std::function<void(double, const std::string&)>& onEnd) override;

    // Cancel a streaming call
    void cancelStream(const std::string& streamId) override;

private:
    // gRPC channel and stub
    std::shared_ptr<grpc::Channel> _channel;
    std::unique_ptr<grpc::GenericStub> _stub;
    
    // Active stream contexts for cancellation
    struct ActiveStream {
        std::unique_ptr<grpc::ClientContext> context;
        std::thread thread;
        std::atomic<bool> cancelled{false};
    };
    std::unordered_map<std::string, std::shared_ptr<ActiveStream>> _activeStreams;
    std::mutex _streamsMutex;
    
    // Stream ID counter
    std::atomic<uint64_t> _streamIdCounter{0};
    
    // Helper to generate unique stream IDs
    std::string generateStreamId();
    
    // Helper to convert ArrayBuffer to gRPC ByteBuffer
    static grpc::ByteBuffer arrayBufferToByteBuffer(const std::shared_ptr<ArrayBuffer>& buffer);
    
    // Helper to convert gRPC ByteBuffer to ArrayBuffer
    static std::shared_ptr<ArrayBuffer> byteBufferToArrayBuffer(const grpc::ByteBuffer& buffer);
};

} // namespace margelo::nitro::nitrogrpc
