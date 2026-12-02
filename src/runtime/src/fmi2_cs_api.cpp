#include "pyfmi_interop/runtime/model_runtime.hpp"
#include "pyfmi_interop/runtime/transport.hpp"
#include "pyfmi_interop/runtime/wire.hpp"

#include "fmi2Functions.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using pyfmi_interop::DataType;
using pyfmi_interop::Direction;
using pyfmi_interop::ModelRuntime;
using pyfmi_interop::Transport;
using pyfmi_interop::ByteSpan;
using pyfmi_interop::ChannelMode;
using pyfmi_interop::FailureStrategy;
using pyfmi_interop::FillStrategy;
using pyfmi_interop::QueueStrategy;
using pyfmi_interop::TransportError;
using pyfmi_interop::TransportRole;
using pyfmi_interop::Value;
using pyfmi_interop::WireModelCodec;
namespace wire = pyfmi_interop::wire;

// One fmi2Component.  The facade is synchronous: fmi2DoStep calls
// model->step() on the caller's thread and no background thread is created.
struct InstanceState {
    ModelRuntime* model = nullptr;
    std::unique_ptr<Transport> transport;
    WireModelCodec* codec = nullptr;
    TransportRole role = TransportRole::None;
    ChannelMode mode = ChannelMode::FanOut;
    QueueStrategy queue_strategy = QueueStrategy::Latest;
    std::uint32_t queue_capacity = 0;
    FillStrategy fill_strategy = FillStrategy::LastValid;
    FailureStrategy failure_strategy = FailureStrategy::BestEffort;
    std::array<std::uint8_t, wire::kModelIdSize> model_id{};
    std::uint32_t instance_id = 0;
    std::uint64_t sequence = 0;
    std::uint64_t receive_misses = 0;
    std::string payload;
    // Receiver FIFO.  Frames are header/model-id/format validated before they
    // enter the queue; the payload is decoded only when a frame is applied.
    std::deque<std::vector<std::byte>> frame_queue;
    std::vector<std::vector<std::byte>> drain_buffer;
    std::uint32_t queue_depth = 0;
    // Sender input bookkeeping: value references set since the last step.
    std::vector<const pyfmi_interop::SignalDescriptor*> input_signals;
    std::vector<unsigned char> input_set;
    // Preallocated gap-fill frame for receiver outputs; applied through the
    // model's consume hook so the output direction stays write-protected.
    pyfmi_interop::Sample fill_sample;
    fmi2CallbackFunctions callbacks {};
    std::string instance_name;
    bool logging_on = false;
    bool in_initialization_mode = false;
    bool initialized = false;
    bool terminated = false;
    bool stop_time_defined = false;
    double start_time = 0.0;
    double stop_time = 0.0;
    double current_time = 0.0;
    double last_successful_time = 0.0;
    // Backing storage for fmi2GetString results.  FMI 2.0 keeps the returned
    // pointers valid until the next call to the same getter.
    std::vector<std::string> string_scratch;
};

InstanceState* as_instance(fmi2Component component) {
    return static_cast<InstanceState*>(component);
}

void log_message(InstanceState* instance, fmi2Status status, const char* category,
                 const std::string& message) {
    if (instance == nullptr || instance->callbacks.logger == nullptr) {
        return;
    }
    instance->callbacks.logger(instance->callbacks.componentEnvironment,
                               instance->instance_name.c_str(), status, category,
                               "%s", message.c_str());
}

fmi2Status report_error(InstanceState* instance, const std::string& message) {
    log_message(instance, fmi2Error, "error", message);
    return fmi2Error;
}

void log_instantiate_error(const fmi2CallbackFunctions* functions,
                           fmi2String instance_name, const char* message) {
    if (functions == nullptr || functions->logger == nullptr) {
        return;
    }
    functions->logger(functions->componentEnvironment,
                      instance_name != nullptr ? instance_name : "pyfmi_interop",
                      fmi2Error, "error", "%s", message);
}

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
// `peer_address`, and `failure_strategy` are the recognised keys.  Build-time
// metadata (role and model-id topic) is baked into this resolver.
std::string resolve_transport_uri(
    const ModelRuntime* model, TransportRole role, ChannelMode mode,
    const std::array<std::uint8_t, wire::kModelIdSize>& model_id,
    std::string& error) {
    const std::string scheme = parameter_text(model, "transport");
    const std::string local = parameter_text(model, "local_address");
    const std::string peer = parameter_text(model, "peer_address");
    const bool fan_in = mode == ChannelMode::FanIn;

    if (scheme.empty()) {
        error = kTransportError;
        return {};
    }
    if (scheme == "loopback") {
        if (fan_in) {
            error =
                "channel mode 'fan-in' requires transport 'zmq'; "
                "transport 'loopback' cannot carry it";
            return {};
        }
        return "loopback";
    }
    if (scheme != "udp" && scheme != "tcp" && scheme != "unix" &&
        scheme != "zmq") {
        error = "parameter 'transport' value '" + scheme +
                "' is not accepted; accepted values: loopback, udp, tcp, "
                "unix, zmq";
        return {};
    }
    if (fan_in && scheme != "zmq") {
        error = "channel mode 'fan-in' requires transport 'zmq'; transport '" +
                scheme + "' cannot carry it";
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
        const bool is_sender =
            role == TransportRole::Sender || is_adapter;
        const bool is_receiver =
            role == TransportRole::Receiver || is_adapter;
        const bool has_local = !local.empty();
        const bool has_peer = !peer.empty();
        if (is_adapter && (!has_local || !has_peer)) {
            error =
                "transport 'zmq' adapter requires both 'local_address' and "
                "'peer_address'";
            return {};
        }

        // Endpoint ownership is inferred from the supplied addresses for a
        // one-way role: only local means this artifact binds, only peer means
        // it connects.  With both supplied (the adapter case) the canonical
        // mode arrangement applies: fan-out/single publishes on the local end,
        // fan-in receives on it.
        bool owner_local = false;
        if ((is_sender || is_receiver) && !has_local && !has_peer) {
            error =
                "parameter 'local_address' or 'peer_address' is required for "
                "transport 'zmq'";
            return {};
        }
        if (has_local && !has_peer) {
            owner_local = true;
        } else if (!has_local && has_peer) {
            owner_local = false;
        } else if (has_local && has_peer) {
            if (role == TransportRole::Receiver) {
                owner_local = fan_in;
            } else {
                owner_local = !fan_in;
            }
        }

        // A standalone publisher binds local under owner=local; an adapter uses
        // local for publishing there, so its subscriber takes the peer end.
        const bool publisher_binds = owner_local;
        const bool subscriber_binds = is_adapter ? !owner_local : owner_local;
        if ((is_sender && publisher_binds && !has_local) ||
            (is_receiver && subscriber_binds && !has_local)) {
            error = "parameter 'local_address' is required for transport 'zmq'";
            return {};
        }
        if ((is_sender && !publisher_binds && !has_peer) ||
            (is_receiver && !subscriber_binds && !has_peer)) {
            error = "parameter 'peer_address' is required for transport 'zmq'";
            return {};
        }
        const std::string effective_local =
            local.empty() ? std::string("0.0.0.0:0") : local;
        static constexpr char kHex[] = "0123456789abcdef";
        std::string topic;
        topic.reserve(model_id.size() * 2u);
        for (const auto byte : model_id) {
            topic.push_back(kHex[(byte >> 4) & 0x0fu]);
            topic.push_back(kHex[byte & 0x0fu]);
        }
        const char* mode_text = "fan-out";
        if (mode == ChannelMode::Single) {
            mode_text = "single";
        } else if (fan_in) {
            mode_text = "fan-in";
        }
        std::string uri = "zmq://" + effective_local + "?";
        if (!peer.empty()) {
            uri += "peer=" + peer + "&";
        }
        uri += std::string("role=") + role_text + "&topic=" + topic +
               "&mode=" + mode_text;
        if (is_sender || is_receiver) {
            uri += std::string("&owner=") +
                   (owner_local ? "local" : "peer");
        }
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

// Fixed parameters are writable in the instantiated state and in
// Initialization Mode; only leaving Initialization Mode (or terminating) locks
// them.
bool parameter_is_locked(const InstanceState* instance,
                         fmi2ValueReference value_reference) {
    if (instance == nullptr || instance->model == nullptr) {
        return false;
    }
    for (const auto& signal : instance->model->signals()) {
        if (signal.value_reference != value_reference) {
            continue;
        }
        if (signal.direction != Direction::Parameter) {
            return false;
        }
        return instance->initialized || instance->terminated;
    }
    return false;
}

fmi2Component transport_instantiate_failure(InstanceState* instance,
                                            const fmi2CallbackFunctions* functions,
                                            fmi2String instance_name,
                                            const std::string& message) {
    if (instance->transport) {
        instance->transport->finalize();
        instance->transport.reset();
    }
    if (instance->model != nullptr) {
        pyfmi_interop_destroy_model(instance->model);
        instance->model = nullptr;
    }
    delete instance;
    log_instantiate_error(functions, instance_name, message.c_str());
    return nullptr;
}

const char* type_name(DataType type) {
    switch (type) {
        case DataType::Real:
            return "Real";
        case DataType::Integer:
            return "Integer";
        case DataType::Boolean:
            return "Boolean";
        case DataType::String:
            return "String";
    }
    return "unknown";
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
Value fill_value(const pyfmi_interop::SignalDescriptor& signal,
                 FillStrategy strategy) {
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

void mark_input_set(InstanceState* instance, fmi2ValueReference value_reference) {
    for (std::size_t index = 0; index < instance->input_signals.size(); ++index) {
        if (instance->input_signals[index]->value_reference == value_reference) {
            instance->input_set[index] = 1;
            return;
        }
    }
}

// Sender gap fill applies only to inputs the caller did not set since the
// previous step.  `last-valid` holds, which means no write at all.
fmi2Status apply_sender_fill(InstanceState* instance) {
    const FillStrategy strategy = instance->fill_strategy;
    if (strategy == FillStrategy::LastValid) {
        return fmi2OK;
    }
    if (strategy == FillStrategy::Error) {
        for (std::size_t index = 0; index < instance->input_set.size(); ++index) {
            if (instance->input_set[index] == 0) {
                return report_error(
                    instance,
                    "fmi2DoStep: fill strategy 'error' cannot fill untouched "
                    "input '" +
                        instance->input_signals[index]->name + "'");
            }
        }
        return fmi2OK;
    }
    for (std::size_t index = 0; index < instance->input_signals.size(); ++index) {
        if (instance->input_set[index] != 0) {
            continue;
        }
        const pyfmi_interop::SignalDescriptor& signal =
            *instance->input_signals[index];
        if (!instance->model->write(signal.value_reference,
                                    fill_value(signal, strategy))) {
            return report_error(instance,
                                "fmi2DoStep: fill strategy '" +
                                    std::string(fill_name(strategy)) +
                                    "' cannot write input '" + signal.name + "'");
        }
    }
    return fmi2OK;
}

// Receiver gap fill applies to every output when no frame was available.  A
// rejected frame suppresses fill, so previous values are held.
fmi2Status apply_receiver_fill(InstanceState* instance) {
    const FillStrategy strategy = instance->fill_strategy;
    if (strategy == FillStrategy::LastValid) {
        return fmi2OK;
    }
    if (strategy == FillStrategy::Error) {
        for (const auto& signal : instance->model->signals()) {
            if (signal.direction == Direction::Output) {
                return report_error(
                    instance,
                    "fmi2DoStep: fill strategy 'error' has no frame for output '" +
                        signal.name + "'");
            }
        }
        return fmi2OK;
    }
    instance->fill_sample.clear_valid();
    instance->fill_sample.simulation_time = instance->current_time;
    bool any = false;
    for (const auto& signal : instance->model->signals()) {
        if (signal.direction != Direction::Output) {
            continue;
        }
        if (static_cast<std::size_t>(signal.value_reference) >=
            instance->fill_sample.values.size()) {
            continue;
        }
        instance->fill_sample.values[signal.value_reference] =
            fill_value(signal, strategy);
        instance->fill_sample.valid[signal.value_reference] = 1;
        any = true;
    }
    if (any && !instance->model->consume(instance->fill_sample)) {
        return report_error(instance,
                            "fmi2DoStep: fill strategy '" +
                                std::string(fill_name(strategy)) +
                                "' was rejected by the model");
    }
    instance->fill_sample.clear_valid();
    return fmi2OK;
}

}  // namespace

extern "C" {

const char* fmi2GetTypesPlatform(void) {
    return fmi2TypesPlatform;
}

const char* fmi2GetVersion(void) {
    return fmi2Version;
}

fmi2Status fmi2SetDebugLogging(fmi2Component c, fmi2Boolean loggingOn, size_t,
                               const fmi2String[]) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr) {
        return fmi2Error;
    }
    instance->logging_on = loggingOn == fmi2True;
    return fmi2OK;
}

fmi2Component fmi2Instantiate(fmi2String instanceName, fmi2Type fmuType,
                              fmi2String, fmi2String fmuResourceLocation,
                              const fmi2CallbackFunctions* functions,
                              fmi2Boolean, fmi2Boolean loggingOn) {
    (void)fmuResourceLocation;

    if (fmuType != fmi2CoSimulation) {
        log_instantiate_error(functions, instanceName,
                              "fmi2Instantiate: only fmi2CoSimulation is supported");
        return nullptr;
    }
    if (functions == nullptr) {
        return nullptr;
    }

    ModelRuntime* model = pyfmi_interop_create_model();
    if (model == nullptr) {
        log_instantiate_error(
            functions, instanceName,
            "pyfmi_interop: pyfmi_interop_create_model() returned nullptr; "
            "the model library was built without a generated model");
        return nullptr;
    }

    auto* instance = new (std::nothrow) InstanceState {};
    if (instance == nullptr) {
        pyfmi_interop_destroy_model(model);
        log_instantiate_error(functions, instanceName,
                              "pyfmi_interop: out of memory creating instance");
        return nullptr;
    }

    instance->model = model;
    instance->callbacks = *functions;
    instance->instance_name =
        instanceName != nullptr ? instanceName : "pyfmi_interop";
    instance->logging_on = loggingOn == fmi2True;
    instance->instance_id = instance_identity(instance->instance_name);

    // The generated model reports its role; a model without a codec keeps the
    // historical no-transport step exactly.
    instance->codec = model->wire_codec();
    if (instance->codec != nullptr) {
        instance->role = instance->codec->transport_role();
        instance->mode = instance->codec->channel_mode();
        instance->queue_strategy = instance->codec->queue_strategy();
        instance->queue_capacity = instance->codec->queue_capacity();
        instance->fill_strategy = instance->codec->fill_strategy();
        for (const auto& signal : model->signals()) {
            if (signal.direction == Direction::Input) {
                instance->input_signals.push_back(&signal);
            }
        }
        instance->input_set.assign(instance->input_signals.size(), 0);
        std::size_t fill_size = 0;
        for (const auto& signal : model->signals()) {
            const std::size_t needed =
                static_cast<std::size_t>(signal.value_reference) + 1u;
            if (needed > fill_size) {
                fill_size = needed;
            }
        }
        instance->fill_sample.resize(fill_size);
    }
    if (instance->role != TransportRole::None &&
        !instance->codec->wire_model_id(instance->model_id)) {
        return transport_instantiate_failure(
            instance, functions, instanceName,
            "pyfmi_interop: the model has a transport role but no wire model id");
    }

    // The transport is opened in fmi2ExitInitializationMode, after the master
    // has written the parameter values that configure it.

    return instance;
}

void fmi2FreeInstance(fmi2Component c) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr) {
        return;
    }
    if (instance->transport) {
        instance->transport->finalize();
        instance->transport.reset();
    }
    if (instance->model != nullptr) {
        pyfmi_interop_destroy_model(instance->model);
        instance->model = nullptr;
    }
    delete instance;
}

fmi2Status fmi2SetupExperiment(fmi2Component c, fmi2Boolean toleranceDefined,
                               fmi2Real tolerance, fmi2Real startTime,
                               fmi2Boolean stopTimeDefined, fmi2Real stopTime) {
    (void)toleranceDefined;
    (void)tolerance;

    InstanceState* instance = as_instance(c);
    if (instance == nullptr) {
        return fmi2Error;
    }
    instance->start_time = startTime;
    instance->current_time = startTime;
    instance->last_successful_time = startTime;
    instance->stop_time_defined = stopTimeDefined == fmi2True;
    instance->stop_time = stopTime;
    return fmi2OK;
}

fmi2Status fmi2EnterInitializationMode(fmi2Component c) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr) {
        return fmi2Error;
    }

    instance->in_initialization_mode = true;
    instance->current_time = instance->start_time;
    return fmi2OK;
}

fmi2Status fmi2ExitInitializationMode(fmi2Component c) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr) {
        return fmi2Error;
    }

    const std::string failure = parameter_text(instance->model, "failure_strategy");
    if (failure.empty() || failure == "best-effort") {
        instance->failure_strategy = FailureStrategy::BestEffort;
    } else if (failure == "strict") {
        instance->failure_strategy = FailureStrategy::Strict;
    } else {
        return report_error(instance,
                            "fmi2ExitInitializationMode: parameter 'failure_strategy' "
                            "value '" +
                                failure +
                                "' is not accepted; accepted values: best-effort, "
                                "strict");
    }

    if (instance->role != TransportRole::None) {
        if (instance->transport) {
            instance->transport->finalize();
            instance->transport.reset();
        }

        std::string uri_error;
        const std::string uri = resolve_transport_uri(
            instance->model, instance->role, instance->mode,
            instance->model_id, uri_error);
        if (uri.empty()) {
            return report_error(
                instance, "fmi2ExitInitializationMode: " +
                              (uri_error.empty()
                                   ? std::string("no transport URI configured")
                                   : uri_error));
        }

        try {
            std::unique_ptr<Transport> transport = pyfmi_interop::make_transport(uri);
            transport->initialize(uri);
            instance->transport = std::move(transport);
        } catch (const std::exception& error) {
            return report_error(instance, "fmi2ExitInitializationMode: transport '" +
                                              uri + "' failed: " + error.what());
        }
    }

    instance->in_initialization_mode = false;
    instance->initialized = true;
    instance->terminated = false;
    instance->last_successful_time = instance->current_time;
    return fmi2OK;
}

fmi2Status fmi2Terminate(fmi2Component c) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr) {
        return fmi2Error;
    }
    instance->terminated = true;
    instance->initialized = false;
    return fmi2OK;
}

fmi2Status fmi2Reset(fmi2Component c) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr) {
        return fmi2Error;
    }
    instance->model->reset();
    instance->sequence = 0;
    instance->receive_misses = 0;
    instance->frame_queue.clear();
    instance->drain_buffer.clear();
    instance->queue_depth = 0;
    instance->input_set.assign(instance->input_signals.size(), 0);
    instance->fill_sample.clear_valid();
    instance->failure_strategy = FailureStrategy::BestEffort;
    instance->in_initialization_mode = false;
    instance->initialized = false;
    instance->terminated = false;
    instance->stop_time_defined = false;
    instance->start_time = 0.0;
    instance->current_time = 0.0;
    instance->last_successful_time = 0.0;
    return fmi2OK;
}

fmi2Status fmi2GetReal(fmi2Component c, const fmi2ValueReference vr[], size_t nvr,
                       fmi2Real value[]) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || vr == nullptr || value == nullptr) {
        return report_error(instance, "fmi2GetReal: null argument");
    }

    for (size_t index = 0; index < nvr; ++index) {
        Value result;
        if (!instance->model->read(vr[index], result)) {
            return report_error(instance, "fmi2GetReal: unknown value reference " +
                                              std::to_string(vr[index]));
        }
        if (result.type != DataType::Real) {
            return report_error(instance,
                                "fmi2GetReal: value reference " +
                                    std::to_string(vr[index]) + " is " +
                                    type_name(result.type) + ", not Real");
        }
        value[index] = result.real_value;
    }
    return fmi2OK;
}

fmi2Status fmi2GetInteger(fmi2Component c, const fmi2ValueReference vr[], size_t nvr,
                          fmi2Integer value[]) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || vr == nullptr || value == nullptr) {
        return report_error(instance, "fmi2GetInteger: null argument");
    }

    std::uint32_t queue_depth_reference = 0;
    const bool has_queue_depth =
        instance->model->addon_value_reference("queue_depth",
                                               &queue_depth_reference);
    for (size_t index = 0; index < nvr; ++index) {
        if (has_queue_depth && vr[index] == queue_depth_reference &&
            (instance->role == TransportRole::Receiver ||
             instance->role == TransportRole::Adapter) &&
            instance->queue_strategy != QueueStrategy::Latest) {
            value[index] = static_cast<fmi2Integer>(instance->queue_depth);
            continue;
        }
        Value result;
        if (!instance->model->read(vr[index], result)) {
            return report_error(instance, "fmi2GetInteger: unknown value reference " +
                                              std::to_string(vr[index]));
        }
        if (result.type != DataType::Integer) {
            return report_error(instance,
                                "fmi2GetInteger: value reference " +
                                    std::to_string(vr[index]) + " is " +
                                    type_name(result.type) + ", not Integer");
        }
        value[index] = static_cast<fmi2Integer>(result.integer_value);
    }
    return fmi2OK;
}

fmi2Status fmi2GetBoolean(fmi2Component c, const fmi2ValueReference vr[], size_t nvr,
                          fmi2Boolean value[]) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || vr == nullptr || value == nullptr) {
        return report_error(instance, "fmi2GetBoolean: null argument");
    }

    for (size_t index = 0; index < nvr; ++index) {
        Value result;
        if (!instance->model->read(vr[index], result)) {
            return report_error(instance, "fmi2GetBoolean: unknown value reference " +
                                              std::to_string(vr[index]));
        }
        if (result.type != DataType::Boolean) {
            return report_error(instance,
                                "fmi2GetBoolean: value reference " +
                                    std::to_string(vr[index]) + " is " +
                                    type_name(result.type) + ", not Boolean");
        }
        value[index] = result.boolean_value ? fmi2True : fmi2False;
    }
    return fmi2OK;
}

fmi2Status fmi2GetString(fmi2Component c, const fmi2ValueReference vr[], size_t nvr,
                         fmi2String value[]) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || vr == nullptr || value == nullptr) {
        return report_error(instance, "fmi2GetString: null argument");
    }

    instance->string_scratch.resize(nvr);
    for (size_t index = 0; index < nvr; ++index) {
        Value result;
        if (!instance->model->read(vr[index], result)) {
            return report_error(instance, "fmi2GetString: unknown value reference " +
                                              std::to_string(vr[index]));
        }
        if (result.type != DataType::String) {
            return report_error(instance,
                                "fmi2GetString: value reference " +
                                    std::to_string(vr[index]) + " is " +
                                    type_name(result.type) + ", not String");
        }
        instance->string_scratch[index] = result.string_value;
        value[index] = instance->string_scratch[index].c_str();
    }
    return fmi2OK;
}

fmi2Status fmi2SetReal(fmi2Component c, const fmi2ValueReference vr[], size_t nvr,
                       const fmi2Real value[]) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || vr == nullptr || value == nullptr) {
        return report_error(instance, "fmi2SetReal: null argument");
    }

    for (size_t index = 0; index < nvr; ++index) {
        if (parameter_is_locked(instance, vr[index])) {
            return report_error(instance, "fmi2SetReal: parameter value reference " +
                                              std::to_string(vr[index]) +
                                              " is fixed after initialization mode");
        }
        if (!instance->model->write(vr[index], Value::make_real(value[index]))) {
            return report_error(instance, "fmi2SetReal: value reference " +
                                              std::to_string(vr[index]) +
                                              " cannot be written");
        }
        mark_input_set(instance, vr[index]);
    }
    return fmi2OK;
}

fmi2Status fmi2SetInteger(fmi2Component c, const fmi2ValueReference vr[], size_t nvr,
                          const fmi2Integer value[]) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || vr == nullptr || value == nullptr) {
        return report_error(instance, "fmi2SetInteger: null argument");
    }

    for (size_t index = 0; index < nvr; ++index) {
        if (parameter_is_locked(instance, vr[index])) {
            return report_error(instance, "fmi2SetInteger: parameter value reference " +
                                              std::to_string(vr[index]) +
                                              " is fixed after initialization mode");
        }
        if (!instance->model->write(
                vr[index], Value::make_integer(static_cast<std::int32_t>(value[index])))) {
            return report_error(instance, "fmi2SetInteger: value reference " +
                                              std::to_string(vr[index]) +
                                              " cannot be written");
        }
        mark_input_set(instance, vr[index]);
    }
    return fmi2OK;
}

fmi2Status fmi2SetBoolean(fmi2Component c, const fmi2ValueReference vr[], size_t nvr,
                          const fmi2Boolean value[]) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || vr == nullptr || value == nullptr) {
        return report_error(instance, "fmi2SetBoolean: null argument");
    }

    for (size_t index = 0; index < nvr; ++index) {
        if (parameter_is_locked(instance, vr[index])) {
            return report_error(instance, "fmi2SetBoolean: parameter value reference " +
                                              std::to_string(vr[index]) +
                                              " is fixed after initialization mode");
        }
        if (!instance->model->write(vr[index],
                                    Value::make_boolean(value[index] == fmi2True))) {
            return report_error(instance, "fmi2SetBoolean: value reference " +
                                              std::to_string(vr[index]) +
                                              " cannot be written");
        }
        mark_input_set(instance, vr[index]);
    }
    return fmi2OK;
}

fmi2Status fmi2SetString(fmi2Component c, const fmi2ValueReference vr[], size_t nvr,
                         const fmi2String value[]) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || vr == nullptr || value == nullptr) {
        return report_error(instance, "fmi2SetString: null argument");
    }

    for (size_t index = 0; index < nvr; ++index) {
        if (value[index] == nullptr) {
            return report_error(instance, "fmi2SetString: null string at index " +
                                              std::to_string(index));
        }
        if (parameter_is_locked(instance, vr[index])) {
            return report_error(instance, "fmi2SetString: parameter value reference " +
                                              std::to_string(vr[index]) +
                                              " is fixed after initialization mode");
        }
        if (!instance->model->write(vr[index], Value::make_string(value[index]))) {
            return report_error(instance, "fmi2SetString: value reference " +
                                              std::to_string(vr[index]) +
                                              " cannot be written");
        }
        mark_input_set(instance, vr[index]);
    }
    return fmi2OK;
}

fmi2Status fmi2GetFMUstate(fmi2Component c, fmi2FMUstate* FMUstate) {
    if (FMUstate != nullptr) {
        *FMUstate = nullptr;
    }
    return report_error(as_instance(c),
                        "fmi2GetFMUstate: FMU state serialization is not implemented "
                        "by the reusable runtime");
}

fmi2Status fmi2SetFMUstate(fmi2Component c, fmi2FMUstate) {
    return report_error(as_instance(c),
                        "fmi2SetFMUstate: FMU state serialization is not implemented "
                        "by the reusable runtime");
}

fmi2Status fmi2FreeFMUstate(fmi2Component c, fmi2FMUstate*) {
    return report_error(as_instance(c),
                        "fmi2FreeFMUstate: FMU state serialization is not implemented "
                        "by the reusable runtime");
}

fmi2Status fmi2SerializedFMUstateSize(fmi2Component c, fmi2FMUstate, size_t*) {
    return report_error(as_instance(c),
                        "fmi2SerializedFMUstateSize: FMU state serialization is not "
                        "implemented by the reusable runtime");
}

fmi2Status fmi2SerializeFMUstate(fmi2Component c, fmi2FMUstate, fmi2Byte[], size_t) {
    return report_error(as_instance(c),
                        "fmi2SerializeFMUstate: FMU state serialization is not "
                        "implemented by the reusable runtime");
}

fmi2Status fmi2DeSerializeFMUstate(fmi2Component c, const fmi2Byte[], size_t,
                                   fmi2FMUstate*) {
    return report_error(as_instance(c),
                        "fmi2DeSerializeFMUstate: FMU state serialization is not "
                        "implemented by the reusable runtime");
}

fmi2Status fmi2GetDirectionalDerivative(fmi2Component c,
                                        const fmi2ValueReference[], size_t,
                                        const fmi2ValueReference[], size_t,
                                        const fmi2Real[], fmi2Real[]) {
    return report_error(as_instance(c),
                        "fmi2GetDirectionalDerivative: directional derivatives are not "
                        "available for a distributed CoSimulation model");
}

fmi2Status fmi2EnterEventMode(fmi2Component c) {
    return report_error(as_instance(c),
                        "fmi2EnterEventMode: Model Exchange API is not available in the "
                        "CoSimulation facade");
}

fmi2Status fmi2NewDiscreteStates(fmi2Component c, fmi2EventInfo* eventInfo) {
    if (eventInfo != nullptr) {
        *eventInfo = fmi2EventInfo {};
    }
    return report_error(as_instance(c),
                        "fmi2NewDiscreteStates: Model Exchange API is not available in "
                        "the CoSimulation facade");
}

fmi2Status fmi2EnterContinuousTimeMode(fmi2Component c) {
    return report_error(as_instance(c),
                        "fmi2EnterContinuousTimeMode: Model Exchange API is not "
                        "available in the CoSimulation facade");
}

fmi2Status fmi2CompletedIntegratorStep(fmi2Component c, fmi2Boolean, fmi2Boolean* enterEventMode,
                                       fmi2Boolean* terminateSimulation) {
    if (enterEventMode != nullptr) {
        *enterEventMode = fmi2False;
    }
    if (terminateSimulation != nullptr) {
        *terminateSimulation = fmi2False;
    }
    return report_error(as_instance(c),
                        "fmi2CompletedIntegratorStep: Model Exchange API is not "
                        "available in the CoSimulation facade");
}

fmi2Status fmi2SetTime(fmi2Component c, fmi2Real time) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr) {
        return fmi2Error;
    }
    instance->current_time = time;
    return fmi2OK;
}

fmi2Status fmi2SetContinuousStates(fmi2Component c, const fmi2Real[], size_t) {
    return report_error(as_instance(c),
                        "fmi2SetContinuousStates: Model Exchange API is not available "
                        "in the CoSimulation facade");
}

fmi2Status fmi2GetDerivatives(fmi2Component c, fmi2Real[], size_t) {
    return report_error(as_instance(c),
                        "fmi2GetDerivatives: Model Exchange API is not available in "
                        "the CoSimulation facade");
}

fmi2Status fmi2GetEventIndicators(fmi2Component c, fmi2Real[], size_t) {
    return report_error(as_instance(c),
                        "fmi2GetEventIndicators: Model Exchange API is not available "
                        "in the CoSimulation facade");
}

fmi2Status fmi2GetContinuousStates(fmi2Component c, fmi2Real[], size_t) {
    return report_error(as_instance(c),
                        "fmi2GetContinuousStates: Model Exchange API is not available "
                        "in the CoSimulation facade");
}

fmi2Status fmi2GetNominalsOfContinuousStates(fmi2Component c, fmi2Real[], size_t) {
    return report_error(as_instance(c),
                        "fmi2GetNominalsOfContinuousStates: Model Exchange API is not "
                        "available in the CoSimulation facade");
}

fmi2Status fmi2SetRealInputDerivatives(fmi2Component c, const fmi2ValueReference[],
                                       size_t, const fmi2Integer[],
                                       const fmi2Real[]) {
    return report_error(as_instance(c),
                        "fmi2SetRealInputDerivatives: input derivatives are not "
                        "supported by the reusable runtime");
}

fmi2Status fmi2GetRealOutputDerivatives(fmi2Component c, const fmi2ValueReference[],
                                        size_t, const fmi2Integer[], fmi2Real[]) {
    return report_error(as_instance(c),
                        "fmi2GetRealOutputDerivatives: output derivatives are not "
                        "supported by the reusable runtime");
}

fmi2Status fmi2DoStep(fmi2Component c, fmi2Real currentCommunicationPoint,
                      fmi2Real communicationStepSize, fmi2Boolean) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr) {
        return fmi2Error;
    }
    if (!instance->initialized || instance->terminated) {
        return report_error(instance,
                            "fmi2DoStep: the instance is not in continuous-time "
                            "CoSimulation mode");
    }
    if (communicationStepSize < 0.0) {
        return report_error(instance, "fmi2DoStep: negative communication step size");
    }

    // Synchronous by design: no background thread and no step queue.  The
    // role decides whether frames are drained, applied and/or sent around the
    // model step; `None` is exactly the historical step-only path.
    auto step_model = [&]() {
        instance->model->step(currentCommunicationPoint, communicationStepSize);
    };

    auto record_rejection = [&](const char* what) {
        if (instance->logging_on) {
            log_message(instance, fmi2Warning, "transport",
                        std::string("dropped frame: ") + what);
        }
    };

    auto apply_payload = [&](const std::vector<std::byte>& payload) -> bool {
        const std::string_view view(
            reinterpret_cast<const char*>(payload.data()), payload.size());
        std::string error;
        if (!instance->codec->decode_wire_payload(view, error)) {
            instance->transport->record_format_error();
            if (instance->logging_on) {
                log_message(instance, fmi2Warning, "transport",
                            "dropped payload: " + error);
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
        instance->drain_buffer.clear();
        try {
            instance->transport->receive_available(instance->drain_buffer);
        } catch (const std::exception& error) {
            had_activity = true;
            ++instance->receive_misses;
            if (instance->logging_on) {
                log_message(instance, fmi2Warning, "transport",
                            "receive failed: " + std::string(error.what()));
            }
            if (instance->failure_strategy == FailureStrategy::Strict) {
                return report_error(instance,
                                    "fmi2DoStep: transport receive failed: " +
                                        std::string(error.what()));
            }
            return fmi2OK;
        }
        if (!instance->drain_buffer.empty()) {
            had_activity = true;
        }
        std::size_t rejected = 0;
        for (auto& raw : instance->drain_buffer) {
            const std::string_view buffer(
                reinterpret_cast<const char*>(raw.data()), raw.size());
            const wire::DecodeResult decoded = wire::decode_frame(buffer);
            if (!decoded) {
                if (decoded.error.code == wire::ErrorCode::HeaderChecksumError ||
                    decoded.error.code == wire::ErrorCode::PayloadChecksumError) {
                    instance->transport->record_crc_error();
                } else {
                    instance->transport->record_format_error();
                }
                record_rejection(decoded.error.message.c_str());
                ++rejected;
                continue;
            }
            if (decoded.frame.header.model_id != instance->model_id) {
                instance->transport->record_model_id_mismatch();
                record_rejection("model id mismatch");
                ++rejected;
                continue;
            }
            if (decoded.frame.header.payload_format !=
                instance->codec->payload_format()) {
                instance->transport->record_format_error();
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
            instance->failure_strategy == FailureStrategy::Strict) {
            return report_error(instance,
                                "fmi2DoStep: " + std::to_string(rejected) +
                                    " frame(s) rejected");
        }
        if (accepted.empty() && rejected == 0) {
            ++instance->receive_misses;
        }
        return fmi2OK;
    };

    // Receiver side: drain, then apply newest (latest) or one oldest (FIFO).
    // `receiver_gap` is true only when no frame arrived at all, so fill never
    // masks a rejection or a receive failure.
    bool receiver_gap = false;
    auto receive_and_apply = [&]() -> fmi2Status {
        receiver_gap = false;
        if (instance->transport == nullptr || instance->codec == nullptr) {
            return fmi2OK;
        }
        std::vector<std::vector<std::byte>> accepted;
        bool had_activity = false;
        const fmi2Status drained = drain_and_validate(accepted, had_activity);
        if (drained != fmi2OK) {
            return drained;
        }

        bool applied = false;
        if (instance->queue_strategy == QueueStrategy::Latest) {
            if (!accepted.empty()) {
                applied = apply_payload(accepted.back());
                if (!applied &&
                    instance->failure_strategy == FailureStrategy::Strict) {
                    return report_error(
                        instance, "fmi2DoStep: newest frame rejected");
                }
            }
            instance->queue_depth = 0;
        } else {
            for (auto& payload : accepted) {
                const bool room =
                    instance->frame_queue.size() < instance->queue_capacity;
                if (room) {
                    instance->frame_queue.push_back(std::move(payload));
                    continue;
                }
                switch (instance->queue_strategy) {
                    case QueueStrategy::FifoDropOldest:
                        if (!instance->frame_queue.empty()) {
                            instance->frame_queue.pop_front();
                            instance->frame_queue.push_back(std::move(payload));
                        }
                        break;
                    case QueueStrategy::FifoDropNewest:
                        break;
                    case QueueStrategy::FifoError:
                        return report_error(
                            instance,
                            "fmi2DoStep: queue 'fifo-error' is full (capacity " +
                                std::to_string(instance->queue_capacity) + ")");
                    case QueueStrategy::Latest:
                        break;
                }
            }
            if (!instance->frame_queue.empty()) {
                std::vector<std::byte> payload =
                    std::move(instance->frame_queue.front());
                instance->frame_queue.pop_front();
                applied = apply_payload(payload);
                if (!applied &&
                    instance->failure_strategy == FailureStrategy::Strict) {
                    return report_error(instance,
                                        "fmi2DoStep: queued frame rejected");
                }
            }
            instance->queue_depth =
                static_cast<std::uint32_t>(instance->frame_queue.size());
        }
        receiver_gap = !had_activity && !applied;
        return fmi2OK;
    };

    auto publish_and_send = [&]() -> fmi2Status {
        if (instance->transport == nullptr || instance->codec == nullptr) {
            return fmi2OK;
        }
        instance->payload.clear();
        std::string error;
        if (!instance->codec->encode_wire_payload(instance->payload, error)) {
            return report_error(instance,
                                "fmi2DoStep: payload encode failed: " + error);
        }

        const double nanoseconds =
            currentCommunicationPoint > 0.0 ? currentCommunicationPoint * 1e9 : 0.0;
        const wire::EncodeResult encoded = wire::encode_frame(
            instance->model_id, instance->payload, instance->instance_id,
            instance->sequence + 1, static_cast<std::uint64_t>(nanoseconds),
            instance->codec->payload_format());
        if (!encoded) {
            return report_error(instance, "fmi2DoStep: frame encode failed: " +
                                              encoded.error.message);
        }
        ++instance->sequence;

        const ByteSpan bytes(
            reinterpret_cast<const std::byte*>(encoded.frame.data()),
            encoded.frame.size());
        try {
            if (!instance->transport->send(bytes)) {
                if (instance->failure_strategy == FailureStrategy::Strict) {
                    return report_error(instance,
                                        "fmi2DoStep: peer unavailable");
                }
                if (instance->logging_on) {
                    log_message(instance, fmi2Warning, "transport",
                                "send skipped: peer unavailable");
                }
            }
        } catch (const std::exception& send_error) {
            return report_error(instance, "fmi2DoStep: transport send failed: " +
                                              std::string(send_error.what()));
        }
        return fmi2OK;
    };

    switch (instance->role) {
        case TransportRole::None:
            step_model();
            break;
        case TransportRole::Sender:
            if (apply_sender_fill(instance) != fmi2OK) {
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
            if (receiver_gap && apply_receiver_fill(instance) != fmi2OK) {
                return fmi2Error;
            }
            break;
        case TransportRole::Adapter:
            if (receive_and_apply() != fmi2OK) {
                return fmi2Error;
            }
            if (apply_sender_fill(instance) != fmi2OK) {
                return fmi2Error;
            }
            step_model();
            if (receiver_gap && apply_receiver_fill(instance) != fmi2OK) {
                return fmi2Error;
            }
            if (publish_and_send() != fmi2OK) {
                return fmi2Error;
            }
            break;
    }

    instance->input_set.assign(instance->input_set.size(), 0);

    instance->current_time = currentCommunicationPoint + communicationStepSize;
    instance->last_successful_time = instance->current_time;
    return fmi2OK;
}

fmi2Status fmi2CancelStep(fmi2Component c) {
    return report_error(as_instance(c),
                        "fmi2CancelStep: the facade is synchronous, so no step can be "
                        "pending");
}

fmi2Status fmi2GetStatus(fmi2Component c, const fmi2StatusKind statusKind,
                         fmi2Status* value) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || value == nullptr) {
        return fmi2Error;
    }

    if (statusKind == fmi2DoStepStatus) {
        *value = fmi2OK;
        return fmi2OK;
    }
    if (statusKind == fmi2PendingStatus) {
        *value = fmi2Discard;  // Never pending: fmi2DoStep is synchronous.
        return fmi2OK;
    }
    return report_error(instance, "fmi2GetStatus: unsupported status kind");
}

fmi2Status fmi2GetRealStatus(fmi2Component c, const fmi2StatusKind statusKind,
                             fmi2Real* value) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || value == nullptr) {
        return fmi2Error;
    }

    if (statusKind == fmi2LastSuccessfulTime) {
        *value = instance->last_successful_time;
        return fmi2OK;
    }
    return report_error(instance, "fmi2GetRealStatus: unsupported status kind");
}

fmi2Status fmi2GetIntegerStatus(fmi2Component c, const fmi2StatusKind, fmi2Integer*) {
    return report_error(as_instance(c),
                        "fmi2GetIntegerStatus: no integer status is defined");
}

fmi2Status fmi2GetBooleanStatus(fmi2Component c, const fmi2StatusKind statusKind,
                                fmi2Boolean* value) {
    InstanceState* instance = as_instance(c);
    if (instance == nullptr || value == nullptr) {
        return fmi2Error;
    }

    if (statusKind == fmi2Terminated) {
        *value = instance->terminated ? fmi2True : fmi2False;
        return fmi2OK;
    }
    return report_error(instance, "fmi2GetBooleanStatus: unsupported status kind");
}

fmi2Status fmi2GetStringStatus(fmi2Component c, const fmi2StatusKind, fmi2String*) {
    return report_error(as_instance(c),
                        "fmi2GetStringStatus: no string status is defined");
}

}  // extern "C"
