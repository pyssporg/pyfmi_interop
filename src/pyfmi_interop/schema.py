"""Deprecated compatibility facade for :mod:`pyfmi_interop.core.schema`;
import from :mod:`pyfmi_interop.core` instead.
"""

from __future__ import annotations

from .core.schema import *  # noqa: F401,F403
from .core.schema import __all__  # noqa: F401
