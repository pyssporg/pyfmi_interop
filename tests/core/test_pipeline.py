"""One specification in, generated sources, a native library and an FMU out."""

from __future__ import annotations

import json
import shutil
from zipfile import ZipFile

import pytest

from pyfmi_interop import BuildConfig, ModelSpec, compile_model
from pyfmi_interop.ir import DataType, Direction, Signal

_CMAKE = shutil.which("cmake")


def _spec() -> ModelSpec:
    return ModelSpec(
        name="pipeline_demo",
        step_size_s=0.001,
        signals=(
            Signal("speed", 1, DataType.REAL, Direction.OUTPUT, rate_hz=1000.0),
        ),
    )


@pytest.mark.cpp
@pytest.mark.skipif(_CMAKE is None, reason="cmake is not available")
def test_compile_model_yields_sources_library_and_fmu(tmp_path):
    compiled = compile_model(_spec(), tmp_path / "model")

    assert compiled.sources.is_dir()
    assert (compiled.sources / "model.json").is_file()
    assert compiled.library.is_file()
    assert compiled.fmu.is_file()
    with ZipFile(compiled.fmu) as archive:
        assert "modelDescription.xml" in archive.namelist()


def _adapter_spec() -> ModelSpec:
    return ModelSpec(
        name="pipeline_adapter",
        step_size_s=0.001,
        signals=(
            Signal("command", 1, DataType.REAL, Direction.INPUT),
            Signal("feedback", 2, DataType.REAL, Direction.OUTPUT),
        ),
    )


@pytest.mark.cpp
@pytest.mark.skipif(_CMAKE is None, reason="cmake is not available")
def test_compile_model_adapter_is_sender_plus_receiver_and_mode_free(tmp_path):
    compiled = compile_model(
        _adapter_spec(), tmp_path / "adapter", config=BuildConfig(role="adapter")
    )

    payload = json.loads((compiled.sources / "model.json").read_text(encoding="utf-8"))
    header = (compiled.sources / "model_runtime.hpp").read_text(encoding="utf-8")
    source = (compiled.sources / "model_runtime.cpp").read_text(encoding="utf-8")

    assert payload["role"] == "adapter"
    assert "mode" not in payload
    assert "bool publish(pyfmi_interop::Sample& sample) const override;" in header
    assert "bool consume(const pyfmi_interop::Sample& sample) override;" in header
    assert "return pyfmi_interop::TransportRole::Adapter;" in source
    assert "ChannelMode" not in header + source

    with ZipFile(compiled.fmu) as archive:
        runtime = json.loads(archive.read("resources/runtime.json"))
        transport = json.loads(archive.read("resources/transport.json"))
        model = json.loads(archive.read("resources/model.json"))
    assert model["role"] == "adapter"
    assert "mode" not in runtime
    assert "mode" not in transport
    assert all("mode=" not in example for example in transport["uri_examples"])
    assert all("owner=" not in example for example in transport["uri_examples"])

