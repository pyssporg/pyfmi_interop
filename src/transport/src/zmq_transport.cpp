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
constexpr int kMonitorEvents =
    ZMQ_EVENT_CONNECTED | ZMQ_EVENT_ACCEPTED | ZMQ_EVENT_HANDSHAKE_SUCCEEDED;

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

// Fan-in subscription: one frame, '\x01' followed by the 8-byte model id.
// Sent best-effort; EAGAIN before a peer attaches is expected and harmless.
void send_subscription(void* xsub,
                       const std::array<std::byte, kTopicBytes>& topic) {
    std::array<std::byte, kTopicBytes + 1u> subscription;
    subscription[0] = std::byte{0x01};
    std::memcpy(subscription.data() + 1, topic.data(), topic.size());
    (void)zmq_send(xsub, subscription.data(), subscription.size(), ZMQ_DONTWAIT);
}

bool is_peer_event(std::uint16_t event) {
    return event == ZMQ_EVENT_CONNECTED || event == ZMQ_EVENT_ACCEPTED ||
           event == ZMQ_EVENT_HANDSHAKE_SUCCEEDED;
}

// Drain the monitor queue without blocking.  A binding XSUB must resend its
// subscription after every attach because libzmq never replays it to a late
// peer.  Monitor frames are [event+value][endpoint string].
void drain_monitor(void* monitor, void* xsub,
                   const std::array<std::byte, kTopicBytes>& topic) {
    if (monitor == nullptr || xsub == nullptr) {
        return;
    }
    for (;;) {
        zmq_msg_t event_frame;
        if (zmq_msg_init(&event_frame) != 0) {
            return;
        }
        if (zmq_msg_recv(&event_frame, monitor, ZMQ_DONTWAIT) < 0) {
            zmq_msg_close(&event_frame);
            return;
        }

        std::uint16_t event = 0;
        const bool has_event = zmq_msg_size(&event_frame) >= sizeof(event);
        if (has_event) {
            std::memcpy(&event, zmq_msg_data(&event_frame), sizeof(event));
        }
        bool more = zmq_msg_more(&event_frame) != 0;
        zmq_msg_close(&event_frame);

        while (more) {
            zmq_msg_t part;
            if (zmq_msg_init(&part) != 0) {
                return;
            }
            if (zmq_msg_recv(&part, monitor, ZMQ_DONTWAIT) < 0) {
                zmq_msg_close(&part);
                return;
            }
            more = zmq_msg_more(&part) != 0;
            zmq_msg_close(&part);
        }

        if (has_event && is_peer_event(event)) {
            send_subscription(xsub, topic);
        }
    }
}

// Consume the remaining parts of a multipart message, if any.  Used after a
// message has already been rejected so its tail never becomes a stray topic.
void drain_remainder(void* socket) {
    for (;;) {
        zmq_msg_t message;
        if (zmq_msg_init(&message) != 0) {
            return;
        }
        const int count = zmq_msg_recv(&message, socket, ZMQ_DONTWAIT);
        const bool more = count >= 0 && zmq_msg_more(&message) != 0;
        zmq_msg_close(&message);
        if (count < 0 || !more) {
            return;
        }
    }
}

}  // namespace

struct ZmqTransport::Impl {
    void* context = nullptr;
    void* publisher = nullptr;
    void* subscriber = nullptr;
    void* monitor = nullptr;
    std::string monitor_endpoint;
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
    const std::string mode = parsed.mode.value_or("fan-out");
    const bool fan_in = mode == "fan-in";
    const bool is_adapter = role == "adapter";
    const bool is_sender = role == "sender" || is_adapter;
    const bool is_receiver = role == "receiver" || is_adapter;

    bool publisher_binds = false;
    bool subscriber_binds = false;
    if (!parsed.owner) {
        // Canonical layout: fan-out/single binds the publisher and connects the
        // receiver; fan-in binds the XSUB receiver and connects the sender.
        publisher_binds = !fan_in;
        subscriber_binds = fan_in;
    } else {
        const bool owner_local = *parsed.owner == "local";
        publisher_binds = owner_local;
        // A receiver owns its subscription end under owner=local; an adapter
        // already publishes from the local end, so its subscriber connects.
        subscriber_binds = is_adapter ? !owner_local : owner_local;
    }
    const bool publisher_connects = is_sender && !publisher_binds;
    const bool subscriber_connects = is_receiver && !subscriber_binds;
    if ((publisher_connects || subscriber_connects) && !parsed.peer) {
        throw TransportError("zmq transport: role '" + role + "' in " + mode +
                             " mode requires a peer endpoint");
    }

    impl_->topic = decode_topic(*parsed.topic);

    impl_->context = zmq_ctx_new();
    if (impl_->context == nullptr) {
        throw TransportError("zmq: " + std::string(zmq_strerror(zmq_errno())));
    }

    try {
        if (is_sender) {
            // A binding fan-in sender is an XPUB so connecting XSUBs can send
            // their subscriptions; every other publisher form is a PUB.
            const bool xpub = fan_in && publisher_binds;
            impl_->publisher =
                zmq_socket(impl_->context, xpub ? ZMQ_XPUB : ZMQ_PUB);
            if (impl_->publisher == nullptr) {
                throw_last_zmq(xpub ? "cannot create XPUB socket"
                                    : "cannot create PUB socket");
            }
            set_socket_option(impl_->publisher, ZMQ_SNDHWM, kSendHighWaterMark,
                              "ZMQ_SNDHWM");
            set_socket_option(impl_->publisher, ZMQ_LINGER, 0, "ZMQ_LINGER");
            const std::string endpoint = tcp_endpoint(
                publisher_binds ? parsed.bind : *parsed.peer);
            if (publisher_binds) {
                if (zmq_bind(impl_->publisher, endpoint.c_str()) != 0) {
                    throw_last_zmq("bind " + endpoint);
                }
            } else if (zmq_connect(impl_->publisher, endpoint.c_str()) != 0) {
                throw_last_zmq("connect " + endpoint);
            }
        }
        if (is_receiver) {
            if (fan_in) {
                impl_->subscriber = zmq_socket(impl_->context, ZMQ_XSUB);
                if (impl_->subscriber == nullptr) {
                    throw_last_zmq("cannot create XSUB socket");
                }
                set_socket_option(impl_->subscriber, ZMQ_RCVHWM,
                                  kReceiveHighWaterMark, "ZMQ_RCVHWM");
                set_socket_option(impl_->subscriber, ZMQ_LINGER, 0, "ZMQ_LINGER");
                // The monitor must exist before bind or connect: a binding
                // socket reports peers as ACCEPTED and a connecting socket as
                // CONNECTED, and the subscription must be replayed once the
                // handshake completes.
                impl_->monitor_endpoint =
                    "inproc://pyfmi_interop-zmq-monitor-" +
                    std::to_string(
                        reinterpret_cast<std::uintptr_t>(impl_.get()));
                if (zmq_socket_monitor(impl_->subscriber,
                                       impl_->monitor_endpoint.c_str(),
                                       kMonitorEvents) != 0) {
                    throw_last_zmq("zmq_socket_monitor");
                }
                impl_->monitor = zmq_socket(impl_->context, ZMQ_PAIR);
                if (impl_->monitor == nullptr) {
                    throw_last_zmq("cannot create monitor PAIR socket");
                }
                set_socket_option(impl_->monitor, ZMQ_LINGER, 0, "ZMQ_LINGER");
                if (zmq_connect(impl_->monitor,
                                impl_->monitor_endpoint.c_str()) != 0) {
                    throw_last_zmq("connect " + impl_->monitor_endpoint);
                }
                const std::string endpoint = tcp_endpoint(
                    subscriber_binds ? parsed.bind : *parsed.peer);
                if (subscriber_binds) {
                    if (zmq_bind(impl_->subscriber, endpoint.c_str()) != 0) {
                        throw_last_zmq("bind " + endpoint);
                    }
                } else if (zmq_connect(impl_->subscriber, endpoint.c_str()) != 0) {
                    throw_last_zmq("connect " + endpoint);
                }
                // Best-effort initial subscription; the monitor replays it if
                // no peer had attached yet.
                send_subscription(impl_->subscriber, impl_->topic);
            } else {
                impl_->subscriber = zmq_socket(impl_->context, ZMQ_SUB);
                if (impl_->subscriber == nullptr) {
                    throw_last_zmq("cannot create SUB socket");
                }
                set_socket_option(impl_->subscriber, ZMQ_RCVHWM,
                                  kReceiveHighWaterMark, "ZMQ_RCVHWM");
                set_socket_option(impl_->subscriber, ZMQ_LINGER, 0, "ZMQ_LINGER");
                if (zmq_setsockopt(impl_->subscriber, ZMQ_SUBSCRIBE,
                                   impl_->topic.data(), impl_->topic.size()) != 0) {
                    throw_last_zmq("setsockopt ZMQ_SUBSCRIBE");
                }
                const std::string endpoint = tcp_endpoint(
                    subscriber_binds ? parsed.bind : *parsed.peer);
                if (subscriber_binds) {
                    if (zmq_bind(impl_->subscriber, endpoint.c_str()) != 0) {
                        throw_last_zmq("bind " + endpoint);
                    }
                } else if (zmq_connect(impl_->subscriber, endpoint.c_str()) != 0) {
                    throw_last_zmq("connect " + endpoint);
                }
            }
        }
    } catch (...) {
        finalize();
        throw;
    }

    stats_ = {};
}

void ZmqTransport::finalize() {
    if (impl_->subscriber != nullptr && !impl_->monitor_endpoint.empty()) {
        (void)zmq_socket_monitor(impl_->subscriber, nullptr, 0);
    }
    if (impl_->monitor != nullptr) {
        (void)zmq_close(impl_->monitor);
        impl_->monitor = nullptr;
    }
    impl_->monitor_endpoint.clear();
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

    zmq_msg_t topic_message;
    if (zmq_msg_init_size(&topic_message, impl_->topic.size()) != 0) {
        throw_last_zmq("cannot allocate topic frame");
    }
    std::memcpy(zmq_msg_data(&topic_message), impl_->topic.data(),
                impl_->topic.size());

    zmq_msg_t frame_message;
    if (zmq_msg_init_size(&frame_message, frame.size()) != 0) {
        const int error = zmq_errno();
        zmq_msg_close(&topic_message);
        throw TransportError("zmq transport: cannot allocate payload frame: " +
                             std::string(zmq_strerror(error)));
    }
    if (!frame.empty()) {
        std::memcpy(zmq_msg_data(&frame_message), frame.data(), frame.size());
    }

    if (zmq_msg_send(&topic_message, impl_->publisher,
                     ZMQ_SNDMORE | ZMQ_DONTWAIT) < 0) {
        const int error = zmq_errno();
        zmq_msg_close(&topic_message);
        zmq_msg_close(&frame_message);
        if (error == EAGAIN || error == EWOULDBLOCK) {
            return false;
        }
        throw TransportError("zmq transport: send topic frame: " +
                             std::string(zmq_strerror(error)));
    }

    // The topic frame is already queued, so a failure here leaves a partial
    // multipart that cannot be recalled: fail loudly instead of continuing.
    if (zmq_msg_send(&frame_message, impl_->publisher, ZMQ_DONTWAIT) < 0) {
        const int error = zmq_errno();
        zmq_msg_close(&frame_message);
        throw TransportError("zmq transport: send payload frame: " +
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

    // Replay the fan-in subscription when a peer attaches, then read data.
    drain_monitor(impl_->monitor, impl_->subscriber, impl_->topic);

    for (;;) {
        zmq_msg_t topic_message;
        if (zmq_msg_init(&topic_message) != 0) {
            throw_last_zmq("cannot allocate topic frame");
        }
        if (zmq_msg_recv(&topic_message, impl_->subscriber, ZMQ_DONTWAIT) < 0) {
            const int error = zmq_errno();
            zmq_msg_close(&topic_message);
            if (error == EAGAIN || error == EWOULDBLOCK) {
                break;
            }
            throw TransportError("zmq transport: receive topic frame: " +
                                 std::string(zmq_strerror(error)));
        }

        const bool has_payload = zmq_msg_more(&topic_message) != 0;
        const bool topic_matches =
            zmq_msg_size(&topic_message) == impl_->topic.size() &&
            std::memcmp(zmq_msg_data(&topic_message), impl_->topic.data(),
                        impl_->topic.size()) == 0;
        zmq_msg_close(&topic_message);

        if (!has_payload) {
            // A single-frame message has no tail to drain; draining here would
            // consume the head of the next queued message instead.  It is not a
            // frame the delivery layer can use.
            ++stats_.format_errors;
            continue;
        }
        if (!topic_matches) {
            drain_remainder(impl_->subscriber);
            ++stats_.format_errors;
            continue;
        }

        zmq_msg_t frame_message;
        if (zmq_msg_init(&frame_message) != 0) {
            throw_last_zmq("cannot allocate payload frame");
        }
        if (zmq_msg_recv(&frame_message, impl_->subscriber, ZMQ_DONTWAIT) < 0) {
            const int error = zmq_errno();
            zmq_msg_close(&frame_message);
            if (error == EAGAIN || error == EWOULDBLOCK) {
                break;
            }
            throw TransportError("zmq transport: receive payload frame: " +
                                 std::string(zmq_strerror(error)));
        }

        const bool extra_frames = zmq_msg_more(&frame_message) != 0;
        std::vector<std::byte> payload(zmq_msg_size(&frame_message));
        if (!payload.empty()) {
            std::memcpy(payload.data(), zmq_msg_data(&frame_message),
                        payload.size());
        }
        zmq_msg_close(&frame_message);

        if (extra_frames) {
            drain_remainder(impl_->subscriber);
            ++stats_.format_errors;
            continue;
        }

        impl_->inbox.push_back(std::move(payload));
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
