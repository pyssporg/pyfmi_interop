"""Synthetic runtime parameters every generated FMU exposes.

``failure_strategy`` is deployment configuration, not part of the authored
interface: it is a parameter, stays off the wire and out of the model id, and is
resolved through the generated parameter lookup before initialization.
"""

from __future__ import annotations

from dataclasses import replace

from .ir import DataType, Direction, ModelDefinition, Signal

__all__ = [
    "FAILURE_STRATEGY_CAPACITY",
    "FAILURE_STRATEGY_DEFAULT",
    "FAILURE_STRATEGY_NAME",
    "add_runtime_parameters",
]

FAILURE_STRATEGY_NAME = "failure_strategy"
FAILURE_STRATEGY_DEFAULT = "best-effort"
FAILURE_STRATEGY_CAPACITY = 16


def _next_wire_field(model: ModelDefinition) -> int:
    return max((signal.value_reference for signal in model.signals), default=0) + 1


def add_runtime_parameters(model: ModelDefinition) -> ModelDefinition:
    """Append the built-in runtime parameters missing from ``model``.

    The helper is idempotent: a model that already declares
    ``failure_strategy`` keeps its single declaration.
    """

    if any(
        signal.name == FAILURE_STRATEGY_NAME for signal in model.signals
    ):
        return model

    signal = Signal(
        name=FAILURE_STRATEGY_NAME,
        value_reference=_next_wire_field(model),
        data_type=DataType.STRING,
        direction=Direction.PARAMETER,
        initial=FAILURE_STRATEGY_DEFAULT,
        capacity=FAILURE_STRATEGY_CAPACITY,
    )
    return replace(model, signals=model.signals + (signal,))
