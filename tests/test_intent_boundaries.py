"""Static intent boundaries: no ingestion, no runtime environment, no equations."""

from __future__ import annotations

import re
from pathlib import Path

import pytest

from pyfmi_interop import cli

pytestmark = pytest.mark.static

_ROOT = Path(__file__).resolve().parents[1]
_SRC = _ROOT / "src"
_PACKAGE = _SRC / "pyfmi_interop"
_RUNTIME = _SRC / "runtime"
_TRANSPORT = _SRC / "transport"


def _python_files(root: Path) -> list[Path]:
    return sorted(path for path in root.rglob("*.py") if path.is_file())


def _native_files(root: Path) -> list[Path]:
    return sorted(
        path
        for path in root.rglob("*")
        if path.is_file()
        and path.suffix in {".cpp", ".hpp", ".h"}
        and "tests" not in path.relative_to(root).parts
    )


def test_interop_imports_no_source_dialect() -> None:
    forbidden = re.compile(r"\b(?:pyfmi_sysml|pycps_sysml)\b")
    offenders = [
        str(path.relative_to(_ROOT))
        for path in _python_files(_PACKAGE)
        if forbidden.search(path.read_text(encoding="utf-8"))
    ]
    assert offenders == []


def test_cli_has_no_source_dialect_flags() -> None:
    parser = cli.build_parser()
    help_text = parser.format_help()
    assert "--sysml" not in help_text
    assert "--include" not in help_text
    assert "--step-size" not in help_text


def test_runtime_never_reads_the_process_environment() -> None:
    forbidden = re.compile(r"\b(?:std::)?getenv\s*\(")
    offenders = [
        str(path.relative_to(_ROOT))
        for root in (_RUNTIME, _TRANSPORT)
        for path in sorted(root.rglob("*"))
        if path.is_file()
        and path.suffix in {".cpp", ".hpp", ".h"}
        and forbidden.search(path.read_text(encoding="utf-8", errors="ignore"))
    ]
    assert offenders == []


def test_python_is_not_a_runtime_endpoint() -> None:
    forbidden = re.compile(r"^\s*(?:import|from)\s+(?:socket|zmq|asyncio)\b", re.MULTILINE)
    offenders = [
        str(path.relative_to(_ROOT))
        for path in _python_files(_PACKAGE)
        if forbidden.search(path.read_text(encoding="utf-8"))
    ]
    assert offenders == []


def test_fmi_artifact_source_is_declared_and_used() -> None:
    pyproject = (_ROOT / "pyproject.toml").read_text(encoding="utf-8")
    assert re.search(
        r'"pyfmi-interfaces @ https://github\.com/pyssporg/pyfmi_interfaces/'
        r'releases/download/v[^/]+/pyfmi_interfaces-[^"]+\.whl"',
        pyproject,
    )

    packaging = (_PACKAGE / "core" / "packaging.py").read_text(encoding="utf-8")
    assert re.search(
        r"(?:from\s+pyfmi_interfaces\.model_description|"
        r"import\s+pyfmi_interfaces\.model_description)",
        packaging,
    )


def test_deleted_adapter_modules_are_gone() -> None:
    for name in ("adapter.py", "adapter_model.py", "adapter_render.py", "channel.py"):
        assert not (_PACKAGE / "core" / name).exists(), name

    forbidden = re.compile(
        r"\b(?:AdapterModel|adapter_from_reduction|write_adapter_tree|"
        r"adapter_model|adapter_render)\b"
    )
    offenders = [
        str(path.relative_to(_ROOT))
        for path in _python_files(_PACKAGE)
        if forbidden.search(path.read_text(encoding="utf-8"))
    ]
    assert offenders == []


def test_no_channel_mode_symbol_remains() -> None:
    forbidden = re.compile(
        r"\b(?:ChannelMode|channel_mode|validate_mode|MODES)\b|"
        r"\bmode\s*[:=]|\"mode\"|'mode'"
    )
    py_offenders = [
        str(path.relative_to(_ROOT))
        for path in _python_files(_PACKAGE)
        if forbidden.search(path.read_text(encoding="utf-8"))
    ]
    native_forbidden = re.compile(r"\b(?:ChannelMode|channel_mode|fan-in|fan-out)\b")
    native_offenders = [
        str(path.relative_to(_ROOT))
        for root in (_RUNTIME, _TRANSPORT)
        for path in _native_files(root)
        if native_forbidden.search(path.read_text(encoding="utf-8", errors="ignore"))
    ]
    assert py_offenders == []
    assert native_offenders == []


def test_no_non_goal_protocol_is_implemented() -> None:
    forbidden = re.compile(r"\b(?:RPR|DIS|HLA|RTI|DCP|ED-247|ROS\s*2)\b")
    offenders = [
        str(path.relative_to(_ROOT))
        for path in _python_files(_PACKAGE)
        if forbidden.search(path.read_text(encoding="utf-8"))
    ]
    assert offenders == []


def test_generated_model_hook_is_the_only_equation_site() -> None:
    source = (_PACKAGE / "core" / "codegen" / "cpp.py").read_text(encoding="utf-8")
    assert source.count("inline void user_step(") == 1
    assert "TODO: implement the model equations" in source
