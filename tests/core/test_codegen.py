from __future__ import annotations

import json
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

from pyfmi_interop import native
from pyfmi_interop.builder import build_model
from pyfmi_interop.codegen import generate_model
from pyfmi_interop.core import BuildConfig
from pyfmi_interop.ir import (
    DataType,
    Direction,
    ModelDefinition,
    RateGroup,
    Signal,
    deterministic_guid,
)

EXPECTED_FILES = {
    "CMakeLists.txt",
    "bindings.cpp",
    "demo_model.proto",
    "demo_model_InterfaceCommon.h",
    "demo_model_demo_model.h",
    "demo_model_demo_model_fmi.cpp",
    "demo_model_demo_model_hooks.h",
    "demo_model_demo_model_model.cpp",
    "fmi2",
    "model.json",
    "model_impl.hpp",
    "model_runtime.cpp",
    "model_runtime.hpp",
    "model_wire.cpp",
    "wire.json",
    "wire_conformance.cpp",
}


def make_model() -> ModelDefinition:
    signals = (
        Signal("speed", 1, DataType.REAL, Direction.OUTPUT, unit="m/s", initial=1.5),
        Signal("setpoint", 5, DataType.REAL, Direction.INPUT, rate_hz=50.0),
        Signal("label", 2, DataType.STRING, Direction.OUTPUT, capacity=16, initial="hi"),
        Signal("enable", 3, DataType.BOOLEAN, Direction.PARAMETER, initial=True),
        Signal("mode", 4, DataType.INTEGER, Direction.PARAMETER, initial=2),
    )
    rate_groups = (RateGroup("fast", 0.02, 0.01, ("setpoint",)),)
    return ModelDefinition(
        name="demo_model",
        guid=deterministic_guid("demo_model"),
        step_size_s=0.01,
        signals=signals,
        rate_groups=rate_groups,
        description="codegen fixture",
    )


def test_generate_writes_self_contained_tree(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")

    assert target == tmp_path / "gen"
    assert {path.name for path in target.iterdir()} == EXPECTED_FILES
    assert (target / "model.json").read_text(encoding="utf-8").endswith("\n")


def test_generated_tree_uses_the_interfaces_fmi_shell(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")

    for name in (
        "demo_model_demo_model_fmi.cpp",
        "demo_model_demo_model_model.cpp",
        "demo_model_demo_model_hooks.h",
        "demo_model_demo_model.h",
        "demo_model_InterfaceCommon.h",
        "model_runtime.cpp",
        "bindings.cpp",
        "model_wire.cpp",
        "demo_model.proto",
        "fmi2/fmi2Functions.h",
        "fmi2/fmi2FunctionTypes.h",
        "fmi2/fmi2TypesPlatform.h",
    ):
        assert (target / name).is_file(), name

    hooks = (
        target / "demo_model_demo_model_model.cpp"
    ).read_text(encoding="utf-8")
    shell = (
        target / "demo_model_demo_model_fmi.cpp"
    ).read_text(encoding="utf-8")
    assert "demo_model_demo_model_model_initialize" in hooks
    assert "demo_model_demo_model_context(instance)" in hooks
    assert "state->channel->step(" in hooks
    assert "demo_model_demo_model_model_do_step" in shell
    for source in sorted(target.glob("*.cpp")):
        text = source.read_text(encoding="utf-8")
        assert "fmi2_cs_api.cpp" not in text, source.name


def test_receiver_shell_reads_decoded_inputs_after_the_step(tmp_path):
    receiver = generate_model(
        make_model(), tmp_path / "receiver", BuildConfig(role="receiver")
    )
    hooks = (receiver / "demo_model_demo_model_model.cpp").read_text(
        encoding="utf-8"
    )

    assert "fmi2Status sync_received_inputs(" in hooks
    assert "instance->setpoint.value = value.real_value;" in hooks
    step = hooks.index("state->channel->step(")
    received = hooks.index("sync_received_inputs(instance, *state->runtime)")
    assert received > step

    # The receiver runtime must expose the decoded input through read().
    received_body = hooks[hooks.index("fmi2Status sync_received_inputs("):]
    marker = "runtime.read("
    start = received_body.index(marker) + len(marker)
    value_reference = received_body[start:received_body.index("u", start)]

    def read_block(path: Path) -> str:
        text = path.read_text(encoding="utf-8")
        start = text.index("bool GeneratedModelRuntime::read(")
        end = text.index("bool GeneratedModelRuntime::write(", start)
        return text[start:end]

    assert f"case {value_reference}u:" in read_block(
        receiver / "model_runtime.cpp"
    )

    sender = generate_model(
        make_model(), tmp_path / "sender", BuildConfig(role="sender")
    )
    sender_hooks = (sender / "demo_model_demo_model_model.cpp").read_text(
        encoding="utf-8"
    )
    assert "sync_received_inputs" not in sender_hooks
    assert f"case {value_reference}u:" not in read_block(
        sender / "model_runtime.cpp"
    )


def test_generate_is_byte_deterministic(tmp_path):
    first = generate_model(make_model(), tmp_path / "first")
    second = generate_model(make_model(), tmp_path / "second")

    first_files = sorted(
        path.relative_to(first) for path in first.rglob("*") if path.is_file()
    )
    second_files = sorted(
        path.relative_to(second) for path in second.rglob("*") if path.is_file()
    )
    assert first_files == second_files
    for name in first_files:
        assert (first / name).read_bytes() == (second / name).read_bytes(), str(name)


def test_generated_sources_carry_generator_header(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")

    for name in (
        "model_runtime.hpp",
        "model_runtime.cpp",
        "model_impl.hpp",
        "bindings.cpp",
        "model_wire.cpp",
        "wire_conformance.cpp",
    ):
        text = (target / name).read_text(encoding="utf-8")
        assert text.startswith("// Generated by pyfmi-interop"), name
    assert (target / "CMakeLists.txt").read_text(encoding="utf-8").startswith(
        "# Generated by pyfmi-interop"
    )


def test_descriptors_follow_value_reference_order(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")
    source = (target / "model_runtime.cpp").read_text(encoding="utf-8")

    assert "std::vector<pyfmi_interop::SignalDescriptor>" in source
    positions = [
        source.index(f'"{signal.name}", {signal.fmi_value_reference}u')
        for signal in sorted(
            make_model().signals, key=lambda item: item.fmi_value_reference
        )
    ]
    assert positions == sorted(positions)


def test_typed_members_use_ir_types(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")
    header = (target / "model_runtime.hpp").read_text(encoding="utf-8")

    assert "double m_vr0_speed = 1.5;" in header
    assert "std::array<char, 16> m_vr2_label{};" in header
    assert "bool m_vr3_enable = true;" in header
    assert "std::int32_t m_vr4_mode = 2;" in header


def test_parameter_lookup_is_generated_and_instance_scoped(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")
    header = (target / "model_runtime.hpp").read_text(encoding="utf-8")
    source = (target / "model_runtime.cpp").read_text(encoding="utf-8")

    assert "interop_parameter_string(" in header
    assert "interop_parameter_integer(" in header
    assert (
        "GeneratedModelRuntime::interop_parameter_string(" in source
    )
    assert "parameter_key_matches(name" in source
    # The lookup reads typed members, so two instances keep separate values.
    assert '"enable"' in source
    assert '"mode"' in source
    assert "m_vr3_enable" in source
    assert "m_vr4_mode" in source


def test_model_id_records_exclude_parameters(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")
    source = (target / "model_runtime.cpp").read_text(encoding="utf-8")

    records_block = source.split("ModelIdSignal>{", 1)[1].split("});", 1)[0]
    assert '{"speed", 2u, 0u, 1u}' in records_block
    assert '{"setpoint", 1u, 1u, 1u}' in records_block
    assert '{"label", 2u, 2u, 4u}' in records_block
    assert '"enable"' not in records_block
    assert '"mode"' not in records_block


def test_generated_proto_and_codec_omit_parameters(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")
    proto = (target / "demo_model.proto").read_text(encoding="utf-8")
    codec = (target / "model_wire.cpp").read_text(encoding="utf-8")

    assert "Value enable = 4;" not in proto
    assert "Value mode = 5;" not in proto
    assert "Value setpoint = 2;" in proto
    assert "payload field 2 is missing" in codec
    assert "payload field 4 is missing" not in codec
    assert "payload field 5 is missing" not in codec


def test_read_and_write_enforce_direction_and_type(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")
    source = (target / "model_runtime.cpp").read_text(encoding="utf-8")
    read_section = source.split("::read(")[1].split("::write(")[0]
    write_section = source.split("::write(")[1].split('extern "C"')[0]

    # Readable: outputs 0/2 and parameters 3/4.  Input 1 is write-only.
    assert "case 0u:" in read_section
    assert "case 1u:" not in read_section
    # Writable: input 1 and parameters 3/4.  Outputs 0/2 are read-only.
    assert "case 1u:" in write_section
    assert "case 0u:" not in write_section
    assert "case 2u:" not in write_section
    # Strict type checks on every write branch.
    assert "value.type != pyfmi_interop::DataType::Real" in write_section
    assert "value.type != pyfmi_interop::DataType::Boolean" in write_section
    assert "value.type != pyfmi_interop::DataType::Integer" in write_section


def test_publish_and_consume_copy_values_in_the_wire_direction(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")
    source = (target / "bindings.cpp").read_text(encoding="utf-8")
    publish = source.split("::publish(")[1].split("::consume(")[0]
    consume = source.split("::consume(")[1]

    assert "sample.simulation_time = m_simulation_time;" in publish
    # FMI input at value reference 1 is wire "out": publish reads it.
    assert "sample.values[1] = pyfmi_interop::Value::make_real(m_vr1_setpoint);" in publish
    assert "sample.valid[1] = 1u;" in publish
    # Parameters at value references 3 and 4 are wire "none" and never travel.
    assert "sample.values[3]" not in publish
    assert "sample.values[4]" not in publish
    # FMI outputs at value references 0 and 2 are wire "in": consume applies them.
    assert "if (sample.is_valid(0u))" in consume
    assert "m_vr0_speed = sample.values[0].real_value;" in consume
    assert 'copy_bounded(m_vr2_label.data(), m_vr2_label.size(),' in consume
    assert "sample.values[1]" not in consume


def test_role_is_derived_from_causality(tmp_path):
    target = generate_model(make_model(), tmp_path / "adapter")
    model = json.loads((target / "model.json").read_text(encoding="utf-8"))
    wire_json = json.loads((target / "wire.json").read_text(encoding="utf-8"))
    assert model["role"] == "adapter"
    # The role is a channel-plane fact; the data-plane descriptor omits it.
    assert "role" not in wire_json

    cases = {
        "sender": (Signal("u", 1, DataType.REAL, Direction.INPUT),),
        "receiver": (Signal("y", 1, DataType.REAL, Direction.OUTPUT),),
        "none": (Signal("p", 1, DataType.REAL, Direction.PARAMETER),),
    }
    for role, signals in cases.items():
        name = f"{role}_model"
        derived = ModelDefinition(
            name=name,
            guid=deterministic_guid(name),
            step_size_s=0.01,
            signals=signals,
        )
        generated = generate_model(derived, tmp_path / role)
        payload = json.loads((generated / "model.json").read_text(encoding="utf-8"))
        assert payload["role"] == role


def test_adapter_role_composes_sender_and_receiver_without_a_mode(tmp_path):
    target = generate_model(
        make_model(), tmp_path / "adapter", BuildConfig(role="adapter")
    )
    model = json.loads((target / "model.json").read_text(encoding="utf-8"))
    header = (target / "model_runtime.hpp").read_text(encoding="utf-8")
    source = (target / "model_runtime.cpp").read_text(encoding="utf-8")

    assert model["role"] == "adapter"
    assert "mode" not in model
    # The adapter is the sender plus the receiver, not a third channel part.
    assert "bool publish(pyfmi_interop::Sample& sample) const override;" in header
    assert "bool consume(const pyfmi_interop::Sample& sample) override;" in header
    assert "return pyfmi_interop::TransportRole::Adapter;" in source
    assert "ChannelMode" not in header + source


def test_delivery_settings_reach_model_json_and_codec(tmp_path):
    target = generate_model(
        make_model(),
        tmp_path / "gen",
        BuildConfig(queue="fifo-drop-newest", queue_capacity=7, fill="start"),
    )
    model = json.loads((target / "model.json").read_text(encoding="utf-8"))
    source = (target / "model_runtime.cpp").read_text(encoding="utf-8")

    assert "mode" not in model
    assert (model["queue"], model["queue_capacity"], model["fill"]) == (
        "fifo-drop-newest",
        7,
        "start",
    )
    assert "return pyfmi_interop::QueueStrategy::FifoDropNewest;" in source
    assert "return 7u;" in source
    assert "return pyfmi_interop::FillStrategy::Start;" in source
    assert "ChannelMode" not in source


def test_role_override_cannot_widen_the_interface(tmp_path):
    sender = ModelDefinition(
        name="sender_model",
        guid=deterministic_guid("sender_model"),
        step_size_s=0.01,
        signals=(Signal("u", 1, DataType.REAL, Direction.INPUT),),
    )
    with pytest.raises(ValueError, match="widens"):
        generate_model(sender, tmp_path / "bad", BuildConfig(role="receiver"))
    # Narrowing is allowed.
    target = generate_model(sender, tmp_path / "none", BuildConfig(role="none"))
    assert '"role": "none"' in (target / "model.json").read_text(encoding="utf-8")


def test_opaque_backend_emits_only_the_descriptor(tmp_path):
    target = generate_model(
        make_model(), tmp_path / "opaque", BuildConfig(serialization="opaque")
    )
    names = {path.name for path in target.iterdir()}

    assert "wire.json" in names
    assert "model_wire.cpp" not in names
    assert "wire_conformance.cpp" not in names
    assert "demo_model.proto" not in names
    assert '"format": "opaque"' in (target / "wire.json").read_text(encoding="utf-8")


def test_packed_backend_emits_descriptor_without_proto(tmp_path):
    target = generate_model(
        make_model(), tmp_path / "packed", BuildConfig(serialization="packed")
    )
    names = {path.name for path in target.iterdir()}

    assert "demo_model.proto" not in names
    assert "model_wire.cpp" in names
    assert "wire_conformance.cpp" in names
    wire_json = (target / "wire.json").read_text(encoding="utf-8")
    assert '"format": "packed"' in wire_json
    assert '"format_id": 2' in wire_json
    assert '"role"' not in wire_json


def test_factory_is_global_extern_c(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")
    source = (target / "model_runtime.cpp").read_text(encoding="utf-8")

    assert (
        'extern "C" pyfmi_interop::ModelRuntime* '
        "pyfmi_interop_create_model()" in source
    )
    assert 'extern "C" void pyfmi_interop_destroy_model(' in source


def test_user_step_hook_is_a_documented_noop(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")
    impl = (target / "model_impl.hpp").read_text(encoding="utf-8")

    assert (
        "inline void user_step(GeneratedModelRuntime& model, double time, double dt)"
        in impl
    )
    assert "TODO" in impl
    assert "#pragma once" in impl


def test_cmake_exposes_runtime_and_wire_cache_vars(tmp_path):
    target = generate_model(make_model(), tmp_path / "gen")
    cmake = (target / "CMakeLists.txt").read_text(encoding="utf-8")

    assert "PYFMI_INTEROP_RUNTIME_INCLUDE_DIR" in cmake
    assert "PYFMI_INTEROP_RUNTIME_LIBRARY" in cmake
    assert "PYFMI_INTEROP_CMAKE_DIR" in cmake
    assert "PYFMI_INTEROP_SOURCE_DIR" not in cmake
    assert "demo_model_demo_model_fmi.cpp" in cmake
    assert "demo_model_demo_model_model.cpp" in cmake
    assert "model_runtime.cpp" in cmake
    assert "bindings.cpp" in cmake
    assert "fmi2_cs_api.cpp" not in cmake
    assert '${CMAKE_CURRENT_SOURCE_DIR}/fmi2' in cmake
    assert 'OUTPUT_NAME "demo_model"' in cmake
    assert "CMAKE_CXX_STANDARD 17" in cmake
    assert 'include("${PYFMI_INTEROP_CMAKE_DIR}/wire.cmake")' in cmake
    assert "pyfmi_interop_resolve_wire()" in cmake
    assert "pyfmi_interop_configure_wire(demo_model)" in cmake
    assert "pyfmi_interop_wire_add_proto(" in cmake
    assert "demo_model.proto" in cmake
    assert "wire_conformance" in cmake
    assert "PYFMI_INTEROP_ENABLE_" not in cmake
    assert "adapters.cmake" not in cmake
    assert '"${PYFMI_INTEROP_RUNTIME_LIBRARY}"' in cmake
    assert "-Wl,--whole-archive" in cmake
    assert "-Wl,--no-whole-archive" in cmake
    assert "-Wl,-force_load" in cmake
    assert "/WHOLEARCHIVE:" in cmake


def test_invalid_ir_is_rejected(tmp_path):
    duplicate = ModelDefinition(
        name="bad_model",
        guid=deterministic_guid("bad_model"),
        step_size_s=0.01,
        signals=(
            Signal("same", 1, DataType.REAL, Direction.OUTPUT),
            Signal("same", 2, DataType.REAL, Direction.INPUT),
        ),
    )
    with pytest.raises(ValueError, match="duplicate signal names"):
        generate_model(duplicate, tmp_path / "duplicate")

    misaligned = ModelDefinition(
        name="bad_rate",
        guid=deterministic_guid("bad_rate"),
        step_size_s=0.01,
        signals=(Signal("x", 1, DataType.REAL, Direction.OUTPUT, rate_hz=30.0),),
    )
    with pytest.raises(ValueError, match="does not align"):
        generate_model(misaligned, tmp_path / "rate")


_CMAKE = shutil.which("cmake")


@pytest.mark.cpp
@pytest.mark.skipif(_CMAKE is None, reason="cmake is not available")
def test_generated_model_builds_with_native_runtime(tmp_path):
    repo_root = Path(__file__).resolve().parents[2]
    library = native.bundled_library_path()
    if not library.is_file():
        library = native.default_runtime_library_path(repo_root)
    if not library.is_file():
        pytest.skip("native runtime library has not been built")
    includes = native.runtime_include_dirs(repo_root)
    if not includes:
        pytest.skip("native runtime headers are not available")

    source = generate_model(make_model(), tmp_path / "gen")
    built = build_model(
        source,
        tmp_path / "build",
        runtime_library=library,
        runtime_include=includes[0],
    )

    assert built.is_file()

    cache = (tmp_path / "build" / "CMakeCache.txt").read_text(encoding="utf-8")
    assert "PYFMI_INTEROP_CMAKE_DIR:" in cache

    nm = shutil.which("nm")
    if sys.platform.startswith("linux") and nm is not None:
        exported = subprocess.run(
            [nm, "-D", "--defined-only", str(built)],
            capture_output=True,
            text=True,
            check=True,
        ).stdout
        for symbol in (
            "fmi2Instantiate",
            "fmi2DoStep",
            "fmi2GetReal",
            "fmi2SetReal",
            "pyfmi_interop_create_model",
        ):
            assert symbol in exported, symbol
