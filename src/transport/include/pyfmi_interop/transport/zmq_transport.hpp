#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "pyfmi_interop/runtime/transport.hpp"

namespace pyfmi_interop {
namespace transport {

// ZeroMQ PUB/SUB transport.  One ZMQ message is a two-frame multipart: the
// 8-byte model id (the subscription topic) followed by the unchanged wire
// frame.  The URI must be `zmq://<bind>:<port>?role=...&topic=<16 hex>` with a
// `peer=` for receiver and adapter roles.  Every call is non-blocking; receive
// keeps the newest queued frame and the header stays free of zmq.h.
class ZmqTransport final : public Transport {
public:
    ZmqTransport();
    ~ZmqTransport() override;

    ZmqTransport(const ZmqTransport&) = delete;
    ZmqTransport& operator=(const ZmqTransport&) = delete;

    void initialize(const std::string& uri) override;
    void finalize() override;
    bool send(ByteSpan frame) override;
    std::optional<std::vector<std::byte>> receive() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace transport
}  // namespace pyfmi_interop
