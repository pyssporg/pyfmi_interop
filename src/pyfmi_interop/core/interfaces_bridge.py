"""Map one interop model onto the ``pyfmi_interfaces`` FMI reduction.

``pyfmi_interfaces`` owns the FMI 2.0 ``modelDescription.xml`` document; this
bridge is the one place that projects a :class:`ModelDefinition` onto its
caller-built :class:`Reduction`.  The mapping keeps the generated interface
byte-for-behaviour identical to the former hand-rolled XML: the same sorted
variables, value references, starts, causalities, addons, and initial unknowns.
"""

from __future__ import annotations

from pyfmi_interfaces.core import (
    Component,
    Experiment,
    ExportIdentity,
    Field,
    PortGroup,
    Reduction,
    Variable,
)

from .addons import addons_for
from .ir import DataType, Direction, ModelDefinition, Signal
from .runtime_parameters import add_runtime_parameters

__all__ = [
    "CAPABILITIES",
    "addon_member",
    "instance_member",
    "reduction_for_model",
]

#: Extra ``CoSimulation`` attributes emitted for every interop artifact.
CAPABILITIES = (
    ("canHandleVariableCommunicationStepSize", "true"),
    ("canGetAndSetFMUstate", "false"),
    ("canSerializeFMUstate", "false"),
    ("providesDirectionalDerivative", "false"),
)


def reduction_for_model(model: ModelDefinition) -> Reduction:
    """Return the single-component FMI reduction for ``model``."""

    model = add_runtime_parameters(model)

    variables: list[Variable] = []
    parameters: list[Field] = []
    port_order: list[str] = []
    port_fields: dict[str, list[Field]] = {}
    port_kinds: dict[str, set[str]] = {}
    members: dict[str, str] = {}
    initial_unknowns: list[int] = []
    position = 0
    for signal in sorted(
        model.signals,
        key=lambda item: (item.fmi_value_reference, item.name),
    ):
        position += 1
        initial = _initial(signal)
        type_name = _type_name(signal.data_type)
        if signal.direction is Direction.PARAMETER:
            member = signal.name
            parameters.append(
                Field(name=signal.name, type_name=type_name, array=None, base_index=0)
            )
        else:
            port_name, field_name = _port_and_field(signal.name)
            member = f"{port_name}.{field_name}"
            _add_field(
                port_order,
                port_fields,
                port_kinds,
                port_name,
                Field(
                    name=field_name,
                    type_name=type_name,
                    array=None,
                    base_index=0,
                ),
                signal.direction.value,
            )
        _claim_member(members, member, signal.name)
        variables.append(
            Variable(
                name=signal.name,
                type_name=type_name,
                causality=signal.direction.value,
                variability=_variability(signal),
                value_reference=signal.fmi_value_reference,
                index=position,
                description=None,
                member=member,
                start_text=_start_value(signal),
                unit=signal.unit or None,
                initial=initial,
            )
        )
        if signal.direction is Direction.OUTPUT and initial in ("approx", "calculated"):
            initial_unknowns.append(position)

    for addon in addons_for(model):
        if addon.declared:
            continue
        position += 1
        type_name = _type_name(addon.data_type)
        port_name, field_name = _port_and_field(addon.name)
        member = f"{port_name}.{field_name}"
        _add_field(
            port_order,
            port_fields,
            port_kinds,
            port_name,
            Field(name=field_name, type_name=type_name, array=None, base_index=0),
            "output",
        )
        _claim_member(members, member, addon.name)
        variables.append(
            Variable(
                name=addon.name,
                type_name=type_name,
                causality="output",
                variability=addon.variability,
                value_reference=addon.value_reference,
                index=position,
                description=None,
                member=member,
                start_text=None,
                unit=None,
                initial="calculated",
            )
        )
        initial_unknowns.append(position)

    ports = tuple(
        PortGroup(
            name=port_name,
            definition=port_name,
            direction=_port_direction(port_kinds[port_name]),
            causality=(
                "output" if "output" in port_kinds[port_name] else "input"
            ),
            fields=tuple(port_fields[port_name]),
            doc=None,
            attributes=(),
        )
        for port_name in port_order
    )
    component = Component(
        name=model.name,
        doc=model.description or None,
        parameters=tuple(parameters),
        ports=ports,
        variables=tuple(variables),
        capabilities=CAPABILITIES,
        initial_unknowns=tuple(initial_unknowns),
    )
    identity = ExportIdentity(model_name=model.name, guid=model.guid)
    experiment = (
        Experiment(start_time=0, step_size=model.step_size_s)
        if model.realtime
        else None
    )
    return Reduction(
        component=component,
        identity=identity,
        package=model.name,
        experiment=experiment,
        generation_tool="pyfmi-interop",
    )


def instance_member(signal: Signal) -> str:
    """Return the C++ member path for ``signal`` in the generated shell.

    A parameter is stored directly on the instance.  A non-parameter signal
    lives in its port struct: ``port.field`` for a structured port, or the
    flat port ``name.value`` when the FMI name has no dot.  The spelling is the
    same one the ``pyfmi_interfaces`` headers declare, including keyword
    escaping.
    """

    from pyfmi_interfaces.c.headers import member_expression

    return member_expression(_signal_member(signal))


def addon_member(name: str) -> str:
    """Return the C++ member path for an addon output in the generated shell."""

    from pyfmi_interfaces.c.headers import member_expression

    port_name, field_name = _port_and_field(name)
    return member_expression(f"{port_name}.{field_name}")


def _port_and_field(name: str) -> tuple[str, str]:
    """Split an FMI name into its port instance and simple C field name.

    A structured signal is named ``port.field``; a flat signal is named after
    its port alone and keeps the one ``value`` member the interface headers
    declare for it.
    """

    port_name, dot, field_name = name.partition(".")
    if dot:
        return port_name, field_name
    return name, "value"


def _signal_member(signal: Signal) -> str:
    """Return the declared member path for one parameter or port signal."""

    if signal.direction is Direction.PARAMETER:
        return signal.name
    port_name, field_name = _port_and_field(signal.name)
    return f"{port_name}.{field_name}"


def _add_field(
    port_order: list[str],
    port_fields: dict[str, list[Field]],
    port_kinds: dict[str, set[str]],
    port_name: str,
    field: Field,
    kind: str,
) -> None:
    """Append ``field`` to the port's declaration, preserving first-use order."""

    if port_name not in port_fields:
        port_order.append(port_name)
        port_fields[port_name] = []
        port_kinds[port_name] = set()
    port_fields[port_name].append(field)
    port_kinds[port_name].add(kind)


def _port_direction(kinds: set[str]) -> str | None:
    """Return the port direction when every member agrees, else ``None``."""

    if kinds == {"input"}:
        return "in"
    if kinds == {"output"}:
        return "out"
    return None


def _claim_member(members: dict[str, str], member: str, name: str) -> None:
    """Reserve one C member expression, rejecting a duplicate mapping."""

    previous = members.get(member)
    if previous is not None:
        raise ValueError(
            f"duplicate C member {member!r}: signals {previous!r} and {name!r} "
            "would map to the same field"
        )
    members[member] = name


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


def _initial(signal: Signal) -> str:
    """Return the FMI ``initial`` attribute for one interface signal."""

    if signal.direction is Direction.OUTPUT and signal.initial is None:
        return "calculated"
    return "exact"


def _start_value(signal: Signal) -> str | None:
    value = signal.initial
    if value is None:
        value = _default_start(signal)
    if value is None:
        return None
    if signal.data_type is DataType.REAL:
        return _format_real(float(value))
    if signal.data_type is DataType.INTEGER:
        return str(int(value))
    if signal.data_type is DataType.BOOLEAN:
        return "true" if value else "false"
    return str(value)


def _default_start(signal: Signal) -> object | None:
    """Return the FMI-required start for a writable signal without one."""

    if signal.direction is Direction.OUTPUT:
        return None
    return {
        DataType.REAL: 0.0,
        DataType.INTEGER: 0,
        DataType.BOOLEAN: False,
        DataType.STRING: "",
    }[signal.data_type]


def _format_real(value: float) -> str:
    number = float(value)
    if number != number or number in (float("inf"), float("-inf")):
        raise ValueError(f"non-finite floating point value: {number!r}")
    return repr(number)
