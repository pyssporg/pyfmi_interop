#pragma once

#include <deque>
#include <optional>
#include <vector>

#include "pyfmi_interop/runtime/transport.hpp"

namespace pyfmi_interop {

// In-process reference transport used by tests and single-process models.
// send() enqueues a frame; receive() returns the oldest queued frame and
// receive_available() drains the queue in arrival order.
class LoopbackTransport final : public Transport {
public:
    LoopbackTransport() = default;

    void initialize(const std::string& uri) override;
    void finalize() override;
    bool send(ByteSpan frame) override;
    std::optional<std::vector<std::byte>> receive() override;
    void receive_available(std::vector<std::vector<std::byte>>& out) override;

private:
    std::deque<std::vector<std::byte>> inbox_;
};

}  // namespace pyfmi_interop
