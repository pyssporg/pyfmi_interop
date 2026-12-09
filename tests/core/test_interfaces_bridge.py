"""Contracts for the interop projection onto the pyfmi_interfaces Reduction."""

from __future__ import annotations

import re

import pytest
from pyfmi_interfaces import generate_c_headers
from pyfmi_interfaces.core import sanitize_identifier

from pyfmi_interop.core.interfaces_bridge import (
    instance_member,
    reduction_for_model,
)
from pyfmi_interop.ir import (
    DataType,
    Direction,
    ModelDefinition,
    Signal,
    deterministic_guid,
)

pytestmark = pytest.mark.unit


def _model(*signals: Signal, **overrides) -> ModelDefinition:
    values = {
        "name": "bridge_model",
        "guid": deterministic_guid("bridge_model"),
        "step_size_s": 0.01,
        "signals": tuple(signals),
    }
    values.update(overrides)
    return ModelDefinition(**values)


def _mixed_model() -> ModelDefinition:
    return _model(
        Signal("speed", 1, DataType.REAL, Direction.OUTPUT, unit="m/s", initial=1.5),
        Signal("mode", 2, DataType.INTEGER, Direction.INPUT, initial=3),
        Signal("enabled", 3, DataType.BOOLEAN, Direction.OUTPUT, initial=True),
        Signal("label", 4, DataType.STRING, Direction.OUTPUT, capacity=16, initial="hi"),
        Signal("gain", 5, DataType.REAL, Direction.PARAMETER, initial=2.5),
        Signal("count", 6, DataType.INTEGER, Direction.PARAMETER, initial=7),
        queue="fifo-drop-oldest",
        queue_capacity=4,
        role="receiver",
    )


def _valid_members(component) -> set[str]:
    members = {field.name for field in component.parameters}
    for port in component.ports:
        members.update(f"{port.name}.{field.name}" for field in port.fields)
    return members


def test_projection_covers_every_variable_member():
    component = reduction_for_model(_mixed_model()).component

    parameter_names = {field.name for field in component.parameters}
    port_fields = {
        f"{port.name}.{field.name}"
        for port in component.ports
        for field in port.fields
    }

    assert parameter_names
    assert port_fields
    for variable in component.variables:
        if variable.member in parameter_names:
            continue
        assert variable.member in port_fields, f"dangling member {variable.member!r}"


def test_generated_headers_store_every_variable_member(tmp_path):
    reduction = reduction_for_model(_mixed_model())
    component = reduction.component

    paths = generate_c_headers(reduction, tmp_path)
    text = "\n".join(path.read_text(encoding="utf-8") for path in paths)
    component_header = text
    common_header = "\n".join(
        path.read_text(encoding="utf-8")
        for path in paths
        if path.name.endswith("_InterfaceCommon.h")
    )

    for field in component.parameters:
        assert re.search(rf"\b{re.escape(field.name)}\b", component_header)
    for variable in component.variables:
        entry = f"_VR_{sanitize_identifier(variable.c_name)}"
        assert entry in component_header

    for port in component.ports:
        assert f"typedef struct bridge_model_{port.definition} {{" in common_header
        for field in port.fields:
            assert re.search(rf"\b{re.escape(field.name)}\b", common_header)
        assert (
            f"bridge_model_{port.definition} {port.name} = {{}};"
            in component_header
        )
    assert "io." not in common_header
    assert "io." not in component_header

    valid = _valid_members(component)
    mapped = set(
        re.findall(r"&instance->([A-Za-z_][A-Za-z0-9_.\[\]]*)", component_header)
    )
    assert mapped
    assert mapped <= valid
    for variable in component.variables:
        assert f"&instance->{variable.member}" in component_header


def _dotted_model() -> ModelDefinition:
    return _model(
        Signal("command.demand", 1, DataType.REAL, Direction.INPUT, initial=1.0),
        Signal("status.actual", 2, DataType.REAL, Direction.OUTPUT, initial=2.0),
        Signal("flag", 3, DataType.BOOLEAN, Direction.INPUT, initial=True),
    )


def test_dotted_names_split_into_real_port_structs(tmp_path):
    model = _dotted_model()
    reduction = reduction_for_model(model)
    component = reduction.component

    ports = {port.name: port for port in component.ports}
    assert set(ports) == {"command", "status", "flag"}
    assert [field.name for field in ports["command"].fields] == ["demand"]
    assert [field.name for field in ports["status"].fields] == ["actual"]
    assert [field.name for field in ports["flag"].fields] == ["value"]

    by_name = {variable.name: variable for variable in component.variables}
    assert by_name["command.demand"].member == "command.demand"
    assert by_name["status.actual"].member == "status.actual"
    assert by_name["flag"].member == "flag.value"
    assert instance_member(model.signal("command.demand")) == "command.demand"
    assert instance_member(model.signal("flag")) == "flag.value"

    paths = generate_c_headers(reduction, tmp_path)
    common_header = "\n".join(
        path.read_text(encoding="utf-8")
        for path in paths
        if path.name.endswith("_InterfaceCommon.h")
    )
    component_header = "\n".join(
        path.read_text(encoding="utf-8")
        for path in paths
        if not path.name.endswith("_InterfaceCommon.h")
    )

    assert "typedef struct bridge_model_command {" in common_header
    assert "double demand;" in common_header
    assert "double actual;" in common_header
    assert "bridge_model_flag flag = {};" in component_header
    assert "instance->command.demand" in component_header
    assert "instance->status.actual" in component_header
    assert "instance->flag.value" in component_header
    assert "io." not in common_header
    assert "io." not in component_header


def test_duplicate_member_collision_raises_value_error():
    model = _model(
        Signal("dup", 1, DataType.REAL, Direction.INPUT),
        Signal("dup", 2, DataType.REAL, Direction.OUTPUT),
    )

    with pytest.raises(ValueError, match="duplicate C member"):
        reduction_for_model(model)
