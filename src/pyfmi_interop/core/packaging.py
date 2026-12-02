"""Package a built model and its IR into a deterministic FMI 2.0 ``.fmu``.

The realtime FMU differs from the adapter artifact packages: this repository
owns its own FMI XML and does not depend on an external FMI library.  The archive is
written from an in-memory table with fixed timestamps, sorted names, and a
fixed permission mask, so packaging the same inputs twice yields identical
bytes.
"""

from __future__ import annotations

import json
import sys
from collections.abc import Mapping
from dataclasses import replace
from pathlib import Path
from xml.etree.ElementTree import Element, SubElement, tostring
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from .addons import addons_for
from .ir import (
    DataType,
    Direction,
    ModelDefinition,
    Signal,
    fingerprint,
    model_from_dict,
    model_to_dict,
)
from .roles import resolve_role
from .runtime_parameters import add_runtime_parameters
from .schema import schema_entries
from .serialization import get as get_serialization
from .wire import model_id as wire_model_id

__all__ = [
    "package_fmu",
    "platform_binary_dir",
    "platform_library_extension",
    "render_model_description",
]

_FIXED_DATE_TIME = (1980, 1, 1, 0, 0, 0)


def platform_binary_dir() -> str:
    """Return the FMI platform directory for the host."""

    if sys.platform.startswith("linux"):
        return "linux64"
    if sys.platform == "darwin":
        return "darwin64"
    if sys.platform == "win32":
        return "win64"
    raise RuntimeError(f"unsupported platform: {sys.platform}")


def platform_library_extension() -> str:
    platform = platform_binary_dir()
    if platform == "linux64":
        return ".so"
    if platform == "darwin64":
        return ".dylib"
    return ".dll"


def package_fmu(
    model_dir: str | Path,
    library: str | Path,
    out_path: str | Path,
    *,
    model: ModelDefinition | None = None,
    model_description: str | bytes | None = None,
    model_json: bytes | None = None,
    model_name: str | None = None,
    extra_entries: Mapping[str, bytes] | None = None,
    include_schema: bool = True,
) -> Path:
    """Write ``out_path`` from a generated model directory and shared library.

    ``model_description``, ``model_json`` and ``extra_entries`` let the adapter
    FMI layer inject the document and schemas another generator owns while
    this packager still fixes the archive layout, timestamps and order.  The
    legacy facade leaves all three unset and keeps the historical archive.
    """

    destination = Path(out_path)
    binary = Path(library)
    if not binary.is_file():
        raise FileNotFoundError(f"shared library does not exist: {binary}")

    if model is None:
        model = _load_model(Path(model_dir))
    model = add_runtime_parameters(model)
    model = model.with_value_references()
    model = replace(model, role=resolve_role(model, model.role))
    model.validate()

    platform_dir = platform_binary_dir()
    extension = platform_library_extension()
    binary_arcname = f"binaries/{platform_dir}/{model.name}{extension}"

    serialization = model.serialization or "protobuf"
    backend = get_serialization(serialization)
    if model_description is None:
        description = render_model_description(model).encode("utf-8")
    elif isinstance(model_description, str):
        description = model_description.encode("utf-8")
    else:
        description = model_description
    entries: dict[str, bytes] = {
        "modelDescription.xml": description,
        "resources/model.json": (
            _canonical_model_json(model) if model_json is None else model_json
        ),
        "resources/runtime.json": _runtime_json(
            model,
            binary_arcname,
            platform_dir,
            serialization,
            model_name=model_name,
        ),
        "resources/transport.json": _transport_json(model),
        binary_arcname: binary.read_bytes(),
    }
    # Only the selected backend's artifacts travel with the binary: a packed
    # FMU never carries a protobuf schema it did not emit.
    if include_schema:
        entries.update(
            schema_entries(
                model,
                prefix=f"binaries/{platform_dir}",
                serialization=backend.name,
            )
        )
    if extra_entries is not None:
        for name, data in extra_entries.items():
            entries[name] = data

    destination.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(
        destination,
        "w",
        compression=ZIP_DEFLATED,
        compresslevel=9,
    ) as archive:
        for name in sorted(entries):
            archive.writestr(_zip_info(name), entries[name])

    return destination


def _load_model(model_dir: Path) -> ModelDefinition:
    model_json = model_dir / "model.json"
    if not model_json.is_file():
        raise FileNotFoundError(f"model.json not found in model directory: {model_dir}")
    payload = json.loads(model_json.read_text(encoding="utf-8"))
    return model_from_dict(payload)


def _canonical_model_json(model: ModelDefinition) -> bytes:
    text = json.dumps(model_to_dict(model), indent=2, sort_keys=True) + "\n"
    return text.encode("utf-8")


def _runtime_json(
    model: ModelDefinition,
    binary_arcname: str,
    platform_dir: str,
    serialization: str,
    *,
    model_name: str | None = None,
) -> bytes:
    payload = {
        "modelName": model_name or model.name,
        "modelIdentifier": model.name,
        "guid": model.guid,
        "fingerprint": fingerprint(model),
        "binary": binary_arcname,
        "platform": platform_dir,
        "serialization": serialization,
        "format_id": get_serialization(serialization).format_id,
        "role": model.role,
        "mode": model.mode,
        "interface": model.interface,
    }
    return (json.dumps(payload, indent=2, sort_keys=True) + "\n").encode("utf-8")


def _transport_json(model: ModelDefinition) -> bytes:
    """Consumer documentation for the parameter-only transport contract."""

    topic = wire_model_id(model).hex()
    required = [] if model.role == "none" else ["transport"]
    payload = {
        "configuration": "parameter",
        "required": required,
        "optional": ["local_address", "peer_address"],
        "schemes": ["loopback", "udp", "tcp", "unix", "zmq"],
        "parameter_keys": [
            "transport",
            "local_address",
            "peer_address",
            "failure_strategy",
        ],
        "role": model.role,
        "mode": model.mode,
        "topic": topic,
        "uri_examples": _uri_examples(topic, model.mode),
    }
    return (json.dumps(payload, indent=2, sort_keys=True) + "\n").encode("utf-8")


#: Transports other than ZMQ have one addressing form regardless of channel mode.
_BASE_URI_EXAMPLES = (
    "loopback",
    "udp://239.0.0.1:5000",
    "tcp://127.0.0.1:5001",
    "unix:///tmp/model.sock",
    "unix://@model-name",
)


def _uri_examples(topic: str, mode: str) -> list[str]:
    """Return mode-aware transport examples.

    The ``owner=local`` form binds the artifact's ``local_address`` and the
    ``owner=peer`` form connects its ``peer_address``.  Both ownership
    arrangements are shown for ZMQ because endpoint ownership is orthogonal to
    channel mode; the first pair of each mode is the canonical arrangement.
    """

    examples = list(_BASE_URI_EXAMPLES)
    if mode == "fan-in":
        examples.extend(
            [
                f"zmq://0.0.0.0:5555?role=receiver&topic={topic}"
                "&mode=fan-in&owner=local",
                f"zmq://0.0.0.0:0?peer=127.0.0.1:5555&role=sender&topic={topic}"
                "&mode=fan-in&owner=peer",
                f"zmq://0.0.0.0:5555?role=sender&topic={topic}"
                "&mode=fan-in&owner=local",
                f"zmq://0.0.0.0:0?peer=127.0.0.1:5555&role=receiver&topic={topic}"
                "&mode=fan-in&owner=peer",
            ]
        )
    elif mode == "single":
        examples.extend(
            [
                f"zmq://127.0.0.1:5555?role=sender&topic={topic}"
                "&mode=single&owner=local",
                f"zmq://0.0.0.0:0?peer=127.0.0.1:5555&role=receiver&topic={topic}"
                "&mode=single&owner=peer",
                f"zmq://0.0.0.0:0?peer=127.0.0.1:5555&role=sender&topic={topic}"
                "&mode=single&owner=peer",
                f"zmq://127.0.0.1:5555?role=receiver&topic={topic}"
                "&mode=single&owner=local",
            ]
        )
    else:
        examples.extend(
            [
                f"zmq://127.0.0.1:5555?role=sender&topic={topic}"
                "&mode=fan-out&owner=local",
                f"zmq://0.0.0.0:0?peer=127.0.0.1:5555&role=receiver&topic={topic}"
                "&mode=fan-out&owner=peer",
                f"zmq://0.0.0.0:0?peer=127.0.0.1:5555&role=sender&topic={topic}"
                "&mode=fan-out&owner=peer",
                f"zmq://127.0.0.1:5555?role=receiver&topic={topic}"
                "&mode=fan-out&owner=local",
            ]
        )
    return examples


def _zip_info(name: str) -> ZipInfo:
    info = ZipInfo(name, date_time=_FIXED_DATE_TIME)
    info.compress_type = ZIP_DEFLATED
    info.create_system = 3  # Unix, so the mode below is meaningful.
    info.external_attr = 0o644 << 16
    return info


def render_model_description(model: ModelDefinition) -> str:
    """Return a deterministic FMI 2.0 ``modelDescription.xml`` document."""

    model = add_runtime_parameters(model)
    root = Element(
        "fmiModelDescription",
        {
            "fmiVersion": "2.0",
            "modelName": model.name,
            "guid": model.guid,
            "generationTool": "pyfmi-interop",
            "variableNamingConvention": "structured",
        },
    )
    if model.description:
        root.set("description", model.description)

    SubElement(
        root,
        "CoSimulation",
        {
            "modelIdentifier": model.name,
            "canHandleVariableCommunicationStepSize": "true",
            "canGetAndSetFMUstate": "false",
            "canSerializeFMUstate": "false",
            "providesDirectionalDerivative": "false",
        },
    )
    if model.realtime:
        SubElement(
            root,
            "DefaultExperiment",
            {"startTime": "0", "stepSize": _format_real(model.step_size_s)},
        )

    model_variables = SubElement(root, "ModelVariables")
    outputs: list[int] = []
    position = 0
    for signal in sorted(
        model.signals,
        key=lambda item: (item.fmi_value_reference, item.name),
    ):
        position += 1
        variable = SubElement(
            model_variables,
            "ScalarVariable",
            {
                "name": signal.name,
                "valueReference": str(signal.fmi_value_reference),
                "causality": signal.direction.value,
                "variability": _variability(signal),
            },
        )
        data = SubElement(variable, _type_name(signal.data_type))
        if signal.unit:
            data.set("unit", signal.unit)
        start = _start_value(signal)
        if start is not None:
            data.set("start", start)
        if signal.direction is Direction.OUTPUT:
            outputs.append(position)

    for addon in addons_for(model):
        if addon.declared:
            continue
        position += 1
        variable = SubElement(
            model_variables,
            "ScalarVariable",
            {
                "name": addon.name,
                "valueReference": str(addon.value_reference),
                "causality": "output",
                "variability": addon.variability,
            },
        )
        SubElement(variable, _type_name(addon.data_type))
        outputs.append(position)

    model_structure = SubElement(root, "ModelStructure")
    if outputs:
        outputs_element = SubElement(model_structure, "Outputs")
        for index in outputs:
            SubElement(outputs_element, "Unknown", {"index": str(index)})

    text = tostring(root, encoding="unicode")
    return '<?xml version="1.0" encoding="UTF-8"?>\n' + text + "\n"


def _variability(signal: Signal) -> str:
    if signal.direction is Direction.PARAMETER:
        return "fixed"
    if signal.data_type is DataType.REAL:
        return "continuous"
    return "discrete"


def _type_name(data_type: DataType) -> str:
    return {
        DataType.REAL: "Real",
        DataType.INTEGER: "Integer",
        DataType.BOOLEAN: "Boolean",
        DataType.STRING: "String",
    }[data_type]


def _start_value(signal: Signal) -> str | None:
    if signal.initial is None:
        return None
    if signal.data_type is DataType.REAL:
        return _format_real(float(signal.initial))
    if signal.data_type is DataType.INTEGER:
        return str(int(signal.initial))
    if signal.data_type is DataType.BOOLEAN:
        return "true" if signal.initial else "false"
    return str(signal.initial)


def _format_real(value: float) -> str:
    number = float(value)
    if number != number or number in (float("inf"), float("-inf")):
        raise ValueError(f"non-finite floating point value: {number!r}")
    return repr(number)
