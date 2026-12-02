"""Build the sender/receiver/adapter FMUs shared by the e2e suites."""

from __future__ import annotations

import json
import zipfile
from dataclasses import dataclass
from pathlib import Path

from conftest import REPO_ROOT

from pyfmi_interop.core import BuildConfig, DataType, Direction, ModelSpec, Signal
from pyfmi_interop.core.builder import build_model
from pyfmi_interop.core.codegen import generate_model
from pyfmi_interop.core.delivery import DEFAULT_QUEUE
from pyfmi_interop.core.packaging import package_fmu

CHANNEL_TRANSFER = 42.0
_RUNTIME_LIBRARY = REPO_ROOT / "build" / "runtime" / "libpyfmi_interop_runtime.a"
_TRANSPORT_LIBRARY = REPO_ROOT / "build" / "runtime" / "libpyfmi_interop_transport.a"

_HOOK = """#pragma once

#include "model_runtime.hpp"

inline void user_step(GeneratedModelRuntime& model, double time, double dt) {
    (void)time;
    (void)dt;
    model.__STATUS__ = model.__COMMAND__;
}
"""


@dataclass(frozen=True)
class BuiltFmu:
    """One generated model source tree, binary, and packaged archive."""

    role: str
    serialization: str
    sources: Path
    library: Path
    metadata: dict
    path: Path

    def value_reference(self, name: str) -> int:
        return next(
            signal["fmi_value_reference"]
            for signal in self.metadata["signals"]
            if signal["name"] == name
        )


def channel_spec() -> ModelSpec:
    """The one interface every channel-matrix role is narrowed from."""

    return ModelSpec(
        name="channel_matrix",
        step_size_s=0.01,
        signals=(
            Signal("command", 1, DataType.REAL, Direction.INPUT),
            Signal("status", 2, DataType.REAL, Direction.OUTPUT, initial=0.0),
        ),
    )


def build_channel_fmu(
    root: Path,
    role: str,
    *,
    serialization: str = "protobuf",
    queue: str = DEFAULT_QUEUE,
) -> BuiltFmu:
    """Generate, build, and package one role of the channel interface."""

    stem = f"{role}-{serialization}"
    if queue != DEFAULT_QUEUE:
        stem += f"-{queue}"
    sources = Path(
        generate_model(
            channel_spec(),
            root / stem,
            BuildConfig(serialization=serialization, role=role, queue=queue),
        )
    )
    metadata = json.loads((sources / "model.json").read_text(encoding="utf-8"))
    references = {
        signal["name"]: signal["fmi_value_reference"]
        for signal in metadata["signals"]
    }
    if role in ("sender", "adapter"):
        # model_impl.hpp is the write-if-absent hook and the only place model
        # behaviour belongs: it copies the input onto the published output.
        hook = _HOOK.replace(
            "__STATUS__", f"m_vr{references['status']}_status"
        ).replace("__COMMAND__", f"m_vr{references['command']}_command")
        (sources / "model_impl.hpp").write_text(hook, encoding="utf-8")
    library = Path(
        build_model(
            sources,
            root / f"{stem}-build",
            runtime_library=_RUNTIME_LIBRARY,
            transport_library=_TRANSPORT_LIBRARY,
        )
    )
    fmu = Path(package_fmu(sources, library, root / f"{stem}.fmu"))
    assert zipfile.is_zipfile(fmu)
    with zipfile.ZipFile(fmu) as archive:
        binaries = [
            name
            for name in archive.namelist()
            if name.startswith("binaries/") and name.endswith((".so", ".dylib", ".dll"))
        ]
    assert len(binaries) == 1
    return BuiltFmu(
        role=role,
        serialization=serialization,
        sources=sources,
        library=library,
        metadata=metadata,
        path=fmu,
    )


def channel_parameters(
    endpoint: str,
    *,
    bind: bool,
    transport: str = "zmq",
) -> dict[str, str]:
    return {
        "transport": transport,
        "local_address": endpoint if bind else "",
        "peer_address": "" if bind else endpoint,
    }
