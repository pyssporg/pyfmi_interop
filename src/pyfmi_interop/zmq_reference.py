"""Reference Python pub/sub for the two-frame ZeroMQ wire convention.

This module is a reference only, not a production transport. One ZMQ message
is multipart with exactly two frames: frame 0 is the 8-byte
``pyfmi_interop`` model id (the subscription topic) and frame 1 is one complete
``pyfmi_interop`` wire frame (the 56-byte envelope plus payload), unchanged.
There is no extra length prefix.

Each socket is owned by one thread: create, use, and close a :class:`Subscriber`
or :class:`Publisher` on the same thread. The module is deterministic and reads
no clock; ``Subscriber.receive`` waits only through ZMQ's poll timeout and the
timeout is always caller-supplied. Endpoints are passed to libzmq unchanged, so
any opaque libzmq endpoint string (including ``ipc:///path``) is accepted; this
module does no scheme validation. The authoritative runtime is the C++ ``zmq``
transport once it is implemented; this module only defines and exercises the
Python end of the convention so downstream repositories can build subscribers.
"""

from __future__ import annotations

import importlib
from typing import Any

from .wire import DecodedFrame, decode

__all__ = [
    "Publisher",
    "Subscriber",
    "TopicMismatch",
    "ZmqReferenceError",
    "normalise_model_id",
]

_MODEL_ID_SIZE = 8
_MODEL_ID_HEX_LENGTH = _MODEL_ID_SIZE * 2

_zmq_module: Any | None = None


class ZmqReferenceError(RuntimeError):
    """Raised by the reference ZeroMQ layer."""


class TopicMismatch(ZmqReferenceError):
    """Raised when a message topic or header model id does not match."""


def _zmq() -> Any:
    """Import pyzmq lazily so the package works without the ``zmq`` extra."""

    global _zmq_module
    if _zmq_module is None:
        try:
            _zmq_module = importlib.import_module("zmq")
        except ImportError as error:
            raise ZmqReferenceError(
                "pyzmq is required for the ZeroMQ reference transport; "
                "install pyfmi-interop[zmq]"
            ) from error
    return _zmq_module


def normalise_model_id(value: bytes | str) -> bytes:
    """Return the 8-byte model id for raw bytes or a 16-character hex string."""

    if isinstance(value, str):
        if len(value) != _MODEL_ID_HEX_LENGTH:
            raise ValueError("model id must be a 16-character hex string")
        try:
            raw = bytes.fromhex(value)
        except ValueError as error:
            raise ValueError("model id hex string is not valid hexadecimal") from error
        if len(raw) != _MODEL_ID_SIZE:
            raise ValueError("model id hex string must encode exactly 8 bytes")
        return raw
    if isinstance(value, bytes):
        if len(value) != _MODEL_ID_SIZE:
            raise ValueError(
                f"model id must be {_MODEL_ID_SIZE} bytes, got {len(value)}"
            )
        return value
    raise ValueError("model id must be 8 raw bytes or a 16-character hex string")


class Subscriber:
    """A CONNECTed ZMQ ``SUB`` for one model id."""

    def __init__(
        self,
        endpoint: str,
        model_id: bytes | str,
        *,
        context: Any | None = None,
        conflate: bool = True,
        rcvhwm: int = 1,
        linger_ms: int = 0,
    ) -> None:
        zmq = _zmq()
        self._model_id = normalise_model_id(model_id)
        self._owns_context = context is None
        self._context = context if context is not None else zmq.Context()
        self._linger_ms = linger_ms
        # libzmq's ZMQ_CONFLATE drops multipart messages once a subscription
        # filter is set, so keep the newest queued frame in receive instead.
        self._conflate = conflate
        self._closed = False
        self._socket = self._context.socket(zmq.SUB)
        self._socket.setsockopt(zmq.SUBSCRIBE, self._model_id)
        self._socket.setsockopt(zmq.RCVHWM, int(rcvhwm))
        self._socket.setsockopt(zmq.LINGER, int(linger_ms))
        self._socket.connect(endpoint)

    @property
    def model_id(self) -> bytes:
        return self._model_id

    def receive(self, timeout_s: float = 0.0) -> DecodedFrame | None:
        if self._closed:
            raise ZmqReferenceError("subscriber is closed")
        timeout_ms = max(0, int(timeout_s * 1000))
        if self._socket.poll(timeout_ms) == 0:
            return None
        parts = self._socket.recv_multipart()
        if self._conflate:
            while self._socket.poll(0):
                parts = self._socket.recv_multipart()
        if len(parts) != 2:
            raise ZmqReferenceError(
                f"expected a two-frame ZMQ message, got {len(parts)} frames"
            )
        topic, frame = parts
        if topic != self._model_id:
            raise TopicMismatch(
                f"message topic {topic.hex()} does not match {self._model_id.hex()}"
            )
        decoded = decode(frame)
        if decoded.header.model_id != self._model_id:
            raise TopicMismatch(
                "frame header model id "
                f"{decoded.header.model_id.hex()} does not match {self._model_id.hex()}"
            )
        return decoded

    def close(self) -> None:
        if self._closed:
            return
        self._closed = True
        self._socket.close(linger=self._linger_ms)
        if self._owns_context:
            self._context.term()

    def __enter__(self) -> Subscriber:
        return self

    def __exit__(self, *args: object) -> None:
        self.close()


class Publisher:
    """A ZMQ ``PUB`` that sends ``[model_id, frame]`` without blocking.

    PUB/XPUB never block: ``send`` is best-effort, each peer's queue is bounded
    by ``SNDHWM``, and a full queue drops its oldest message. libzmq exposes no
    drop counter and there is no replay, so a lossless consumer needs a
    different transport contract.
    """

    def __init__(
        self,
        endpoint: str,
        *,
        bind: bool = True,
        context: Any | None = None,
        sndhwm: int = 4,
        linger_ms: int = 0,
    ) -> None:
        zmq = _zmq()
        self._owns_context = context is None
        self._context = context if context is not None else zmq.Context()
        self._linger_ms = linger_ms
        self._closed = False
        self._socket = self._context.socket(zmq.PUB)
        self._socket.setsockopt(zmq.SNDHWM, int(sndhwm))
        self._socket.setsockopt(zmq.LINGER, int(linger_ms))
        if bind:
            self._socket.bind(endpoint)
        else:
            self._socket.connect(endpoint)

    def send(self, frame: bytes, *, model_id: bytes | str) -> bool:
        zmq = _zmq()
        topic = normalise_model_id(model_id)
        try:
            self._socket.send_multipart([topic, bytes(frame)], flags=zmq.NOBLOCK)
        except zmq.Again:
            return False
        return True

    def close(self) -> None:
        if self._closed:
            return
        self._closed = True
        self._socket.close(linger=self._linger_ms)
        if self._owns_context:
            self._context.term()

    def __enter__(self) -> Publisher:
        return self

    def __exit__(self, *args: object) -> None:
        self.close()
