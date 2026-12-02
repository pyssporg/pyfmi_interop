"""Off-wire addon FMI outputs.

An addon carries diagnostics for one generated artifact.  It is never a wire
field, never enters ``wire.json``, the payload, or the model id.  When the
interface does not already declare the output, the addon is appended after the
runtime parameters and receives the next free FMI value reference.
"""

from __future__ import annotations

from dataclasses import dataclass, replace

from .delivery import DEFAULT_QUEUE
from .ir import FMI_VALUE_REFERENCE_MAX, DataType, Direction, ModelDefinition
from .roles import derive_role

__all__ = [
    "ADDON_OUTPUTS",
    "AddonOutput",
    "QUEUE_DEPTH",
    "addons_for",
]


@dataclass(frozen=True)
class AddonOutput:
    """One generated FMI output that carries a diagnostic, not an interface value."""

    name: str
    data_type: DataType
    variability: str
    value_reference: int | None = None
    declared: bool = False


#: ``queue_depth``: frames pending after the step on a queue receiver/adapter.
QUEUE_DEPTH = AddonOutput(
    name="queue_depth",
    data_type=DataType.INTEGER,
    variability="discrete",
)

#: The append-only addon order.  New addons go after the existing ones.
ADDON_OUTPUTS = (QUEUE_DEPTH,)


def addons_for(model: ModelDefinition) -> tuple[AddonOutput, ...]:
    """Return the addon outputs this artifact exposes, in stable order.

    ``queue_depth`` belongs only to a queue receiver or adapter: a ``latest``
    receiver keeps no pending frames and a sender never queues.  A declared
    output of the same name is reused instead of appended.
    """

    role = model.role or derive_role(model)
    if model.queue == DEFAULT_QUEUE or role not in ("receiver", "adapter"):
        return ()

    declared = {signal.name: signal for signal in model.signals}
    next_reference = max(
        (
            signal.fmi_value_reference
            for signal in model.signals
            if signal.fmi_value_reference is not None
        ),
        default=-1,
    ) + 1
    addons: list[AddonOutput] = []
    for spec in ADDON_OUTPUTS:
        signal = declared.get(spec.name)
        if signal is not None:
            if (
                signal.direction is not Direction.OUTPUT
                or signal.data_type is not spec.data_type
            ):
                raise ValueError(
                    f"interface signal {spec.name!r} must be an "
                    f"{spec.data_type.value} output"
                )
            addons.append(
                replace(
                    spec,
                    value_reference=signal.fmi_value_reference,
                    declared=True,
                )
            )
            continue
        if next_reference > FMI_VALUE_REFERENCE_MAX:
            raise ValueError("FMI value-reference space is exhausted")
        addons.append(replace(spec, value_reference=next_reference))
        next_reference += 1
    return tuple(addons)
