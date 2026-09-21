"""Reject release sign-off unless evidence belongs to this exact protected candidate."""

import argparse
import json
from pathlib import Path
import sys

from common import BUNDLES, fingerprint, inventory, now, sha256, write_json


def required_checks():
    checks = [
        "installer.clean_machine",
        "installer.upgrade",
        "installer.offline_launch",
    ]
    for kind in BUNDLES:
        checks += [
            f"host.{kind}.{case}"
            for case in (
                "load_reopen",
                "channels_2_4_8",
                "automation",
                "session_hold_recall",
                "performance_scope",
            )
        ]
        checks += [
            f"licensing.{kind}.{case}"
            for case in (
                "valid",
                "missing",
                "expired",
                "offline_authorized",
                "offline_unauthorized",
                "authorization_lost_during_playback",
                "multiple_instances",
                "session_recovery",
            )
        ]
        if kind != "Standalone":
            checks += [
                f"host.{kind}.offline_render",
                f"licensing.{kind}.authorization_lost_during_render",
            ]
    return checks + ["host.Standalone.device_changes", "host.Standalone.native_menus"]


def template(candidate):
    return {
        "schema": 1,
        "fingerprint": candidate["fingerprint"],
        "package_sha256": candidate["package"]["sha256"],
        "policy_reference": "",
        "supported_configurations": "",
        "checks": [
            {
                "id": check,
                "status": "pending",
                "tester": "",
                "observed": "",
                "log": "",
                "log_sha256": "",
            }
            for check in required_checks()
        ],
    }


def log_matches(entry, directory):
    try:
        directory = Path(directory).resolve()
        log = (directory / entry["log"]).resolve()
        log.relative_to(directory)
        return log.stat().st_size > 0 and sha256(log) == entry["log_sha256"]
    except (OSError, ValueError, KeyError):
        return False


def check(candidate, evidence, wrappers, evidence_directory, wrappers_directory=None):
    problems = []
    if (
        candidate.get("schema") != 1
        or evidence.get("schema") != 1
        or wrappers.get("schema") != 1
    ):
        problems.append("Unsupported evidence schema")
    identity = fingerprint(candidate.get("artifacts", {}))
    if candidate.get("fingerprint") != identity:
        problems.append("Candidate fingerprint is inconsistent")
    for name, report in (("manual", evidence), ("wrapper", wrappers)):
        if report.get("fingerprint") != identity:
            problems.append(f"Stale or missing {name} evidence")
    if wrappers.get("artifacts") != candidate.get("artifacts"):
        problems.append("Wrapper artifact inventory differs")
    if (
        candidate.get("mode") != "protected"
        or candidate.get("protection", {}).get("status") != "verified_by_adapter"
    ):
        problems.append("PACE protection has not been verified with vendor tooling")
    if candidate.get("notarization", {}).get("status") != "Accepted":
        problems.append("Apple notarization is not accepted")
    if candidate.get("payload_check") != "passed":
        problems.append("Installer payload not verified")
    if evidence.get("package_sha256") != candidate.get("package", {}).get("sha256"):
        problems.append("Installer changed since testing")
    if not evidence.get("policy_reference", "").strip():
        problems.append("Authorization/expiry policy is not approved")
    if not evidence.get("supported_configurations", "").strip():
        problems.append("Supported host/device/performance scope is not recorded")
    passed = {
        (item.get("check"), item.get("format"))
        for item in wrappers.get("results", [])
        if item.get("status") == "passed"
    }
    if not {("pluginval", "VST3"), ("pluginval", "AU"), ("auval", "AU")} <= passed:
        problems.append("Wrapper validators have not all passed")
    results = wrappers.get("results", [])
    wrapper_ids = [(entry.get("check"), entry.get("format")) for entry in results]
    if len(wrapper_ids) != len(set(wrapper_ids)):
        problems.append("Duplicate wrapper checks")
    if any(
        entry.get("status") != "passed"
        or not log_matches(entry, wrappers_directory or evidence_directory)
        for entry in results
    ):
        problems.append("Failed wrapper checks or missing/changed validator logs")
    entries = evidence.get("checks", [])
    ids = [entry.get("id") for entry in entries]
    if len(ids) != len(set(ids)):
        problems.append("Duplicate evidence IDs")
    directory = Path(evidence_directory).resolve()
    by_id = {entry.get("id"): entry for entry in entries}
    for case in required_checks():
        entry = by_id.get(case, {})
        if entry.get("status") != "passed" or not all(
            entry.get(field, "").strip()
            for field in ("tester", "observed", "log", "log_sha256")
        ):
            problems.append(f"Unverified: {case}")
            continue
        if not log_matches(entry, directory):
            problems.append(f"Missing/changed evidence log: {case}")
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate", required=True)
    parser.add_argument(
        "--template", help="Write a pending checklist, never a fabricated pass"
    )
    parser.add_argument("--evidence")
    parser.add_argument("--wrappers")
    parser.add_argument("--output")
    args = parser.parse_args()
    try:
        candidate_path = Path(args.candidate).resolve()
        candidate = json.loads(candidate_path.read_text())
        if args.template:
            write_json(args.template, template(candidate))
            return 0
        if not all((args.evidence, args.wrappers, args.output)):
            raise ValueError("Provide --evidence, --wrappers and --output")
        if inventory(candidate_path.parent / "artifacts") != candidate["artifacts"]:
            raise ValueError("Candidate bundles changed")
        package = (candidate_path.parent / candidate["package"]["path"]).resolve()
        package.relative_to(candidate_path.parent)
        if sha256(package) != candidate["package"]["sha256"]:
            raise ValueError("Candidate package changed")
        problems = check(
            candidate,
            json.loads(Path(args.evidence).read_text()),
            json.loads(Path(args.wrappers).read_text()),
            Path(args.evidence).parent,
            Path(args.wrappers).parent,
        )
        write_json(
            args.output,
            {
                "schema": 1,
                "created": now(),
                "fingerprint": candidate["fingerprint"],
                "ready": not problems,
                "blockers": problems,
            },
        )
        print("\n".join(problems) if problems else "Release evidence accepted.")
        return 1 if problems else 0
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
