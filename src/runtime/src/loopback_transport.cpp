#include "pyfmi_interop/runtime/loopback_transport.hpp"

#include <cstddef>
#include <utility>
#include <vector>

namespace pyfmi_interop {

void LoopbackTransport::initialize(const std::string& uri) {
    (void)uri;
    inbox_.clear();
}

void LoopbackTransport::finalize() {
    inbox_.clear();
}

bool LoopbackTransport::send(ByteSpan frame) {
    inbox_.emplace_back(frame.begin(), frame.end());
    ++stats_.frames_sent;
    return true;
}

std::optional<std::vector<std::byte>> LoopbackTransport::receive() {
    if (inbox_.empty()) {
        return std::nullopt;
    }
    std::vector<std::byte> frame = std::move(inbox_.front());
    inbox_.pop_front();
    ++stats_.frames_received;
    return frame;
}

void LoopbackTransport::receive_available(
    std::vector<std::vector<std::byte>>& out) {
    for (auto& frame : inbox_) {
        out.push_back(std::move(frame));
    }
    stats_.frames_received += inbox_.size();
    inbox_.clear();
}

namespace {
const bool kLoopbackRegistered = register_transport(
    "loopback", []() -> std::unique_ptr<Transport> {
        return std::make_unique<LoopbackTransport>();
    });
}

}  // namespace pyfmi_interop
