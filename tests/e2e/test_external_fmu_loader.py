"""End-to-end checks that load packaged FMUs through an external FMI host.

The native channel matrix links the generated shared library directly.  These
tests instead hand the packaged ``.fmu`` to FMPy, which extracts the archive,
loads the binary from ``binaries/<platform>/``, and drives the FMI 2.0
CoSimulation ABI.  That proves the artifact users ship, not just the build tree.
"""

from __future__ import annotations

import importlib.util
import subprocess
import sys
import time
from pathlib import Path

import pytest
from conftest import free_tcp_port, skip_reason
from fmu_builder import CHANNEL_TRANSFER, BuiltFmu, build_channel_fmu, channel_parameters

_REASON = skip_reason()
if _REASON is None and importlib.util.find_spec("fmpy") is None:
    _REASON = "the external FMI loader (FMPy) is not installed"

pytestmark = [
    pytest.mark.cpp,
    pytest.mark.system,
    pytest.mark.skipif(_REASON is not None, reason=_REASON or "native runtime missing"),
]

_RUNNER = Path(__file__).with_name("fmpy_runner.py")


def _start(
    fmu: BuiltFmu,
    *,
    transport: str | None = None,
    local_address: str | None = None,
    peer_address: str | None = None,
    receive: bool = False,
    collect: bool = False,
    command: float = CHANNEL_TRANSFER,
    steps: int = 1500,
    ready_file: Path | None = None,
    expect_init_error: bool = False,
) -> subprocess.Popen[str]:
    process_command = [
        sys.executable,
        str(_RUNNER),
        "--fmu",
        str(fmu.path),
        "--command",
        repr(command),
        "--steps",
        str(steps),
    ]
    if transport is not None:
        process_command.extend(["--transport", transport])
    if local_address is not None:
        process_command.extend(["--local-address", local_address])
    if peer_address is not None:
        process_command.extend(["--peer-address", peer_address])
    if receive:
        process_command.append("--receive")
    if collect:
        process_command.append("--collect")
    if ready_file is not None:
        process_command.extend(["--ready-file", str(ready_file)])
    if expect_init_error:
        process_command.append("--expect-init-error")
    return subprocess.Popen(
        process_command,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )


def _finish(process: subprocess.Popen[str]) -> tuple[str, str, int]:
    try:
        out, err = process.communicate(timeout=30)
    finally:
        if process.poll() is None:
            process.kill()
            process.wait()
    return out, err, process.returncode


def _cleanup(*processes: subprocess.Popen[str] | None) -> None:
    for process in processes:
        if process is not None and process.poll() is None:
            process.kill()
            process.wait()


def _wait_ready(
    process: subprocess.Popen[str], ready_file: Path, timeout: float = 20.0
) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if ready_file.is_file():
            return
        if process.poll() is not None:
            out, err, code = _finish(process)
            pytest.fail(f"FMU exited before ready ({code}): {err}{out}")
        time.sleep(0.02)
    pytest.fail(f"FMU did not initialize within {timeout:.0f}s")


def _collected_values(output: str) -> set[float]:
    return {
        float(line.split()[1])
        for line in output.splitlines()
        if line.startswith("VALUE ")
    }


def test_external_loader_reads_packaged_interface(tmp_path: Path) -> None:
    from fmpy import read_model_description

    fmu = build_channel_fmu(tmp_path, "sender", serialization="protobuf")
    description = read_model_description(str(fmu.path))

    assert description.fmiVersion == "2.0"
    assert description.modelName == "channel_matrix"
    assert description.coSimulation.modelIdentifier == "channel_matrix"

    variables = {variable.name: variable for variable in description.modelVariables}
    assert {"command", "status", "transport", "local_address", "peer_address"} <= set(
        variables
    )
    assert variables["command"].causality == "input"
    assert variables["command"].start == "0.0"
    assert variables["status"].causality == "output"
    assert variables["status"].initial == "exact"
    assert variables["status"].start == "0.0"


@pytest.mark.parametrize("serialization", ("protobuf", "packed"))
@pytest.mark.parametrize(
    "sender_binds", (True, False), ids=("sender-binds", "receiver-binds")
)
def test_external_loader_runs_sender_and_receiver(
    tmp_path: Path, serialization: str, sender_binds: bool
) -> None:
    label = f"{serialization}/{'sender binds' if sender_binds else 'receiver binds'}"
    endpoint = f"127.0.0.1:{free_tcp_port()}"
    sender = build_channel_fmu(tmp_path, "sender", serialization=serialization)
    receiver = build_channel_fmu(tmp_path, "receiver", serialization=serialization)
    assert sender.metadata["role"] == "sender"
    assert sender.metadata["serialization"] == serialization
    assert receiver.metadata["role"] == "receiver"
    assert receiver.metadata["serialization"] == serialization

    ready = tmp_path / "receiver.ready"
    receiver_process = _start(
        receiver,
        **channel_parameters(endpoint, bind=not sender_binds),
        receive=True,
        steps=1500,
        ready_file=ready,
    )
    sender_process = None
    try:
        _wait_ready(receiver_process, ready)
        sender_process = _start(
            sender,
            **channel_parameters(endpoint, bind=sender_binds),
            receive=False,
            steps=500,
        )
        sender_out, sender_err, sender_code = _finish(sender_process)
        receiver_out, receiver_err, receiver_code = _finish(receiver_process)
    finally:
        _cleanup(sender_process, receiver_process)

    assert sender_code == 0, f"{label}: sender failed: {sender_err}{sender_out}"
    assert receiver_code == 0, (
        f"{label}: receiver failed: {receiver_err}{receiver_out}"
    )
    assert receiver_out.startswith("RECEIVED"), receiver_out


@pytest.mark.parametrize("serialization", ("protobuf", "packed"))
def test_external_loader_runs_sender_adapter_receiver(
    tmp_path: Path, serialization: str
) -> None:
    sender_endpoint = f"127.0.0.1:{free_tcp_port()}"
    adapter_endpoint = f"127.0.0.1:{free_tcp_port()}"
    sender = build_channel_fmu(tmp_path, "sender", serialization=serialization)
    adapter = build_channel_fmu(tmp_path, "adapter", serialization=serialization)
    receiver = build_channel_fmu(tmp_path, "receiver", serialization=serialization)
    assert sender.metadata["role"] == "sender"
    assert sender.metadata["serialization"] == serialization
    assert adapter.metadata["role"] == "adapter"
    assert adapter.metadata["serialization"] == serialization
    assert receiver.metadata["role"] == "receiver"
    assert receiver.metadata["serialization"] == serialization

    receiver_ready = tmp_path / "receiver.ready"
    adapter_ready = tmp_path / "adapter.ready"
    receiver_process = _start(
        receiver,
        **channel_parameters(adapter_endpoint, bind=False),
        receive=True,
        steps=2000,
        ready_file=receiver_ready,
    )
    adapter_process = None
    sender_process = None
    try:
        _wait_ready(receiver_process, receiver_ready)
        adapter_process = _start(
            adapter,
            transport="zmq",
            local_address=adapter_endpoint,
            peer_address=sender_endpoint,
            receive=True,
            steps=2000,
            ready_file=adapter_ready,
        )
        _wait_ready(adapter_process, adapter_ready)
        sender_process = _start(
            sender,
            **channel_parameters(sender_endpoint, bind=True),
            receive=False,
            steps=500,
        )
        sender_out, sender_err, sender_code = _finish(sender_process)
        adapter_out, adapter_err, adapter_code = _finish(adapter_process)
        receiver_out, receiver_err, receiver_code = _finish(receiver_process)
    finally:
        _cleanup(sender_process, adapter_process, receiver_process)

    assert sender_code == 0, f"sender failed: {sender_err}{sender_out}"
    assert adapter_code == 0, f"adapter failed: {adapter_err}{adapter_out}"
    assert adapter_out.startswith("RECEIVED"), adapter_out
    assert receiver_code == 0, f"receiver failed: {receiver_err}{receiver_out}"
    assert receiver_out.startswith("RECEIVED"), receiver_out


def test_external_loader_fans_out_to_two_receivers(tmp_path: Path) -> None:
    endpoint = f"127.0.0.1:{free_tcp_port()}"
    sender = build_channel_fmu(tmp_path, "sender", serialization="protobuf")
    receiver = build_channel_fmu(tmp_path, "receiver", serialization="protobuf")

    ready_a = tmp_path / "receiver-a.ready"
    ready_b = tmp_path / "receiver-b.ready"
    receiver_a = _start(
        receiver,
        **channel_parameters(endpoint, bind=False),
        receive=True,
        steps=1500,
        ready_file=ready_a,
    )
    receiver_b = _start(
        receiver,
        **channel_parameters(endpoint, bind=False),
        receive=True,
        steps=1500,
        ready_file=ready_b,
    )
    sender_process = None
    try:
        _wait_ready(receiver_a, ready_a)
        _wait_ready(receiver_b, ready_b)
        # Both SUB sockets are initialized; give the ZMQ subscription
        # handshake a moment before the publisher starts.
        time.sleep(0.1)
        sender_process = _start(
            sender,
            **channel_parameters(endpoint, bind=True),
            receive=False,
            steps=500,
        )
        sender_out, sender_err, sender_code = _finish(sender_process)
        a_out, a_err, a_code = _finish(receiver_a)
        b_out, b_err, b_code = _finish(receiver_b)
    finally:
        _cleanup(sender_process, receiver_a, receiver_b)

    assert sender_code == 0, f"sender failed: {sender_err}{sender_out}"
    assert a_code == 0, f"receiver A failed: {a_err}{a_out}"
    assert b_code == 0, f"receiver B failed: {b_err}{b_out}"
    assert a_out.startswith("RECEIVED"), a_out
    assert b_out.startswith("RECEIVED"), b_out


def test_external_loader_fans_in_two_senders(tmp_path: Path) -> None:
    endpoint = f"127.0.0.1:{free_tcp_port()}"
    receiver = build_channel_fmu(
        tmp_path,
        "receiver",
        serialization="packed",
        queue="fifo-drop-oldest",
    )
    sender = build_channel_fmu(tmp_path, "sender", serialization="packed")
    assert receiver.metadata["queue"] == "fifo-drop-oldest"

    ready = tmp_path / "receiver.ready"
    receiver_process = _start(
        receiver,
        **channel_parameters(endpoint, bind=True),
        receive=True,
        collect=True,
        steps=1500,
        ready_file=ready,
    )
    sender_a = None
    sender_b = None
    try:
        _wait_ready(receiver_process, ready)
        sender_a = _start(
            sender,
            **channel_parameters(endpoint, bind=False),
            receive=False,
            command=41.0,
            steps=600,
        )
        sender_b = _start(
            sender,
            **channel_parameters(endpoint, bind=False),
            receive=False,
            command=42.0,
            steps=600,
        )
        a_out, a_err, a_code = _finish(sender_a)
        b_out, b_err, b_code = _finish(sender_b)
        receiver_out, receiver_err, receiver_code = _finish(receiver_process)
    finally:
        _cleanup(sender_a, sender_b, receiver_process)

    assert a_code == 0, f"sender A failed: {a_err}{a_out}"
    assert b_code == 0, f"sender B failed: {b_err}{b_out}"
    assert receiver_code == 0, f"receiver failed: {receiver_err}{receiver_out}"
    assert {41.0, 42.0} <= _collected_values(receiver_out), receiver_out


@pytest.mark.parametrize(
    ("transport", "local_address", "peer_address", "label"),
    (
        (None, None, None, "missing-transport"),
        ("", "", "", "empty-transport"),
        ("bogus", "", "", "unknown-transport"),
        ("zmq", "", "", "missing-endpoint"),
    ),
)
def test_external_loader_rejects_bad_transport(
    tmp_path: Path,
    transport: str | None,
    local_address: str | None,
    peer_address: str | None,
    label: str,
) -> None:
    sender = build_channel_fmu(tmp_path, "sender", serialization="packed")
    process = _start(
        sender,
        transport=transport,
        local_address=local_address,
        peer_address=peer_address,
        steps=1,
        expect_init_error=True,
    )
    out, err, code = _finish(process)

    assert code == 0, f"{label}: unexpected exit: {err}{out}"
    assert any(line.startswith("INIT_ERROR") for line in out.splitlines()), out
