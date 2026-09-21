"""Validate exact built wrappers, recording evidence without installing anything."""

import argparse
from pathlib import Path
import sys

from common import (
    BUNDLES,
    fingerprint,
    inventory,
    now,
    run_logged,
    sha256,
    tree_digest,
    write_json,
)


def validate(root, validator, output, installed_au=None):
    root, output = Path(root).resolve(), Path(output).resolve()
    artifacts = inventory(root)
    results = []
    for kind in ("VST3", "AU"):
        log = output.parent / f"pluginval-{kind.lower()}.log"
        command = [
            str(Path(validator).resolve()),
            "--strictness-level",
            "5",
            "--sample-rates",
            "44100,48000,96000,192000",
            "--block-sizes",
            "16,32,64,128,256",
            "--random-seed",
            "20260921",
            "--timeout-ms",
            "120000",
            "--validate",
            str(root / BUNDLES[kind]),
        ]
        # AU hosts resolve component identities through the registry. Do not
        # mistake a stale installed copy for the file passed on the command line.
        status = "blocked"
        if kind != "AU" or (
            installed_au
            and tree_digest(installed_au) == artifacts["AU"]["bundle_sha256"]
        ):
            status = run_logged(command, log)
            if status == "passed":
                text = log.read_text(errors="replace")
                if not (
                    text.rstrip().endswith("SUCCESS")
                    and "Num plugins found: 1" in text
                    and "DidiCompensator" in text
                ):
                    status = "failed"
        results.append(
            {
                "check": "pluginval",
                "format": kind,
                "status": status,
                "log": log.name,
                "log_sha256": sha256(log) if status != "blocked" else "",
                "command": command,
            }
        )
    log = output.parent / "auval.log"
    status = "blocked"
    if installed_au and tree_digest(installed_au) == artifacts["AU"]["bundle_sha256"]:
        status = run_logged(["/usr/bin/auval", "-v", "aufx", "DDCP", "DIDI"], log)
        if status == "passed" and "AU VALIDATION SUCCEEDED" not in log.read_text(
            errors="replace"
        ):
            status = "failed"
    results.append(
        {
            "check": "auval",
            "format": "AU",
            "status": status,
            "log": log.name,
            "log_sha256": sha256(log) if status != "blocked" else "",
        }
    )
    if inventory(root) != artifacts:
        raise ValueError("Artifacts changed during validation")
    report = {
        "schema": 1,
        "created": now(),
        "artifacts": artifacts,
        "fingerprint": fingerprint(artifacts),
        "results": results,
        "validator_sha256": sha256(validator),
        "scope": "Wrapper validation only; no DAW, hardware or PACE certification.",
    }
    write_json(output, report)
    return all(item["status"] == "passed" for item in results)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--artifact-root", required=True)
    parser.add_argument("--pluginval", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument(
        "--installed-au", help="Installed AU bundle; its full digest must match"
    )
    args = parser.parse_args()
    try:
        return (
            0
            if validate(
                args.artifact_root, args.pluginval, args.output, args.installed_au
            )
            else 1
        )
    except (ValueError, OSError, KeyError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
