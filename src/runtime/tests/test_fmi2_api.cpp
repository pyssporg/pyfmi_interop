#include "pyfmi_interop/runtime/model_runtime.hpp"
#include "pyfmi_interop/runtime/wire.hpp"

#include "fmi2Functions.h"

#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#include <unistd.h>

namespace {

using pyfmi_interop::DataType;
using pyfmi_interop::Direction;
using pyfmi_interop::FailureStrategy;
using pyfmi_interop::FillStrategy;
using pyfmi_interop::ModelRuntime;
using pyfmi_interop::QueueStrategy;
using pyfmi_interop::Sample;
using pyfmi_interop::SignalDescriptor;
using pyfmi_interop::TransportRole;
using pyfmi_interop::Value;
using pyfmi_interop::WireModelCodec;

std::string g_last_log;

void logger(fmi2ComponentEnvironment, fmi2String, fmi2Status, fmi2String,
            fmi2String message, ...) {
    char buffer[512] = {0};
    va_list args;
    va_start(args, message);
    std::vsnprintf(buffer, sizeof(buffer), message != nullptr ? message : "", args);
    va_end(args);
    g_last_log = buffer;
}

int fail(const char* message) {
    std::cerr << message << '\n';
    return EXIT_FAILURE;
}

bool g_no_model = false;
TransportRole g_role = TransportRole::None;
QueueStrategy g_queue_strategy = QueueStrategy::Latest;
std::uint32_t g_queue_capacity = 0;
FillStrategy g_fill_strategy = FillStrategy::LastValid;
std::string g_model_name = "test";

void set_no_model(bool enabled) { g_no_model = enabled; }

void set_queue(QueueStrategy strategy, std::uint32_t capacity) {
    g_queue_strategy = strategy;
    g_queue_capacity = capacity;
}

void set_fill(FillStrategy strategy) { g_fill_strategy = strategy; }

void set_model_name(const char* name) { g_model_name = name != nullptr ? name : "test"; }

std::uint8_t direction_number(Direction direction) {
    return direction == Direction::Input ? 1u : 2u;
}

std::uint8_t type_number(DataType type) {
    switch (type) {
        case DataType::Real:
            return 1u;
        case DataType::Integer:
            return 2u;
        case DataType::Boolean:
            return 3u;
        case DataType::String:
            return 4u;
    }
    return 0u;
}

void set_role(const char* role) {
    if (role == nullptr) {
        g_role = TransportRole::None;
        return;
    }
    const std::string_view value(role);
    if (value == "sender") {
        g_role = TransportRole::Sender;
    } else if (value == "receiver") {
        g_role = TransportRole::Receiver;
    } else if (value == "adapter") {
        g_role = TransportRole::Adapter;
    } else {
        g_role = TransportRole::None;
    }
}

class TestModel final : public ModelRuntime, public WireModelCodec {
public:
    TestModel() {
        signals_ = {
            {"speed", 1, DataType::Real, Direction::Output, 0.0, 0, 1,
             Value::make_real(1.5)},
            {"count", 2, DataType::Integer, Direction::Output, 0.0, 0, 2,
             Value::make_integer(7)},
            {"enabled", 3, DataType::Boolean, Direction::Output, 0.0, 0, 3,
             Value::make_boolean(true)},
            {"mode", 4, DataType::String, Direction::Output, 0.0, 16, 4,
             Value::make_string("auto")},
            {"command", 5, DataType::Real, Direction::Input, 0.0, 0, 5,
             Value::make_real(2.5)},
            {"setpoint", 6, DataType::Integer, Direction::Input, 0.0, 0, 6,
             Value::make_integer(3)},
            {"gain", 7, DataType::Real, Direction::Parameter, 0.0, 0, 0, Value()},
            {"transport", 8, DataType::String, Direction::Parameter, 0.0, 16, 0,
             Value()},
            {"flag", 9, DataType::Boolean, Direction::Input, 0.0, 0, 7,
             Value::make_boolean(true)},
            {"label", 10, DataType::String, Direction::Input, 0.0, 16, 8,
             Value::make_string("seed")},
            {"local_address", 11, DataType::String, Direction::Parameter, 0.0, 64, 0,
             Value()},
            {"peer_address", 12, DataType::String, Direction::Parameter, 0.0, 64, 0,
             Value()},
            {"failure_strategy", 13, DataType::String, Direction::Parameter, 0.0, 16, 0,
             Value()},
        };
        reset();
    }

    const std::vector<SignalDescriptor>& signals() const override {
        return signals_;
    }

    bool addon_value_reference(
        const char* name, std::uint32_t* value_reference) const override {
        if (name == nullptr || value_reference == nullptr ||
            std::strcmp(name, "queue_depth") != 0) {
            return false;
        }
        *value_reference = 14u;
        return true;
    }

    void reset() override {
        speed_ = 1.5;
        count_ = 7;
        enabled_ = true;
        mode_ = "auto";
        command_ = 0.0;
        setpoint_ = 0;
        gain_ = 2.0;
        transport_.clear();
        flag_ = false;
        label_ = "seed";
        local_.clear();
        peer_.clear();
        failure_.clear();
        steps_ = 0;
        last_time_ = 0.0;
    }

    void step(double time, double step_size) override {
        last_time_ = time;
        ++steps_;
        speed_ += command_ * step_size;
        count_ += 1;
        enabled_ = !enabled_;
    }

    bool read(std::uint32_t value_reference, Value& out) const override {
        switch (value_reference) {
            case 1:
                out = Value::make_real(speed_);
                return true;
            case 2:
                out = Value::make_integer(count_);
                return true;
            case 3:
                out = Value::make_boolean(enabled_);
                return true;
            case 4:
                out = Value::make_string(mode_.c_str());
                return true;
            case 5:
                out = Value::make_real(command_);
                return true;
            case 6:
                out = Value::make_integer(setpoint_);
                return true;
            case 7:
                out = Value::make_real(gain_);
                return true;
            case 8:
                out = Value::make_string(transport_.c_str());
                return true;
            case 9:
                out = Value::make_boolean(flag_);
                return true;
            case 10:
                out = Value::make_string(label_.c_str());
                return true;
            case 11:
                out = Value::make_string(local_.c_str());
                return true;
            case 12:
                out = Value::make_string(peer_.c_str());
                return true;
            case 13:
                out = Value::make_string(failure_.c_str());
                return true;
            default:
                return false;
        }
    }

    bool write(std::uint32_t value_reference, const Value& value) override {
        switch (value_reference) {
            case 5:
                if (value.type != DataType::Real) {
                    return false;
                }
                command_ = value.real_value;
                return true;
            case 6:
                if (value.type != DataType::Integer) {
                    return false;
                }
                setpoint_ = value.integer_value;
                return true;
            case 7:
                if (value.type != DataType::Real) {
                    return false;
                }
                gain_ = value.real_value;
                return true;
            case 8:
                if (value.type != DataType::String) {
                    return false;
                }
                transport_ = value.string_value;
                return true;
            case 9:
                if (value.type != DataType::Boolean) {
                    return false;
                }
                flag_ = value.boolean_value;
                return true;
            case 10:
                if (value.type != DataType::String) {
                    return false;
                }
                label_ = value.string_value;
                return true;
            case 11:
                if (value.type != DataType::String) {
                    return false;
                }
                local_ = value.string_value;
                return true;
            case 12:
                if (value.type != DataType::String) {
                    return false;
                }
                peer_ = value.string_value;
                return true;
            case 13:
                if (value.type != DataType::String) {
                    return false;
                }
                failure_ = value.string_value;
                return true;
            default:
                return false;  // Outputs are not writable.
        }
    }

    bool publish(Sample& sample) const override {
        if (sample.values.size() > 1) {
            sample.values[1] = Value::make_real(speed_);
            sample.valid[1] = 1;
        }
        // Feed the input back with an offset so the consume hook is observable.
        if (sample.values.size() > 5) {
            sample.values[5] = Value::make_real(command_ + 1.0);
            sample.valid[5] = 1;
        }
        sample.simulation_time = last_time_;
        return true;
    }

    bool consume(const Sample& sample) override {
        for (const SignalDescriptor& signal : signals_) {
            const std::uint32_t vr = signal.value_reference;
            if (!sample.is_valid(vr) || vr >= sample.values.size()) {
                continue;
            }
            const Value& value = sample.values[vr];
            switch (vr) {
                case 1:
                    speed_ = value.real_value;
                    break;
                case 2:
                    count_ = value.integer_value;
                    break;
                case 3:
                    enabled_ = value.boolean_value;
                    break;
                case 4:
                    mode_ = value.string_value;
                    break;
                case 5:
                    command_ = value.real_value;
                    break;
                case 6:
                    setpoint_ = value.integer_value;
                    break;
                case 9:
                    flag_ = value.boolean_value;
                    break;
                case 10:
                    label_ = value.string_value;
                    break;
                default:
                    break;
            }
        }
        return true;
    }

    WireModelCodec* wire_codec() noexcept override { return this; }

    TransportRole transport_role() const override { return g_role; }

    QueueStrategy queue_strategy() const noexcept override { return g_queue_strategy; }

    std::uint32_t queue_capacity() const noexcept override {
        return g_queue_capacity;
    }

    FillStrategy fill_strategy() const noexcept override {
        return g_fill_strategy;
    }

    const char* interop_parameter_string(const char* name,
                                         std::size_t* length) const override {
        const std::string* value = nullptr;
        if (name != nullptr) {
            if (std::strcmp(name, "transport") == 0) {
                value = &transport_;
            } else if (std::strcmp(name, "local_address") == 0) {
                value = &local_;
            } else if (std::strcmp(name, "peer_address") == 0) {
                value = &peer_;
            } else if (std::strcmp(name, "failure_strategy") == 0) {
                value = &failure_;
            }
        }
        if (value == nullptr) {
            if (length != nullptr) {
                *length = 0;
            }
            return nullptr;
        }
        if (length != nullptr) {
            *length = value->size();
        }
        return value->c_str();
    }

    pyfmi_interop::wire::PayloadFormat payload_format() const override {
        return pyfmi_interop::wire::PayloadFormat::Opaque;
    }

    bool wire_model_id(
        std::array<std::uint8_t, pyfmi_interop::wire::kModelIdSize>& out) const override {
        std::vector<pyfmi_interop::wire::ModelIdSignal> records;
        records.reserve(signals_.size());
        for (const SignalDescriptor& signal : signals_) {
            if (signal.direction == Direction::Parameter) {
                continue;
            }
            records.push_back({signal.name, direction_number(signal.direction),
                               signal.value_reference, type_number(signal.type)});
        }
        out = pyfmi_interop::wire::model_id(g_model_name, records);
        return true;
    }

    // The test payload is one little-endian double: the input is fed back with
    // an offset, which makes the round trip observable.
    bool encode_wire_payload(std::string& payload,
                             std::string& error) const override {
        (void)error;
        const double value = command_ + 1.0;
        payload.assign(reinterpret_cast<const char*>(&value), sizeof(value));
        return true;
    }

    bool decode_wire_payload(std::string_view payload,
                             std::string& error) override {
        if (payload.size() != sizeof(double)) {
            error = "test payload must be one double";
            return false;
        }
        std::memcpy(&command_, payload.data(), sizeof(command_));
        return true;
    }

private:
    std::vector<SignalDescriptor> signals_;
    double speed_ = 0.0;
    std::int32_t count_ = 0;
    bool enabled_ = false;
    std::string mode_;
    double command_ = 0.0;
    std::int32_t setpoint_ = 0;
    double gain_ = 0.0;
    std::string transport_;
    bool flag_ = false;
    std::string label_;
    std::string local_;
    std::string peer_;
    std::string failure_;
    std::uint64_t steps_ = 0;
    double last_time_ = 0.0;
};

struct Fixture {
    TransportRole role = TransportRole::None;
    const char* transport = nullptr;
    const char* local = nullptr;
    const char* peer = nullptr;
    const char* failure = nullptr;
    QueueStrategy queue = QueueStrategy::Latest;
    std::uint32_t capacity = 0;
    FillStrategy fill = FillStrategy::LastValid;
    const char* name = "test";
};

std::string unique_abstract(const char* tag) {
    static int counter = 0;
    return "@pyfmi_interop_fmi2_" + std::to_string(::getpid()) + "_" + tag + "_" +
           std::to_string(counter++);
}

bool set_string_parameter(fmi2Component component, fmi2ValueReference reference,
                          const char* text) {
    if (text == nullptr) {
        return true;
    }
    const fmi2String value[] = {text};
    return fmi2SetString(component, &reference, 1, value) == fmi2OK;
}

fmi2Component start_fixture(const Fixture& fixture,
                            const fmi2CallbackFunctions& callbacks,
                            const char* label) {
    g_role = fixture.role;
    set_queue(fixture.queue, fixture.capacity);
    set_fill(fixture.fill);
    set_model_name(fixture.name);

    fmi2Component component =
        fmi2Instantiate(label, fmi2CoSimulation, "guid", "file:///tmp", &callbacks,
                        fmi2False, fmi2False);
    if (component == nullptr) {
        return nullptr;
    }
    if (!set_string_parameter(component, 8, fixture.transport) ||
        !set_string_parameter(component, 11, fixture.local) ||
        !set_string_parameter(component, 12, fixture.peer) ||
        !set_string_parameter(component, 13, fixture.failure) ||
        fmi2SetupExperiment(component, fmi2False, 0.0, 0.0, fmi2False, 0.0) != fmi2OK ||
        fmi2EnterInitializationMode(component) != fmi2OK ||
        fmi2ExitInitializationMode(component) != fmi2OK) {
        fmi2FreeInstance(component);
        return nullptr;
    }
    return component;
}

double get_real(fmi2Component component, fmi2ValueReference reference) {
    fmi2Real value = 0.0;
    return fmi2GetReal(component, &reference, 1, &value) == fmi2OK ? value : 0.0;
}

std::int32_t get_integer(fmi2Component component, fmi2ValueReference reference) {
    fmi2Integer value = 0;
    return fmi2GetInteger(component, &reference, 1, &value) == fmi2OK ? value : 0;
}

bool get_boolean(fmi2Component component, fmi2ValueReference reference) {
    fmi2Boolean value = fmi2False;
    return fmi2GetBoolean(component, &reference, 1, &value) == fmi2OK &&
           value == fmi2True;
}

std::string get_string(fmi2Component component, fmi2ValueReference reference) {
    fmi2String value = nullptr;
    if (fmi2GetString(component, &reference, 1, &value) != fmi2OK || value == nullptr) {
        return std::string();
    }
    return std::string(value);
}

}  // namespace

// Strong test factory.  The shared facade carries a weak default; the test
// executable exports this definition (ENABLE_EXPORTS) so it wins at load time.
extern "C" pyfmi_interop::ModelRuntime* pyfmi_interop_create_model() {
    if (g_no_model) {
        return nullptr;
    }
    return new TestModel();
}

extern "C" void pyfmi_interop_destroy_model(pyfmi_interop::ModelRuntime* model) {
    delete model;
}

int main() {
    set_role(nullptr);

    fmi2CallbackFunctions callbacks {};
    callbacks.logger = logger;
    callbacks.allocateMemory = std::calloc;
    callbacks.freeMemory = std::free;

    // Factory returning nullptr must make fmi2Instantiate fail with a message.
    set_no_model(true);
    g_last_log.clear();
    fmi2Component component = fmi2Instantiate("no-model", fmi2CoSimulation, "guid",
                                              "file:///tmp", &callbacks, fmi2False,
                                              fmi2False);
    if (component != nullptr) {
        return fail("instantiate must fail when the factory returns nullptr");
    }
    if (g_last_log.find("returned nullptr") == std::string::npos) {
        return fail("instantiate failure must log a clear message");
    }
    set_no_model(false);

    // Type and callback validation.
    component = fmi2Instantiate("me", fmi2ModelExchange, "guid", "file:///tmp", &callbacks,
                                fmi2False, fmi2False);
    if (component != nullptr) {
        return fail("instantiate must reject fmi2ModelExchange");
    }
    component = fmi2Instantiate("no-callbacks", fmi2CoSimulation, "guid", "file:///tmp",
                                nullptr, fmi2False, fmi2False);
    if (component != nullptr) {
        return fail("instantiate must reject null callbacks");
    }

    component = fmi2Instantiate("model", fmi2CoSimulation, "guid", "file:///tmp", &callbacks,
                                fmi2False, fmi2False);
    if (component == nullptr) {
        return fail("instantiate must succeed with the test model factory");
    }

    if (std::string(fmi2GetTypesPlatform()) != "default" ||
        std::string(fmi2GetVersion()) != "2.0") {
        return fail("FMI version/platform strings");
    }
    if (fmi2SetDebugLogging(component, fmi2True, 0, nullptr) != fmi2OK) {
        return fail("setDebugLogging");
    }

    // Fixed parameters are writable in the instantiated state and during
    // Initialization Mode; leaving Initialization Mode locks them (FMI 2.0.1).
    const fmi2ValueReference gain_vr[] = {7};
    const fmi2Real gain_value[] = {3.0};
    const fmi2ValueReference transport_vr[] = {8};
    const fmi2String transport_value[] = {"udp"};
    if (fmi2SetReal(component, gain_vr, 1, gain_value) != fmi2OK ||
        fmi2SetString(component, transport_vr, 1, transport_value) != fmi2OK) {
        return fail("set fixed parameter in the instantiated state");
    }

    if (fmi2SetupExperiment(component, fmi2False, 0.0, 1.0, fmi2False, 0.0) != fmi2OK ||
        fmi2EnterInitializationMode(component) != fmi2OK) {
        return fail("initialization sequence");
    }
    if (fmi2SetReal(component, gain_vr, 1, gain_value) != fmi2OK ||
        fmi2SetString(component, transport_vr, 1, transport_value) != fmi2OK) {
        return fail("set fixed parameter during initialization mode");
    }
    if (fmi2ExitInitializationMode(component) != fmi2OK) {
        return fail("exit initialization mode");
    }

    g_last_log.clear();
    if (fmi2SetReal(component, gain_vr, 1, gain_value) != fmi2Error ||
        g_last_log.find("fixed after initialization mode") == std::string::npos) {
        return fail("fixed parameter must be locked after initialization mode");
    }
    if (fmi2SetString(component, transport_vr, 1, transport_value) != fmi2Error) {
        return fail("fixed string parameter must be locked after initialization mode");
    }

    const fmi2ValueReference command_vr[] = {5};
    const fmi2Real command_value[] = {4.0};
    if (fmi2SetReal(component, command_vr, 1, command_value) != fmi2OK) {
        return fail("setReal input");
    }
    const fmi2ValueReference setpoint_vr[] = {6};
    const fmi2Integer setpoint_value[] = {11};
    if (fmi2SetInteger(component, setpoint_vr, 1, setpoint_value) != fmi2OK) {
        return fail("setInteger input");
    }

    const fmi2ValueReference speed_vr[] = {1};
    fmi2Real real_value[] = {0.0};
    if (fmi2GetReal(component, speed_vr, 1, real_value) != fmi2OK ||
        real_value[0] != 1.5) {
        return fail("getReal before step");
    }

    if (fmi2DoStep(component, 1.0, 0.5, fmi2True) != fmi2OK) {
        return fail("doStep");
    }
    if (fmi2GetReal(component, speed_vr, 1, real_value) != fmi2OK ||
        real_value[0] != 3.5) {
        return fail("doStep must call model->step()");
    }

    const fmi2ValueReference count_vr[] = {2};
    fmi2Integer integer_value[] = {0};
    if (fmi2GetInteger(component, count_vr, 1, integer_value) != fmi2OK ||
        integer_value[0] != 8) {
        return fail("getInteger after step");
    }

    const fmi2ValueReference enabled_vr[] = {3};
    fmi2Boolean boolean_value[] = {fmi2True};
    if (fmi2GetBoolean(component, enabled_vr, 1, boolean_value) != fmi2OK ||
        boolean_value[0] != fmi2False) {
        return fail("getBoolean after step");
    }

    const fmi2ValueReference mode_vr[] = {4};
    fmi2String string_value[] = {nullptr};
    if (fmi2GetString(component, mode_vr, 1, string_value) != fmi2OK ||
        std::string(string_value[0]) != "auto") {
        return fail("getString after step");
    }

    if (fmi2GetInteger(component, setpoint_vr, 1, integer_value) != fmi2OK ||
        integer_value[0] != 11) {
        return fail("getInteger input round-trip");
    }

    // Type and direction checks.
    if (fmi2GetReal(component, count_vr, 1, real_value) == fmi2OK) {
        return fail("getReal must reject an Integer reference");
    }
    if (fmi2SetReal(component, speed_vr, 1, command_value) == fmi2OK) {
        return fail("setReal must reject an output reference");
    }

    // Status and unsupported optional APIs.
    fmi2Status status = fmi2Error;
    if (fmi2GetStatus(component, fmi2DoStepStatus, &status) != fmi2OK ||
        status != fmi2OK) {
        return fail("getStatus DoStepStatus");
    }
    if (fmi2GetRealStatus(component, fmi2LastSuccessfulTime, real_value) != fmi2OK ||
        real_value[0] != 1.5) {
        return fail("getRealStatus LastSuccessfulTime");
    }
    if (fmi2GetBooleanStatus(component, fmi2Terminated, boolean_value) != fmi2OK ||
        boolean_value[0] != fmi2False) {
        return fail("getBooleanStatus Terminated before terminate");
    }
    fmi2FMUstate fmu_state = nullptr;
    if (fmi2GetFMUstate(component, &fmu_state) != fmi2Error || fmu_state != nullptr) {
        return fail("getFMUstate is expected to report fmi2Error in this runtime");
    }
    if (fmi2CancelStep(component) != fmi2Error) {
        return fail("cancelStep is expected to report fmi2Error");
    }

    if (fmi2Terminate(component) != fmi2OK) {
        return fail("terminate");
    }
    if (fmi2SetReal(component, gain_vr, 1, gain_value) != fmi2Error) {
        return fail("fixed parameter must stay locked after terminate");
    }
    if (fmi2GetBooleanStatus(component, fmi2Terminated, boolean_value) != fmi2OK ||
        boolean_value[0] != fmi2True) {
        return fail("getBooleanStatus Terminated after terminate");
    }
    if (fmi2DoStep(component, 1.5, 0.5, fmi2True) != fmi2Error) {
        return fail("doStep after terminate must fail");
    }

    if (fmi2Reset(component) != fmi2OK) {
        return fail("reset");
    }
    if (fmi2SetReal(component, gain_vr, 1, gain_value) != fmi2OK) {
        return fail("reset must unlock fixed parameters");
    }
    if (fmi2DoStep(component, 0.0, 1.0, fmi2True) != fmi2Error) {
        return fail("doStep after reset must fail until initialization");
    }
    if (fmi2SetupExperiment(component, fmi2False, 0.0, 0.0, fmi2False, 0.0) != fmi2OK ||
        fmi2EnterInitializationMode(component) != fmi2OK ||
        fmi2ExitInitializationMode(component) != fmi2OK ||
        fmi2DoStep(component, 0.0, 1.0, fmi2True) != fmi2OK) {
        return fail("re-initialization after reset");
    }
    if (fmi2GetReal(component, speed_vr, 1, real_value) != fmi2OK ||
        real_value[0] != 1.5) {
        return fail("reset must restore the model state");
    }

    fmi2FreeInstance(component);

    // The transport is opened in fmi2ExitInitializationMode from the parameter
    // interface; an unavailable backend must make that call fail clearly, not
    // instantiate.
    set_role("adapter");
    g_last_log.clear();
    component = fmi2Instantiate("bad-transport", fmi2CoSimulation, "guid",
                                "file:///tmp", &callbacks, fmi2False, fmi2False);
    if (component == nullptr) {
        return fail("instantiate must not open the transport");
    }
    const fmi2String bad_transport_value[] = {"does-not-exist"};
    if (fmi2SetString(component, transport_vr, 1, bad_transport_value) != fmi2OK) {
        return fail("set transport parameter before initialization");
    }
    if (fmi2SetupExperiment(component, fmi2False, 0.0, 0.0, fmi2False, 0.0) != fmi2OK ||
        fmi2EnterInitializationMode(component) != fmi2OK ||
        fmi2ExitInitializationMode(component) != fmi2Error) {
        return fail("exitInitializationMode must fail for an unavailable transport");
    }
    if (g_last_log.find("not accepted") == std::string::npos) {
        return fail("unavailable transport failure must log a clear message");
    }
    fmi2FreeInstance(component);

    // A transport role with an empty (unset) transport parameter is an error,
    // not a loopback default.
    g_last_log.clear();
    component = fmi2Instantiate("missing-transport", fmi2CoSimulation, "guid",
                                "file:///tmp", &callbacks, fmi2False, fmi2False);
    if (component == nullptr) {
        return fail("instantiate must accept a model with an unset transport");
    }
    if (fmi2SetupExperiment(component, fmi2False, 0.0, 0.0, fmi2False, 0.0) != fmi2OK ||
        fmi2EnterInitializationMode(component) != fmi2OK ||
        fmi2ExitInitializationMode(component) != fmi2Error) {
        return fail("exitInitializationMode must fail for an empty transport");
    }
    if (g_last_log.find("is required") == std::string::npos) {
        return fail("empty transport failure must log a clear message");
    }
    fmi2FreeInstance(component);

    // ZMQ endpoint ownership: a one-way role supplies exactly one of
    // local_address (bind) or peer_address (connect); an adapter needs both.
    auto expect_zmq_init_error = [&](const char* role, const char* local,
                                     const char* peer, const char* fragment,
                                     const char* label) -> bool {
        set_role(role);
        g_last_log.clear();
        fmi2Component candidate =
            fmi2Instantiate(label, fmi2CoSimulation, "guid", "file:///tmp",
                            &callbacks, fmi2False, fmi2False);
        if (candidate == nullptr) {
            return false;
        }
        const bool parameters_set =
            set_string_parameter(candidate, 8, "zmq") &&
            set_string_parameter(candidate, 11, local) &&
            set_string_parameter(candidate, 12, peer);
        const bool exited =
            parameters_set &&
            fmi2SetupExperiment(candidate, fmi2False, 0.0, 0.0, fmi2False,
                                0.0) == fmi2OK &&
            fmi2EnterInitializationMode(candidate) == fmi2OK &&
            fmi2ExitInitializationMode(candidate) == fmi2Error;
        const bool logged = g_last_log.find(fragment) != std::string::npos;
        fmi2FreeInstance(candidate);
        return exited && logged;
    };

    if (!expect_zmq_init_error("sender", "127.0.0.1:7000", "127.0.0.1:7001",
                               "exactly one", "zmq-one-way-both")) {
        return fail("zmq one-way role with both endpoints must fail init");
    }
    if (!expect_zmq_init_error("receiver", nullptr, nullptr,
                               "required for transport 'zmq'",
                               "zmq-one-way-neither")) {
        return fail("zmq one-way role with no endpoint must fail init");
    }
    if (!expect_zmq_init_error("adapter", "127.0.0.1:7000", nullptr,
                               "requires both", "zmq-adapter-local-only")) {
        return fail("zmq adapter with only local_address must fail init");
    }
    if (!expect_zmq_init_error("adapter", nullptr, "127.0.0.1:7001",
                               "requires both", "zmq-adapter-peer-only")) {
        return fail("zmq adapter with only peer_address must fail init");
    }

    // An adapter with both endpoints is valid; loopback ignores the endpoint
    // values, so this exercises the success path without a live peer.
    {
        set_role("adapter");
        set_queue(QueueStrategy::Latest, 0);
        set_fill(FillStrategy::LastValid);
        set_model_name("test");
        Fixture fixture;
        fixture.role = TransportRole::Adapter;
        fixture.transport = "loopback";
        fixture.local = "127.0.0.1:7000";
        fixture.peer = "127.0.0.1:7001";
        fmi2Component bidirectional =
            start_fixture(fixture, callbacks, "adapter-both");
        if (bidirectional == nullptr ||
            fmi2DoStep(bidirectional, 0.0, 0.1, fmi2True) != fmi2OK) {
            return fail("adapter with both endpoints must initialize and step");
        }
        fmi2FreeInstance(bidirectional);
    }

    // Role-aware stepping: adapter does receive -> apply -> step -> publish ->
    // send around a loopback byte transport.  The first step has no inbound
    // frame and must hold its input value; the second consumes the published
    // frame.
    set_role("adapter");
    g_last_log.clear();
    component = fmi2Instantiate("loopback", fmi2CoSimulation, "guid",
                                "file:///tmp", &callbacks, fmi2False, fmi2False);
    if (component == nullptr) {
        return fail("instantiate must accept the loopback transport");
    }
    const fmi2String loopback_value[] = {"loopback"};
    if (fmi2SetString(component, transport_vr, 1, loopback_value) != fmi2OK) {
        return fail("set loopback transport parameter");
    }
    if (fmi2SetupExperiment(component, fmi2False, 0.0, 0.0, fmi2False, 0.0) != fmi2OK ||
        fmi2EnterInitializationMode(component) != fmi2OK ||
        fmi2ExitInitializationMode(component) != fmi2OK) {
        return fail("loopback initialization sequence");
    }
    if (fmi2SetReal(component, command_vr, 1, command_value) != fmi2OK) {
        return fail("loopback setReal input");
    }
    if (fmi2DoStep(component, 0.0, 0.5, fmi2True) != fmi2OK ||
        fmi2GetReal(component, speed_vr, 1, real_value) != fmi2OK ||
        real_value[0] != 3.5) {
        return fail("loopback first step");
    }
    // The published frame feeds back into the input before the second step.
    if (fmi2DoStep(component, 0.5, 0.5, fmi2True) != fmi2OK ||
        fmi2GetReal(component, speed_vr, 1, real_value) != fmi2OK ||
        real_value[0] != 6.0) {
        return fail("loopback exchange must apply the received payload");
    }
    fmi2FreeInstance(component);
    set_role(nullptr);

    set_role(nullptr);

    // failure_strategy: an unknown value fails initialization; empty defaults.
    {
        set_role("sender");
        set_queue(QueueStrategy::Latest, 0);
        set_fill(FillStrategy::LastValid);
        set_model_name("test");
        g_last_log.clear();
        fmi2Component bad = fmi2Instantiate("bad-strategy", fmi2CoSimulation, "guid",
                                            "file:///tmp", &callbacks, fmi2False,
                                            fmi2False);
        if (bad == nullptr ||
            !set_string_parameter(bad, 8, "loopback") ||
            !set_string_parameter(bad, 13, "sideways") ||
            fmi2SetupExperiment(bad, fmi2False, 0.0, 0.0, fmi2False, 0.0) != fmi2OK ||
            fmi2EnterInitializationMode(bad) != fmi2OK ||
            fmi2ExitInitializationMode(bad) != fmi2Error ||
            g_last_log.find("failure_strategy") == std::string::npos) {
            return fail("invalid failure_strategy must fail initialization");
        }
        fmi2FreeInstance(bad);
    }

    // Sender fill, per type: null, start, last-valid and error.
    {
        Fixture fixture;
        fixture.role = TransportRole::Sender;
        fixture.transport = "loopback";
        fixture.fill = FillStrategy::Null;
        fmi2Component component_ =
            start_fixture(fixture, callbacks, "sender-null");
        if (component_ == nullptr ||
            fmi2DoStep(component_, 0.0, 0.1, fmi2True) != fmi2OK ||
            !std::isnan(get_real(component_, 5)) ||
            get_integer(component_, 6) != 0 ||
            get_boolean(component_, 9) ||
            !get_string(component_, 10).empty()) {
            return fail("sender null fill per type");
        }
        fmi2FreeInstance(component_);

        fixture.fill = FillStrategy::Start;
        component_ = start_fixture(fixture, callbacks, "sender-start");
        if (component_ == nullptr ||
            fmi2DoStep(component_, 0.0, 0.1, fmi2True) != fmi2OK ||
            get_real(component_, 5) != 2.5 || get_integer(component_, 6) != 3 ||
            !get_boolean(component_, 9) ||
            get_string(component_, 10) != "seed") {
            return fail("sender start fill per type");
        }
        fmi2FreeInstance(component_);

        fixture.fill = FillStrategy::LastValid;
        component_ = start_fixture(fixture, callbacks, "sender-hold");
        const fmi2ValueReference command_vr[] = {5};
        const fmi2ValueReference setpoint_vr[] = {6};
        const fmi2ValueReference flag_vr[] = {9};
        const fmi2ValueReference label_vr[] = {10};
        const fmi2Real held_real[] = {7.0};
        const fmi2Integer held_integer[] = {8};
        const fmi2Boolean held_boolean[] = {fmi2True};
        const fmi2String held_string[] = {"held"};
        if (component_ == nullptr ||
            fmi2SetReal(component_, command_vr, 1, held_real) != fmi2OK ||
            fmi2SetInteger(component_, setpoint_vr, 1, held_integer) != fmi2OK ||
            fmi2SetBoolean(component_, flag_vr, 1, held_boolean) != fmi2OK ||
            fmi2SetString(component_, label_vr, 1, held_string) != fmi2OK ||
            fmi2DoStep(component_, 0.0, 0.1, fmi2True) != fmi2OK ||
            fmi2DoStep(component_, 0.1, 0.1, fmi2True) != fmi2OK ||
            get_real(component_, 5) != 7.0 || get_integer(component_, 6) != 8 ||
            !get_boolean(component_, 9) ||
            get_string(component_, 10) != "held") {
            return fail("sender last-valid must hold untouched inputs");
        }
        fmi2FreeInstance(component_);

        fixture.fill = FillStrategy::Error;
        g_last_log.clear();
        component_ = start_fixture(fixture, callbacks, "sender-error");
        if (component_ == nullptr ||
            fmi2DoStep(component_, 0.0, 0.1, fmi2True) != fmi2Error ||
            g_last_log.find("fill strategy 'error'") == std::string::npos) {
            return fail("sender fill error must fail the step");
        }
        fmi2FreeInstance(component_);
    }

    // Receiver fill when no frame arrives: null and start per type.
    {
        Fixture fixture;
        fixture.role = TransportRole::Receiver;
        fixture.transport = "loopback";
        fixture.fill = FillStrategy::Null;
        fmi2Component component_ =
            start_fixture(fixture, callbacks, "receiver-null");
        if (component_ == nullptr ||
            fmi2DoStep(component_, 0.0, 0.1, fmi2True) != fmi2OK ||
            !std::isnan(get_real(component_, 1)) ||
            get_integer(component_, 2) != 0 || get_boolean(component_, 3) ||
            !get_string(component_, 4).empty()) {
            return fail("receiver null fill per type");
        }
        fmi2FreeInstance(component_);

        fixture.fill = FillStrategy::Start;
        component_ = start_fixture(fixture, callbacks, "receiver-start");
        if (component_ == nullptr ||
            fmi2DoStep(component_, 0.0, 0.1, fmi2True) != fmi2OK ||
            get_real(component_, 1) != 1.5 || get_integer(component_, 2) != 7 ||
            !get_boolean(component_, 3) ||
            get_string(component_, 4) != "auto") {
            return fail("receiver start fill per type");
        }
        fmi2FreeInstance(component_);
    }

    set_fill(FillStrategy::LastValid);
    set_queue(QueueStrategy::Latest, 0);

    auto start_pair = [&](QueueStrategy strategy, std::uint32_t capacity,
                          FillStrategy fill, const char* receiver_failure,
                          const char* receiver_name, const char* sender_name,
                          const char* tag, fmi2Component& receiver,
                          fmi2Component& sender) -> bool {
        const std::string rx_name = unique_abstract((std::string(tag) + "_rx").c_str());
        const std::string tx_name = unique_abstract((std::string(tag) + "_tx").c_str());
        Fixture rx_fixture;
        rx_fixture.role = TransportRole::Receiver;
        rx_fixture.transport = "unix";
        rx_fixture.local = rx_name.c_str();
        rx_fixture.queue = strategy;
        rx_fixture.capacity = capacity;
        rx_fixture.fill = fill;
        rx_fixture.failure = receiver_failure;
        rx_fixture.name = receiver_name;
        receiver = start_fixture(rx_fixture, callbacks, "rx");
        Fixture tx_fixture;
        tx_fixture.role = TransportRole::Sender;
        tx_fixture.transport = "unix";
        tx_fixture.local = tx_name.c_str();
        tx_fixture.peer = rx_name.c_str();
        tx_fixture.name = sender_name;
        sender = start_fixture(tx_fixture, callbacks, "tx");
        return receiver != nullptr && sender != nullptr;
    };

    auto send_value = [&](fmi2Component sender, double value) -> bool {
        const fmi2ValueReference command_vr[] = {5};
        const fmi2Real command_value[] = {value};
        return fmi2SetReal(sender, command_vr, 1, command_value) == fmi2OK &&
               fmi2DoStep(sender, 0.0, 0.1, fmi2True) == fmi2OK;
    };

    // Latest drains all available frames and applies the newest one.
    {
        fmi2Component receiver = nullptr;
        fmi2Component sender = nullptr;
        if (!start_pair(QueueStrategy::Latest, 0, FillStrategy::LastValid, nullptr,
                        "test", "test", "latest", receiver, sender) ||
            !send_value(sender, 9.0) || !send_value(sender, 19.0) ||
            !send_value(sender, 29.0) ||
            fmi2DoStep(receiver, 0.0, 0.1, fmi2True) != fmi2OK ||
            get_real(receiver, 5) != 30.0) {
            return fail("latest must apply the newest drained frame");
        }
        fmi2Integer addon = 0;
        const fmi2ValueReference addon_vr[] = {14u};
        if (fmi2GetInteger(receiver, addon_vr, 1, &addon) == fmi2OK) {
            return fail("queue_depth must not exist for latest");
        }
        fmi2FreeInstance(sender);
        fmi2FreeInstance(receiver);
    }

    // FIFO drop-oldest applies the oldest surviving frame; the addon reports
    // the pending depth after the step.
    {
        fmi2Component receiver = nullptr;
        fmi2Component sender = nullptr;
        if (!start_pair(QueueStrategy::FifoDropOldest, 2, FillStrategy::LastValid,
                        nullptr, "test", "test", "oldest", receiver, sender) ||
            !send_value(sender, 9.0) || !send_value(sender, 19.0) ||
            !send_value(sender, 29.0) ||
            fmi2DoStep(receiver, 0.0, 0.1, fmi2True) != fmi2OK ||
            get_real(receiver, 5) != 20.0) {
            return fail("fifo-drop-oldest must drop the oldest and apply one");
        }
        fmi2Integer depth = -1;
        const fmi2ValueReference addon_vr[] = {14u};
        if (fmi2GetInteger(receiver, addon_vr, 1, &depth) != fmi2OK || depth != 1) {
            return fail("queue_depth addon after fifo-drop-oldest");
        }
        fmi2FreeInstance(sender);
        fmi2FreeInstance(receiver);
    }

    // FIFO drop-newest discards the incoming frame when full.
    {
        fmi2Component receiver = nullptr;
        fmi2Component sender = nullptr;
        if (!start_pair(QueueStrategy::FifoDropNewest, 2, FillStrategy::LastValid,
                        nullptr, "test", "test", "newest", receiver, sender) ||
            !send_value(sender, 9.0) || !send_value(sender, 19.0) ||
            !send_value(sender, 29.0) ||
            fmi2DoStep(receiver, 0.0, 0.1, fmi2True) != fmi2OK ||
            get_real(receiver, 5) != 10.0) {
            return fail("fifo-drop-newest must drop the incoming frame");
        }
        fmi2Integer depth = -1;
        const fmi2ValueReference addon_vr[] = {14u};
        if (fmi2GetInteger(receiver, addon_vr, 1, &depth) != fmi2OK || depth != 1) {
            return fail("queue_depth addon after fifo-drop-newest");
        }
        fmi2FreeInstance(sender);
        fmi2FreeInstance(receiver);
    }

    // FIFO error is fatal: a full queue fails the step.
    {
        fmi2Component receiver = nullptr;
        fmi2Component sender = nullptr;
        g_last_log.clear();
        if (!start_pair(QueueStrategy::FifoError, 2, FillStrategy::LastValid,
                        nullptr, "test", "test", "fifoerror", receiver, sender) ||
            !send_value(sender, 9.0) || !send_value(sender, 19.0) ||
            !send_value(sender, 29.0) ||
            fmi2DoStep(receiver, 0.0, 0.1, fmi2True) != fmi2Error ||
            g_last_log.find("fifo-error") == std::string::npos) {
            return fail("fifo-error must fail a full queue");
        }
        fmi2FreeInstance(sender);
        fmi2FreeInstance(receiver);
    }

    // Best-effort frame rejection holds previous values and suppresses fill.
    {
        fmi2Component receiver = nullptr;
        fmi2Component sender = nullptr;
        if (!start_pair(QueueStrategy::Latest, 0, FillStrategy::Null, nullptr,
                        "test", "other", "reject-best", receiver, sender) ||
            !send_value(sender, 9.0) ||
            fmi2DoStep(receiver, 0.0, 0.1, fmi2True) != fmi2OK ||
            get_real(receiver, 1) != 1.5 || get_integer(receiver, 2) != 8) {
            return fail("best-effort rejection must hold and skip fill");
        }
        fmi2FreeInstance(sender);
        fmi2FreeInstance(receiver);
    }

    // Strict frame rejection fails the step.
    {
        fmi2Component receiver = nullptr;
        fmi2Component sender = nullptr;
        g_last_log.clear();
        if (!start_pair(QueueStrategy::Latest, 0, FillStrategy::LastValid,
                        "strict", "test", "other", "reject-strict", receiver,
                        sender) ||
            !send_value(sender, 9.0) ||
            fmi2DoStep(receiver, 0.0, 0.1, fmi2True) != fmi2Error ||
            g_last_log.find("rejected") == std::string::npos) {
            return fail("strict rejection must fail the step");
        }
        fmi2FreeInstance(sender);
        fmi2FreeInstance(receiver);
    }

    // Send false is peer-unavailable: best-effort skips, strict fails.
    {
        Fixture fixture;
        fixture.role = TransportRole::Sender;
        fixture.transport = "unix";
        const std::string name = unique_abstract("lonely");
        fixture.local = name.c_str();
        fmi2Component best =
            start_fixture(fixture, callbacks, "peer-best");
        if (best == nullptr ||
            fmi2DoStep(best, 0.0, 0.1, fmi2True) != fmi2OK) {
            return fail("best-effort peer-unavailable must complete the step");
        }
        fmi2FreeInstance(best);

        fixture.failure = "strict";
        const std::string strict_name = unique_abstract("lonely-strict");
        fixture.local = strict_name.c_str();
        g_last_log.clear();
        fmi2Component strict =
            start_fixture(fixture, callbacks, "peer-strict");
        if (strict == nullptr ||
            fmi2DoStep(strict, 0.0, 0.1, fmi2True) != fmi2Error ||
            g_last_log.find("peer unavailable") == std::string::npos) {
            return fail("strict peer-unavailable must fail the step");
        }
        fmi2FreeInstance(strict);
    }

    set_role(nullptr);
    set_queue(QueueStrategy::Latest, 0);
    set_fill(FillStrategy::LastValid);
    set_model_name("test");

    fmi2FreeInstance(nullptr);

    return EXIT_SUCCESS;
}
