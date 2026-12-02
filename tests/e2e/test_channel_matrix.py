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

import os
import subprocess
import time
from pathlib import Path

import pytest
from conftest import compile_runner, free_tcp_port, skip_reason
from fmu_builder import (
    CHANNEL_TRANSFER,
    BuiltFmu,
    build_channel_fmu,
    channel_parameters,
)

_REASON = skip_reason()
pytestmark = [
    pytest.mark.cpp,
    pytest.mark.system,
    pytest.mark.skipif(_REASON is not None, reason=_REASON or "native runtime missing"),
]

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


def _command(
    binary: Path,
    fmu: BuiltFmu,
    parameters: dict[str, str],
    *,
    receive: bool,
    steps: int,
) -> list[str]:
    return [
        str(binary),
        str(fmu.metadata["guid"]),
        str(fmu.sources) + os.sep,
        str(fmu.value_reference("transport")),
        str(fmu.value_reference("local_address")),
        str(fmu.value_reference("peer_address")),
        str(fmu.value_reference("command")),
        str(fmu.value_reference("status")),
        parameters["transport"],
        parameters["local_address"],
        parameters["peer_address"],
        repr(CHANNEL_TRANSFER),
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

    sender = build_channel_fmu(tmp_path, "sender")
    receiver = build_channel_fmu(tmp_path, "receiver")
    assert sender.metadata["role"] == "sender"
    assert receiver.metadata["role"] == "receiver"

    sender_binary = compile_runner(
        tmp_path, sender.library, _RUNNER, stem="sender-runner"
    )
    receiver_binary = compile_runner(
        tmp_path, receiver.library, _RUNNER, stem="receiver-runner"
    )

    receiver_process = subprocess.Popen(
        _command(
            receiver_binary,
            receiver,
            channel_parameters(endpoint, bind=not sender_binds),
            receive=True,
            steps=1500,
        ),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    time.sleep(0.4)
    sender_process = subprocess.Popen(
        _command(
            sender_binary,
            sender,
            channel_parameters(endpoint, bind=sender_binds),
            receive=False,
            steps=500,
        ),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    sender_out, sender_err, sender_code = _communicate([sender_process])[0]
    receiver_out, receiver_err, receiver_code = _communicate([receiver_process])[0]

    assert sender_code == 0, f"{label}: sender failed: {sender_err}{sender_out}"
    assert receiver_code == 0, (
        f"{label}: receiver failed: {receiver_err}{receiver_out}"
    )
    assert receiver_out.startswith("RECEIVED"), receiver_out


def test_sender_adapter_receiver_interoperate(tmp_path: Path) -> None:
    sender_endpoint = f"127.0.0.1:{free_tcp_port()}"
    adapter_endpoint = f"127.0.0.1:{free_tcp_port()}"

    sender = build_channel_fmu(tmp_path, "sender")
    adapter = build_channel_fmu(tmp_path, "adapter")
    receiver = build_channel_fmu(tmp_path, "receiver")
    assert sender.metadata["role"] == "sender"
    assert adapter.metadata["role"] == "adapter"
    assert receiver.metadata["role"] == "receiver"

    def runner(library: Path, stem: str) -> Path:
        return compile_runner(tmp_path, library, _RUNNER, stem=stem)

    sender_binary = runner(sender.library, "sender-runner")
    adapter_binary = runner(adapter.library, "adapter-runner")
    receiver_binary = runner(receiver.library, "receiver-runner")

    receiver_process = subprocess.Popen(
        _command(
            receiver_binary,
            receiver,
            channel_parameters(adapter_endpoint, bind=False),
            receive=True,
            steps=2000,
        ),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    time.sleep(0.3)
    adapter_process = subprocess.Popen(
        _command(
            adapter_binary,
            adapter,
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
    sender_process = subprocess.Popen(
        _command(
            sender_binary,
            sender,
            channel_parameters(sender_endpoint, bind=True),
            receive=False,
            steps=500,
        ),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    sender_out, sender_err, sender_code = _communicate([sender_process])[0]
    adapter_out, adapter_err, adapter_code = _communicate([adapter_process])[0]
    receiver_out, receiver_err, receiver_code = _communicate([receiver_process])[0]

    assert sender_code == 0, f"sender failed: {sender_err}{sender_out}"
    assert adapter_code == 0, f"adapter failed: {adapter_err}{adapter_out}"
    assert adapter_out.startswith("RECEIVED"), adapter_out
    assert receiver_code == 0, f"receiver failed: {receiver_err}{receiver_out}"
    assert receiver_out.startswith("RECEIVED"), receiver_out
