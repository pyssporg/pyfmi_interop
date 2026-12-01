"""Off-wire addon FMI outputs with stable high value references.

An addon carries diagnostics for one generated artifact.  It is never a wire
field, never enters ``wire.json``, the payload, or the model id.  Value
references come from the reserved static base and are appended in this order;
never derive one from declaration order and never reuse one.
"""

from __future__ import annotations

from dataclasses import dataclass

from .delivery import DEFAULT_QUEUE
from .ir import DataType, ModelDefinition
from .roles import derive_role

__all__ = [
    "ADDON_BASE",
    "ADDON_OUTPUTS",
    "AddonOutput",
    "NEXT_ADDON_VALUE_REFERENCE",
    "QUEUE_DEPTH",
    "addons_for",
]

#: Reserved base for addon value references.  It clears the FMI and protobuf
#: field-number ranges with room to grow in append-only order.
ADDON_BASE = 0x40000000


@dataclass(frozen=True)
class AddonOutput:
    """One generated FMI output that carries a diagnostic, not an interface value."""

    name: str
    value_reference: int
    data_type: DataType
    variability: str


#: ``queue_depth``: frames pending after the step on a queue receiver/adapter.
QUEUE_DEPTH = AddonOutput(
    name="queue_depth",
    value_reference=ADDON_BASE,
    data_type=DataType.INTEGER,
    variability="discrete",
)

#: The append-only addon order.  New addons go after the existing ones.
ADDON_OUTPUTS = (QUEUE_DEPTH,)

#: The next addon value reference this artifact family may claim.
NEXT_ADDON_VALUE_REFERENCE = ADDON_BASE + len(ADDON_OUTPUTS)

for _addon in ADDON_OUTPUTS:
    if _addon.value_reference < ADDON_BASE:
        raise ValueError(f"addon {_addon.name!r} is below the reserved base")
if len({_addon.value_reference for _addon in ADDON_OUTPUTS}) != len(ADDON_OUTPUTS):
    raise ValueError("addon value references must be unique")


def addons_for(model: ModelDefinition) -> tuple[AddonOutput, ...]:
    """Return the addon outputs this artifact exposes, in stable order.

    ``queue_depth`` belongs only to a queue receiver or adapter: a ``latest``
    receiver keeps no pending frames and a sender never queues.
    """

    role = model.role or derive_role(model)
    if model.queue != DEFAULT_QUEUE and role in ("receiver", "adapter"):
        return ADDON_OUTPUTS
    return ()
