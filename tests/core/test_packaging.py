from __future__ import annotations

import json
import re
import sys
import xml.etree.ElementTree as ET
from dataclasses import replace
from zipfile import ZipFile

import pytest

from pyfmi_interop import native, wire
from pyfmi_interop.codegen import generate_model
from pyfmi_interop.core import BuildConfig
from pyfmi_interop.ir import (
    DataType,
    Direction,
    ModelDefinition,
    ProjectionError,
    RateGroup,
    Signal,
    deterministic_guid,
)
from pyfmi_interop.packaging import (
    package_fmu,
    platform_binary_dir,
    platform_library_extension,
)
from pyfmi_interop.schema import render_proto, render_wire_json


def make_model() -> ModelDefinition:
    signals = (
        Signal("speed", 1, DataType.REAL, Direction.OUTPUT, unit="m/s", initial=1.5),
        Signal("setpoint", 5, DataType.REAL, Direction.INPUT, rate_hz=50.0),
        Signal("label", 2, DataType.STRING, Direction.OUTPUT, capacity=16, initial="hi"),
        Signal("enable", 3, DataType.BOOLEAN, Direction.PARAMETER, initial=True),
        Signal("mode", 4, DataType.INTEGER, Direction.PARAMETER, initial=2),
    )
    return ModelDefinition(
        name="demo_model",
        guid=deterministic_guid("demo_model"),
        step_size_s=0.01,
        signals=signals,
        rate_groups=(RateGroup("fast", 0.02, 0.01, ("setpoint",)),),
        description="packaging fixture",
    )


def package_fixture(tmp_path, name: str = "demo.fmu"):
    model_dir = generate_model(make_model(), tmp_path / "gen")
    library = tmp_path / "libdemo_model.so"
    library.write_bytes(b"\x7fELF fake runtime")
    destination = package_fmu(model_dir, library, tmp_path / name)
    return model_dir, destination


def test_archive_layout_is_sorted_and_self_describing(tmp_path):
    _, destination = package_fixture(tmp_path)

    with ZipFile(destination) as archive:
        names = archive.namelist()

    assert names == sorted(names)
    expected_binary = (
        f"binaries/{platform_binary_dir()}/demo_model{platform_library_extension()}"
    )
    assert set(names) == {
        "modelDescription.xml",
        "resources/model.json",
        "resources/runtime.json",
        "resources/transport.json",
        expected_binary,
        f"binaries/{platform_binary_dir()}/demo_model.proto",
        f"binaries/{platform_binary_dir()}/wire.json",
    }
    assert expected_binary.startswith("binaries/")
    assert expected_binary.endswith(platform_library_extension())


def test_schema_bundle_lands_next_to_the_binary(tmp_path):
    model = make_model()
    model_dir, destination = package_fixture(tmp_path)
    platform = platform_binary_dir()

    with ZipFile(destination) as archive:
        proto = archive.read(f"binaries/{platform}/demo_model.proto").decode("utf-8")
        descriptor = archive.read(f"binaries/{platform}/wire.json").decode("utf-8")

    assert proto == render_proto(model.with_value_references())
    assert descriptor == render_wire_json(model.with_value_references())
    assert (model_dir / "model.json").is_file()


def test_non_projectable_signal_fails_packaging_without_writing_a_fmu(tmp_path):
    model = ModelDefinition(
        name="bad_model",
        guid=deterministic_guid("bad_model"),
        step_size_s=0.01,
        signals=(Signal("bad\x00name", 1, DataType.REAL, Direction.OUTPUT),),
    )
    model_dir = tmp_path / "gen"
    model_dir.mkdir()
    library = tmp_path / "libbad_model.so"
    library.write_bytes(b"fake")
    destination = tmp_path / "bad.fmu"

    with pytest.raises(ProjectionError):
        package_fmu(model_dir, library, destination, model=model)
    assert not destination.exists()


def test_packaging_is_byte_deterministic(tmp_path):
    _, first = package_fixture(tmp_path, "first.fmu")
    _, second = package_fixture(tmp_path, "second.fmu")

    assert first.read_bytes() == second.read_bytes()


def test_model_description_is_valid_fmi2(tmp_path):
    _, destination = package_fixture(tmp_path)

    with ZipFile(destination) as archive:
        document = archive.read("modelDescription.xml")

    root = ET.fromstring(document)
    assert root.tag == "fmiModelDescription"
    assert root.attrib["fmiVersion"] == "2.0"
    assert root.attrib["modelName"] == "demo_model"
    assert root.attrib["guid"] == deterministic_guid("demo_model")
    assert len(root.findall("CoSimulation")) == 1

    variables = {
        variable.attrib["name"]: variable
        for variable in root.findall("./ModelVariables/ScalarVariable")
    }
    assert set(variables) == {
        "speed",
        "setpoint",
        "label",
        "enable",
        "mode",
        "transport",
        "local_address",
        "peer_address",
        "failure_strategy",
    }
    assert variables["speed"].attrib["causality"] == "output"
    assert variables["speed"].attrib["variability"] == "continuous"
    assert variables["speed"].attrib["valueReference"] == "0"
    assert variables["speed"].attrib["initial"] == "exact"
    assert variables["speed"].find("Real").attrib == {"unit": "m/s", "start": "1.5"}
    assert variables["setpoint"].attrib["causality"] == "input"
    assert variables["setpoint"].attrib["initial"] == "exact"
    assert variables["setpoint"].find("Real").attrib == {"start": "0.0"}
    assert variables["label"].attrib["initial"] == "exact"
    assert variables["label"].find("String").attrib["start"] == "hi"
    assert variables["enable"].attrib["causality"] == "parameter"
    assert variables["enable"].attrib["variability"] == "fixed"
    assert variables["enable"].find("Boolean").attrib["start"] == "true"
    assert variables["mode"].attrib["causality"] == "parameter"
    assert variables["mode"].attrib["variability"] == "fixed"
    assert variables["mode"].find("Integer").attrib["start"] == "2"
    assert variables["failure_strategy"].attrib["causality"] == "parameter"
    assert variables["failure_strategy"].attrib["variability"] == "fixed"
    assert variables["failure_strategy"].find("String").attrib["start"] == "best-effort"

    experiment = root.find("DefaultExperiment")
    assert experiment is not None
    assert experiment.attrib["stepSize"] == "0.01"

    outputs = root.findall("./ModelStructure/Outputs/Unknown")
    assert [item.attrib["index"] for item in outputs] == ["1", "3"]
    assert root.find("./ModelStructure/InitialUnknowns") is None


def test_adapter_description_has_no_default_experiment(tmp_path):
    adapter = replace(make_model(), realtime=False, step_size_s=None)
    model_dir = generate_model(adapter, tmp_path / "adapter")
    library = tmp_path / "libdemo_model.so"
    library.write_bytes(b"\x7fELF fake adapter")
    destination = package_fmu(
        model_dir, library, tmp_path / "adapter.fmu", model=adapter
    )

    with ZipFile(destination) as archive:
        root = ET.fromstring(archive.read("modelDescription.xml"))

    assert root.find("DefaultExperiment") is None


def test_packaged_parameter_block_is_fixed_and_carries_authored_starts(tmp_path):
    _, destination = package_fixture(tmp_path)

    with ZipFile(destination) as archive:
        root = ET.fromstring(archive.read("modelDescription.xml"))

    variables = {
        variable.attrib["name"]: variable
        for variable in root.findall("./ModelVariables/ScalarVariable")
        if variable.attrib["causality"] == "parameter"
    }
    assert set(variables) == {
        "enable",
        "mode",
        "transport",
        "local_address",
        "peer_address",
        "failure_strategy",
    }
    for variable in variables.values():
        assert variable.attrib["variability"] == "fixed"
    assert variables["enable"].find("Boolean").attrib["start"] == "true"
    assert variables["mode"].find("Integer").attrib["start"] == "2"
    assert variables["failure_strategy"].find("String").attrib["start"] == "best-effort"


def test_runtime_and_model_resources(tmp_path):
    _, destination = package_fixture(tmp_path)

    with ZipFile(destination) as archive:
        runtime = json.loads(archive.read("resources/runtime.json"))
        model = json.loads(archive.read("resources/model.json"))

    assert runtime["modelIdentifier"] == "demo_model"
    assert runtime["platform"] == platform_binary_dir()
    assert runtime["binary"].endswith(f"demo_model{platform_library_extension()}")
    assert runtime["serialization"] == "protobuf"
    assert runtime["format_id"] == 1
    assert runtime["role"] == "adapter"
    assert "mode" not in runtime
    assert "adapters" not in runtime
    assert model["name"] == "demo_model"
    assert model["role"] == "adapter"
    assert "mode" not in model


def test_transport_json_documents_the_parameter_contract(tmp_path):
    model = make_model()
    model_dir = generate_model(model, tmp_path / "gen")
    library = tmp_path / "libdemo_model.so"
    library.write_bytes(b"\x7fELF fake runtime")
    destination = package_fmu(model_dir, library, tmp_path / "demo.fmu", model=model)

    with ZipFile(destination) as archive:
        transport = json.loads(archive.read("resources/transport.json"))
        packed_model = json.loads(archive.read("resources/model.json"))

    assert set(transport) == {
        "configuration",
        "required",
        "optional",
        "schemes",
        "parameter_keys",
        "role",
        "topic",
        "uri_examples",
    }
    assert transport["configuration"] == "parameter"
    assert transport["required"] == ["transport"]
    assert transport["optional"] == ["local_address", "peer_address"]
    assert transport["schemes"] == ["loopback", "udp", "tcp", "unix", "zmq"]
    assert "zmq" in transport["schemes"]
    assert transport["parameter_keys"] == [
        "transport",
        "local_address",
        "peer_address",
        "failure_strategy",
    ]
    assert transport["role"] == packed_model["role"]
    assert "mode" not in transport
    assert re.fullmatch(r"[0-9a-f]{16}", transport["topic"])
    assert transport["topic"] == wire.model_id(model).hex()
    assert "env" not in transport
    assert "env_fallback" not in transport
    assert "default" not in transport
    assert transport["uri_examples"]


def test_transport_examples_show_endpoint_ownership_not_a_mode(tmp_path):
    model = make_model()
    model_dir = generate_model(model, tmp_path / "gen")
    library = tmp_path / "libdemo_model.so"
    library.write_bytes(b"\x7fELF fake runtime")
    destination = package_fmu(model_dir, library, tmp_path / "demo.fmu", model=model)

    with ZipFile(destination) as archive:
        transport = json.loads(archive.read("resources/transport.json"))

    topic = transport["topic"]
    examples = transport["uri_examples"]
    assert examples[:5] == [
        "loopback",
        "udp://239.0.0.1:5000",
        "tcp://127.0.0.1:5001",
        "unix:///tmp/model.sock",
        "unix://@model-name",
    ]
    zmq_examples = examples[5:]
    assert zmq_examples == [
        f"zmq://127.0.0.1:5555?role=sender&topic={topic}",
        f"zmq://0.0.0.0:0?peer=127.0.0.1:5555&role=receiver&topic={topic}",
        f"zmq://127.0.0.1:5555?role=receiver&topic={topic}",
        f"zmq://0.0.0.0:0?peer=127.0.0.1:5555&role=sender&topic={topic}",
        f"zmq://127.0.0.1:5556?peer=127.0.0.1:5555&role=adapter&topic={topic}",
    ]
    # The sender without a peer binds; the receiver with a peer connects.
    assert "peer=" not in zmq_examples[0]
    assert "peer=" in zmq_examples[1]
    # The receiver without a peer binds; the sender with a peer connects.
    assert "peer=" not in zmq_examples[2]
    assert "peer=" in zmq_examples[3]
    # The adapter binds its local endpoint and connects its peer endpoint.
    assert "peer=" in zmq_examples[4]
    assert "127.0.0.1:5556?" in zmq_examples[4]
    for example in examples:
        assert "mode=" not in example
        assert "owner=" not in example


def test_packed_fmu_ships_only_its_own_schema(tmp_path):
    model = replace(make_model(), serialization="packed", role="adapter")
    model_dir = generate_model(
        model, tmp_path / "gen-packed", BuildConfig(serialization="packed")
    )
    library = tmp_path / "libdemo_model_packed.so"
    library.write_bytes(b"fake")
    destination = package_fmu(
        model_dir, library, tmp_path / "packed.fmu", model=model
    )

    with ZipFile(destination) as archive:
        names = archive.namelist()
        runtime = json.loads(archive.read("resources/runtime.json"))

    platform = platform_binary_dir()
    assert f"binaries/{platform}/wire.json" in names
    assert f"binaries/{platform}/demo_model.proto" not in names
    assert runtime["serialization"] == "packed"
    assert runtime["format_id"] == 2


def test_missing_library_is_rejected(tmp_path):
    model_dir = generate_model(make_model(), tmp_path / "gen")

    with pytest.raises(FileNotFoundError, match="shared library"):
        package_fmu(model_dir, tmp_path / "missing.so", tmp_path / "demo.fmu")


def test_missing_model_json_is_rejected(tmp_path):
    model_dir = tmp_path / "empty"
    model_dir.mkdir()
    library = tmp_path / "libdemo_model.so"
    library.write_bytes(b"fake")

    with pytest.raises(FileNotFoundError, match="model.json"):
        package_fmu(model_dir, library, tmp_path / "demo.fmu")


def test_native_cmake_module_prefers_source_tree(tmp_path):
    source = tmp_path / "repo"
    (source / "cmake").mkdir(parents=True)
    (source / "cmake" / "wire.cmake").write_text("# bundled wire\n", encoding="utf-8")

    assert native.cmake_module_dir(source) == source / "cmake"


def test_bundled_cmake_dir_lives_under_the_runtime_package():
    bundled = native.bundled_cmake_dir()

    assert bundled.name == "cmake"
    assert bundled.parent.name == "_runtime"


_SUPPORTED = sys.platform.startswith("linux") or sys.platform in {"darwin", "win32"}


@pytest.mark.skipif(not _SUPPORTED, reason="unsupported platform")
def test_platform_directory_matches_host():
    assert platform_binary_dir() in {"linux64", "darwin64", "win64"}
    assert platform_library_extension() in {".so", ".dylib", ".dll"}
