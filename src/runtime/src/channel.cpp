#include "pyfmi_interop/runtime/channel.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace pyfmi_interop {
namespace {

using wire::DecodeResult;
using wire::EncodeResult;

std::uint32_t instance_identity(const std::string& name) {
    std::uint32_t hash = 2166136261u;  // FNV-1a, stable across processes.
    for (const char character : name) {
        hash ^= static_cast<std::uint8_t>(character);
        hash *= 16777619u;
    }
    return hash == 0u ? 1u : hash;
}

std::string parameter_text(const ModelRuntime* model, const char* key) {
    std::size_t length = 0;
    const char* value = model->interop_parameter_string(key, &length);
    return value != nullptr ? std::string(value, length) : std::string();
}

constexpr char kTransportError[] =
    "parameter 'transport' is required for a transport role; accepted values: "
    "loopback, udp, tcp, unix, zmq";

// Parameter values are deployment configuration: `transport`, `local_address`,
// `peer_address`, and `failure_strategy` are the recognised keys.  The role and
// the derived model-id topic are build metadata baked into this resolver.
std::string resolve_transport_uri(
    const ModelRuntime* model, TransportRole role,
    const std::array<std::uint8_t, wire::kModelIdSize>& model_id,
    std::string& error) {
    const std::string scheme = parameter_text(model, "transport");
    const std::string local = parameter_text(model, "local_address");
    const std::string peer = parameter_text(model, "peer_address");

    if (scheme.empty()) {
        error = kTransportError;
        return {};
    }
    if (scheme == "loopback") {
        return "loopback";
    }
    if (scheme != "udp" && scheme != "tcp" && scheme != "unix" &&
        scheme != "zmq") {
        error = "parameter 'transport' value '" + scheme +
                "' is not accepted; accepted values: loopback, udp, tcp, "
                "unix, zmq";
        return {};
    }
    if (scheme == "zmq") {
        const char* role_text = "none";
        switch (role) {
            case TransportRole::Sender:
                role_text = "sender";
                break;
            case TransportRole::Receiver:
                role_text = "receiver";
                break;
            case TransportRole::Adapter:
                role_text = "adapter";
                break;
            case TransportRole::None:
                break;
        }
        const bool is_adapter = role == TransportRole::Adapter;
        const bool has_local = !local.empty();
        const bool has_peer = !peer.empty();

        // Endpoint ownership is a deployment fact: `local_address` binds this
        // artifact's endpoint and `peer_address` connects to the peer's bound
        // endpoint.  A one-way role supplies exactly one of the two; an adapter
        // binds its publish endpoint and connects its consume endpoint.
        if (is_adapter) {
            if (!has_local || !has_peer) {
                error =
                    "transport 'zmq' adapter requires both 'local_address' and "
                    "'peer_address'";
                return {};
            }
        } else if (has_local && has_peer) {
            error =
                "transport 'zmq' requires exactly one of 'local_address' "
                "(bind) or 'peer_address' (connect)";
            return {};
        } else if (!has_local && !has_peer) {
            error =
                "parameter 'local_address' or 'peer_address' is required for "
                "transport 'zmq'";
            return {};
        }

        const std::string bind_endpoint =
            has_local ? local : std::string("0.0.0.0:0");
        static constexpr char kHex[] = "0123456789abcdef";
        std::string topic;
        topic.reserve(model_id.size() * 2u);
        for (const auto byte : model_id) {
            topic.push_back(kHex[(byte >> 4) & 0x0fu]);
            topic.push_back(kHex[byte & 0x0fu]);
        }
        std::string uri = "zmq://" + bind_endpoint + "?";
        if (has_peer) {
            uri += "peer=" + peer + "&";
        }
        uri += std::string("role=") + role_text + "&topic=" + topic;
        return uri;
    }
    if (local.empty()) {
        error = "parameter 'local_address' is required for transport '" +
                scheme + "'";
        return {};
    }
    if (scheme == "unix" && local.front() != '/' && local.front() != '@') {
        error = "parameter 'local_address' value '" + local +
                "' is not an absolute path or '@name' for transport 'unix'";
        return {};
    }

    std::string uri = scheme + "://" + local;
    if (!peer.empty()) {
        uri += "?peer=" + peer;
    }
    return uri;
}

const char* fill_name(FillStrategy strategy) {
    switch (strategy) {
        case FillStrategy::LastValid:
            return "last-valid";
        case FillStrategy::Null:
            return "null";
        case FillStrategy::Start:
            return "start";
        case FillStrategy::Error:
            return "error";
    }
    return "unknown";
}

// Build the value a fill strategy writes for one signal.  `Start` copies the
// authored initial value into the signal's declared type; `Null` uses NaN for
// Real, 0 for Integer, false for Boolean and the empty string for String.
Value fill_value(const SignalDescriptor& signal, FillStrategy strategy) {
    Value value;
    value.type = signal.type;
    if (strategy == FillStrategy::Start) {
        switch (signal.type) {
            case DataType::Real:
                value.real_value = signal.initial.real_value;
                break;
            case DataType::Integer:
                value.integer_value = signal.initial.integer_value;
                break;
            case DataType::Boolean:
                value.boolean_value = signal.initial.boolean_value;
                break;
            case DataType::String:
                value.string_value = signal.initial.string_value;
                break;
        }
        return value;
    }
    switch (signal.type) {
        case DataType::Real:
            value.real_value = std::numeric_limits<double>::quiet_NaN();
            break;
        case DataType::Integer:
            value.integer_value = 0;
            break;
        case DataType::Boolean:
            value.boolean_value = false;
            break;
        case DataType::String:
            break;
    }
    return value;
}

}  // namespace

Channel::Channel(ModelRuntime& model, const WireModelCodec& codec,
                 const fmi2CallbackFunctions* callbacks,
                 std::string instance_name, double creation_time) {
    configure(model, &codec, callbacks, std::move(instance_name),
              creation_time);
}

Channel::Channel(ModelRuntime& model, const fmi2CallbackFunctions* callbacks,
                 std::string instance_name, double creation_time) {
    configure(model, nullptr, callbacks, std::move(instance_name),
              creation_time);
}

void Channel::configure(ModelRuntime& model, const WireModelCodec* codec,
                        const fmi2CallbackFunctions* callbacks,
                        std::string instance_name, double creation_time) {
    model_ = &model;
    codec_ = codec;
    callbacks_ = callbacks;
    instance_name_ = std::move(instance_name);
    instance_id_ = instance_identity(instance_name_);
    current_time_ = creation_time;
    fill_sample_.simulation_time = creation_time;

    if (codec_ == nullptr) {
        return;
    }

    role_ = codec_->transport_role();
    queue_strategy_ = codec_->queue_strategy();
    queue_capacity_ = codec_->queue_capacity();
    fill_strategy_ = codec_->fill_strategy();

    for (const auto& signal : model_->signals()) {
        if (signal.direction == Direction::Input) {
            input_signals_.push_back(&signal);
        }
    }

    std::size_t fill_size = 0;
    for (const auto& signal : model_->signals()) {
        const std::size_t needed =
            static_cast<std::size_t>(signal.value_reference) + 1u;
        if (needed > fill_size) {
            fill_size = needed;
        }
    }
    input_set_.assign(fill_size, 0);
    fill_sample_.resize(fill_size);

    has_model_id_ = codec_->wire_model_id(model_id_);
}

Channel::~Channel() { free(); }

void Channel::set_logging_enabled(bool enabled) noexcept {
    logging_on_ = enabled;
}

void Channel::set_current_time(double time) noexcept { current_time_ = time; }

void Channel::log(fmi2Status status, const char* category,
                  const std::string& message) const {
    if (callbacks_ == nullptr || callbacks_->logger == nullptr) {
        return;
    }
    callbacks_->logger(callbacks_->componentEnvironment, instance_name_.c_str(),
                       status, category, "%s", message.c_str());
}

fmi2Status Channel::report_error(const std::string& message) const {
    log(fmi2Error, "error", message);
    return fmi2Error;
}

fmi2Status Channel::initialize() {
    const std::string failure = parameter_text(model_, "failure_strategy");
    if (failure.empty() || failure == "best-effort") {
        failure_strategy_ = FailureStrategy::BestEffort;
    } else if (failure == "strict") {
        failure_strategy_ = FailureStrategy::Strict;
    } else {
        return report_error(
            "fmi2ExitInitializationMode: parameter 'failure_strategy' "
            "value '" +
            failure +
            "' is not accepted; accepted values: best-effort, strict");
    }

    if (role_ != TransportRole::None) {
        if (transport_) {
            transport_->finalize();
            transport_.reset();
        }

        std::string uri_error;
        const std::string uri =
            resolve_transport_uri(model_, role_, model_id_, uri_error);
        if (uri.empty()) {
            return report_error(
                "fmi2ExitInitializationMode: " +
                (uri_error.empty() ? std::string("no transport URI configured")
                                   : uri_error));
        }

        try {
            std::unique_ptr<Transport> transport = make_transport(uri);
            transport->initialize(uri);
            transport_ = std::move(transport);
        } catch (const std::exception& error) {
            return report_error("fmi2ExitInitializationMode: transport '" + uri +
                                "' failed: " + error.what());
        }
    }

    initialized_ = true;
    terminated_ = false;
    return fmi2OK;
}

void Channel::terminate() {
    terminated_ = true;
    initialized_ = false;
}

void Channel::reset() {
    sequence_ = 0;
    receive_misses_ = 0;
    frame_queue_.clear();
    drain_buffer_.clear();
    queue_depth_ = 0;
    input_set_.assign(input_set_.size(), 0);
    fill_sample_.clear_valid();
    failure_strategy_ = FailureStrategy::BestEffort;
    current_time_ = 0.0;
    initialized_ = false;
    terminated_ = false;
}

void Channel::free() {
    if (transport_) {
        transport_->finalize();
        transport_.reset();
    }
}

std::uint32_t Channel::queue_depth() const noexcept { return queue_depth_; }

TransportRole Channel::role() const noexcept { return role_; }

QueueStrategy Channel::queue_strategy() const noexcept {
    return queue_strategy_;
}

bool Channel::initialized() const noexcept { return initialized_; }

bool Channel::terminated() const noexcept { return terminated_; }

bool Channel::has_wire_model_id() const noexcept { return has_model_id_; }

bool Channel::parameter_is_locked(
    fmi2ValueReference value_reference) const noexcept {
    if (model_ == nullptr) {
        return false;
    }
    for (const auto& signal : model_->signals()) {
        if (signal.value_reference != value_reference) {
            continue;
        }
        if (signal.direction != Direction::Parameter) {
            return false;
        }
        return initialized_ || terminated_;
    }
    return false;
}

void Channel::mark_input_set(fmi2ValueReference value_reference) noexcept {
    for (const auto* signal : input_signals_) {
        if (signal->value_reference == value_reference) {
            if (static_cast<std::size_t>(value_reference) < input_set_.size()) {
                input_set_[value_reference] = 1;
            }
            return;
        }
    }
}

void Channel::clear_input_set() noexcept {
    input_set_.assign(input_set_.size(), 0);
}

bool Channel::input_is_set(std::uint32_t value_reference,
                           const bool* value_set,
                           std::size_t value_set_size) const noexcept {
    if (value_set != nullptr) {
        return static_cast<std::size_t>(value_reference) < value_set_size &&
               value_set[value_reference];
    }
    return static_cast<std::size_t>(value_reference) < input_set_.size() &&
           input_set_[value_reference] != 0;
}

// Sender gap fill applies only to inputs the caller did not set since the
// previous step.  `last-valid` holds, which means no write at all.
fmi2Status Channel::apply_sender_fill(const bool* value_set,
                                      std::size_t value_set_size) {
    if (fill_strategy_ == FillStrategy::LastValid) {
        return fmi2OK;
    }
    if (fill_strategy_ == FillStrategy::Error) {
        for (const auto* signal : input_signals_) {
            if (!input_is_set(signal->value_reference, value_set,
                              value_set_size)) {
                return report_error(
                    "fmi2DoStep: fill strategy 'error' cannot fill untouched "
                    "input '" +
                    signal->name + "'");
            }
        }
        return fmi2OK;
    }
    for (const auto* signal : input_signals_) {
        if (input_is_set(signal->value_reference, value_set, value_set_size)) {
            continue;
        }
        if (!model_->write(signal->value_reference,
                           fill_value(*signal, fill_strategy_))) {
            return report_error("fmi2DoStep: fill strategy '" +
                                std::string(fill_name(fill_strategy_)) +
                                "' cannot write input '" + signal->name + "'");
        }
    }
    return fmi2OK;
}

// Receiver gap fill applies to every output when no frame was available.  A
// rejected frame suppresses fill, so previous values are held.
fmi2Status Channel::apply_receiver_fill() {
    if (fill_strategy_ == FillStrategy::LastValid) {
        return fmi2OK;
    }
    if (fill_strategy_ == FillStrategy::Error) {
        for (const auto& signal : model_->signals()) {
            if (signal.direction == Direction::Output) {
                return report_error(
                    "fmi2DoStep: fill strategy 'error' has no frame for output '" +
                    signal.name + "'");
            }
        }
        return fmi2OK;
    }
    fill_sample_.clear_valid();
    fill_sample_.simulation_time = current_time_;
    bool any = false;
    for (const auto& signal : model_->signals()) {
        if (signal.direction != Direction::Output) {
            continue;
        }
        if (static_cast<std::size_t>(signal.value_reference) >=
            fill_sample_.values.size()) {
            continue;
        }
        fill_sample_.values[signal.value_reference] =
            fill_value(signal, fill_strategy_);
        fill_sample_.valid[signal.value_reference] = 1;
        any = true;
    }
    if (any && !model_->consume(fill_sample_)) {
        return report_error("fmi2DoStep: fill strategy '" +
                            std::string(fill_name(fill_strategy_)) +
                            "' was rejected by the model");
    }
    fill_sample_.clear_valid();
    return fmi2OK;
}

fmi2Status Channel::step(double current_communication_point,
                         double step_size, const bool* value_set,
                         std::size_t value_set_size) {
    auto step_model = [&]() {
        model_->step(current_communication_point, step_size);
    };

    auto record_rejection = [&](const char* what) {
        if (logging_on_) {
            log(fmi2Warning, "transport",
                std::string("dropped frame: ") + what);
        }
    };

    auto apply_payload = [&](const std::vector<std::byte>& payload) -> bool {
        const std::string_view view(
            reinterpret_cast<const char*>(payload.data()), payload.size());
        std::string error;
        // Decoding applies the payload to the model, so the codec's mutating
        // half is the one place the channel needs a non-const view.
        if (!const_cast<WireModelCodec*>(codec_)->decode_wire_payload(view,
                                                                    error)) {
            transport_->record_format_error();
            if (logging_on_) {
                log(fmi2Warning, "transport", "dropped payload: " + error);
            }
            return false;
        }
        return true;
    };

    // Drain every available frame and validate header, model id and payload
    // format before the delivery strategy sees it.  `had_activity` is set for
    // any frame or receive failure, so a rejection suppresses gap fill.
    auto drain_and_validate = [&](std::vector<std::vector<std::byte>>& accepted,
                                  bool& had_activity) -> fmi2Status {
        accepted.clear();
        had_activity = false;
        drain_buffer_.clear();
        try {
            transport_->receive_available(drain_buffer_);
        } catch (const std::exception& error) {
            had_activity = true;
            ++receive_misses_;
            if (logging_on_) {
                log(fmi2Warning, "transport",
                    "receive failed: " + std::string(error.what()));
            }
            if (failure_strategy_ == FailureStrategy::Strict) {
                return report_error("fmi2DoStep: transport receive failed: " +
                                    std::string(error.what()));
            }
            return fmi2OK;
        }
        if (!drain_buffer_.empty()) {
            had_activity = true;
        }
        std::size_t rejected = 0;
        for (auto& raw : drain_buffer_) {
            const std::string_view buffer(
                reinterpret_cast<const char*>(raw.data()), raw.size());
            const DecodeResult decoded = wire::decode_frame(buffer);
            if (!decoded) {
                if (decoded.error.code == wire::ErrorCode::HeaderChecksumError ||
                    decoded.error.code == wire::ErrorCode::PayloadChecksumError) {
                    transport_->record_crc_error();
                } else {
                    transport_->record_format_error();
                }
                record_rejection(decoded.error.message.c_str());
                ++rejected;
                continue;
            }
            if (decoded.frame.header.model_id != model_id_) {
                transport_->record_model_id_mismatch();
                record_rejection("model id mismatch");
                ++rejected;
                continue;
            }
            if (decoded.frame.header.payload_format !=
                codec_->payload_format()) {
                transport_->record_format_error();
                record_rejection("payload format mismatch");
                ++rejected;
                continue;
            }
            const auto* payload_begin =
                reinterpret_cast<const std::byte*>(decoded.frame.payload.data());
            accepted.emplace_back(payload_begin,
                                  payload_begin + decoded.frame.payload.size());
        }
        if (rejected != 0 &&
            failure_strategy_ == FailureStrategy::Strict) {
            return report_error("fmi2DoStep: " + std::to_string(rejected) +
                                " frame(s) rejected");
        }
        if (accepted.empty() && rejected == 0) {
            ++receive_misses_;
        }
        return fmi2OK;
    };

    // Receiver side: drain, then apply newest (latest) or one oldest (FIFO).
    // `receiver_gap` is true only when no frame arrived at all, so fill never
    // masks a rejection or a receive failure.
    bool receiver_gap = false;
    auto receive_and_apply = [&]() -> fmi2Status {
        receiver_gap = false;
        if (transport_ == nullptr || codec_ == nullptr) {
            return fmi2OK;
        }
        std::vector<std::vector<std::byte>> accepted;
        bool had_activity = false;
        const fmi2Status drained = drain_and_validate(accepted, had_activity);
        if (drained != fmi2OK) {
            return drained;
        }

        bool applied = false;
        if (queue_strategy_ == QueueStrategy::Latest) {
            if (!accepted.empty()) {
                applied = apply_payload(accepted.back());
                if (!applied &&
                    failure_strategy_ == FailureStrategy::Strict) {
                    return report_error("fmi2DoStep: newest frame rejected");
                }
            }
            queue_depth_ = 0;
        } else {
            for (auto& payload : accepted) {
                const bool room = frame_queue_.size() < queue_capacity_;
                if (room) {
                    frame_queue_.push_back(std::move(payload));
                    continue;
                }
                switch (queue_strategy_) {
                    case QueueStrategy::FifoDropOldest:
                        if (!frame_queue_.empty()) {
                            frame_queue_.pop_front();
                            frame_queue_.push_back(std::move(payload));
                        }
                        break;
                    case QueueStrategy::FifoDropNewest:
                        break;
                    case QueueStrategy::FifoError:
                        return report_error(
                            "fmi2DoStep: queue 'fifo-error' is full (capacity " +
                            std::to_string(queue_capacity_) + ")");
                    case QueueStrategy::Latest:
                        break;
                }
            }
            if (!frame_queue_.empty()) {
                std::vector<std::byte> payload = std::move(frame_queue_.front());
                frame_queue_.pop_front();
                applied = apply_payload(payload);
                if (!applied &&
                    failure_strategy_ == FailureStrategy::Strict) {
                    return report_error("fmi2DoStep: queued frame rejected");
                }
            }
            queue_depth_ = static_cast<std::uint32_t>(frame_queue_.size());
        }
        receiver_gap = !had_activity && !applied;
        return fmi2OK;
    };

    auto publish_and_send = [&]() -> fmi2Status {
        if (transport_ == nullptr || codec_ == nullptr) {
            return fmi2OK;
        }
        payload_.clear();
        std::string error;
        if (!codec_->encode_wire_payload(payload_, error)) {
            return report_error("fmi2DoStep: payload encode failed: " + error);
        }

        const double nanoseconds =
            current_communication_point > 0.0
                ? current_communication_point * 1e9
                : 0.0;
        const EncodeResult encoded = wire::encode_frame(
            model_id_, payload_, instance_id_, sequence_ + 1,
            static_cast<std::uint64_t>(nanoseconds),
            codec_->payload_format());
        if (!encoded) {
            return report_error("fmi2DoStep: frame encode failed: " +
                                encoded.error.message);
        }
        ++sequence_;

        const ByteSpan bytes(
            reinterpret_cast<const std::byte*>(encoded.frame.data()),
            encoded.frame.size());
        try {
            if (!transport_->send(bytes)) {
                if (failure_strategy_ == FailureStrategy::Strict) {
                    return report_error("fmi2DoStep: peer unavailable");
                }
                if (logging_on_) {
                    log(fmi2Warning, "transport",
                        "send skipped: peer unavailable");
                }
            }
        } catch (const std::exception& send_error) {
            return report_error("fmi2DoStep: transport send failed: " +
                                std::string(send_error.what()));
        }
        return fmi2OK;
    };

    switch (role_) {
        case TransportRole::None:
            step_model();
            break;
        case TransportRole::Sender:
            if (apply_sender_fill(value_set, value_set_size) != fmi2OK) {
                return fmi2Error;
            }
            step_model();
            if (publish_and_send() != fmi2OK) {
                return fmi2Error;
            }
            break;
        case TransportRole::Receiver:
            if (receive_and_apply() != fmi2OK) {
                return fmi2Error;
            }
            step_model();
            if (receiver_gap &&
                apply_receiver_fill() != fmi2OK) {
                return fmi2Error;
            }
            break;
        case TransportRole::Adapter:
            if (receive_and_apply() != fmi2OK) {
                return fmi2Error;
            }
            if (apply_sender_fill(value_set, value_set_size) != fmi2OK) {
                return fmi2Error;
            }
            step_model();
            if (receiver_gap &&
                apply_receiver_fill() != fmi2OK) {
                return fmi2Error;
            }
            if (publish_and_send() != fmi2OK) {
                return fmi2Error;
            }
            break;
    }

    current_time_ = current_communication_point + step_size;
    return fmi2OK;
}

}  // namespace pyfmi_interop
