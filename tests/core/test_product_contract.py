"""Focused contracts for the frozen product target."""

from __future__ import annotations

import json
import os
import struct
import subprocess
import sys
import xml.etree.ElementTree as ET
from dataclasses import replace
from pathlib import Path
from zipfile import ZipFile

import pytest

from pyfmi_interop import ir, wire
from pyfmi_interop.codegen import generate_model
from pyfmi_interop.core import BuildConfig
from pyfmi_interop.core.addons import addons_for
from pyfmi_interop.core.delivery import (
    DEFAULT_QUEUE,
    DEFAULT_QUEUE_CAPACITY,
)
from pyfmi_interop.core.runtime_parameters import add_runtime_parameters
from pyfmi_interop.ir import DataType, Direction, ModelDefinition, Signal, deterministic_guid
from pyfmi_interop.packaging import package_fmu, render_model_description
from pyfmi_interop.schema import render_proto, render_wire_json
from pyfmi_interop.serialization import packed

pytestmark = pytest.mark.unit


def _model(*signals: Signal, **overrides) -> ModelDefinition:
    values = {
        "name": "demo",
        "guid": deterministic_guid("demo"),
        "step_size_s": 0.01,
        "signals": tuple(signals),
    }
    values.update(overrides)
    return ModelDefinition(**values)


def _package(model: ModelDefinition, tmp_path, name: str = "demo.fmu"):
    model_dir = generate_model(model, tmp_path / f"gen-{name}")
    library = tmp_path / f"lib-{name}.so"
    library.write_bytes(b"\x7fELF fake runtime")
    return model_dir, package_fmu(model_dir, library, tmp_path / name)


# -- delivery configuration -------------------------------------------------


def test_delivery_defaults_and_validation():
    assert BuildConfig().queue == DEFAULT_QUEUE == "latest"
    assert BuildConfig().queue_capacity == DEFAULT_QUEUE_CAPACITY == 16
    assert BuildConfig().fill == "last-valid"
    assert BuildConfig(queue="fifo-drop-oldest").queue_capacity == 16
    assert BuildConfig(queue="fifo-error", queue_capacity=1).queue_capacity == 1
    assert BuildConfig(queue="latest", queue_capacity=0).queue_capacity == 0

    with pytest.raises(ValueError, match="unknown queue strategy"):
        BuildConfig(queue="nope")
    with pytest.raises(ValueError, match="unknown fill strategy"):
        BuildConfig(fill="nope")
    with pytest.raises(ValueError, match="queue_capacity must be >= 1"):
        BuildConfig(queue="fifo-drop-newest", queue_capacity=0)
    with pytest.raises(ValueError, match="queue_capacity must be >= 0"):
        BuildConfig(queue="latest", queue_capacity=-1)


def test_delivery_round_trips_and_legacy_defaults():
    model = _model(
        Signal("y", 1, DataType.REAL, Direction.OUTPUT),
        queue="fifo-drop-oldest",
        queue_capacity=4,
        fill="start",
    )
    payload = ir.model_to_dict(model)

    assert (payload["queue"], payload["queue_capacity"], payload["fill"]) == (
        "fifo-drop-oldest",
        4,
        "start",
    )
    restored = ir.model_from_dict(json.loads(json.dumps(payload)))
    assert (restored.queue, restored.queue_capacity, restored.fill) == (
        "fifo-drop-oldest",
        4,
        "start",
    )

    legacy = dict(payload)
    legacy.pop("queue")
    legacy.pop("queue_capacity")
    legacy.pop("fill")
    old = ir.model_from_dict(legacy)
    assert (old.queue, old.queue_capacity, old.fill) == (
        "latest",
        16,
        "last-valid",
    )


# -- FMI value reference versus wire field ---------------------------------


def test_assign_value_references_puts_parameters_after_wire_signals():
    assigned = ir.assign_value_references(
        (
            Signal("z", 90, DataType.REAL, Direction.PARAMETER),
            Signal("b", 91, DataType.REAL, Direction.OUTPUT),
            Signal("a", 92, DataType.REAL, Direction.INPUT),
        )
    )

    assert [signal.name for signal in assigned] == ["a", "b", "z"]
    assert [signal.value_reference for signal in assigned] == [1, 2, 3]


def test_fmi_value_references_are_declaration_order_and_parameters_count():
    model = _model(
        Signal("speed", 5, DataType.REAL, Direction.OUTPUT),
        Signal("gain", 2, DataType.REAL, Direction.PARAMETER),
        Signal("setpoint", 9, DataType.REAL, Direction.INPUT),
    )

    assert [signal.fmi_value_reference for signal in model.signals] == [0, 1, 2]
    assert [signal.value_reference for signal in model.signals] == [5, 2, 9]


def test_fmi_description_and_wire_descriptor_use_different_namespaces():
    model = _model(
        Signal("speed", 5, DataType.REAL, Direction.OUTPUT),
        Signal("gain", 2, DataType.REAL, Direction.PARAMETER),
    )

    description = ET.fromstring(render_model_description(model))
    references = {
        variable.attrib["name"]: variable.attrib["valueReference"]
        for variable in description.findall("./ModelVariables/ScalarVariable")
    }
    assert references == {
        "speed": "0",
        "gain": "1",
        "transport": "2",
        "local_address": "3",
        "peer_address": "4",
        "failure_strategy": "5",
    }

    payload = json.loads(render_wire_json(model))
    assert payload["signals"] == [
        {
            "capacity": 0,
            "data_type": "real",
            "direction": "output",
            "field": "speed",
            "id": 5,
            "name": "speed",
            "rate_hz": None,
            "unit": None,
            "wire": "in",
        }
    ]
    assert "Value speed = 5;" in render_proto(model)


def test_runtime_parameters_are_appended_only_when_missing():
    model = _model(
        Signal("port.transport", 1, DataType.STRING, Direction.PARAMETER, capacity=16),
        Signal("local_address", 2, DataType.STRING, Direction.PARAMETER, capacity=64),
    )
    description = ET.fromstring(render_model_description(model))
    names = [
        variable.attrib["name"]
        for variable in description.findall("./ModelVariables/ScalarVariable")
    ]

    assert names.count("port.transport") == 1
    assert "transport" not in names
    assert names.count("local_address") == 1
    assert names.count("peer_address") == 1
    assert names.count("failure_strategy") == 1


def test_declared_queue_depth_output_is_not_duplicated():
    model = _model(
        Signal("y", 1, DataType.REAL, Direction.OUTPUT),
        Signal(
            "queue_depth",
            2,
            DataType.INTEGER,
            Direction.OUTPUT,
            fmi_value_reference=9,
        ),
        queue="fifo-drop-oldest",
        role="receiver",
    )
    description = ET.fromstring(render_model_description(model))
    depths = [
        variable
        for variable in description.findall("./ModelVariables/ScalarVariable")
        if variable.attrib["name"] == "queue_depth"
    ]

    assert len(depths) == 1
    assert depths[0].attrib["valueReference"] == "9"
    assert depths[0].attrib["causality"] == "output"
    assert depths[0].attrib["initial"] == "calculated"


# -- v3 model id ------------------------------------------------------------


def _id(*signals: Signal) -> bytes:
    return wire.model_id(_model(*signals))


def test_v3_model_id_moves_on_rename_direction_reference_and_type():
    base = _id(
        Signal("alpha", 1, DataType.REAL, Direction.OUTPUT, fmi_value_reference=0),
        Signal("beta", 2, DataType.INTEGER, Direction.INPUT, fmi_value_reference=1),
    )
    renamed = _id(
        Signal("gamma", 1, DataType.REAL, Direction.OUTPUT, fmi_value_reference=0),
        Signal("beta", 2, DataType.INTEGER, Direction.INPUT, fmi_value_reference=1),
    )
    moved = _id(
        Signal("alpha", 1, DataType.REAL, Direction.INPUT, fmi_value_reference=0),
        Signal("beta", 2, DataType.INTEGER, Direction.INPUT, fmi_value_reference=1),
    )
    renumbered = _id(
        Signal("alpha", 1, DataType.REAL, Direction.OUTPUT, fmi_value_reference=1),
        Signal("beta", 2, DataType.INTEGER, Direction.INPUT, fmi_value_reference=0),
    )
    retyped = _id(
        Signal("alpha", 1, DataType.INTEGER, Direction.OUTPUT, fmi_value_reference=0),
        Signal("beta", 2, DataType.INTEGER, Direction.INPUT, fmi_value_reference=1),
    )

    assert len({base, renamed, moved, renumbered, retyped}) == 5


def test_parameters_do_not_enter_the_model_id_or_wire():
    base = _model(
        Signal("y", 1, DataType.REAL, Direction.OUTPUT, fmi_value_reference=0),
    )
    with_parameter = _model(
        Signal("y", 1, DataType.REAL, Direction.OUTPUT, fmi_value_reference=0),
        Signal("gain", 2, DataType.REAL, Direction.PARAMETER, fmi_value_reference=1),
    )

    assert wire.model_id(base) == wire.model_id(with_parameter)
    assert "gain" not in render_wire_json(with_parameter)
    assert "gain" not in render_proto(with_parameter)


# -- packed order -----------------------------------------------------------


def test_packed_uses_fmi_value_reference_order_not_wire_field_order():
    model = _model(
        Signal("z", 1, DataType.REAL, Direction.OUTPUT, fmi_value_reference=1),
        Signal("a", 2, DataType.REAL, Direction.OUTPUT, fmi_value_reference=0),
    )

    payload = packed.encode(model, {"z": 1.0, "a": 2.0})
    assert payload == struct.pack("<d", 2.0) + struct.pack("<d", 1.0)
    assert list(packed.decode(model, payload)) == ["a", "z"]

    wire_payload = json.loads(render_wire_json(model))
    assert [item["name"] for item in wire_payload["signals"]] == ["z", "a"]
    assert "Value z = 1;" in render_proto(model)
    assert "Value a = 2;" in render_proto(model)


def test_generated_packed_codec_follows_fmi_value_reference_order(tmp_path):
    model = _model(
        Signal("z", 1, DataType.REAL, Direction.OUTPUT, fmi_value_reference=1),
        Signal("a", 2, DataType.REAL, Direction.OUTPUT, fmi_value_reference=0),
    )
    target = generate_model(model, tmp_path / "gen", BuildConfig(serialization="packed"))
    source = (target / "model_wire.cpp").read_text(encoding="utf-8")

    assert source.index("m_vr0_a") < source.index("m_vr1_z")


# -- addons and failure strategy -------------------------------------------


def test_addon_value_reference_is_appended_or_reuses_declared_output():
    model = add_runtime_parameters(
        _model(
            Signal("y", 1, DataType.REAL, Direction.OUTPUT),
            queue="fifo-drop-oldest",
            role="receiver",
        )
    )
    addon = addons_for(model)[0]
    assert addon.value_reference == 5
    assert not addon.declared

    declared = _model(
        Signal("y", 1, DataType.REAL, Direction.OUTPUT),
        Signal(
            "queue_depth",
            2,
            DataType.INTEGER,
            Direction.OUTPUT,
            fmi_value_reference=7,
        ),
        queue="fifo-drop-oldest",
        role="receiver",
    )
    addon = addons_for(declared)[0]
    assert addon.value_reference == 7
    assert addon.declared


def test_queue_receiver_exposes_queue_depth_addon_only(tmp_path):
    receiver = _model(
        Signal("y", 1, DataType.REAL, Direction.OUTPUT),
        queue="fifo-drop-oldest",
        role="receiver",
    )
    _, destination = _package(receiver, tmp_path, "queue.fmu")

    with ZipFile(destination) as archive:
        root = ET.fromstring(archive.read("modelDescription.xml"))
        wire_doc = json.loads(archive.read("binaries/linux64/wire.json"))

    assert "queue_depth" not in json.dumps(wire_doc)
    assert wire_doc["model_id"] == wire.model_id(receiver).hex()
    variables = {
        variable.attrib["name"]: variable
        for variable in root.findall("./ModelVariables/ScalarVariable")
    }
    assert set(variables) == {
        "y",
        "transport",
        "local_address",
        "peer_address",
        "failure_strategy",
        "queue_depth",
    }
    depth = variables["queue_depth"]
    assert depth.attrib["valueReference"] == "5"
    assert depth.attrib["causality"] == "output"
    assert depth.attrib["variability"] == "discrete"
    assert depth.find("Integer") is not None
    indices = [
        item.attrib["index"]
        for item in root.findall("./ModelStructure/Outputs/Unknown")
    ]
    assert indices == ["1", "6"]  # y, then the addon after four parameters
    initial = [
        item.attrib["index"]
        for item in root.findall("./ModelStructure/InitialUnknowns/Unknown")
    ]
    assert initial == ["1", "6"]

    latest = replace(receiver, queue="latest")
    _, plain = _package(latest, tmp_path, "latest.fmu")
    with ZipFile(plain) as archive:
        root = ET.fromstring(archive.read("modelDescription.xml"))
    names = {
        variable.attrib["name"]
        for variable in root.findall("./ModelVariables/ScalarVariable")
    }
    assert "queue_depth" not in names


def test_failure_strategy_is_one_fixed_parameter_off_the_wire(tmp_path):
    model = _model(Signal("y", 1, DataType.REAL, Direction.OUTPUT))
    model_dir, destination = _package(model, tmp_path, "strategy.fmu")

    payload = json.loads((model_dir / "model.json").read_text(encoding="utf-8"))
    strategies = [
        item for item in payload["signals"] if item["name"] == "failure_strategy"
    ]
    assert len(strategies) == 1
    assert strategies[0]["direction"] == "parameter"

    with ZipFile(destination) as archive:
        root = ET.fromstring(archive.read("modelDescription.xml"))
        wire_json = archive.read("binaries/linux64/wire.json").decode("utf-8")

    variables = [
        variable
        for variable in root.findall("./ModelVariables/ScalarVariable")
        if variable.attrib["name"] == "failure_strategy"
    ]
    assert len(variables) == 1
    assert variables[0].attrib["causality"] == "parameter"
    assert variables[0].attrib["variability"] == "fixed"
    assert variables[0].find("String").attrib["start"] == "best-effort"
    assert "failure_strategy" not in wire_json
    assert wire.model_id(model) == wire.model_id(
        replace(
            model,
            signals=model.signals
            + (
                Signal(
                    "failure_strategy",
                    2,
                    DataType.STRING,
                    Direction.PARAMETER,
                    initial="best-effort",
                    capacity=16,
                ),
            ),
        )
    )


# -- channel role and generated policy -------------------------------------


def test_role_is_derived_from_causality_and_only_narrowed(tmp_path):
    cases = {
        "sender": (Signal("u", 1, DataType.REAL, Direction.INPUT),),
        "receiver": (Signal("y", 1, DataType.REAL, Direction.OUTPUT),),
        "adapter": (
            Signal("u", 1, DataType.REAL, Direction.INPUT),
            Signal("y", 2, DataType.REAL, Direction.OUTPUT),
        ),
        "none": (Signal("p", 1, DataType.REAL, Direction.PARAMETER),),
    }
    for role, signals in cases.items():
        name = f"role_{role}"
        model = ModelDefinition(
            name=name,
            guid=deterministic_guid(name),
            step_size_s=0.01,
            signals=signals,
        )
        target = generate_model(model, tmp_path / role)
        payload = json.loads((target / "model.json").read_text(encoding="utf-8"))
        assert payload["role"] == role
        assert "mode" not in payload

    adapter = ModelDefinition(
        name="role_narrow",
        guid=deterministic_guid("role_narrow"),
        step_size_s=0.01,
        signals=cases["adapter"],
    )
    narrowed = generate_model(
        adapter, tmp_path / "narrowed", BuildConfig(role="receiver")
    )
    assert (
        json.loads((narrowed / "model.json").read_text(encoding="utf-8"))["role"]
        == "receiver"
    )

    sender = ModelDefinition(
        name="role_widen",
        guid=deterministic_guid("role_widen"),
        step_size_s=0.01,
        signals=cases["sender"],
    )
    with pytest.raises(ValueError, match="widens"):
        generate_model(sender, tmp_path / "widened", BuildConfig(role="receiver"))


def test_adapter_role_is_sender_plus_receiver_and_mode_free(tmp_path):
    model = _model(
        Signal("u", 1, DataType.REAL, Direction.INPUT),
        Signal("y", 2, DataType.REAL, Direction.OUTPUT),
    )
    target = generate_model(model, tmp_path / "adapter", BuildConfig(role="adapter"))
    payload = json.loads((target / "model.json").read_text(encoding="utf-8"))
    header = (target / "model_runtime.hpp").read_text(encoding="utf-8")
    source = (target / "model_runtime.cpp").read_text(encoding="utf-8")

    assert payload["role"] == "adapter"
    assert "mode" not in payload
    assert "bool publish(pyfmi_interop::Sample& sample) const override;" in header
    assert "bool consume(const pyfmi_interop::Sample& sample) override;" in header
    assert "return pyfmi_interop::TransportRole::Adapter;" in source
    assert "ChannelMode" not in header + source


def test_generated_codec_emits_queue_fill_and_signal_descriptors(tmp_path):
    model = _model(
        Signal("y", 1, DataType.REAL, Direction.OUTPUT, initial=1.5),
        queue="fifo-drop-newest",
        queue_capacity=8,
        fill="start",
        role="receiver",
    )
    target = generate_model(model, tmp_path / "gen")
    source = (target / "model_runtime.cpp").read_text(encoding="utf-8")
    header = (target / "model_runtime.hpp").read_text(encoding="utf-8")

    assert "return pyfmi_interop::QueueStrategy::FifoDropNewest;" in source
    assert "return 8u;" in source
    assert "return pyfmi_interop::FillStrategy::Start;" in source
    assert "queue_strategy() const noexcept override;" in header
    assert "fill_strategy() const noexcept override;" in header
    assert "bool publish(pyfmi_interop::Sample& sample) const override;" in header
    assert "bool consume(const pyfmi_interop::Sample& sample) override;" in header
    # Descriptor: name, FMI VR, type, direction, period, capacity, wire field, start.
    assert (
        'pyfmi_interop::SignalDescriptor{"y", 0u, '
        "pyfmi_interop::DataType::Real, pyfmi_interop::Direction::Output, "
        "0.0, 0u, 1u, pyfmi_interop::Value::make_real(1.5)}"
    ) in source


def test_opaque_emits_only_wire_json_and_no_codec(tmp_path):
    target = generate_model(
        _model(), tmp_path / "opaque", BuildConfig(serialization="opaque")
    )
    names = {path.name for path in target.iterdir()}

    assert "wire.json" in names
    assert "model_wire.cpp" not in names
    assert "wire_conformance.cpp" not in names
    assert wire.PayloadFormat.OPAQUE == 0


def test_cross_process_packaging_is_byte_identical(tmp_path):
    spec = _model(
        Signal("y", 1, DataType.REAL, Direction.OUTPUT, initial=1.5),
        queue="fifo-drop-oldest",
        queue_capacity=3,
        fill="start",
        role="receiver",
    )
    model_json = tmp_path / "model.json"
    ir.write_model_json(spec, model_json)
    repo = Path(__file__).resolve().parents[2]
    env = dict(os.environ)
    env["PYTHONPATH"] = str(repo / "src")
    script = """
import sys
from pathlib import Path
from pyfmi_interop.core import BuildConfig
from pyfmi_interop.core.codegen import generate_model
from pyfmi_interop.core.ir import model_from_dict
from pyfmi_interop.core.packaging import package_fmu
import json

out = Path(sys.argv[1])
model = model_from_dict(json.loads(Path(sys.argv[2]).read_text(encoding="utf-8")))
sources = generate_model(model, out / "model", BuildConfig(serialization="protobuf"))
library = out / "lib.so"
library.write_bytes(b"fixed-binary")
package_fmu(sources, library, out / "model.fmu", model=model)
"""
    hashes = []
    for index in range(2):
        out = tmp_path / f"run-{index}"
        out.mkdir()
        subprocess.run(
            [sys.executable, "-c", script, str(out), str(model_json)],
            check=True,
            env=env,
            cwd=repo,
        )
        hashes.append((out / "model.fmu").read_bytes())
    assert hashes[0] == hashes[1]


def test_generation_and_packaging_are_byte_deterministic_with_delivery(tmp_path):
    model = _model(
        Signal("y", 1, DataType.REAL, Direction.OUTPUT),
        queue="fifo-error",
        queue_capacity=2,
        role="receiver",
    )
    first_dir = generate_model(model, tmp_path / "a")
    second_dir = generate_model(model, tmp_path / "b")
    for name in sorted(path.name for path in first_dir.iterdir() if path.is_file()):
        assert (first_dir / name).read_bytes() == (second_dir / name).read_bytes()

    library = tmp_path / "lib.so"
    library.write_bytes(b"fake")
    first = package_fmu(first_dir, library, tmp_path / "a.fmu")
    second = package_fmu(second_dir, library, tmp_path / "b.fmu")
    assert first.read_bytes() == second.read_bytes()
