#include "pyfmi_interop/transport/zmq_transport.hpp"

#include "pyfmi_interop/transport/transport_uri.hpp"

#include <zmq.h>

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace pyfmi_interop {
namespace transport {
namespace {

constexpr std::size_t kTopicBytes = 8;
constexpr int kSendHighWaterMark = 4;
constexpr int kReceiveHighWaterMark = 16;

[[noreturn]] void throw_last_zmq(const std::string& action) {
    const int error = zmq_errno();
    throw TransportError("zmq transport: " + action + ": " +
                         std::string(zmq_strerror(error)));
}

void set_socket_option(void* socket, int option, int value, const char* name) {
    if (zmq_setsockopt(socket, option, &value, sizeof(value)) != 0) {
        throw_last_zmq(std::string("setsockopt ") + name);
    }
}

std::array<std::byte, kTopicBytes> decode_topic(const std::string& hex) {
    if (hex.size() != kTopicBytes * 2u) {
        throw TransportError("zmq transport: topic must be exactly 16 hex characters");
    }
    const auto nibble = [&hex](std::size_t index) -> unsigned {
        const char character = hex[index];
        if (character >= '0' && character <= '9') {
            return static_cast<unsigned>(character - '0');
        }
        if (character >= 'a' && character <= 'f') {
            return static_cast<unsigned>(character - 'a' + 10);
        }
        if (character >= 'A' && character <= 'F') {
            return static_cast<unsigned>(character - 'A' + 10);
        }
        throw TransportError("zmq transport: topic '" + hex + "' is not hexadecimal");
    };

    std::array<std::byte, kTopicBytes> topic {};
    for (std::size_t index = 0; index < kTopicBytes; ++index) {
        const unsigned high = nibble(index * 2u);
        const unsigned low = nibble(index * 2u + 1u);
        topic[index] = static_cast<std::byte>((high << 4u) | low);
    }
    return topic;
}

std::string tcp_endpoint(const Endpoint& endpoint) {
    return "tcp://" + endpoint.host + ":" + std::to_string(endpoint.port);
}

}  // namespace

struct ZmqTransport::Impl {
    void* context = nullptr;
    void* publisher = nullptr;
    void* subscriber = nullptr;
    std::array<std::byte, kTopicBytes> topic {};
    std::deque<std::vector<std::byte>> inbox;
};

ZmqTransport::ZmqTransport() : impl_(std::make_unique<Impl>()) {}

ZmqTransport::~ZmqTransport() {
    finalize();
}

void ZmqTransport::initialize(const std::string& uri) {
    finalize();

    const Uri parsed = parse_uri(uri);
    if (parsed.scheme != "zmq") {
        throw TransportError("zmq transport: URI scheme is '" + parsed.scheme +
                             "', expected 'zmq'");
    }
    if (!parsed.role) {
        throw TransportError("zmq transport: URI is missing role");
    }
    if (!parsed.topic) {
        throw TransportError("zmq transport: URI is missing topic");
    }
    const std::string& role = *parsed.role;
    if (role != "sender" && role != "receiver" && role != "adapter") {
        throw TransportError("zmq transport: role '" + role +
                             "' must be sender, receiver or adapter");
    }
    const bool is_adapter = role == "adapter";
    const bool is_sender = role == "sender" || is_adapter;
    const bool is_receiver = role == "receiver" || is_adapter;
    if (is_adapter && !parsed.peer) {
        throw TransportError(
            "zmq transport: an adapter binds 'local_address' and connects "
            "'peer_address'");
    }

    // `local_address` is the bind endpoint; `peer_address` is the connect
    // endpoint.  One-way roles bind when no peer is given and connect when one
    // is.  An adapter publishes from its bound endpoint and subscribes to the
    // peer's bound endpoint.
    const bool publisher_binds = is_sender && (is_adapter || !parsed.peer);
    const bool subscriber_binds = is_receiver && !is_adapter && !parsed.peer;

    impl_->topic = decode_topic(*parsed.topic);

    impl_->context = zmq_ctx_new();
    if (impl_->context == nullptr) {
        throw TransportError("zmq: " + std::string(zmq_strerror(zmq_errno())));
    }

    try {
        if (is_sender) {
            impl_->publisher = zmq_socket(impl_->context, ZMQ_PUB);
            if (impl_->publisher == nullptr) {
                throw_last_zmq("cannot create PUB socket");
            }
            set_socket_option(impl_->publisher, ZMQ_SNDHWM, kSendHighWaterMark,
                              "ZMQ_SNDHWM");
            set_socket_option(impl_->publisher, ZMQ_LINGER, 0, "ZMQ_LINGER");
            const std::string endpoint =
                tcp_endpoint(publisher_binds ? parsed.bind : *parsed.peer);
            if (publisher_binds) {
                if (zmq_bind(impl_->publisher, endpoint.c_str()) != 0) {
                    throw_last_zmq("bind " + endpoint);
                }
            } else if (zmq_connect(impl_->publisher, endpoint.c_str()) != 0) {
                throw_last_zmq("connect " + endpoint);
            }
        }
        if (is_receiver) {
            impl_->subscriber = zmq_socket(impl_->context, ZMQ_SUB);
            if (impl_->subscriber == nullptr) {
                throw_last_zmq("cannot create SUB socket");
            }
            set_socket_option(impl_->subscriber, ZMQ_RCVHWM, kReceiveHighWaterMark,
                              "ZMQ_RCVHWM");
            set_socket_option(impl_->subscriber, ZMQ_LINGER, 0, "ZMQ_LINGER");
            // The wire envelope starts with the 8-byte model id, so the topic
            // filter is a prefix subscription; libzmq moves and filters bytes
            // without this transport parsing a frame.
            if (zmq_setsockopt(impl_->subscriber, ZMQ_SUBSCRIBE,
                               impl_->topic.data(), impl_->topic.size()) != 0) {
                throw_last_zmq("setsockopt ZMQ_SUBSCRIBE");
            }
            const std::string endpoint =
                tcp_endpoint(subscriber_binds ? parsed.bind : *parsed.peer);
            if (subscriber_binds) {
                if (zmq_bind(impl_->subscriber, endpoint.c_str()) != 0) {
                    throw_last_zmq("bind " + endpoint);
                }
            } else if (zmq_connect(impl_->subscriber, endpoint.c_str()) != 0) {
                throw_last_zmq("connect " + endpoint);
            }
        }
    } catch (...) {
        finalize();
        throw;
    }

    stats_ = {};
}

void ZmqTransport::finalize() {
    if (impl_->publisher != nullptr) {
        (void)zmq_close(impl_->publisher);
        impl_->publisher = nullptr;
    }
    if (impl_->subscriber != nullptr) {
        (void)zmq_close(impl_->subscriber);
        impl_->subscriber = nullptr;
    }
    if (impl_->context != nullptr) {
        (void)zmq_ctx_term(impl_->context);
        impl_->context = nullptr;
    }
    impl_->inbox.clear();
}

bool ZmqTransport::send(ByteSpan frame) {
    if (impl_->publisher == nullptr) {
        throw TransportError(
            "zmq transport: send requires a publisher socket (role sender or adapter)");
    }

    // One socket call moves the whole wire frame.  The envelope already starts
    // with the topic, so no separate topic frame exists to become orphaned.
    const int sent = zmq_send(impl_->publisher, frame.data(), frame.size(),
                              ZMQ_DONTWAIT);
    if (sent < 0) {
        const int error = zmq_errno();
        if (error == EAGAIN || error == EWOULDBLOCK) {
            // No peer attached or the send high-water mark is reached.  This is
            // the recoverable peer-unavailable class, never a partial frame.
            return false;
        }
        throw TransportError("zmq transport: send: " +
                             std::string(zmq_strerror(error)));
    }
    ++stats_.frames_sent;
    return true;
}

void ZmqTransport::fill_inbox() {
    if (impl_->subscriber == nullptr) {
        throw TransportError(
            "zmq transport: receive requires a subscriber socket (role receiver or adapter)");
    }

    for (;;) {
        zmq_msg_t message;
        if (zmq_msg_init(&message) != 0) {
            throw_last_zmq("cannot allocate receive frame");
        }
        if (zmq_msg_recv(&message, impl_->subscriber, ZMQ_DONTWAIT) < 0) {
            const int error = zmq_errno();
            zmq_msg_close(&message);
            if (error == EAGAIN || error == EWOULDBLOCK) {
                break;
            }
            throw TransportError("zmq transport: receive: " +
                                 std::string(zmq_strerror(error)));
        }

        std::vector<std::byte> frame(zmq_msg_size(&message));
        if (!frame.empty()) {
            std::memcpy(frame.data(), zmq_msg_data(&message), frame.size());
        }
        zmq_msg_close(&message);
        impl_->inbox.push_back(std::move(frame));
    }
}

std::optional<std::vector<std::byte>> ZmqTransport::receive() {
    fill_inbox();
    if (impl_->inbox.empty()) {
        return std::nullopt;
    }
    std::vector<std::byte> frame = std::move(impl_->inbox.front());
    impl_->inbox.pop_front();
    ++stats_.frames_received;
    return frame;
}

void ZmqTransport::receive_available(std::vector<std::vector<std::byte>>& out) {
    fill_inbox();
    for (auto& frame : impl_->inbox) {
        out.push_back(std::move(frame));
    }
    stats_.frames_received += impl_->inbox.size();
    impl_->inbox.clear();
}

REGISTER_TRANSPORT("zmq", []() -> std::unique_ptr<Transport> {
    return std::make_unique<ZmqTransport>();
});

}  // namespace transport
}  // namespace pyfmi_interop
