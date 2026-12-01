"""Build-time channel mode.

The channel plane owns direction, bind ownership, and topic.  Its mode is a
build choice, not a runtime selector: ``single`` is one-to-one, ``fan-out`` is
the default one-to-many distribution, and ``fan-in`` converges several senders
on one receiver.
"""

from __future__ import annotations

__all__ = ["DEFAULT_MODE", "MODES", "validate_mode"]

#: Every legal channel mode, in a stable order for CLI choices.
MODES = ("single", "fan-out", "fan-in")

#: The mode a specification without an explicit choice receives.
DEFAULT_MODE = "fan-out"


def validate_mode(value: str) -> str:
    """Return ``value`` when it is a legal mode, else raise :class:`ValueError`."""

    if value not in MODES:
        raise ValueError(
            f"unknown channel mode {value!r}; expected one of {', '.join(MODES)}"
        )
    return value
