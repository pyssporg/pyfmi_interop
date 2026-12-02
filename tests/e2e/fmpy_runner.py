"""Drive one packaged FMU through FMPy's external FMI 2.0 CoSimulation host.

This is test infrastructure, not a runtime endpoint.  It exists so the e2e
suite can prove that a *packaged* ``.fmu`` loads and exchanges frames without
linking the generated library directly.
"""

from __future__ import annotations

import argparse
import time
from pathlib import Path

from fmpy import extract, read_model_description
from fmpy.fmi1 import FMICallException
from fmpy.fmi2 import FMU2Slave, fmi2OK, fmi2True


def _parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser()
    parser.add_argument("--fmu", required=True, type=Path)
    parser.add_argument("--transport", default=None)
    parser.add_argument("--local-address", default=None)
    parser.add_argument("--peer-address", default=None)
    parser.add_argument("--command", type=float, default=42.0)
    parser.add_argument("--receive", action="store_true")
    parser.add_argument("--collect", action="store_true")
    parser.add_argument("--steps", type=int, default=1500)
    parser.add_argument("--step-size", type=float, default=0.01)
    parser.add_argument("--sleep", type=float, default=0.002)
    parser.add_argument("--ready-file", type=Path, default=None)
    parser.add_argument("--expect-init-error", action="store_true")
    return parser


def main(argv: list[str] | None = None) -> int:
    args = _parser().parse_args(argv)
    description = read_model_description(str(args.fmu))
    references = {
        variable.name: variable.valueReference
        for variable in description.modelVariables
    }
    unzip_directory = extract(str(args.fmu))
    slave = FMU2Slave(
        guid=description.guid,
        modelIdentifier=description.coSimulation.modelIdentifier,
        unzipDirectory=unzip_directory,
        instanceName="external-loader",
    )

    instantiated = False
    initialized = False
    try:
        slave.instantiate()
        instantiated = True
        slave.setupExperiment(startTime=0.0)
        slave.enterInitializationMode()
        for name, value in (
            ("transport", args.transport),
            ("local_address", args.local_address),
            ("peer_address", args.peer_address),
        ):
            if value is not None:
                slave.setString([references[name]], [value])

        try:
            status = slave.exitInitializationMode()
        except FMICallException as exc:
            print(f"INIT_ERROR {exc.status}", flush=True)
            return 0 if args.expect_init_error else 6
        if status != fmi2OK:
            print(f"INIT_ERROR {status}", flush=True)
            return 0 if args.expect_init_error else 6
        initialized = True
        if args.expect_init_error:
            print("INIT_OK", flush=True)
            return 1

        if args.ready_file is not None:
            args.ready_file.write_text("ready", encoding="utf-8")
        if not args.receive:
            slave.setReal([references["command"]], [args.command])

        time_value = 0.0
        status_value = 0.0
        collected: list[float] = []
        for _ in range(args.steps):
            try:
                slave.doStep(time_value, args.step_size, fmi2True)
            except FMICallException as exc:
                print(f"STEP_ERROR {exc.status}", flush=True)
                return 8
            time_value += args.step_size
            if args.receive:
                status_value = slave.getReal([references["status"]])[0]
                if args.collect:
                    if not collected or status_value != collected[-1]:
                        collected.append(status_value)
                        print(f"VALUE {status_value:.17g}", flush=True)
                elif status_value == args.command:
                    print(f"RECEIVED {status_value:.17g}", flush=True)
                    return 0
            if args.sleep:
                time.sleep(args.sleep)

        if args.receive:
            if args.collect:
                print(
                    "COLLECTED " + " ".join(f"{value:.17g}" for value in collected),
                    flush=True,
                )
                return 0
            print(f"TIMEOUT {status_value:.17g}", flush=True)
            return 1
        return 0
    finally:
        if instantiated:
            if initialized:
                try:
                    slave.terminate()
                except Exception:
                    pass
            try:
                slave.freeInstance()
            except Exception:
                pass


if __name__ == "__main__":
    raise SystemExit(main())
