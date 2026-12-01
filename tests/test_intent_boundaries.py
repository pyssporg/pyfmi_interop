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


def test_adapter_renderer_contains_no_model_equations_or_user_step() -> None:
    source = (_PACKAGE / "core" / "adapter_render.py").read_text(encoding="utf-8")
    assert "user_step" not in source
    assert "GeneratedModelRuntime" not in source


def test_generated_model_hook_is_the_only_equation_site() -> None:
    source = (_PACKAGE / "core" / "codegen" / "cpp.py").read_text(encoding="utf-8")
    assert source.count("inline void user_step(") == 1
    assert "TODO: implement the model equations" in source
