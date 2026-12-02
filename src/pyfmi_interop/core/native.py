"""Locations of the bundled native runtime and of a source-tree build.

The wheel ships a prebuilt static runtime plus its public headers.  A source
checkout builds them with CMake into ``build/runtime``.  Both lookup orders are
centralised here so ``setup.py``, the generator and the tests agree.
"""

from __future__ import annotations

import sys
from pathlib import Path

__all__ = [
    "RUNTIME_LIBRARY_NAME",
    "TRANSPORT_LIBRARY_NAME",
    "bundled_cmake_dir",
    "bundled_include_dir",
    "bundled_library_path",
    "bundled_transport_library_path",
    "cmake_module_dir",
    "default_runtime_library_path",
    "default_transport_library_path",
    "fmi2_include_dir",
    "runtime_include_dirs",
    "runtime_library_name",
    "runtime_search_paths",
    "transport_include_dirs",
    "transport_library_name",
    "transport_search_paths",
]

RUNTIME_LIBRARY_NAME = "pyfmi_interop_runtime"
TRANSPORT_LIBRARY_NAME = "pyfmi_interop_transport"


def runtime_library_name() -> str:
    if sys.platform == "win32":
        return f"{RUNTIME_LIBRARY_NAME}.lib"
    return f"lib{RUNTIME_LIBRARY_NAME}.a"


def transport_library_name() -> str:
    if sys.platform == "win32":
        return f"{TRANSPORT_LIBRARY_NAME}.lib"
    return f"lib{TRANSPORT_LIBRARY_NAME}.a"


def fmi2_include_dir() -> Path:
    """Return the directory holding the FMI 2.0 headers.

    The headers come from the installed :mod:`pyfmi_interfaces` package, which
    owns them; this repository does not vendor a second copy.  The import is
    deferred to call time because ``setup.py`` imports this module during PEP
    517 metadata generation, where build isolation must not require the
    dependency.
    """

    try:
        import pyfmi_interfaces
    except ImportError as exc:  # pragma: no cover - depends on the environment
        raise RuntimeError(
            "the FMI 2.0 headers are provided by pyfmi-interfaces, which is not "
            "installed; install pyfmi-interfaces or point "
            "PYFMI_INTEROP_FMI2_INCLUDE_DIR at the headers"
        ) from exc

    try:
        headers = pyfmi_interfaces.fmi2_headers()
        first = next(iter(headers))
    except Exception as exc:  # noqa: BLE001 - surface any provider failure
        raise RuntimeError(
            "pyfmi-interfaces could not provide the FMI 2.0 headers; install "
            "pyfmi-interfaces from an unpacked (non-zipped) distribution"
        ) from exc

    return Path(first).parent


def bundled_include_dir() -> Path:
    return Path(__file__).resolve().parent.parent / "_runtime" / "include"


def bundled_library_path() -> Path:
    return Path(__file__).resolve().parent.parent / "_runtime" / runtime_library_name()


def bundled_transport_library_path() -> Path:
    return Path(__file__).resolve().parent.parent / "_runtime" / transport_library_name()


def bundled_cmake_dir() -> Path:
    """CMake modules bundled into the wheel (``wire.cmake`` lives here)."""

    return Path(__file__).resolve().parent.parent / "_runtime" / "cmake"


def cmake_module_dir(repo_root: Path | None = None) -> Path:
    """Return the directory holding the shared CMake modules.

    A source checkout is preferred over the wheel copy so development builds
    use the current CMake logic.
    """

    source_candidates: list[Path] = []
    if repo_root is not None:
        source_candidates.append(Path(repo_root) / "cmake")
    bundled = bundled_cmake_dir()
    source_candidates.append(bundled)

    for candidate in source_candidates:
        if (candidate / "wire.cmake").is_file():
            return candidate

    searched = ", ".join(str(path) for path in source_candidates)
    raise FileNotFoundError(
        f"cmake modules not found (searched: {searched})"
    )


def default_runtime_library_path(repo_root: Path) -> Path:
    """Static library produced by the top-level CMake build."""

    return Path(repo_root) / "build" / "runtime" / runtime_library_name()


def runtime_search_paths(repo_root: Path | None = None) -> list[Path]:
    """Return candidate library paths in precedence order."""

    candidates = [bundled_library_path()]
    if repo_root is not None:
        candidates.append(default_runtime_library_path(Path(repo_root)))
    return candidates


def runtime_include_dirs(repo_root: Path | None = None) -> list[Path]:
    """Return include directories that expose ``pyfmi_interop/runtime/*``."""

    candidates: list[Path] = []
    bundled = bundled_include_dir()
    if bundled.is_dir():
        candidates.append(bundled)
    if repo_root is not None:
        source_include = Path(repo_root) / "src" / "runtime" / "include"
        if source_include.is_dir():
            candidates.append(source_include)
    return candidates


def default_transport_library_path(repo_root: Path) -> Path:
    """Static transport library produced by the top-level CMake build.

    The build writes every archive into ``build/runtime`` (the top-level
    ``CMAKE_ARCHIVE_OUTPUT_DIRECTORY``), while ``build/transport`` is kept as
    the conventional location for a build that overrides it.
    """

    return Path(repo_root) / "build" / "transport" / transport_library_name()


def transport_search_paths(repo_root: Path | None = None) -> list[Path]:
    """Return candidate transport library paths in precedence order."""

    candidates = [bundled_transport_library_path()]
    if repo_root is not None:
        candidates.append(default_transport_library_path(Path(repo_root)))
        candidates.append(
            Path(repo_root) / "build" / "runtime" / transport_library_name()
        )
    return candidates


def transport_include_dirs(repo_root: Path | None = None) -> list[Path]:
    """Return include directories that expose ``pyfmi_interop/transport/*``."""

    candidates: list[Path] = []
    bundled = bundled_include_dir()
    if (bundled / "pyfmi_interop" / "transport").is_dir():
        candidates.append(bundled)
    if repo_root is not None:
        source_include = Path(repo_root) / "src" / "transport" / "include"
        if source_include.is_dir():
            candidates.append(source_include)
    return candidates
