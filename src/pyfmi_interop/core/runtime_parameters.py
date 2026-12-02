"""Synthetic runtime parameters every generated FMU exposes.

``transport``, ``local_address``, ``peer_address`` and ``failure_strategy`` are
deployment configuration, not part of the authored interface: they are
parameters, stay off the wire and out of the model id, and are resolved through
the generated parameter lookup before initialization.

If an interface already declares one under its own port, that declaration is
kept; otherwise the missing parameter is appended after the interface signals.
"""

from __future__ import annotations

from dataclasses import dataclass, replace

from .ir import DataType, Direction, ModelDefinition, Signal

__all__ = [
    "FAILURE_STRATEGY_CAPACITY",
    "FAILURE_STRATEGY_DEFAULT",
    "FAILURE_STRATEGY_NAME",
    "RUNTIME_PARAMETERS",
    "RuntimeParameter",
    "add_runtime_parameters",
]

FAILURE_STRATEGY_NAME = "failure_strategy"
FAILURE_STRATEGY_DEFAULT = "best-effort"
FAILURE_STRATEGY_CAPACITY = 16


@dataclass(frozen=True)
class RuntimeParameter:
    """One parameter the runtime reads from the generated FMU interface."""

    name: str
    initial: str
    capacity: int


#: Declaration order for parameters appended by this module.
RUNTIME_PARAMETERS = (
    RuntimeParameter("transport", "", 64),
    RuntimeParameter("local_address", "", 256),
    RuntimeParameter("peer_address", "", 256),
    RuntimeParameter(FAILURE_STRATEGY_NAME, FAILURE_STRATEGY_DEFAULT, FAILURE_STRATEGY_CAPACITY),
)


def _short_name(name: str) -> str:
    return name.rsplit(".", 1)[-1].lower()


def _next_wire_field(model: ModelDefinition) -> int:
    return max((signal.value_reference for signal in model.signals), default=0) + 1


def _next_fmi_value_reference(model: ModelDefinition) -> int:
    references = [
        signal.fmi_value_reference
        for signal in model.signals
        if signal.fmi_value_reference is not None
    ]
    return max(references, default=-1) + 1


def add_runtime_parameters(model: ModelDefinition) -> ModelDefinition:
    """Append the built-in runtime parameters missing from ``model``.

    The helper is idempotent: a model that already declares one of these names,
    including under a port, keeps its single declaration.  Appended parameters
    receive the next free FMI value reference, so they land after the declared
    interface in XML order.
    """

    declared = {
        _short_name(signal.name)
        for signal in model.signals
        if signal.direction is Direction.PARAMETER
    }
    for signal in model.signals:
        short = _short_name(signal.name)
        if short in {parameter.name for parameter in RUNTIME_PARAMETERS} and (
            signal.direction is not Direction.PARAMETER
        ):
            raise ValueError(
                f"{signal.name!r} collides with a built-in runtime parameter"
            )

    missing = [parameter for parameter in RUNTIME_PARAMETERS if parameter.name not in declared]
    if not missing:
        return model

    wire = _next_wire_field(model)
    fmi = _next_fmi_value_reference(model)
    signals = list(model.signals)
    for parameter in missing:
        signals.append(
            Signal(
                name=parameter.name,
                value_reference=wire,
                data_type=DataType.STRING,
                direction=Direction.PARAMETER,
                initial=parameter.initial,
                capacity=parameter.capacity,
                fmi_value_reference=fmi,
            )
        )
        wire += 1
        fmi += 1
    return replace(model, signals=tuple(signals))
