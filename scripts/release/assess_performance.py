"""Summarize measured callback limits without turning CPU timings into DAW guarantees."""

import argparse
import csv
import io
import math
from pathlib import Path
import sys

from common import now, sha256, write_json


def read_measurements(path):
    lines = Path(path).read_text().splitlines()
    if not lines or lines[-1] != "# complete":
        raise ValueError(f"Incomplete benchmark: {path}")
    metadata = [line for line in lines if line.startswith("#")]
    if not any("build=Release sanitizer=none" in line for line in metadata):
        raise ValueError(f"Not an uninstrumented Release benchmark: {path}")
    fixture = next(
        (
            line.removeprefix("# fixture=")
            for line in metadata
            if line.startswith("# fixture=")
        ),
        "unspecified",
    )
    if fixture not in (
        "broadband_colored",
        "broadband_plus_phase_skewed_tone",
        "unspecified",
    ):
        raise ValueError("Unknown fixture")
    rows = list(
        csv.DictReader(
            io.StringIO("\n".join(line for line in lines if not line.startswith("#")))
        )
    )
    if not rows:
        raise ValueError("No measurements")
    for row in rows:
        for key, value in row.items():
            if key not in ("profile", "phase", "classification"):
                if value is None or not math.isfinite(float(value)) or float(value) < 0:
                    raise ValueError(f"Invalid {key}: {value}")
        count = int(row["callbacks"])
        deadline = float(row["deadline_ms"])
        if (
            int(row["channels"]) not in range(2, 9)
            or int(row["rate"]) not in (44100, 48000, 96000, 192000)
            or not 16 <= int(row["buffer"]) <= 2048
            or int(row["repeat"]) < 1
        ):
            raise ValueError("Invalid benchmark configuration")
        if (
            count <= 0
            or float(row["rate"]) <= 0
            or not math.isclose(
                deadline, int(row["buffer"]) * 1000 / float(row["rate"]), rel_tol=1e-7
            )
        ):
            raise ValueError("Invalid callback count/deadline")
        if row["phase"] not in ("startup", "steady", "reconfigure"):
            raise ValueError("Unknown phase")
        if row["profile"] not in ("alignment", "cascade_fir192"):
            raise ValueError("Unknown profile")
        for prefix in ("cpu", "wall"):
            if not 0 <= int(row[prefix + "_misses"]) <= count:
                raise ValueError("Invalid miss count")
            mean, p99, p999, maximum = (
                float(row[prefix + "_" + suffix + "_ms"])
                for suffix in ("mean", "p99", "p999", "max")
            )
            if not (mean <= maximum and p99 <= p999 <= maximum):
                raise ValueError("Inconsistent timing summary")
        for key in ("locked_callbacks", "learning_callbacks", "phase_active_callbacks"):
            if not 0 <= int(row[key]) <= count:
                raise ValueError("Invalid workload counter")
        if row["phase"] == "steady":
            if (
                int(row["locked_callbacks"]) != count
                or float(row["max_lag_error_samples"]) >= 0.5
                or float(row["max_residual_samples"]) >= 0.5
            ):
                raise ValueError("Steady workload failed alignment validation")
            if row["profile"] != "alignment":
                if int(row["learning_callbacks"]) == 0:
                    raise ValueError("FIR workload never learned")
                if (
                    fixture == "broadband_plus_phase_skewed_tone"
                    and int(row["phase_active_callbacks"]) == 0
                ):
                    raise ValueError("Phase Assist workload never engaged")
        row["fixture"] = fixture
    return metadata, rows


def assess(paths):
    groups, sources, machines = {}, [], set()
    for path in paths:
        metadata, rows = read_measurements(path)
        machines.add(
            tuple(
                line
                for line in metadata
                if line.startswith(("# os=", "# schema=", "# compiler="))
            )
        )
        sources.append(
            {"path": str(path), "sha256": sha256(path), "metadata": metadata}
        )
        for row in rows:
            key = tuple(
                row[field] for field in ("channels", "rate", "buffer", "profile")
            )
            groups.setdefault(key, []).append(row)
    if len(machines) != 1:
        raise ValueError(
            "Do not combine different machines, revisions or toolchains in one report"
        )
    cells = []
    for key, rows in sorted(
        groups.items(), key=lambda pair: (pair[0][3], *(int(v) for v in pair[0][:3]))
    ):
        phases = {}
        for row in rows:
            run = (row["fixture"], int(row["repeat"]))
            if row["phase"] in phases.setdefault(run, set()):
                raise ValueError("Duplicate benchmark phase/repeat")
            phases[run].add(row["phase"])
        complete = all(
            value == {"startup", "steady", "reconfigure"} for value in phases.values()
        )
        fixtures = {run[0] for run in phases}
        required = (
            {"broadband_colored"}
            if key[3] == "alignment"
            else {"broadband_colored", "broadband_plus_phase_skewed_tone"}
        )
        sufficient = (
            complete
            and required <= fixtures
            and all(
                sum(1 for run in phases if run[0] == fixture) >= 3
                for fixture in required
            )
            and all(
                int(row["callbacks"]) >= 10000
                for row in rows
                if row["phase"] == "steady"
            )
        )
        cpu = sum(int(row["cpu_misses"]) for row in rows)
        wall = sum(int(row["wall_misses"]) for row in rows)
        tail = max(
            float(row["wall_p999_ms"]) / float(row["deadline_ms"]) for row in rows
        )
        status = (
            "over_budget"
            if cpu
            else (
                "insufficient_evidence"
                if not sufficient
                else (
                    "needs_host_validation"
                    if wall
                    else "limited_headroom" if tail > 0.7 else "candidate"
                )
            )
        )
        cells.append(
            dict(
                zip(("channels", "rate", "buffer", "profile"), key),
                status=status,
                cpu_misses=cpu,
                wall_misses=wall,
                wall_p999_budget_ratio=tail,
                cpu_max_budget_ratio=max(
                    float(row["cpu_max_ms"]) / float(row["deadline_ms"]) for row in rows
                ),
                callbacks=sum(int(row["callbacks"]) for row in rows),
                complete_fixture_coverage=sufficient,
            )
        )
    return {
        "schema": 1,
        "created": now(),
        "sources": sources,
        "cells": cells,
        "scope": "Unpaced, single-instance compute evidence, not a supported DAW boundary. Protected binaries need separate host measurements.",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True)
    parser.add_argument("csv", nargs="+")
    args = parser.parse_args()
    try:
        result = assess(args.csv)
        write_json(args.output, result)
        for cell in result["cells"]:
            print(
                f'{cell["channels"]}ch {cell["rate"]}/{cell["buffer"]} {cell["profile"]}: {cell["status"]}'
            )
        return 0
    except (ValueError, OSError, KeyError, TypeError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
