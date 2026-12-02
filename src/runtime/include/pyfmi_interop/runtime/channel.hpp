#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "fmi2Functions.h"
#include "pyfmi_interop/runtime/model_runtime.hpp"
#include "pyfmi_interop/runtime/transport.hpp"
#include "pyfmi_interop/runtime/wire.hpp"

namespace pyfmi_interop {

// Role-specific transport behaviour shared by the hand-written FMI facade and
// the generated C shell.  The channel owns the per-instance transport, the
// receiver queue, sender fill bookkeeping and the wire framing around a
// model.  It never knows the payload format: encoding and decoding go through
// the model's WireModelCodec.
//
// The FMI entry points stay in the facade: this class has no fmi2Component and
// receives only the callback table, the instance name and the current step.
class Channel {
public:
    Channel(ModelRuntime& model, const WireModelCodec& codec,
            const fmi2CallbackFunctions* callbacks, std::string instance_name,
            double creation_time = 0.0);
    // No-codec model: role is None and step() only advances the model.
    Channel(ModelRuntime& model, const fmi2CallbackFunctions* callbacks,
            std::string instance_name, double creation_time = 0.0);
    ~Channel();

    Channel(const Channel&) = delete;
    Channel& operator=(const Channel&) = delete;

    // Mirrors fmi2ExitInitializationMode: resolve the transport URI from the
    // model's parameters, open the backend and mark the channel initialized.
    fmi2Status initialize();

    // Mirrors the channel part of fmi2DoStep: receive/apply, fill, advance the
    // model and encode/send according to the role.  `value_set` is indexed by
    // value reference; when it is null the mask marked through mark_input_set()
    // is used.  The caller owns clearing the mask after a successful step.
    fmi2Status step(double current_communication_point, double step_size,
                    const bool* value_set, std::size_t value_set_size);

    void terminate();
    void reset();
    void free();

    std::uint32_t queue_depth() const noexcept;
    TransportRole role() const noexcept;
    QueueStrategy queue_strategy() const noexcept;
    bool initialized() const noexcept;
    bool terminated() const noexcept;
    bool has_wire_model_id() const noexcept;
    bool parameter_is_locked(fmi2ValueReference value_reference) const noexcept;

    void mark_input_set(fmi2ValueReference value_reference) noexcept;
    void clear_input_set() noexcept;
    void set_logging_enabled(bool enabled) noexcept;
    void set_current_time(double time) noexcept;

private:
    void configure(ModelRuntime& model, const WireModelCodec* codec,
                   const fmi2CallbackFunctions* callbacks,
                   std::string instance_name, double creation_time);

    bool input_is_set(std::uint32_t value_reference, const bool* value_set,
                      std::size_t value_set_size) const noexcept;
    void log(fmi2Status status, const char* category,
             const std::string& message) const;
    fmi2Status report_error(const std::string& message) const;

    fmi2Status apply_sender_fill(const bool* value_set,
                                 std::size_t value_set_size);
    fmi2Status apply_receiver_fill();

    ModelRuntime* model_ = nullptr;
    const WireModelCodec* codec_ = nullptr;
    const fmi2CallbackFunctions* callbacks_ = nullptr;
    std::string instance_name_;
    bool logging_on_ = false;

    TransportRole role_ = TransportRole::None;
    QueueStrategy queue_strategy_ = QueueStrategy::Latest;
    std::uint32_t queue_capacity_ = 0;
    FillStrategy fill_strategy_ = FillStrategy::LastValid;
    FailureStrategy failure_strategy_ = FailureStrategy::BestEffort;

    std::array<std::uint8_t, wire::kModelIdSize> model_id_{};
    bool has_model_id_ = false;
    std::uint32_t instance_id_ = 0;
    std::uint64_t sequence_ = 0;
    std::uint64_t receive_misses_ = 0;

    std::unique_ptr<Transport> transport_;
    std::string payload_;
    // Receiver FIFO.  Frames are header/model-id/format validated before they
    // enter the queue; the payload is decoded only when a frame is applied.
    std::deque<std::vector<std::byte>> frame_queue_;
    std::vector<std::vector<std::byte>> drain_buffer_;
    std::uint32_t queue_depth_ = 0;

    std::vector<const SignalDescriptor*> input_signals_;
    std::vector<unsigned char> input_set_;
    Sample fill_sample_;

    double current_time_ = 0.0;
    bool initialized_ = false;
    bool terminated_ = false;
};

}  // namespace pyfmi_interop
