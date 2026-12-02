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
    port_fields: list[Field] = []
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
            member = f"io.{signal.name}"
            port_fields.append(
                Field(name=signal.name, type_name=type_name, array=None, base_index=0)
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
        member = f"io.{addon.name}"
        port_fields.append(
            Field(name=addon.name, type_name=type_name, array=None, base_index=0)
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

    ports = (
        (
            PortGroup(
                name="io",
                definition="Io",
                direction=None,
                causality="output",
                fields=tuple(port_fields),
                doc=None,
                attributes=(),
            ),
        )
        if port_fields
        else ()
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
    identity = ExportIdentity(system="", direct=True, guid=model.guid)
    experiment = (
        Experiment(start_time=0, step_size=model.step_size_s)
        if model.realtime
        else None
    )
    return Reduction(
        components=(component,),
        identity=identity,
        package=model.name,
        experiment=experiment,
        generation_tool="pyfmi-interop",
    )


def instance_member(signal: Signal) -> str:
    """Return the C++ member path for ``signal`` in the generated shell.

    A parameter is stored directly on the instance; every input and output is
    stored in the generated ``io`` port.  The spelling is the same one the
    ``pyfmi_interfaces`` headers use, including keyword escaping.
    """

    from pyfmi_interfaces.c.headers import member_expression

    member = (
        signal.name
        if signal.direction is Direction.PARAMETER
        else f"io.{signal.name}"
    )
    return member_expression(member)


def addon_member(name: str) -> str:
    """Return the C++ member path for an addon output in the generated shell."""

    from pyfmi_interfaces.c.headers import member_expression

    return member_expression(f"io.{name}")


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
