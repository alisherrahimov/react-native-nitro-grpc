#include "HybridGrpcClient.hpp"

#include <grpcpp/grpcpp.h>
#include <grpcpp/generic/generic_stub.h>
#include <grpc/byte_buffer_reader.h>
#include <grpc/slice.h>

#include <NitroModules/ArrayBuffer.hpp>
#include <NitroModules/NitroLogger.hpp>

#include <chrono>
#include <sstream>

namespace margelo::nitro::nitrogrpc {

// ---------- Destructor ----------
HybridGrpcClient::~HybridGrpcClient() {
    // Cancel all active streams
    {
        std::lock_guard<std::mutex> lock(_streamsMutex);
        for (auto& [id, stream] : _activeStreams) {
            stream->cancelled = true;
            if (stream->context) {
                stream->context->TryCancel();
            }
        }
    }
    // Wait for all stream threads to finish
    {
        std::lock_guard<std::mutex> lock(_streamsMutex);
        for (auto& [id, stream] : _activeStreams) {
            if (stream->thread.joinable()) {
                stream->thread.detach();
            }
        }
        _activeStreams.clear();
    }
    closeChannel();
}

// ---------- Channel Management ----------
void HybridGrpcClient::createChannel(const std::string& target, bool useTls) {
    if (_channel) {
        closeChannel();
    }

    std::shared_ptr<grpc::ChannelCredentials> creds;
    if (useTls) {
        creds = grpc::SslCredentials(grpc::SslCredentialsOptions());
    } else {
        creds = grpc::InsecureChannelCredentials();
    }

    _channel = grpc::CreateChannel(target, creds);
    _stub = std::make_unique<grpc::GenericStub>(_channel);

    Logger::log(LogLevel::Info, TAG, "gRPC channel created to: %s (TLS: %s)",
                target.c_str(), useTls ? "true" : "false");
}

void HybridGrpcClient::closeChannel() {
    _stub.reset();
    _channel.reset();
}

// ---------- Unary RPC ----------
std::shared_ptr<Promise<GrpcUnaryResponse>> HybridGrpcClient::unaryCall(
    const std::string& method,
    const std::shared_ptr<ArrayBuffer>& requestData) {

    return Promise<GrpcUnaryResponse>::async([this, method, requestData]() -> GrpcUnaryResponse {
        if (!_stub) {
            throw std::runtime_error("gRPC channel not created. Call createChannel() first.");
        }

        // Convert input ArrayBuffer to gRPC ByteBuffer
        grpc::ByteBuffer request = arrayBufferToByteBuffer(requestData);

        // Create client context
        grpc::ClientContext context;

        // Prepare and execute the unary call
        grpc::ByteBuffer response;
        grpc::CompletionQueue cq;

        auto rpc = _stub->PrepareUnaryCall(&context, method, request, &cq);
        rpc->StartCall();

        grpc::Status status;
        rpc->Finish(&response, &status, (void*)1);

        // Wait for completion
        void* got_tag;
        bool ok = false;
        cq.Next(&got_tag, &ok);

        // Build response
        GrpcUnaryResponse result;
        result.statusCode = static_cast<double>(status.error_code());
        result.statusMessage = status.error_message();

        if (status.ok()) {
            result.data = byteBufferToArrayBuffer(response);
        } else {
            // Return empty buffer on error
            result.data = std::make_shared<NativeArrayBuffer>(nullptr, 0);
        }

        return result;
    });
}

// ---------- Server Streaming RPC ----------
std::string HybridGrpcClient::serverStreamingCall(
    const std::string& method,
    const std::shared_ptr<ArrayBuffer>& requestData,
    const std::function<void(const std::shared_ptr<ArrayBuffer>&)>& onData,
    const std::function<void(double, const std::string&)>& onEnd) {

    if (!_stub) {
        throw std::runtime_error("gRPC channel not created. Call createChannel() first.");
    }

    std::string streamId = generateStreamId();
    auto activeStream = std::make_shared<ActiveStream>();
    activeStream->context = std::make_unique<grpc::ClientContext>();

    // Store the active stream
    {
        std::lock_guard<std::mutex> lock(_streamsMutex);
        _activeStreams[streamId] = activeStream;
    }

    // Convert request data
    grpc::ByteBuffer request = arrayBufferToByteBuffer(requestData);

    // Spawn a thread for the streaming call
    activeStream->thread = std::thread([this, method, request, onData, onEnd, streamId, activeStream]() {
        grpc::CompletionQueue cq;

        // Prepare the call (server streaming uses PrepareCall which gives a reader/writer)
        auto call = _stub->PrepareCall(activeStream->context.get(), method, &cq);
        call->StartCall((void*)1);

        void* got_tag;
        bool ok = false;
        cq.Next(&got_tag, &ok);

        if (!ok) {
            onEnd(static_cast<double>(grpc::StatusCode::INTERNAL), "Failed to start stream");
            return;
        }

        // Write the request
        call->Write(request, (void*)2);
        cq.Next(&got_tag, &ok);

        // Signal we're done writing (half-close)
        call->WritesDone((void*)3);
        cq.Next(&got_tag, &ok);

        // Read responses
        while (!activeStream->cancelled) {
            grpc::ByteBuffer responseBuffer;
            call->Read(&responseBuffer, (void*)4);
            
            if (!cq.Next(&got_tag, &ok) || !ok) {
                break;
            }

            // Convert and send to JS
            auto data = byteBufferToArrayBuffer(responseBuffer);
            onData(data);
        }

        // Finish the call
        grpc::Status status;
        call->Finish(&status, (void*)5);
        cq.Next(&got_tag, &ok);

        // Report end
        onEnd(static_cast<double>(status.error_code()), status.error_message());

        // Clean up
        {
            std::lock_guard<std::mutex> lock(_streamsMutex);
            _activeStreams.erase(streamId);
        }
    });

    return streamId;
}

// ---------- Cancel Stream ----------
void HybridGrpcClient::cancelStream(const std::string& streamId) {
    std::lock_guard<std::mutex> lock(_streamsMutex);
    auto it = _activeStreams.find(streamId);
    if (it != _activeStreams.end()) {
        it->second->cancelled = true;
        if (it->second->context) {
            it->second->context->TryCancel();
        }
        if (it->second->thread.joinable()) {
            it->second->thread.detach();
        }
        _activeStreams.erase(it);
    }
}

// ---------- Helpers ----------
std::string HybridGrpcClient::generateStreamId() {
    uint64_t id = _streamIdCounter.fetch_add(1);
    std::ostringstream oss;
    oss << "stream_" << id;
    return oss.str();
}

grpc::ByteBuffer HybridGrpcClient::arrayBufferToByteBuffer(const std::shared_ptr<ArrayBuffer>& buffer) {
    if (!buffer || buffer->size() == 0) {
        return grpc::ByteBuffer();
    }
    
    grpc_slice slice = grpc_slice_from_copied_buffer(
        reinterpret_cast<const char*>(buffer->data()), buffer->size());
    grpc::Slice grpcSlice(slice, grpc::Slice::STEAL_REF);
    grpc::ByteBuffer byteBuffer(&grpcSlice, 1);
    return byteBuffer;
}

std::shared_ptr<ArrayBuffer> HybridGrpcClient::byteBufferToArrayBuffer(const grpc::ByteBuffer& buffer) {
    std::vector<grpc::Slice> slices;
    buffer.Dump(&slices);
    
    size_t totalSize = 0;
    for (auto& slice : slices) {
        totalSize += slice.size();
    }
    
    if (totalSize == 0) {
        return std::make_shared<NativeArrayBuffer>(nullptr, 0);
    }
    
    // Allocate and copy all slices into a single buffer
    auto data = new uint8_t[totalSize];
    size_t offset = 0;
    for (auto& slice : slices) {
        memcpy(data + offset, slice.begin(), slice.size());
        offset += slice.size();
    }
    
    // Create an owning ArrayBuffer
    return std::make_shared<NativeArrayBuffer>(
        data,
        totalSize,
        [data]() { delete[] data; }
    );
}

} // namespace margelo::nitro::nitrogrpc
