"""Deprecated compatibility facade for :mod:`pyfmi_interop.core.wire`;
import from :mod:`pyfmi_interop.core` instead.
"""

from __future__ import annotations

from ..core.wire import *  # noqa: F401,F403
from ..core.wire import __all__  # noqa: F401
