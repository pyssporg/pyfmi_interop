#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "pyfmi_interop/runtime/wire.hpp"

namespace pyfmi_interop {

// FMI scalar types supported by the realtime runtime.
enum class DataType { Real, Integer, Boolean, String };

enum class Direction { Input, Output, Parameter };

// One typed value.  Real, Integer and Boolean are trivially copyable and never
// allocate.  String carries storage because the FMI ABI hands out C strings;
// string signals are a recovery-path feature and are excluded from the
// deadline-critical fast path by the scheduler.
struct Value {
    DataType type = DataType::Real;
    double real_value = 0.0;
    std::int32_t integer_value = 0;
    bool boolean_value = false;
    std::string string_value;

    static Value make_real(double value);
    static Value make_integer(std::int32_t value);
    static Value make_boolean(bool value);
    static Value make_string(const char* value);

    // Copies the payload of `other`, leaving `type` untouched.  The scheduler
    // uses this on preallocated frames so no allocation happens per step.
    void assign_from(const Value& other);
};

// Preallocated frame exchanged with a transport.  `values` and `valid` are
// sized once from the model's value-reference count; the scheduler reuses the
// same frame every step.
struct Sample {
    double simulation_time = 0.0;
    std::vector<Value> values;
    std::vector<unsigned char> valid;

    void resize(std::size_t signal_count);
    bool is_valid(std::uint32_t value_reference) const;
    void clear_valid();
};

// Interface contract between the generated model and the reusable runtime.
// A generated model implements this class; the FMI facade, scheduler and
// transport layer only ever see this interface.
struct SignalDescriptor {
    std::string name;
    // FMI value reference: zero-based declaration order, parameters included.
    // Never used as a wire field.
    std::uint32_t value_reference = 0;
    DataType type = DataType::Real;
    Direction direction = Direction::Input;
    // 0.0 means "every scheduler step"; otherwise the signal is exchanged at
    // this period.  It must be an integer multiple of the model step size.
    double period = 0.0;
    // Fixed capacity for string signals (0 for numeric types).
    std::uint32_t capacity = 0;
    // Wire field: canonical name order 1..n over INPUT/OUTPUT signals only.
    // Zero for parameters and addon outputs.
    std::uint32_t wire_field = 0;
    // Authored start value, used by the `start` fill strategy.
    Value initial;
};

// Role of one FMU instance on the wire.  `None` is the no-transport path; the
// generated model reports its role through wire_codec().
enum class TransportRole { None, Sender, Receiver, Adapter };

// Channel topology baked into one artifact.  Single is one-to-one, FanOut is
// one-to-many, FanIn is many-to-one.  Ownership is separate: FanOut and Single
// bind the publisher side; FanIn binds the receiver side.
enum class ChannelMode { Single, FanOut, FanIn };

// Receiver delivery path.  Latest replaces outputs with the newest frame;
// the FIFO variants queue frames and apply one oldest frame per step.
enum class QueueStrategy { Latest, FifoDropOldest, FifoDropNewest, FifoError };

// Gap fill for a sender with no new set calls or a receiver with no frame.
enum class FillStrategy { LastValid, Null, Start, Error };

// Runtime recovery policy for the classes CP-014 marks recoverable.
enum class FailureStrategy { BestEffort, Strict };

// Optional interface implemented by a generated model that can encode and
// decode its own payload.  The FMI facade only frames bytes; it never knows
// the protobuf schema.  A model without a codec keeps the no-transport path.
class WireModelCodec {
public:
    virtual ~WireModelCodec() = default;

    virtual TransportRole transport_role() const = 0;

    // Channel topology baked into the generated model.  The default keeps
    // out-of-tree codecs compiling and preserves the historical fan-out path.
    virtual ChannelMode channel_mode() const noexcept { return ChannelMode::FanOut; }

    // Build-time receiver delivery policy.  The facade owns the queue; the
    // codec only reports what the artifact was built for.
    virtual QueueStrategy queue_strategy() const noexcept { return QueueStrategy::Latest; }
    virtual std::uint32_t queue_capacity() const noexcept { return 0; }
    virtual FillStrategy fill_strategy() const noexcept { return FillStrategy::LastValid; }

    // Serializer this model emits and expects on receive.  It is written into
    // the envelope's payload_format field and compared before decoding.
    virtual wire::PayloadFormat payload_format() const = 0;

    // Interface identity from wire::model_id(); false means "not available".
    virtual bool wire_model_id(std::array<std::uint8_t, wire::kModelIdSize>& out) const = 0;

    // Serialize the model's wire signal values and apply a received payload to
    // those members.  Both may allocate and may be called from the step loop.
    virtual bool encode_wire_payload(std::string& payload, std::string& error) const = 0;
    virtual bool decode_wire_payload(std::string_view payload, std::string& error) = 0;
};

class ModelRuntime {
public:
    virtual ~ModelRuntime() = default;

    virtual const std::vector<SignalDescriptor>& signals() const = 0;

    // Optional wire role and codec.  The default is the no-transport path;
    // a generated model returns `this` from its override.
    virtual WireModelCodec* wire_codec() noexcept { return nullptr; }

    // Clears outputs and restores initial values.  Propagation of parameters
    // into the model state is performed by the generated implementation.
    virtual void reset() = 0;

    // Advances the model by `step_size` seconds.  Called only from the realtime
    // thread.  Implementations must not block and must not allocate.
    virtual void step(double time, double step_size) = 0;

    // Value-reference access.  Return false for unknown value references or a
    // direction mismatch; the FMI facade maps that to fmi2Error.
    virtual bool read(std::uint32_t value_reference, Value& out) const = 0;
    virtual bool write(std::uint32_t value_reference, const Value& value) = 0;

    // Optional name-based deployment parameter access.  A generated model with
    // a parameter interface overrides these to read its own typed members, so
    // the runtime can resolve configuration per instance before initialization
    // without knowing the parameter port name.  The default means "no
    // parameter interface".
    virtual const char* interop_parameter_string(const char* name,
                                                 std::size_t* length) const {
        (void)name;
        if (length != nullptr) {
            *length = 0u;
        }
        return nullptr;
    }
    virtual bool interop_parameter_integer(const char* name,
                                           std::int32_t* value) const {
        (void)name;
        (void)value;
        return false;
    }

    // Optional addon output lookup.  A generated model reports the FMI value
    // reference it assigned to a synthetic diagnostic output; the default means
    // "this model has no addon outputs".
    virtual bool addon_value_reference(const char* name,
                                       std::uint32_t* value_reference) const {
        (void)name;
        (void)value_reference;
        return false;
    }

    // Transport exchange hooks.  The generated model owns sample population;
    // defaults are no-ops.  Both hooks run inside the step deadline and must
    // not allocate.
    virtual bool publish(Sample& sample) const {
        (void)sample;
        return true;
    }
    virtual bool consume(const Sample& sample) {
        (void)sample;
        return true;
    }
};

}  // namespace pyfmi_interop

// Factory supplied by the generated translation unit.  The default weak
// definition in the runtime returns nullptr, which makes the FMI facade report
// that the shared library was built without a model.  Declared at global scope
// because the symbols are looked up by the FMI importer through dlsym().
extern "C" pyfmi_interop::ModelRuntime* pyfmi_interop_create_model();
extern "C" void pyfmi_interop_destroy_model(pyfmi_interop::ModelRuntime* model);
