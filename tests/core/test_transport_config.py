from __future__ import annotations

import json
import re
from zipfile import ZipFile

import pytest

from pyfmi_interop import wire
from pyfmi_interop.codegen import generate_model
from pyfmi_interop.ir import (
    DataType,
    Direction,
    ModelDefinition,
    Signal,
    deterministic_guid,
)
from pyfmi_interop.packaging import package_fmu

pytestmark = pytest.mark.component


def make_sender() -> ModelDefinition:
    signals = (
        Signal("command", 1, DataType.REAL, Direction.INPUT),
        Signal(
            "transport", 2, DataType.STRING, Direction.PARAMETER, capacity=16
        ),
        Signal(
            "local_address", 3, DataType.STRING, Direction.PARAMETER, capacity=64
        ),
        Signal(
            "peer_address", 4, DataType.STRING, Direction.PARAMETER, capacity=64
        ),
    )
    return ModelDefinition(
        name="sender_model",
        guid=deterministic_guid("sender_model"),
        step_size_s=0.01,
        role="sender",
        signals=signals,
    )


def test_generated_sources_never_read_the_environment(tmp_path):
    model = make_sender()
    model_dir = generate_model(model, tmp_path / "gen")

    sources = sorted(model_dir.rglob("*.cpp"))
    assert sources
    for source in sources:
        text = source.read_text(encoding="utf-8")
        assert "getenv" not in text, source.name
        assert "PYFMI_INTEROP_TRANSPORT" not in text, source.name


def test_packed_transport_descriptor_describes_the_parameter_contract(tmp_path):
    model = make_sender()
    model_dir = generate_model(model, tmp_path / "gen")
    library = tmp_path / "libsender_model.so"
    library.write_bytes(b"\x7fELF fake runtime")
    destination = package_fmu(
        model_dir, library, tmp_path / "sender.fmu", model=model
    )

    with ZipFile(destination) as archive:
        transport = json.loads(archive.read("resources/transport.json"))
        packed_model = json.loads(archive.read("resources/model.json"))

    assert transport["configuration"] == "parameter"
    assert transport["required"] == ["transport"]
    assert transport["optional"] == ["local_address", "peer_address"]
    assert transport["schemes"] == ["loopback", "udp", "tcp", "unix", "zmq"]
    assert "zmq" in transport["schemes"]
    assert transport["parameter_keys"] == [
        "transport",
        "local_address",
        "peer_address",
        "queue_depth",
        "deadline_s",
    ]
    assert transport["role"] == packed_model["role"] == "sender"
    assert transport["mode"] == packed_model["mode"] == "fan-out"
    assert re.fullmatch(r"[0-9a-f]{16}", transport["topic"])
    assert transport["topic"] == wire.model_id(model).hex()
    assert "env" not in transport
    assert "env_fallback" not in transport
    assert "default" not in transport

    examples = transport["uri_examples"]
    assert any(
        example.startswith("zmq://")
        and "role=sender" in example
        and "mode=fan-out" in example
        for example in examples
    )
    assert any(
        example.startswith("zmq://")
        and "peer=" in example
        and "role=receiver" in example
        and "mode=fan-out" in example
        for example in examples
    )
