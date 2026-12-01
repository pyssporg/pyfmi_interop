"""Wire envelope: the byte framing that carries an opaque protobuf payload.

The public surface is :func:`encode`, :func:`decode`, :func:`model_id`,
:func:`frame_model_id`, the :class:`Header` / :class:`DecodedFrame` records, the
:data:`HEADER_SIZE` and :data:`WIRE_VERSION` constants, and the
:class:`WireError` taxonomy.  See
``docs/wire.md`` for the byte layout and the model-id and CRC definitions.
"""

from __future__ import annotations

from .codec import (
    HEADER_SIZE,
    MODEL_ID_SIZE,
    WIRE_MAGIC,
    WIRE_VERSION,
    DecodedFrame,
    Header,
    PayloadFormat,
    decode,
    encode,
    frame_model_id,
    model_id,
)
from .errors import (
    ChecksumError,
    FieldRangeError,
    HeaderChecksumError,
    InvalidFlags,
    InvalidHeaderSize,
    InvalidMagic,
    InvalidReserved,
    LengthOverflow,
    NonZeroFlags,
    NonZeroReserved,
    PayloadChecksumError,
    TrailingBytes,
    TruncatedFrame,
    UnsupportedPayloadFormat,
    UnsupportedWireVersion,
    WireError,
)

__all__ = [
    "ChecksumError",
    "DecodedFrame",
    "FieldRangeError",
    "HEADER_SIZE",
    "Header",
    "HeaderChecksumError",
    "InvalidFlags",
    "InvalidHeaderSize",
    "InvalidMagic",
    "InvalidReserved",
    "LengthOverflow",
    "NonZeroFlags",
    "NonZeroReserved",
    "MODEL_ID_SIZE",
    "PayloadFormat",
    "PayloadChecksumError",
    "TrailingBytes",
    "TruncatedFrame",
    "UnsupportedPayloadFormat",
    "UnsupportedWireVersion",
    "WIRE_MAGIC",
    "WIRE_VERSION",
    "WireError",
    "decode",
    "encode",
    "frame_model_id",
    "model_id",
]
