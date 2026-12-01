"""Build-path API for the realtime model, the adapter model, and the FMU.

The public surface is the build path: ``ModelSpec``/``BuildConfig`` in,
generated sources and a packaged FMU out. The runtime interface is the
generated FMU and its parameter interface (``transport``, ``local_address``,
``peer_address``); this package is not imported by a runtime endpoint. Python
remains the generator, the adapter emitter, the packager, and the CLI.

The package is independent of any source dialect: it takes IR JSON or a
``ModelSpec``. Source-format ingestion lives in a separate composition layer.
The old module paths remain as deprecated compatibility facades, and ``timing``
is imported lazily.
"""

from __future__ import annotations

import importlib
from typing import Any

from .builder import build_model
from .codegen import generate_model
from .core import BuildConfig, Compilation, ModelSpec, compile_model
from .ir import (
    DataType,
    Direction,
    ModelDefinition,
    ProjectionError,
    RateGroup,
    Signal,
    assign_value_references,
    deterministic_guid,
    encode_string,
    fingerprint,
    model_from_dict,
    model_to_dict,
    write_model_json,
)
from .packaging import package_fmu
from .roles import derive_role, resolve_role
from .schema import build_schema, schema_entries, write_schema

__version__ = "0.7.0"

_LAZY_MODULES = {
    "timing": ".timing",
}

__all__ = [
    "BuildConfig",
    "Compilation",
    "DataType",
    "Direction",
    "ModelDefinition",
    "ModelSpec",
    "ProjectionError",
    "RateGroup",
    "Signal",
    "__version__",
    "assign_value_references",
    "build_model",
    "build_schema",
    "compile_model",
    "derive_role",
    "deterministic_guid",
    "encode_string",
    "fingerprint",
    "generate_model",
    "model_from_dict",
    "model_to_dict",
    "package_fmu",
    "resolve_role",
    "schema_entries",
    "write_model_json",
    "write_schema",
]


def __getattr__(name: str) -> Any:
    module = _LAZY_MODULES.get(name)
    if module is not None:
        return importlib.import_module(module, __name__)
    raise AttributeError(f"module {__name__!r} has no attribute {name!r}")


def __dir__() -> list[str]:
    return sorted(set(__all__))
