#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "pyfmi_interop/runtime/transport.hpp"

namespace pyfmi_interop {
namespace transport {

// ZeroMQ PUB/SUB transport.  One ZMQ message is the unchanged wire frame: the
// envelope starts with the 8-byte model id, so the SUB socket subscribes to
// that prefix and libzmq filters without this transport parsing bytes.  The
// URI is `zmq://<bind>:<port>?role=sender|receiver|adapter&topic=<16 hex>` with
// an optional `peer=<host>:<port>`.  `local_address` binds; `peer_address`
// connects.  A one-way role binds with no peer and connects with one; an
// adapter binds its publisher and connects its subscriber.  Every call is
// non-blocking; receive returns the oldest queued frame, keeping younger frames
// queued, and the header stays free of zmq.h.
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
    void receive_available(std::vector<std::vector<std::byte>>& out) override;

private:
    void fill_inbox();

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace transport
}  // namespace pyfmi_interop
