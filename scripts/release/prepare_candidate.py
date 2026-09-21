"""Build an isolated macOS candidate. Protected mode requires real vendor tooling."""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET

from common import (
    BUNDLES,
    REPO,
    fingerprint,
    inventory,
    now,
    sha256,
    tree_digest,
    write_json,
)


DESTINATIONS = {
    "Standalone": "Applications/DidiCompensator.app",
    "VST3": "Library/Audio/Plug-Ins/VST3/DidiCompensator.vst3",
    "AU": "Library/Audio/Plug-Ins/Components/DidiCompensator.component",
    "AAX": "Library/Application Support/Avid/Audio/Plug-Ins/DidiCompensator.aaxplugin",
}
REQUIRED_PROTECTED = (
    "DIDICOMPENSATOR_PACE_ADAPTER",
    "DIDICOMPENSATOR_PACE_INTEGRATION",
    "DIDICOMPENSATOR_MACOS_APP_SIGN_IDENTITY",
    "DIDICOMPENSATOR_MACOS_INSTALLER_SIGN_IDENTITY",
    "DIDICOMPENSATOR_MACOS_TEAM_ID",
    "DIDICOMPENSATOR_MACOS_NOTARY_PROFILE",
)


def protected_preflight(env):
    missing = [key for key in REQUIRED_PROTECTED if not env.get(key)]
    if missing:
        raise ValueError("Protected release blocked; configure " + ", ".join(missing))
    adapter = Path(env[REQUIRED_PROTECTED[0]])
    if (
        not adapter.is_absolute()
        or not adapter.is_file()
        or not os.access(adapter, os.X_OK)
    ):
        raise ValueError("PACE adapter must be an absolute path to an executable")
    if env["DIDICOMPENSATOR_PACE_INTEGRATION"] not in (
        "Wrapper",
        "Fusion Express",
        "Fusion",
    ):
        raise ValueError("Unknown PACE integration")
    if not re.fullmatch(r"[A-Z0-9]{10}", env["DIDICOMPENSATOR_MACOS_TEAM_ID"]):
        raise ValueError("Invalid Apple team identifier")
    return adapter


def verify_package_info(path, version):
    info = ET.parse(path).getroot()
    expected = {
        "identifier": "com.didisounds.didicompensate.installer",
        "version": version,
        "install-location": "/",
        "relocatable": "false",
    }
    if info.tag != "pkg-info" or any(
        info.get(key) != value for key, value in expected.items()
    ):
        raise ValueError("Unexpected installer identity, version or destination policy")
    paths = [str(Path(bundle.get("path", ""))) for bundle in info.findall("bundle")]
    if sorted(paths) != sorted(DESTINATIONS.values()):
        raise ValueError("Installer bundle destinations differ")
    if info.find("scripts") is not None or info.findall("relocate/*"):
        raise ValueError("Unexpected installer scripts or relocation rules")


def verify_payload(package, artifacts, directory):
    subprocess.run(
        ["/usr/sbin/pkgutil", "--expand-full", str(package), str(directory)], check=True
    )
    payload = directory / "Payload"
    verify_package_info(directory / "PackageInfo", artifacts["Standalone"]["version"])
    for kind, relative in DESTINATIONS.items():
        if tree_digest(payload / relative) != artifacts[kind]["bundle_sha256"]:
            raise ValueError(f"Installer payload differs: {kind}")
    if (directory / "Scripts").exists():
        raise ValueError("Unexpected installer scripts")
    destinations = [Path(relative) for relative in DESTINATIONS.values()]
    for entry in payload.rglob("*"):
        if entry.is_file() or entry.is_symlink():
            relative = entry.relative_to(payload)
            if not any(
                destination == relative or destination in relative.parents
                for destination in destinations
            ):
                raise ValueError(f"Unexpected installer payload: {relative}")


def prepare(root, output, mode, env):
    source = inventory(root)
    version = subprocess.check_output(
        ["bash", str(REPO / "scripts/project_version.sh")], text=True
    ).strip()
    if any(item["version"] != version for item in source.values()):
        raise ValueError("Rebuild first: artifact version does not match CMake")
    adapter = protected_preflight(env) if mode == "protected" else None
    output = Path(output).resolve()
    if output.exists():
        raise ValueError(
            "Use a new output directory; existing candidates are never overwritten"
        )
    output.mkdir(parents=True)
    staged = output / "artifacts"
    for relative in BUNDLES.values():
        destination = staged / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(Path(root) / relative, destination, symlinks=True)
    protection = {"status": "unprotected"}
    if adapter:
        # The private adapter implements the actual SDK-specific protection/signing
        # order, including AAX. Never codesign over its output here.
        subprocess.run(
            [str(adapter), "protect-and-sign", str(staged)],
            env=env,
            check=True,
            timeout=1800,
        )
        subprocess.run(
            [str(adapter), "verify", str(staged)], env=env, check=True, timeout=600
        )
        team = env["DIDICOMPENSATOR_MACOS_TEAM_ID"]
        for kind, relative in BUNDLES.items():
            bundle = staged / relative
            subprocess.run(
                [
                    "/usr/bin/codesign",
                    "--verify",
                    "--deep",
                    "--strict",
                    "-R",
                    f'anchor apple generic and certificate leaf[subject.OU] = "{team}"',
                    str(bundle),
                ],
                check=True,
            )
            details = subprocess.check_output(
                ["/usr/bin/codesign", "-d", "--verbose=4", str(bundle)],
                stderr=subprocess.STDOUT,
                text=True,
            )
            if "Authority=Developer ID Application:" not in details or (
                kind == "Standalone" and "(runtime)" not in details
            ):
                raise ValueError(
                    f"Missing Developer ID or standalone hardened runtime: {kind}"
                )
        protection = {
            "status": "verified_by_adapter",
            "integration": env["DIDICOMPENSATOR_PACE_INTEGRATION"],
            "adapter_sha256": sha256(adapter),
        }
    artifacts = inventory(staged)
    if any(item["version"] != version for item in artifacts.values()):
        raise ValueError("Protection changed the product version")
    package = output / f"DidiCompensator_{version}_{mode}.pkg"
    packaging_env = env.copy()
    if not adapter:
        packaging_env.pop("DIDICOMPENSATOR_MACOS_INSTALLER_SIGN_IDENTITY", None)
    subprocess.run(
        [
            "bash",
            str(REPO / "scripts/create_macos_installer.sh"),
            str(staged),
            version,
            str(package),
        ],
        env=packaging_env,
        check=True,
    )
    expanded = output / "expanded"
    verify_payload(package, artifacts, expanded)
    shutil.rmtree(expanded)
    notarization = {"status": "not_requested"}
    if adapter:
        subprocess.run(
            ["/usr/sbin/pkgutil", "--check-signature", str(package)], check=True
        )
        result = subprocess.check_output(
            [
                "xcrun",
                "notarytool",
                "submit",
                str(package),
                "--keychain-profile",
                env["DIDICOMPENSATOR_MACOS_NOTARY_PROFILE"],
                "--wait",
                "--timeout",
                "30m",
                "--output-format",
                "json",
            ],
            text=True,
            timeout=1900,
        )
        notarization = json.loads(result)
        write_json(output / "notarization.json", notarization)
        if notarization.get("status") != "Accepted":
            raise ValueError("Notarization was not accepted")
        subprocess.run(["xcrun", "stapler", "staple", str(package)], check=True)
        subprocess.run(["xcrun", "stapler", "validate", str(package)], check=True)
        subprocess.run(
            ["/usr/sbin/spctl", "--assess", "--type", "install", str(package)],
            check=True,
        )
    if inventory(staged) != artifacts:
        raise ValueError("Artifacts changed during packaging")
    manifest = {
        "schema": 1,
        "created": now(),
        "mode": mode,
        "version": version,
        "artifacts": artifacts,
        "fingerprint": fingerprint(artifacts),
        "package": {"path": package.name, "sha256": sha256(package)},
        "protection": protection,
        "notarization": notarization,
        "payload_check": "passed",
    }
    write_json(output / "candidate.json", manifest)
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--artifact-root", required=True)
    parser.add_argument("--output-dir", required=True)
    parser.add_argument(
        "--mode", choices=("development", "protected"), default="development"
    )
    args = parser.parse_args()
    try:
        prepare(
            Path(args.artifact_root).resolve(),
            args.output_dir,
            args.mode,
            dict(os.environ),
        )
        return 0
    except (
        ValueError,
        OSError,
        KeyError,
        ET.ParseError,
        subprocess.SubprocessError,
    ) as error:
        print(f"Candidate creation failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
