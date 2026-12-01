"""Build-time delivery policy: receiver queue and gap fill.

The queue strategy applies only to a receiver or an adapter: a sender always
offers at most one frame per step.  Fill applies to every interface and never
becomes a wire field.  The names are stable build values; the generated codec
maps them onto the runtime's ``QueueStrategy`` and ``FillStrategy`` enums.
"""

from __future__ import annotations

__all__ = [
    "DEFAULT_FILL",
    "DEFAULT_QUEUE",
    "DEFAULT_QUEUE_CAPACITY",
    "FILL_STRATEGIES",
    "QUEUE_STRATEGIES",
    "fill_strategy_enum",
    "queue_strategy_enum",
    "validate_fill",
    "validate_queue",
    "validate_queue_capacity",
]

#: Every legal queue strategy, in a stable order for CLI choices.
QUEUE_STRATEGIES = (
    "latest",
    "fifo-drop-oldest",
    "fifo-drop-newest",
    "fifo-error",
)

#: Every legal fill strategy, in a stable order for CLI choices.
FILL_STRATEGIES = ("last-valid", "null", "start", "error")

#: The receiver path a specification without an explicit choice receives.
DEFAULT_QUEUE = "latest"

#: The default bound for a FIFO queue.
DEFAULT_QUEUE_CAPACITY = 16

#: The gap behavior a specification without an explicit choice receives.
DEFAULT_FILL = "last-valid"

_QUEUE_ENUMS = {
    "latest": "Latest",
    "fifo-drop-oldest": "FifoDropOldest",
    "fifo-drop-newest": "FifoDropNewest",
    "fifo-error": "FifoError",
}

_FILL_ENUMS = {
    "last-valid": "LastValid",
    "null": "Null",
    "start": "Start",
    "error": "Error",
}


def validate_queue(value: str) -> str:
    """Return ``value`` when it is a legal queue strategy, else raise."""

    if value not in QUEUE_STRATEGIES:
        raise ValueError(
            f"unknown queue strategy {value!r}; expected one of "
            f"{', '.join(QUEUE_STRATEGIES)}"
        )
    return value


def validate_fill(value: str) -> str:
    """Return ``value`` when it is a legal fill strategy, else raise."""

    if value not in FILL_STRATEGIES:
        raise ValueError(
            f"unknown fill strategy {value!r}; expected one of "
            f"{', '.join(FILL_STRATEGIES)}"
        )
    return value


def validate_queue_capacity(queue: str, capacity: int) -> int:
    """Validate the FIFO bound; ``latest`` needs no queue but keeps the field."""

    validate_queue(queue)
    if isinstance(capacity, bool) or not isinstance(capacity, int):
        raise ValueError("queue_capacity must be an integer")
    if capacity < 0:
        raise ValueError("queue_capacity must be >= 0")
    if queue != DEFAULT_QUEUE and capacity < 1:
        raise ValueError(
            f"queue_capacity must be >= 1 for queue strategy {queue!r}"
        )
    return capacity


def queue_strategy_enum(value: str) -> str:
    """Return the ``QueueStrategy`` member name for ``value``."""

    return _QUEUE_ENUMS[validate_queue(value)]


def fill_strategy_enum(value: str) -> str:
    """Return the ``FillStrategy`` member name for ``value``."""

    return _FILL_ENUMS[validate_fill(value)]
