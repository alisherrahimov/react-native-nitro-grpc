#pragma once
#include <vector>
#include "HybridNitroGrpcSpec.hpp"

namespace margelo::nitro::nitrogrpc {
class HybridNitroGrpc : public HybridNitroGrpcSpec {
    public:
        HybridNitroGrpc() : HybridObject(TAG), HybridNitroGrpcSpec() {}
       
        double sum(double a, double b) override;
    };
} // namespace margelo::nitro::nitrogrpc
