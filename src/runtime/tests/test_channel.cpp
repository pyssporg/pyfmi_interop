#include "pyfmi_interop/runtime/channel.hpp"
#include "pyfmi_interop/runtime/loopback_transport.hpp"
#include "pyfmi_interop/runtime/model_runtime.hpp"
#include "pyfmi_interop/runtime/wire.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#include <unistd.h>

namespace {

using pyfmi_interop::Channel;
using pyfmi_interop::DataType;
using pyfmi_interop::Direction;
using pyfmi_interop::FillStrategy;
using pyfmi_interop::ModelRuntime;
using pyfmi_interop::QueueStrategy;
using pyfmi_interop::SignalDescriptor;
using pyfmi_interop::TransportRole;
using pyfmi_interop::Value;
using pyfmi_interop::WireModelCodec;

int fail(const char* message) {
    std::cerr << message << '\n';
    return EXIT_FAILURE;
}

std::string unique_abstract(const char* tag) {
    static int counter = 0;
    return "@pyfmi_interop_channel_" + std::to_string(::getpid()) + "_" + tag +
           "_" + std::to_string(counter++);
}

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

class TestModel final : public ModelRuntime, public WireModelCodec {
public:
    TestModel(TransportRole role, QueueStrategy queue, std::uint32_t capacity,
              FillStrategy fill)
        : role_(role), queue_(queue), capacity_(capacity), fill_(fill) {
        signals_ = {
            {"out", 1, DataType::Real, Direction::Output, 0.0, 0, 1,
             Value::make_real(1.0)},
            {"in", 2, DataType::Real, Direction::Input, 0.0, 0, 2,
             Value::make_real(0.0)},
            {"transport", 3, DataType::String, Direction::Parameter, 0.0, 16, 0,
             Value()},
            {"local_address", 4, DataType::String, Direction::Parameter, 0.0, 64,
             0, Value()},
            {"peer_address", 5, DataType::String, Direction::Parameter, 0.0, 64,
             0, Value()},
            {"failure_strategy", 6, DataType::String, Direction::Parameter, 0.0,
             16, 0, Value()},
        };
        reset();
    }

    const std::vector<SignalDescriptor>& signals() const override {
        return signals_;
    }

    void reset() override {
        in_ = 0.0;
        out_ = 1.0;
        transport_.clear();
        local_.clear();
        peer_.clear();
        failure_.clear();
    }

    void step(double, double) override { out_ = in_ + 1.0; }

    bool read(std::uint32_t value_reference, Value& out) const override {
        switch (value_reference) {
            case 1:
                out = Value::make_real(out_);
                return true;
            case 2:
                out = Value::make_real(in_);
                return true;
            case 3:
                out = Value::make_string(transport_.c_str());
                return true;
            case 4:
                out = Value::make_string(local_.c_str());
                return true;
            case 5:
                out = Value::make_string(peer_.c_str());
                return true;
            case 6:
                out = Value::make_string(failure_.c_str());
                return true;
            default:
                return false;
        }
    }

    bool write(std::uint32_t value_reference, const Value& value) override {
        switch (value_reference) {
            case 2:
                if (value.type != DataType::Real) {
                    return false;
                }
                in_ = value.real_value;
                return true;
            case 3:
                if (value.type != DataType::String) {
                    return false;
                }
                transport_ = value.string_value;
                return true;
            case 4:
                if (value.type != DataType::String) {
                    return false;
                }
                local_ = value.string_value;
                return true;
            case 5:
                if (value.type != DataType::String) {
                    return false;
                }
                peer_ = value.string_value;
                return true;
            case 6:
                if (value.type != DataType::String) {
                    return false;
                }
                failure_ = value.string_value;
                return true;
            default:
                return false;
        }
    }

    WireModelCodec* wire_codec() noexcept override { return this; }

    TransportRole transport_role() const override { return role_; }

    QueueStrategy queue_strategy() const noexcept override { return queue_; }

    std::uint32_t queue_capacity() const noexcept override { return capacity_; }

    FillStrategy fill_strategy() const noexcept override { return fill_; }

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

    bool wire_model_id(std::array<std::uint8_t,
                                  pyfmi_interop::wire::kModelIdSize>& out) const
        override {
        std::vector<pyfmi_interop::wire::ModelIdSignal> records;
        records.reserve(signals_.size());
        for (const SignalDescriptor& signal : signals_) {
            if (signal.direction == Direction::Parameter) {
                continue;
            }
            records.push_back({signal.name, direction_number(signal.direction),
                               signal.value_reference, type_number(signal.type)});
        }
        out = pyfmi_interop::wire::model_id("channel", records);
        return true;
    }

    bool encode_wire_payload(std::string& payload,
                             std::string& error) const override {
        (void)error;
        const double value = in_ + 1.0;
        payload.assign(reinterpret_cast<const char*>(&value), sizeof(value));
        return true;
    }

    bool decode_wire_payload(std::string_view payload,
                             std::string& error) override {
        if (payload.size() != sizeof(double)) {
            error = "channel test payload must be one double";
            return false;
        }
        std::memcpy(&in_, payload.data(), sizeof(in_));
        return true;
    }

private:
    std::vector<SignalDescriptor> signals_;
    TransportRole role_ = TransportRole::None;
    QueueStrategy queue_ = QueueStrategy::Latest;
    std::uint32_t capacity_ = 0;
    FillStrategy fill_ = FillStrategy::LastValid;
    double in_ = 0.0;
    double out_ = 1.0;
    std::string transport_;
    std::string local_;
    std::string peer_;
    std::string failure_;
};

void set_string_parameter(TestModel& model, std::uint32_t value_reference,
                          const std::string& value) {
    model.write(value_reference, Value::make_string(value.c_str()));
}

double input_value(const TestModel& model) {
    Value value;
    if (!model.read(2, value)) {
        return 0.0;
    }
    return value.real_value;
}

}  // namespace

int main() {
    // Pull the loopback backend object out of the static runtime so its
    // REGISTER_TRANSPORT static initializer runs for make_transport().
    pyfmi_interop::LoopbackTransport loopback_probe;
    (void)loopback_probe;

    // Loopback adapter: the first step publishes input+1, the second receives
    // its own frame through the wire and applies the decoded payload.
    {
        TestModel model(TransportRole::Adapter, QueueStrategy::Latest, 0,
                        FillStrategy::LastValid);
        Channel channel(model, model, nullptr, "loopback-adapter");
        set_string_parameter(model, 3, "loopback");
        if (channel.initialize() != fmi2OK) {
            return fail("loopback adapter initialize");
        }
        model.write(2, Value::make_real(4.0));
        channel.mark_input_set(2);
        if (channel.step(0.0, 0.5, nullptr, 0) != fmi2OK) {
            return fail("loopback adapter first step");
        }
        if (channel.step(0.5, 0.5, nullptr, 0) != fmi2OK) {
            return fail("loopback adapter second step");
        }
        if (input_value(model) != 5.0) {
            return fail("loopback adapter must apply its published payload");
        }
        if (channel.queue_depth() != 0) {
            return fail("latest queue depth must be zero");
        }
    }

    // Sender/receiver pair over the unix transport.  The FIFO receiver drains
    // three frames into capacity two, drops the oldest, applies one and reports
    // the pending depth.
    {
        const std::string rx_name = unique_abstract("rx");
        const std::string tx_name = unique_abstract("tx");

        TestModel tx(TransportRole::Sender, QueueStrategy::Latest, 0,
                     FillStrategy::LastValid);
        Channel sender(tx, tx, nullptr, "channel-sender");
        set_string_parameter(tx, 3, "unix");
        set_string_parameter(tx, 4, tx_name);
        set_string_parameter(tx, 5, rx_name);
        if (sender.initialize() != fmi2OK) {
            return fail("sender initialize");
        }

        TestModel rx(TransportRole::Receiver, QueueStrategy::FifoDropOldest, 2,
                     FillStrategy::LastValid);
        Channel receiver(rx, rx, nullptr, "channel-receiver");
        set_string_parameter(rx, 3, "unix");
        set_string_parameter(rx, 4, rx_name);
        if (receiver.initialize() != fmi2OK) {
            return fail("receiver initialize");
        }

        for (const double value : {9.0, 19.0, 29.0}) {
            tx.write(2, Value::make_real(value));
            sender.mark_input_set(2);
            if (sender.step(0.0, 0.1, nullptr, 0) != fmi2OK) {
                return fail("sender step");
            }
        }

        if (receiver.step(0.0, 0.1, nullptr, 0) != fmi2OK) {
            return fail("receiver step");
        }
        if (input_value(rx) != 20.0) {
            return fail("receiver must apply the oldest surviving frame");
        }
        if (receiver.queue_depth() != 1) {
            return fail("receiver queue depth after fifo-drop-oldest");
        }
    }

    // Fill-mask handling: the internal mark suppresses Null fill, an empty
    // caller mask lets it write, and a caller mask indexed by value reference
    // suppresses it again.
    {
        TestModel model(TransportRole::Sender, QueueStrategy::Latest, 0,
                        FillStrategy::Null);
        Channel channel(model, model, nullptr, "fill-mask");
        set_string_parameter(model, 3, "loopback");
        if (channel.initialize() != fmi2OK) {
            return fail("fill-mask initialize");
        }

        model.write(2, Value::make_real(7.0));
        channel.mark_input_set(2);
        if (channel.step(0.0, 0.1, nullptr, 0) != fmi2OK ||
            input_value(model) != 7.0) {
            return fail("internal input mark must suppress null fill");
        }
        channel.clear_input_set();

        bool empty_mask[6] = {false, false, false, false, false, false};
        if (channel.step(0.1, 0.1, empty_mask, 6) != fmi2OK ||
            !std::isnan(input_value(model))) {
            return fail("empty caller mask must allow null fill");
        }

        model.write(2, Value::make_real(8.0));
        bool set_mask[6] = {false, false, true, false, false, false};
        if (channel.step(0.2, 0.1, set_mask, 6) != fmi2OK ||
            input_value(model) != 8.0) {
            return fail("caller mask must suppress null fill");
        }
    }

    return EXIT_SUCCESS;
}
