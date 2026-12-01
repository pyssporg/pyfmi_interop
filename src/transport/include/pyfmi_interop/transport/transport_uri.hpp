#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "pyfmi_interop/runtime/transport.hpp"

namespace pyfmi_interop {
namespace transport {

struct Endpoint {
    std::string host;
    std::uint16_t port = 0;
};

// Parsed configuration URI.  Grammar:
//   loopback
//   udp://<bind-host>:<port>[?peer=<host>:<port>]
//   tcp://<bind-host>:<port>[?peer=<host>:<port>]
//   unix://<abs-path>|@<abstract-name>[?peer=<abs-path>|@<abstract-name>]
//   zmq://<bind-host>:<port>[?peer=<host>:<port>]&role=sender|receiver|adapter
//                                                 &topic=<16 hex>
//                                                 [&mode=single|fan-out|fan-in]
//                                                 [&owner=local|peer]
// A port of 0 asks the OS for an ephemeral port.  The peer form of tcp is
// connect mode; without it the backend listens.  A unix address is kept in
// `bind_path`/`peer_path` exactly as written; `bind`/`peer` stay IP-only.
// Query options are introduced by '?' and separated by '&'.  `role`, `topic`,
// `mode` and `owner` are valid only with the `zmq` scheme; `topic` is exactly 16
// hexadecimal characters naming the 8-byte model id.  `mode` is optional and
// defaults to fan-out; `single` is one-to-one and uses the same publisher-binds
// arrangement.  `owner` is optional: `local` binds this artifact's local
// endpoint, `peer` connects to the peer endpoint, and its absence preserves the
// canonical publisher-binds (fan-out/single) or receiver-binds (fan-in) layout.
struct Uri {
    std::string scheme;
    Endpoint bind;
    std::optional<Endpoint> peer;
    std::string bind_path;
    std::optional<std::string> peer_path;
    std::optional<std::string> role;
    std::optional<std::string> topic;
    std::optional<std::string> mode;
    std::optional<std::string> owner;

    bool has_peer() const noexcept { return peer.has_value() || peer_path.has_value(); }
};

// Throws TransportError with a diagnostic on a malformed URI.
Uri parse_uri(std::string_view uri);

// Scheme part of a bare name or a full URI.
std::string scheme_of(std::string_view name_or_uri);

}  // namespace transport
}  // namespace pyfmi_interop
