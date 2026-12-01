# pyfmi_interop examples

Build a two-signal `ModelSpec` plus one parameter into a packaged FMI 2.0
Co-Simulation FMU, without SysML.

## Run

From the repository root, with the repository install active:

```bash
python examples/core/compile_model.py
```

That is the whole example: it builds the `ModelSpec` by hand, generates the
C++, builds the native model, and packages `core_demo.fmu`. Everything lands
under the gitignored `build/examples/core/`:

| Path | What |
| --- | --- |
| `build/examples/core/` | generated C++ sources, CMake files, wire schema |
| `build/examples/core/build/libcore_demo.so` | native model library |
| `build/examples/core/core_demo.fmu` | packaged FMI 2.0 CoSimulation FMU |

Expected output:

```text
build/examples/core
build/examples/core/build/libcore_demo.so
build/examples/core/core_demo.fmu
```

Pass `--out DIR` to write elsewhere, for example
`python examples/core/compile_model.py --out /tmp/core_demo`.

## Setup

Build the native runtime and install the package from this repository:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
python -m venv .venv
. .venv/bin/activate
pip install -e ".[dev]"
```

`cmake`, `ninja`, and `g++` must be on `PATH`; the `protobuf` backend also
needs `protoc`. `compile_model` links against the static runtime produced by
the CMake build.
