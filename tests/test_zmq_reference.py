"""The reference two-frame ZeroMQ subscriber and publisher."""

from __future__ import annotations

import time
import uuid
from dataclasses import replace

import pytest

zmq = pytest.importorskip("zmq")

from pyfmi_interop import wire  # noqa: E402
from pyfmi_interop.zmq_reference import (  # noqa: E402
    Publisher,
    Subscriber,
    normalise_model_id,
)

pytestmark = pytest.mark.unit


@pytest.fixture
def context():
    ctx = zmq.Context()
    try:
        yield ctx
    finally:
        ctx.term()


def _endpoint() -> str:
    return f"inproc://zmq-reference-{uuid.uuid4().hex}"


def _frame(model, payload: bytes = b"payload") -> bytes:
    return wire.encode(
        model,
        payload,
        instance=1,
        sequence=2,
        timestamp_ns=3,
        payload_format=wire.PayloadFormat.PROTOBUF,
    )


def _deliver(subscriber: Subscriber, send, *, timeout_s: float = 2.0) -> wire.DecodedFrame:
    deadline = time.monotonic() + timeout_s
    while True:
        send()
        received = subscriber.receive(0.05)
        if received is not None:
            return received
        if time.monotonic() >= deadline:
            raise AssertionError("frame was not delivered before the deadline")


def test_round_trip_returns_decoded_frame(context, demo_model) -> None:
    endpoint = _endpoint()
    topic = wire.model_id(demo_model)
    with (
        Publisher(endpoint, context=context) as publisher,
        Subscriber(endpoint, topic, context=context) as subscriber,
    ):
        received = _deliver(subscriber, lambda: publisher.send(_frame(demo_model), model_id=topic))

    assert isinstance(received, wire.DecodedFrame)
    assert received.header.model_id == topic
    assert received.header.instance == 1
    assert received.header.sequence == 2
    assert received.header.timestamp_ns == 3
    assert received.header.payload_format == wire.PayloadFormat.PROTOBUF
    assert received.payload == b"payload"


def test_empty_poll_returns_none(context, demo_model) -> None:
    endpoint = _endpoint()
    with (
        Publisher(endpoint, context=context) as _publisher,
        Subscriber(endpoint, wire.model_id(demo_model), context=context) as subscriber,
    ):
        assert subscriber.receive(0.0) is None


def test_ipc_endpoint_is_accepted(context, demo_model, tmp_path) -> None:
    endpoint = f"ipc://{tmp_path / 'zmq.sock'}"
    topic = wire.model_id(demo_model)
    with (
        Publisher(endpoint, context=context) as publisher,
        Subscriber(endpoint, topic, context=context) as subscriber,
    ):
        received = _deliver(
            subscriber, lambda: publisher.send(_frame(demo_model), model_id=topic)
        )
    assert received.header.model_id == topic


def test_frame_for_different_model_id_is_not_delivered(context, demo_model) -> None:
    endpoint = _endpoint()
    topic = wire.model_id(demo_model)
    other = replace(demo_model, name="other_model")
    other_topic = wire.model_id(other)
    assert other_topic != topic

    with (
        Publisher(endpoint, context=context) as publisher,
        Subscriber(endpoint, topic, context=context) as subscriber,
    ):
        _deliver(subscriber, lambda: publisher.send(_frame(demo_model), model_id=topic))

        assert publisher.send(_frame(other), model_id=other_topic)
        assert subscriber.receive(0.25) is None

        again = _deliver(subscriber, lambda: publisher.send(_frame(demo_model), model_id=topic))
    assert again.header.model_id == topic


@pytest.mark.parametrize(
    "value",
    [
        b"",
        b"1234567",
        b"123456789",
        "001122334455667",
        "001122334455667788",
        "zz11223344556677",
        1234,
    ],
)
def test_normalise_model_id_rejects_invalid_values(value: object) -> None:
    with pytest.raises(ValueError):
        normalise_model_id(value)  # type: ignore[arg-type]


def test_normalise_model_id_accepts_raw_and_hex(demo_model) -> None:
    raw = wire.model_id(demo_model)
    assert normalise_model_id(raw) == raw
    assert normalise_model_id(raw.hex()) == raw


def test_publisher_context_manager_closes_cleanly(context, demo_model) -> None:
    endpoint = _endpoint()
    with Publisher(endpoint, context=context) as publisher:
        assert publisher.send(
            _frame(demo_model), model_id=wire.model_id(demo_model)
        )
    assert publisher._socket.closed
