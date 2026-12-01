"""Deprecated compatibility facade for :mod:`pyfmi_interop.core.timing`;
import from :mod:`pyfmi_interop.core` instead.
"""

from __future__ import annotations

from .core.timing import *  # noqa: F401,F403
from .core.timing import __all__  # noqa: F401
