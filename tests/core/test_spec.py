"""The public specification contract: identity, projection, validation."""

from __future__ import annotations

import pytest

from pyfmi_interop import BuildConfig, ModelSpec, generate_model
from pyfmi_interop.ir import DataType, Direction, Signal, deterministic_guid


def _spec(**overrides) -> ModelSpec:
    fields = {
        "name": "demo",
        "signals": (
            Signal("speed", 1, DataType.REAL, Direction.OUTPUT, rate_hz=1000.0),
        ),
        "step_size_s": 0.001,
        "realtime": True,
    }
    fields.update(overrides)
    return ModelSpec(**fields)  # type: ignore[arg-type]


def test_guid_defaults_to_the_deterministic_name_derivative():
    assert _spec().guid == deterministic_guid("demo")


def test_to_model_carries_role_serialization_and_delivery_from_the_config():
    config = BuildConfig(
        serialization="packed",
        role="receiver",
        queue="fifo-drop-oldest",
        queue_capacity=4,
        fill="start",
    )

    model = _spec().to_model(config)

    assert model.role == "receiver"
    assert model.serialization == "packed"
    assert model.queue == "fifo-drop-oldest"
    assert model.queue_capacity == 4
    assert model.fill == "start"
    assert model.guid == deterministic_guid("demo")
    assert model.name == "demo"
    assert model.step_size_s == 0.001


def test_build_config_has_delivery_defaults_and_no_channel_mode():
    config = BuildConfig()

    assert config.serialization == "protobuf"
    assert config.role is None
    assert config.queue == "latest"
    assert config.queue_capacity == 16
    assert config.fill == "last-valid"
    assert not hasattr(config, "mode")
    assert not hasattr(config, "prefix")
    assert not hasattr(_spec().to_model(), "mode")


def test_build_config_rejects_unknown_delivery_values():
    with pytest.raises(ValueError, match="unknown queue strategy"):
        BuildConfig(queue="broadcast")
    with pytest.raises(ValueError, match="unknown fill strategy"):
        BuildConfig(fill="broadcast")
    with pytest.raises(ValueError, match="queue_capacity must be >= 1"):
        BuildConfig(queue="fifo-error", queue_capacity=0)


def test_empty_name_is_rejected_by_validation():
    with pytest.raises(ValueError, match="model name must not be empty"):
        _spec(name="").validate()


def test_realtime_model_without_a_step_is_rejected():
    with pytest.raises(ValueError, match="realtime models require step_size_s"):
        _spec(step_size_s=None).validate()


def test_non_realtime_model_needs_no_step():
    spec = _spec(step_size_s=None, realtime=False)

    model = spec.to_model()

    assert model.step_size_s is None
    assert model.realtime is False


def test_spec_and_its_projection_generate_byte_identical_trees(tmp_path):
    config = BuildConfig(serialization="packed", role="receiver")
    spec = _spec()

    from_spec = generate_model(spec, tmp_path / "spec", config)
    from_model = generate_model(spec.to_model(config), tmp_path / "model")

    names = sorted(path.name for path in from_spec.iterdir() if path.is_file())
    assert names
    for name in names:
        assert (from_spec / name).read_bytes() == (from_model / name).read_bytes(), name
