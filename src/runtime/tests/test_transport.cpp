#include "pyfmi_interop/runtime/loopback_transport.hpp"
#include "pyfmi_interop/runtime/transport.hpp"
#include "pyfmi_interop/runtime/wire.hpp"
#include "pyfmi_interop/transport/transport_uri.hpp"
#include "pyfmi_interop/transport/tcp_transport.hpp"
#include "pyfmi_interop/transport/udp_transport.hpp"
#include "pyfmi_interop/transport/unix_transport.hpp"
#if defined(PYFMI_INTEROP_HAVE_ZMQ)
#include "pyfmi_interop/transport/zmq_transport.hpp"
#endif

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace {

using pyfmi_interop::LoopbackTransport;
using pyfmi_interop::Transport;
using pyfmi_interop::TransportError;
using pyfmi_interop::TransportStats;
using pyfmi_interop::transport::TcpTransport;
using pyfmi_interop::transport::UdpTransport;
using pyfmi_interop::transport::UnixTransport;
#if defined(PYFMI_INTEROP_HAVE_ZMQ)
using pyfmi_interop::transport::ZmqTransport;
#endif

int fail(const char* message) {
    std::cerr << message << '\n';
    return EXIT_FAILURE;
}

std::vector<std::byte> to_bytes(const std::vector<std::uint8_t>& bytes) {
    std::vector<std::byte> converted(bytes.size());
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        converted[index] = static_cast<std::byte>(bytes[index]);
    }
    return converted;
}

bool equals(const std::optional<std::vector<std::byte>>& frame,
            const std::vector<std::uint8_t>& expected) {
    return frame.has_value() && frame->size() == expected.size() &&
           std::equal(frame->begin(), frame->end(), expected.begin(),
                      [](std::byte left, std::uint8_t right) {
                          return std::to_integer<std::uint8_t>(left) == right;
                      });
}

std::vector<std::uint8_t> sample_frame() {
    const auto model_id = pyfmi_interop::wire::model_id("transport-test", {});
    const auto encoded = pyfmi_interop::wire::encode_frame(
        model_id, "hello", 1, 1, 0, pyfmi_interop::wire::PayloadFormat::Opaque);
    return encoded.frame;
}

bool send_all(int socket, const std::uint8_t* data, std::size_t size) {
    std::size_t offset = 0;
    while (offset < size) {
        const ssize_t written = ::send(socket, data + offset, size - offset, 0);
        if (written <= 0) {
            return false;
        }
        offset += static_cast<std::size_t>(written);
    }
    return true;
}

int raw_connect(std::uint16_t port) {
    const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket < 0) {
        return -1;
    }
    sockaddr_in address {};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(socket, reinterpret_cast<const sockaddr*>(&address),
                  sizeof(address)) != 0) {
        ::close(socket);
        return -1;
    }
    return socket;
}

std::string unique_socket_path(const char* tag) {
    return "/tmp/pyfmi_interop_unix_" + std::to_string(::getpid()) + "_" + tag +
           ".sock";
}

socklen_t unix_address_length(const std::string& path) {
    return static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + path.size() + 1u);
}

bool bind_raw_datagram(const std::string& path) {
    const int socket = ::socket(AF_UNIX, SOCK_DGRAM, 0);
    if (socket < 0) {
        return false;
    }
    sockaddr_un address {};
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path, path.c_str(), path.size() + 1u);
    const bool bound =
        ::bind(socket, reinterpret_cast<const sockaddr*>(&address),
               unix_address_length(path)) == 0;
    ::close(socket);
    return bound;
}

#if defined(PYFMI_INTEROP_HAVE_ZMQ)
std::uint16_t free_tcp_port() {
    const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket < 0) {
        return 0;
    }
    sockaddr_in address {};
    address.sin_family = AF_INET;
    address.sin_port = 0;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::bind(socket, reinterpret_cast<const sockaddr*>(&address),
               sizeof(address)) != 0) {
        ::close(socket);
        return 0;
    }
    socklen_t length = sizeof(address);
    if (::getsockname(socket, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        ::close(socket);
        return 0;
    }
    const std::uint16_t port = ntohs(address.sin_port);
    ::close(socket);
    return port;
}
#endif

std::optional<std::vector<std::byte>> receive_retry(Transport& transport) {
    std::optional<std::vector<std::byte>> frame;
    for (int attempt = 0; attempt < 2000 && !frame; ++attempt) {
        frame = transport.receive();
        if (!frame) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    return frame;
}

}  // namespace

int main() {
    // Registry: names sorted, unknown name lists every backend.
    const std::vector<std::string> names = pyfmi_interop::transport_names();
    if (!std::is_sorted(names.begin(), names.end()) ||
        std::find(names.begin(), names.end(), "loopback") == names.end() ||
        std::find(names.begin(), names.end(), "udp") == names.end() ||
        std::find(names.begin(), names.end(), "tcp") == names.end() ||
        std::find(names.begin(), names.end(), "unix") == names.end()) {
        return fail("transport registry names");
    }
#if defined(PYFMI_INTEROP_HAVE_ZMQ)
    if (std::find(names.begin(), names.end(), "zmq") == names.end()) {
        return fail("transport registry names must include zmq");
    }
#endif
    try {
        (void)pyfmi_interop::make_transport("does-not-exist");
        return fail("unknown transport must throw");
    } catch (const TransportError& error) {
        const std::string message = error.what();
        if (message.find("known transports:") == std::string::npos ||
            message.find("loopback") == std::string::npos) {
            return fail("unknown transport message must list known names");
        }
    }

    // URI parsing: mode is optional (fan-out by default) and zmq-only.
    {
        const auto defaulted = pyfmi_interop::transport::parse_uri(
            "zmq://127.0.0.1:5000?role=receiver&topic=0011223344556677");
        if (defaulted.mode.has_value()) {
            return fail("zmq URI without mode must stay unspecified");
        }
        const auto modelled = pyfmi_interop::transport::parse_uri(
            "zmq://127.0.0.1:5000?role=receiver&topic=0011223344556677"
            "&mode=fan-in");
        if (!modelled.mode || *modelled.mode != "fan-in") {
            return fail("zmq URI mode=fan-in");
        }
        const auto single = pyfmi_interop::transport::parse_uri(
            "zmq://127.0.0.1:5000?role=receiver&topic=0011223344556677"
            "&mode=single");
        if (!single.mode || *single.mode != "single") {
            return fail("zmq URI mode=single");
        }
        const auto owner_local = pyfmi_interop::transport::parse_uri(
            "zmq://127.0.0.1:5000?role=receiver&topic=0011223344556677"
            "&owner=local");
        if (!owner_local.owner || *owner_local.owner != "local") {
            return fail("zmq URI owner=local");
        }
        const auto owner_peer = pyfmi_interop::transport::parse_uri(
            "zmq://127.0.0.1:5000?role=sender&topic=0011223344556677"
            "&owner=peer");
        if (!owner_peer.owner || *owner_peer.owner != "peer") {
            return fail("zmq URI owner=peer");
        }
        if (defaulted.owner.has_value()) {
            return fail("zmq URI without owner must stay unspecified");
        }
        try {
            (void)pyfmi_interop::transport::parse_uri(
                "zmq://127.0.0.1:5000?role=receiver&topic=0011223344556677"
                "&owner=sideways");
            return fail("unknown zmq owner must be rejected");
        } catch (const TransportError&) {
        }
        try {
            (void)pyfmi_interop::transport::parse_uri(
                "udp://127.0.0.1:5000?owner=local");
            return fail("owner must be rejected on a non-zmq URI");
        } catch (const TransportError&) {
        }
        try {
            (void)pyfmi_interop::transport::parse_uri(
                "udp://127.0.0.1:5000?mode=fan-in");
            return fail("mode must be rejected on a non-zmq URI");
        } catch (const TransportError&) {
        }
        try {
            (void)pyfmi_interop::transport::parse_uri(
                "zmq://127.0.0.1:5000?role=receiver&topic=0011223344556677"
                "&mode=sideways");
            return fail("unknown zmq mode must be rejected");
        } catch (const TransportError&) {
        }
    }

    const std::vector<std::uint8_t> expected = sample_frame();

    // Loopback byte round trip and FIFO ordering.  Constructing the class
    // directly also keeps its registration object linked in this test binary.
    {
        LoopbackTransport loopback;
        std::vector<std::byte> first(expected.size(), std::byte{0x01});
        std::vector<std::byte> second = to_bytes(expected);
        std::vector<std::byte> third(expected.size(), std::byte{0x03});
        if (!loopback.send(first) || !loopback.send(second) ||
            !loopback.send(third)) {
            return fail("loopback send");
        }
        const auto received = loopback.receive();
        if (!received || *received != first) {
            return fail("loopback must return the oldest frame");
        }
        std::vector<std::vector<std::byte>> drained;
        loopback.receive_available(drained);
        if (drained.size() != 2 || drained[0] != second || drained[1] != third) {
            return fail("loopback receive_available arrival order");
        }
        const TransportStats stats = loopback.stats();
        if (stats.frames_sent != 3 || stats.frames_received != 3 ||
            stats.dropped_stale != 0) {
            return fail("loopback stats");
        }
    }

    // UDP round trip over 127.0.0.1 with an ephemeral receive port.
    {
        UdpTransport receiver;
        receiver.initialize("udp://127.0.0.1:0");
        UdpTransport sender;
        sender.initialize("udp://127.0.0.1:0?peer=127.0.0.1:" +
                          std::to_string(receiver.bound_port()));
        std::vector<std::byte> second = to_bytes(expected);
        second.push_back(std::byte{0x7f});
        std::vector<std::byte> third = to_bytes(expected);
        third.push_back(std::byte{0x7e});
        if (!sender.send(to_bytes(expected)) || !sender.send(second) ||
            !sender.send(third)) {
            return fail("udp send");
        }
        std::vector<std::vector<std::byte>> received;
        for (int attempt = 0; attempt < 2000 && received.size() < 3; ++attempt) {
            receiver.receive_available(received);
            if (received.size() < 3) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (received.size() != 3 || received[0] != to_bytes(expected) ||
            received[1] != second || received[2] != third) {
            return fail("udp FIFO arrival order");
        }
        if (sender.stats().frames_sent != 3 || receiver.stats().frames_received != 3 ||
            receiver.stats().dropped_stale != 0) {
            return fail("udp stats");
        }

        std::vector<std::byte> oversized(65508, std::byte{0});
        try {
            (void)sender.send(oversized);
            return fail("udp must reject a frame larger than 65507 bytes");
        } catch (const TransportError&) {
        }
    }

    // TCP reassembly: header and payload arrive in separate writes.
    {
        TcpTransport server;
        server.initialize("tcp://127.0.0.1:0");
        const int client = raw_connect(server.bound_port());
        if (client < 0) {
            return fail("tcp raw connect");
        }

        const std::size_t header_size = pyfmi_interop::wire::kHeaderSize;
        if (!send_all(client, expected.data(), header_size)) {
            ::close(client);
            return fail("tcp split header write");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        if (!send_all(client, expected.data() + header_size,
                      expected.size() - header_size)) {
            ::close(client);
            return fail("tcp split payload write");
        }

        std::optional<std::vector<std::byte>> received;
        for (int attempt = 0; attempt < 2000 && !received; ++attempt) {
            received = server.receive();
            if (!received) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (!equals(received, expected)) {
            ::close(client);
            return fail("tcp split-frame reassembly");
        }
        if (server.stats().frames_received != 1) {
            ::close(client);
            return fail("tcp stats");
        }

        // Two more complete frames in one stream burst must both queue.
        std::vector<std::uint8_t> burst = expected;
        burst.insert(burst.end(), expected.begin(), expected.end());
        if (!send_all(client, burst.data(), burst.size())) {
            ::close(client);
            return fail("tcp burst write");
        }
        std::vector<std::vector<std::byte>> queued;
        for (int attempt = 0; attempt < 2000 && queued.size() < 2; ++attempt) {
            server.receive_available(queued);
            if (queued.size() < 2) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (queued.size() != 2) {
            ::close(client);
            return fail("tcp extraction must enqueue every complete frame");
        }

        // Server -> client send path.
        if (!server.send(to_bytes(expected))) {
            ::close(client);
            return fail("tcp send");
        }
        std::vector<std::uint8_t> received_bytes(expected.size());
        std::size_t offset = 0;
        while (offset < received_bytes.size()) {
            const ssize_t count = ::recv(client, received_bytes.data() + offset,
                                         received_bytes.size() - offset, 0);
            if (count <= 0) {
                break;
            }
            offset += static_cast<std::size_t>(count);
        }
        ::close(client);
        if (offset != expected.size() || received_bytes != expected) {
            return fail("tcp send payload");
        }
    }

    // Unix pathname round trip.  The receiver replies to the last observed
    // sender because it has no peer=, so both directions are covered.
    {
        const std::string receiver_path = unique_socket_path("rx");
        const std::string sender_path = unique_socket_path("tx");
        (void)::unlink(receiver_path.c_str());
        (void)::unlink(sender_path.c_str());

        UnixTransport receiver;
        receiver.initialize("unix://" + receiver_path);
        UnixTransport sender;
        sender.initialize("unix://" + sender_path + "?peer=" + receiver_path);
        if (receiver.bound_path() != receiver_path ||
            sender.bound_path() != sender_path) {
            return fail("unix bound_path");
        }
        if (!sender.send(to_bytes(expected))) {
            return fail("unix pathname send");
        }
        const auto received = receive_retry(receiver);
        if (!equals(received, expected)) {
            return fail("unix pathname round trip");
        }
        if (sender.stats().frames_sent != 1 || receiver.stats().frames_received != 1) {
            return fail("unix pathname stats");
        }
        if (!receiver.send(to_bytes(expected))) {
            return fail("unix reply to last sender send");
        }
        const auto reply = receive_retry(sender);
        if (!equals(reply, expected)) {
            return fail("unix reply to last sender");
        }
    }

    // Abstract-namespace round trip: no filesystem entry and no cleanup.
    {
        const std::string receiver_name =
            "@pyfmi_interop_abs_rx_" + std::to_string(::getpid());
        const std::string sender_name =
            "@pyfmi_interop_abs_tx_" + std::to_string(::getpid());
        UnixTransport receiver;
        receiver.initialize("unix://" + receiver_name);
        UnixTransport sender;
        sender.initialize("unix://" + sender_name + "?peer=" + receiver_name);
        std::vector<std::byte> second = to_bytes(expected);
        second.push_back(std::byte{0x42});
        std::vector<std::byte> third = to_bytes(expected);
        third.push_back(std::byte{0x43});
        if (!sender.send(to_bytes(expected)) || !sender.send(second) ||
            !sender.send(third)) {
            return fail("unix abstract send");
        }
        std::vector<std::vector<std::byte>> received;
        for (int attempt = 0; attempt < 2000 && received.size() < 3; ++attempt) {
            receiver.receive_available(received);
            if (received.size() < 3) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (received.size() != 3 || received[0] != to_bytes(expected) ||
            received[1] != second || received[2] != third) {
            return fail("unix abstract FIFO arrival order");
        }
    }

    // A pathname left behind by a closed socket is stale; initialize unlinks
    // it before bind.  finalize removes the pathname this instance created.
    {
        const std::string path = unique_socket_path("stale");
        (void)::unlink(path.c_str());
        if (!bind_raw_datagram(path)) {
            return fail("unix raw stale bind");
        }
        UnixTransport transport;
        transport.initialize("unix://" + path);
        if (transport.bound_path() != path) {
            return fail("unix stale rebind");
        }
        transport.finalize();
        if (::access(path.c_str(), F_OK) == 0) {
            return fail("unix finalize must remove its pathname");
        }
        transport.initialize("unix://" + path);
        transport.finalize();
    }

    // Oversize frames map to TransportError before any send.
    {
        const std::string path = unique_socket_path("oversize");
        UnixTransport transport;
        transport.initialize("unix://" + path);
        std::vector<std::byte> oversized(65508, std::byte{0});
        try {
            (void)transport.send(oversized);
            return fail("unix must reject a frame larger than 65507 bytes");
        } catch (const TransportError&) {
        }
    }

#if defined(PYFMI_INTEROP_HAVE_ZMQ)
    // ZeroMQ PUB/SUB carries [8-byte model-id topic, unchanged wire frame].
    {
        const std::uint16_t port = free_tcp_port();
        if (port == 0) {
            return fail("zmq free port");
        }
        const std::string topic = "0011223344556677";
        const std::string endpoint = "127.0.0.1:" + std::to_string(port);

        ZmqTransport receiver;
        receiver.initialize("zmq://0.0.0.0:0?peer=" + endpoint +
                            "&role=receiver&topic=" + topic + "&mode=fan-out");
        if (receiver.receive()) {
            return fail("zmq receive before send must be empty");
        }

        ZmqTransport sender;
        sender.initialize("zmq://" + endpoint + "?role=sender&topic=" + topic +
                          "&mode=fan-out");

        // A fresh SUB joins asynchronously; retry sends until the subscription
        // handshake lets the frame through.
        std::optional<std::vector<std::byte>> received;
        for (int attempt = 0; attempt < 2000 && !received; ++attempt) {
            if (!sender.send(to_bytes(expected))) {
                return fail("zmq send");
            }
            received = receiver.receive();
            if (!received) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (!equals(received, expected)) {
            return fail("zmq round trip");
        }
        if (sender.stats().frames_sent == 0 ||
            receiver.stats().frames_received != 1) {
            return fail("zmq stats");
        }

        // A receiver subscribed to a different model id must never see it.
        ZmqTransport other;
        other.initialize("zmq://0.0.0.0:0?peer=" + endpoint +
                         "&role=receiver&topic=8899aabbccddeeff&mode=fan-out");
        for (int attempt = 0; attempt < 100; ++attempt) {
            if (!sender.send(to_bytes(expected))) {
                return fail("zmq second send");
            }
            if (other.receive()) {
                return fail("zmq different topic must not receive");
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        sender.finalize();
        receiver.finalize();
        other.finalize();
    }

    // ZeroMQ fan-out with reversed ownership: the subscriber binds its local
    // endpoint and the publisher connects to it.
    {
        const std::uint16_t port = free_tcp_port();
        if (port == 0) {
            return fail("zmq reversed fan-out free port");
        }
        const std::string topic = "0011223344556677";
        const std::string endpoint = "127.0.0.1:" + std::to_string(port);

        ZmqTransport receiver;
        receiver.initialize("zmq://" + endpoint + "?role=receiver&topic=" +
                            topic + "&mode=fan-out&owner=local");
        if (receiver.receive()) {
            return fail("zmq reversed fan-out receive before send must be empty");
        }

        ZmqTransport sender;
        sender.initialize("zmq://0.0.0.0:0?peer=" + endpoint +
                          "&role=sender&topic=" + topic +
                          "&mode=fan-out&owner=peer");

        std::optional<std::vector<std::byte>> received;
        for (int attempt = 0; attempt < 2000 && !received; ++attempt) {
            if (!sender.send(to_bytes(expected))) {
                return fail("zmq reversed fan-out send");
            }
            received = receiver.receive();
            if (!received) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (!equals(received, expected)) {
            return fail("zmq reversed fan-out round trip");
        }
        sender.finalize();
        receiver.finalize();
    }

    // ZeroMQ single mode uses the same publisher-binds arrangement as fan-out.
    {
        const std::uint16_t port = free_tcp_port();
        if (port == 0) {
            return fail("zmq single free port");
        }
        const std::string topic = "0011223344556677";
        const std::string endpoint = "127.0.0.1:" + std::to_string(port);

        ZmqTransport receiver;
        receiver.initialize("zmq://0.0.0.0:0?peer=" + endpoint +
                            "&role=receiver&topic=" + topic + "&mode=single");
        ZmqTransport sender;
        sender.initialize("zmq://" + endpoint + "?role=sender&topic=" + topic +
                          "&mode=single");

        std::optional<std::vector<std::byte>> received;
        for (int attempt = 0; attempt < 2000 && !received; ++attempt) {
            if (!sender.send(to_bytes(expected))) {
                return fail("zmq single send");
            }
            received = receiver.receive();
            if (!received) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (!equals(received, expected)) {
            return fail("zmq single round trip");
        }
        sender.finalize();
        receiver.finalize();
    }

    // ZeroMQ fan-in: the receiver XSUB-binds, a late sender PUB-connects, and
    // the subscription is replayed on attach so the frame arrives.
    {
        const std::uint16_t port = free_tcp_port();
        if (port == 0) {
            return fail("zmq fan-in free port");
        }
        const std::string topic = "0011223344556677";
        const std::string endpoint = "127.0.0.1:" + std::to_string(port);

        ZmqTransport receiver;
        receiver.initialize("zmq://" + endpoint + "?role=receiver&topic=" +
                            topic + "&mode=fan-in");
        if (receiver.receive()) {
            return fail("zmq fan-in receive before send must be empty");
        }

        ZmqTransport sender;
        sender.initialize("zmq://0.0.0.0:0?peer=" + endpoint +
                          "&role=sender&topic=" + topic + "&mode=fan-in");

        std::optional<std::vector<std::byte>> received;
        for (int attempt = 0; attempt < 2000 && !received; ++attempt) {
            if (!sender.send(to_bytes(expected))) {
                return fail("zmq fan-in send");
            }
            received = receiver.receive();
            if (!received) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (!equals(received, expected)) {
            return fail("zmq fan-in round trip");
        }
        if (sender.stats().frames_sent == 0 ||
            receiver.stats().frames_received != 1) {
            return fail("zmq fan-in stats");
        }

        sender.finalize();
        receiver.finalize();
    }

    // ZeroMQ fan-in with reversed ownership: the sender XPUB-binds and the
    // receiver XSUB-connects; the monitor replays the subscription on attach.
    {
        const std::uint16_t port = free_tcp_port();
        if (port == 0) {
            return fail("zmq reversed fan-in free port");
        }
        const std::string topic = "0011223344556677";
        const std::string endpoint = "127.0.0.1:" + std::to_string(port);

        ZmqTransport receiver;
        receiver.initialize("zmq://0.0.0.0:0?peer=" + endpoint +
                            "&role=receiver&topic=" + topic +
                            "&mode=fan-in&owner=peer");
        if (receiver.receive()) {
            return fail("zmq reversed fan-in receive before send must be empty");
        }

        ZmqTransport sender;
        sender.initialize("zmq://" + endpoint + "?role=sender&topic=" + topic +
                          "&mode=fan-in&owner=local");

        std::optional<std::vector<std::byte>> received;
        for (int attempt = 0; attempt < 2000 && !received; ++attempt) {
            if (!sender.send(to_bytes(expected))) {
                return fail("zmq reversed fan-in send");
            }
            received = receiver.receive();
            if (!received) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        if (!equals(received, expected)) {
            return fail("zmq reversed fan-in round trip");
        }
        if (sender.stats().frames_sent == 0 ||
            receiver.stats().frames_received != 1) {
            return fail("zmq reversed fan-in stats");
        }

        sender.finalize();
        receiver.finalize();
    }
#endif

    return EXIT_SUCCESS;
}
