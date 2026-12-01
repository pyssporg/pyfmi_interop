"""Deprecated compatibility facade for :mod:`pyfmi_interop.core.native`;
import from :mod:`pyfmi_interop.core` instead.
"""

from __future__ import annotations

from .core.native import *  # noqa: F401,F403
from .core.native import __all__  # noqa: F401
