"""Artifact identity and subprocess helpers shared by release checks."""

import hashlib
import json
import os
from pathlib import Path
import plistlib
import signal
import subprocess
from datetime import datetime, timezone


BUNDLES = {
    "Standalone": "Standalone/DidiCompensator.app",
    "VST3": "VST3/DidiCompensator.vst3",
    "AU": "AU/DidiCompensator.component",
    "AAX": "AAX/DidiCompensator.aaxplugin",
}
REPO = Path(__file__).resolve().parents[2]


def sha256(path):
    with Path(path).open("rb") as stream:
        digest = hashlib.sha256()
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
        return digest.hexdigest()


def tree_digest(path):
    """Include names, executable bits and links, not timestamps or absolute paths."""
    path = Path(path)
    if not path.is_dir() or path.is_symlink():
        raise ValueError(f"Expected a real bundle directory: {path}")
    entries = []
    for child in sorted(path.rglob("*")):
        name = child.relative_to(path).as_posix()
        if child.is_symlink():
            child.resolve().relative_to(path.resolve())
            entries.append([name, "link", os.readlink(child)])
        elif child.is_file():
            entries.append([name, "file", child.stat().st_mode & 0o111, sha256(child)])
    if not entries:
        raise ValueError(f"Empty bundle: {path}")
    return hashlib.sha256(
        json.dumps(entries, separators=(",", ":")).encode()
    ).hexdigest()


def inventory(root):
    root = Path(root).resolve()
    result = {}
    for kind, relative in BUNDLES.items():
        bundle = root / relative
        with (bundle / "Contents/Info.plist").open("rb") as stream:
            info = plistlib.load(stream)
        executable = bundle / "Contents/MacOS" / info["CFBundleExecutable"]
        executable.resolve().relative_to(bundle)
        if not executable.is_file() or not (executable.stat().st_mode & 0o111):
            raise ValueError(f"Missing or non-executable bundle binary: {executable}")
        result[kind] = {
            "path": relative,
            "bundle_sha256": tree_digest(bundle),
            "executable_sha256": sha256(executable),
            "version": info["CFBundleShortVersionString"],
        }
    if len({item["version"] for item in result.values()}) != 1:
        raise ValueError("Bundle versions disagree")
    return result


def fingerprint(artifacts):
    return hashlib.sha256(json.dumps(artifacts, sort_keys=True).encode()).hexdigest()


def now():
    return datetime.now(timezone.utc).isoformat()


def write_json(path, value):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(value, indent=2, allow_nan=False) + "\n")
    temporary.replace(path)


def run_logged(command, log, timeout=600):
    """Never use a shell; a timeout is a failure, not a successful partial test."""
    log = Path(log)
    log.parent.mkdir(parents=True, exist_ok=True)
    try:
        with log.open("w") as stream:
            with subprocess.Popen(
                command, stdout=stream, stderr=subprocess.STDOUT, start_new_session=True
            ) as process:
                try:
                    code = process.wait(timeout=timeout)
                except subprocess.TimeoutExpired:
                    # Validators can launch a child host. Stop the whole group,
                    # not just the parent that supervises it.
                    if os.name == "posix":
                        try:
                            os.killpg(process.pid, signal.SIGKILL)
                        except ProcessLookupError:
                            pass
                    else:
                        process.kill()
                    process.wait()
                    raise
        return "passed" if code == 0 else "failed"
    except subprocess.TimeoutExpired:
        with log.open("a") as stream:
            stream.write("\nRelease check timed out.\n")
        return "failed"
    except OSError as error:
        log.write_text(str(error) + "\n")
        return "blocked"
