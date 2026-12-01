"""Channel matrix: a sender FMU and a receiver FMU built from one interface.

The artifacts are generated from one ``ModelSpec`` and differ only in
``BuildConfig.role`` and ``BuildConfig.mode``.  Each artifact runs in its own
process through the FMI 2.0 CoSimulation C ABI and they exchange frames over
ZeroMQ, which is the deployment shape: the simulation hosts one FMU and the
visualisation hosts the other.  One process per artifact also avoids the global
protobuf descriptor pool colliding on two builds of the same interface.
"""

from __future__ import annotations

import json
import os
import subprocess
import time
import zipfile
from pathlib import Path

import pytest
from conftest import REPO_ROOT, compile_runner, free_tcp_port, skip_reason

from pyfmi_interop.core import BuildConfig, DataType, Direction, ModelSpec, Signal
from pyfmi_interop.core.builder import build_model
from pyfmi_interop.core.codegen import generate_model
from pyfmi_interop.core.packaging import package_fmu

_REASON = skip_reason()
pytestmark = [
    pytest.mark.cpp,
    pytest.mark.system,
    pytest.mark.skipif(_REASON is not None, reason=_REASON or "native runtime missing"),
]

_MODES = ("single", "fan-out", "fan-in")
_TRANSFER = 42.0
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

_RUNNER = r"""
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "fmi2Functions.h"

namespace {

void log_message(fmi2ComponentEnvironment, fmi2String, fmi2Status, fmi2String,
                 fmi2String message, ...) {
    if (message != nullptr) {
        std::fprintf(stderr, "fmu: %s\n", message);
    }
}

void* allocate(std::size_t, std::size_t) { return nullptr; }
void free_memory(void*) {}
void step_finished(fmi2ComponentEnvironment, fmi2Status) {}

}  // namespace

// argv: guid resources vr_transport vr_bind vr_peer vr_command vr_status
//       transport bind peer command receive steps
int main(int argc, char** argv) {
    if (argc < 14) {
        return 2;
    }
    const char* guid = argv[1];
    const char* resources = argv[2];
    const fmi2ValueReference vr_transport =
        static_cast<fmi2ValueReference>(std::strtoul(argv[3], nullptr, 10));
    const fmi2ValueReference vr_bind =
        static_cast<fmi2ValueReference>(std::strtoul(argv[4], nullptr, 10));
    const fmi2ValueReference vr_peer =
        static_cast<fmi2ValueReference>(std::strtoul(argv[5], nullptr, 10));
    const fmi2ValueReference vr_command =
        static_cast<fmi2ValueReference>(std::strtoul(argv[6], nullptr, 10));
    const fmi2ValueReference vr_status =
        static_cast<fmi2ValueReference>(std::strtoul(argv[7], nullptr, 10));
    const char* transport = argv[8];
    const char* bind = argv[9];
    const char* peer = argv[10];
    const double command = std::strtod(argv[11], nullptr);
    const bool receive = std::strcmp(argv[12], "1") == 0;
    const int steps = std::atoi(argv[13]);

    fmi2CallbackFunctions callbacks{log_message, allocate, free_memory,
                                    step_finished, nullptr};
    fmi2Component component = fmi2Instantiate(
        "matrix", fmi2CoSimulation, guid, resources, &callbacks, fmi2False,
        fmi2True);
    if (component == nullptr) {
        return 3;
    }
    if (fmi2SetupExperiment(component, fmi2False, 0.0, 0.0, fmi2False, 0.0) !=
        fmi2OK) {
        return 4;
    }
    if (fmi2EnterInitializationMode(component) != fmi2OK) {
        return 4;
    }
    auto set_string = [&](fmi2ValueReference reference, const char* value) {
        return fmi2SetString(component, &reference, 1, &value);
    };
    if (set_string(vr_transport, transport) != fmi2OK ||
        set_string(vr_bind, bind) != fmi2OK ||
        set_string(vr_peer, peer) != fmi2OK) {
        return 5;
    }
    if (fmi2ExitInitializationMode(component) != fmi2OK) {
        return 6;
    }
    if (!receive && fmi2SetReal(component, &vr_command, 1, &command) != fmi2OK) {
        return 7;
    }

    double time = 0.0;
    double status = 0.0;
    for (int step = 0; step < steps; ++step) {
        if (fmi2DoStep(component, time, 0.01, fmi2True) != fmi2OK) {
            return 8;
        }
        time += 0.01;
        if (receive) {
            if (fmi2GetReal(component, &vr_status, 1, &status) != fmi2OK) {
                return 9;
            }
            if (status == command) {
                std::printf("RECEIVED %.17g\n", status);
                std::fflush(stdout);
                fmi2Terminate(component);
                fmi2FreeInstance(component);
                return 0;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    fmi2Terminate(component);
    fmi2FreeInstance(component);
    if (receive) {
        std::printf("TIMEOUT %.17g\n", status);
        std::fflush(stdout);
        return 1;
    }
    return 0;
}
"""


def _spec() -> ModelSpec:
    return ModelSpec(
        name="channel_matrix",
        step_size_s=0.01,
        signals=(
            Signal("command", 1, DataType.REAL, Direction.INPUT),
            Signal("status", 2, DataType.REAL, Direction.OUTPUT, initial=0.0),
            Signal("transport", 3, DataType.STRING, Direction.PARAMETER, capacity=64),
            Signal("local_address", 4, DataType.STRING, Direction.PARAMETER, capacity=64),
            Signal("peer_address", 5, DataType.STRING, Direction.PARAMETER, capacity=64),
        ),
    )


def _build(root: Path, role: str, mode: str) -> tuple[Path, Path, dict]:
    spec = _spec()
    config = BuildConfig(serialization="protobuf", role=role, mode=mode)
    sources = Path(generate_model(spec, root / role, config))
    metadata = json.loads((sources / "model.json").read_text(encoding="utf-8"))
    value_reference = {
        signal["name"]: signal["fmi_value_reference"]
        for signal in metadata["signals"]
    }
    if role == "sender":
        # model_impl.hpp is the write-if-absent hook and the only place model
        # behaviour belongs: it copies the input onto the published output.
        hook = _HOOK.replace(
            "__STATUS__", f"m_vr{value_reference['status']}_status"
        ).replace("__COMMAND__", f"m_vr{value_reference['command']}_command")
        (sources / "model_impl.hpp").write_text(hook, encoding="utf-8")
    library = Path(
        build_model(
            sources,
            root / f"{role}-build",
            runtime_library=_RUNTIME_LIBRARY,
            transport_library=_TRANSPORT_LIBRARY,
        )
    )
    fmu = Path(package_fmu(sources, library, root / f"{role}.fmu"))
    assert zipfile.is_zipfile(fmu)
    with zipfile.ZipFile(fmu) as archive:
        binaries = [
            name
            for name in archive.namelist()
            if name.startswith("binaries/") and name.endswith((".so", ".dylib", ".dll"))
        ]
    assert len(binaries) == 1
    return sources, library, metadata


def _parameters(
    mode: str, role: str, port: int, *, reversed_ownership: bool = False
) -> dict[str, str]:
    endpoint = f"127.0.0.1:{port}"
    binds = (mode in ("single", "fan-out") and role == "sender") or (
        mode == "fan-in" and role == "receiver"
    )
    if reversed_ownership:
        binds = not binds
    return {
        "transport": "zmq",
        "local_address": endpoint if binds else "",
        "peer_address": "" if binds else endpoint,
    }


def _command(
    binary: Path,
    sources: Path,
    metadata: dict,
    parameters: dict[str, str],
    *,
    receive: bool,
    steps: int,
) -> list[str]:
    fmi_value_reference = {
        signal["name"]: signal["fmi_value_reference"]
        for signal in metadata["signals"]
    }
    return [
        str(binary),
        str(metadata["guid"]),
        str(sources) + os.sep,
        str(fmi_value_reference["transport"]),
        str(fmi_value_reference["local_address"]),
        str(fmi_value_reference["peer_address"]),
        str(fmi_value_reference["command"]),
        str(fmi_value_reference["status"]),
        parameters["transport"],
        parameters["local_address"],
        parameters["peer_address"],
        repr(_TRANSFER),
        "1" if receive else "0",
        str(steps),
    ]


@pytest.mark.parametrize("mode", _MODES)
def test_sender_and_receiver_artifacts_interoperate(tmp_path: Path, mode: str) -> None:
    _assert_interoperate(tmp_path, mode, reversed_ownership=False)


@pytest.mark.parametrize("mode", ("fan-out", "fan-in"))
def test_reversed_endpoint_ownership_interoperate(
    tmp_path: Path, mode: str
) -> None:
    _assert_interoperate(tmp_path, mode, reversed_ownership=True)


def _assert_interoperate(
    tmp_path: Path, mode: str, *, reversed_ownership: bool
) -> None:
    label = f"{mode} reversed" if reversed_ownership else mode
    port = free_tcp_port()
    sender_sources, sender_library, sender_meta = _build(tmp_path, "sender", mode)
    receiver_sources, receiver_library, receiver_meta = _build(tmp_path, "receiver", mode)
    assert sender_meta["mode"] == mode
    assert receiver_meta["mode"] == mode

    sender_binary = compile_runner(
        tmp_path, sender_library, _RUNNER, stem="sender-runner"
    )
    receiver_binary = compile_runner(
        tmp_path, receiver_library, _RUNNER, stem="receiver-runner"
    )

    receiver = subprocess.Popen(
        _command(
            receiver_binary,
            receiver_sources,
            receiver_meta,
            _parameters(
                mode,
                "receiver",
                port,
                reversed_ownership=reversed_ownership,
            ),
            receive=True,
            steps=1500,
        ),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    try:
        time.sleep(0.4)
        sender = subprocess.Popen(
            _command(
                sender_binary,
                sender_sources,
                sender_meta,
                _parameters(
                    mode,
                    "sender",
                    port,
                    reversed_ownership=reversed_ownership,
                ),
                receive=False,
                steps=500,
            ),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        sender_out, sender_err = sender.communicate(timeout=30)
        receiver_out, receiver_err = receiver.communicate(timeout=30)
    finally:
        for process in (receiver, locals().get("sender")):
            if process is not None and process.poll() is None:
                process.kill()
                process.wait()

    assert sender.returncode == 0, f"{label}: sender failed: {sender_err}{sender_out}"
    assert receiver.returncode == 0, (
        f"{label}: receiver failed: {receiver_err}{receiver_out}"
    )
    assert receiver_out.startswith("RECEIVED"), receiver_out
