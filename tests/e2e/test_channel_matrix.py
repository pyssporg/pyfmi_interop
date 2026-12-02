"""Channel matrix: sender, receiver, and adapter FMUs built from one interface.

The artifacts are generated from one ``ModelSpec`` and differ only in
``BuildConfig.role``.  Each artifact runs in its own process through the FMI 2.0
CoSimulation C ABI and they exchange frames over ZeroMQ.  Endpoint ownership is
a deployment choice, not a build mode: a one-way role either binds or connects,
and an adapter binds its publisher and connects its subscriber.  One process per
artifact also avoids the global protobuf descriptor pool colliding on two builds
of the same interface.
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
        ),
    )


def _build(root: Path, role: str) -> tuple[Path, Path, dict]:
    spec = _spec()
    config = BuildConfig(serialization="protobuf", role=role)
    sources = Path(generate_model(spec, root / role, config))
    metadata = json.loads((sources / "model.json").read_text(encoding="utf-8"))
    value_reference = {
        signal["name"]: signal["fmi_value_reference"]
        for signal in metadata["signals"]
    }
    if role in ("sender", "adapter"):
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


def _parameters(endpoint: str, *, bind: bool) -> dict[str, str]:
    return {
        "transport": "zmq",
        "local_address": endpoint if bind else "",
        "peer_address": "" if bind else endpoint,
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


def _communicate(processes: list[subprocess.Popen]) -> list[tuple[str, str, int]]:
    results: list[tuple[str, str, int]] = []
    for process in processes:
        try:
            out, err = process.communicate(timeout=30)
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
        results.append((out, err, process.returncode))
    return results


@pytest.mark.parametrize(
    "sender_binds", (True, False), ids=("sender-binds", "receiver-binds")
)
def test_sender_and_receiver_interoperate(
    tmp_path: Path, sender_binds: bool
) -> None:
    label = "sender binds" if sender_binds else "receiver binds"
    endpoint = f"127.0.0.1:{free_tcp_port()}"

    sender_sources, sender_library, sender_meta = _build(tmp_path, "sender")
    receiver_sources, receiver_library, receiver_meta = _build(tmp_path, "receiver")
    assert sender_meta["role"] == "sender"
    assert receiver_meta["role"] == "receiver"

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
            _parameters(endpoint, bind=not sender_binds),
            receive=True,
            steps=1500,
        ),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    time.sleep(0.4)
    sender = subprocess.Popen(
        _command(
            sender_binary,
            sender_sources,
            sender_meta,
            _parameters(endpoint, bind=sender_binds),
            receive=False,
            steps=500,
        ),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    sender_out, sender_err, sender_code = _communicate([sender])[0]
    receiver_out, receiver_err, receiver_code = _communicate([receiver])[0]

    assert sender_code == 0, f"{label}: sender failed: {sender_err}{sender_out}"
    assert receiver_code == 0, (
        f"{label}: receiver failed: {receiver_err}{receiver_out}"
    )
    assert receiver_out.startswith("RECEIVED"), receiver_out


def test_sender_adapter_receiver_interoperate(tmp_path: Path) -> None:
    sender_endpoint = f"127.0.0.1:{free_tcp_port()}"
    adapter_endpoint = f"127.0.0.1:{free_tcp_port()}"

    sender_sources, sender_library, sender_meta = _build(tmp_path, "sender")
    adapter_sources, adapter_library, adapter_meta = _build(tmp_path, "adapter")
    receiver_sources, receiver_library, receiver_meta = _build(tmp_path, "receiver")
    assert sender_meta["role"] == "sender"
    assert adapter_meta["role"] == "adapter"
    assert receiver_meta["role"] == "receiver"

    def runner(library: Path, stem: str) -> Path:
        return compile_runner(tmp_path, library, _RUNNER, stem=stem)

    sender_binary = runner(sender_library, "sender-runner")
    adapter_binary = runner(adapter_library, "adapter-runner")
    receiver_binary = runner(receiver_library, "receiver-runner")

    receiver = subprocess.Popen(
        _command(
            receiver_binary,
            receiver_sources,
            receiver_meta,
            _parameters(adapter_endpoint, bind=False),
            receive=True,
            steps=2000,
        ),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    time.sleep(0.3)
    adapter = subprocess.Popen(
        _command(
            adapter_binary,
            adapter_sources,
            adapter_meta,
            {
                "transport": "zmq",
                "local_address": adapter_endpoint,
                "peer_address": sender_endpoint,
            },
            receive=True,
            steps=2000,
        ),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    time.sleep(0.3)
    sender = subprocess.Popen(
        _command(
            sender_binary,
            sender_sources,
            sender_meta,
            _parameters(sender_endpoint, bind=True),
            receive=False,
            steps=500,
        ),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    sender_out, sender_err, sender_code = _communicate([sender])[0]
    adapter_out, adapter_err, adapter_code = _communicate([adapter])[0]
    receiver_out, receiver_err, receiver_code = _communicate([receiver])[0]

    assert sender_code == 0, f"sender failed: {sender_err}{sender_out}"
    assert adapter_code == 0, f"adapter failed: {adapter_err}{adapter_out}"
    assert adapter_out.startswith("RECEIVED"), adapter_out
    assert receiver_code == 0, f"receiver failed: {receiver_err}{receiver_out}"
    assert receiver_out.startswith("RECEIVED"), receiver_out
