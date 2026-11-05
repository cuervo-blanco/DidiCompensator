"""Checks that keep the agent docs honest.

Path rule (check a). Fenced code blocks are skipped. An inline code span is a
repository path when it has no whitespace, glob or placeholder characters
(``* ? < > { } $ | ( )``) and no ``://``, after dropping a trailing ``:LINE``
or ``:LINE-LINE`` and a trailing ``/``, and either

* contains ``/`` and starts with a checked top-level directory
  (``CHECKED_ROOTS``); other first segments such as ``build/``, ``libs/`` or
  ``dist/`` are generated or external and are ignored; or
* is a bare name, only in strict files (AGENTS.md): a root dotfile
  (``.clang-tidy``; a bare extension like ``.md`` is not a path) or a name
  with a ``PATH_SUFFIXES`` extension. It must exist at the repository root,
  so AGENTS.md always writes repo-relative paths.

Suite rule (check b). The ``## Test Suites`` section of AGENTS.md lists one
suite per line as ``- `Name` (LABELS; PLATFORM) ...``, where LABELS are
backticked labels or ``none`` and PLATFORM is ``all`` or ``Apple`` (expected
only on macOS). The names and labels must equal what this build directory
registered. The registration is read with ``ctest --show-only=json-v1`` (plus
``-C CONFIG`` for multi-config generators) from a copy of the build's
CTestTestfile.cmake tree, so the listing never rewrites the build's Testing/
logs while CTest is running this test.

Link rule (check c). Every relative Markdown link outside code resolves to an
existing file or directory, and a ``#fragment`` names a heading of the target
Markdown file (GitHub slug rules).

Symbol rule (check d). In ``SYMBOL_CHECKED`` documents, an inline code span
that is a C++ identifier, optionally ``::``-qualified and/or followed by
``()``, is a symbol when it contains ``::`` or a lowercase letter directly
followed by an uppercase one (so plain words and UPPER_CASE macros are not).
Each ``::`` component must occur as a whole word in ``*.h``, ``*.cpp``,
``CMakeLists.txt`` or ``*.py`` under ``plugin/`` or ``test/`` (this checker's
own directory excluded). ``SYMBOL_ALLOWLIST`` names the few non-code terms
that match the shape.
"""

from __future__ import annotations

import json
import re
import subprocess
import tempfile
from pathlib import Path
from typing import Dict, Iterable, List, Set, Tuple

CHECKED_ROOTS = {"plugin", "test", "docs", "scripts", "cmake", ".github", "assets"}
PATH_SUFFIXES = {
    ".md",
    ".txt",
    ".sh",
    ".py",
    ".yaml",
    ".yml",
    ".h",
    ".cpp",
    ".cmake",
    ".json",
    ".xml",
    ".html",
    ".wav",
}
SYMBOL_CHECKED = ["AGENTS.md", "docs/persistence.md", "docs/processing-architecture.md"]
# Shaped like symbols but defined outside plugin/ and test/: settings keys that
# JUCE's StandalonePluginHolder writes.
SYMBOL_ALLOWLIST = {"audioSetup", "shouldMuteInput"}
SOURCE_PATTERNS = ["*.h", "*.cpp", "CMakeLists.txt", "*.py"]
FORBIDDEN = re.compile(r"[\s*?<>{}$|()]")
LINE_SUFFIX = re.compile(r":\d+(-\d+)?$")
FENCE = re.compile(r"^\s*(```|~~~)")
INLINE_CODE = re.compile(r"(`+)(.+?)\1")
LINK = re.compile(r"(?<!!)\[[^\]]*\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")
IMAGE = re.compile(r"!\[[^\]]*\]\(([^)\s]+)\)")
HEADING = re.compile(r"^(#{1,6})\s+(.*?)\s*#*\s*$")
IDENTIFIER = re.compile(r"(?:[A-Za-z_]\w*::)*[A-Za-z_]\w*(?:\(\))?")
SUITE_LINE = re.compile(r"^- `([^`]+)` \(([^;)]*); ([^)]*)\)")


def prose_lines(text: str) -> Iterable[Tuple[int, str]]:
    """Yields (line number, line) for lines outside fenced code blocks."""
    fenced = False
    for number, line in enumerate(text.splitlines(), start=1):
        if FENCE.match(line):
            fenced = not fenced
            continue
        if not fenced:
            yield number, line


def code_spans(text: str) -> Iterable[Tuple[int, str]]:
    for number, line in prose_lines(text):
        for match in INLINE_CODE.finditer(line):
            yield number, match.group(2).strip()


def path_candidates(text: str, strict: bool) -> List[Tuple[int, str]]:
    found = []
    for number, token in code_spans(text):
        if not token or "://" in token or FORBIDDEN.search(token):
            continue
        token = LINE_SUFFIX.sub("", token).rstrip("/")
        if "/" in token:
            if token.split("/", 1)[0] in CHECKED_ROOTS:
                found.append((number, token))
        elif strict and is_root_file_name(token):
            found.append((number, token))
    return found


def is_root_file_name(token: str) -> bool:
    if re.fullmatch(r"\.\w{1,4}", token):
        return False
    if re.fullmatch(r"\.[A-Za-z][\w.-]*", token):
        return True
    return Path(token).suffix in PATH_SUFFIXES and bool(re.fullmatch(r"[\w.-]+", token))


def missing_paths(root: Path, document: Path, strict: bool) -> List[str]:
    text = document.read_text(encoding="utf-8")
    return [
        f"{document.relative_to(root)}:{number}: `{token}` does not exist"
        for number, token in path_candidates(text, strict)
        if not (root / token).exists()
    ]


def symbol_candidates(text: str) -> List[Tuple[int, str]]:
    found = []
    for number, token in code_spans(text):
        if not IDENTIFIER.fullmatch(token) or token in SYMBOL_ALLOWLIST:
            continue
        if "::" in token or re.search(r"[a-z][A-Z]", token):
            found.append((number, token))
    return found


def source_words(root: Path) -> Set[str]:
    """Every identifier-like word in the plugin and test sources."""
    words: Set[str] = set()
    own = Path(__file__).resolve().parent
    for top in ("plugin", "test"):
        for pattern in SOURCE_PATTERNS:
            for path in (root / top).rglob(pattern):
                if own in path.resolve().parents:
                    continue
                text = path.read_text(encoding="utf-8", errors="replace")
                words.update(re.findall(r"\w+", text))
    return words


def missing_symbols(root: Path, document: Path, words: Set[str]) -> List[str]:
    text = document.read_text(encoding="utf-8")
    problems = []
    for number, token in symbol_candidates(text):
        parts = token[:-2] if token.endswith("()") else token
        absent = [part for part in parts.split("::") if part not in words]
        if absent:
            problems.append(
                f"{document.relative_to(root)}:{number}: `{token}` not found in "
                f"plugin/ or test/ sources ({', '.join(absent)})"
            )
    return problems


def slug(heading: str) -> str:
    text = re.sub(r"`|\*\*|__", "", heading).strip().lower()
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", text)
    text = re.sub(r"[^\w\- ]", "", text)
    return text.replace(" ", "-")


def anchors(document: Path) -> Set[str]:
    result: Set[str] = set()
    counts: Dict[str, int] = {}
    for _, line in prose_lines(document.read_text(encoding="utf-8")):
        match = HEADING.match(line)
        if not match:
            continue
        base = slug(match.group(2))
        seen = counts.get(base, 0)
        counts[base] = seen + 1
        result.add(base if seen == 0 else f"{base}-{seen}")
    return result


def broken_links(root: Path, document: Path) -> List[str]:
    problems = []
    for number, line in prose_lines(document.read_text(encoding="utf-8")):
        line = INLINE_CODE.sub("", line)
        targets = [m.group(1) for m in LINK.finditer(line)]
        targets += [m.group(1) for m in IMAGE.finditer(line)]
        for target in targets:
            if re.match(r"[a-zA-Z][\w+.-]*:", target):
                continue  # http:, https:, mailto: are not fetched
            path_part, _, fragment = target.partition("#")
            destination = (
                document if not path_part else (document.parent / path_part).resolve()
            )
            where = f"{document.relative_to(root)}:{number}: {target}"
            if not destination.exists():
                problems.append(f"{where}: missing file")
            elif fragment and destination.suffix == ".md":
                if fragment not in anchors(destination):
                    problems.append(f"{where}: missing anchor")
    return problems


def suite_list(agents: Path) -> Dict[str, Tuple[Set[str], str]]:
    """Maps suite name to (labels, platform) from the AGENTS.md Test Suites section."""
    rows: Dict[str, Tuple[Set[str], str]] = {}
    in_section = False
    found_section = False
    for _, line in prose_lines(agents.read_text(encoding="utf-8")):
        if line.startswith("## "):
            in_section = line.strip() == "## Test Suites"
            found_section = found_section or in_section
            continue
        match = SUITE_LINE.match(line) if in_section else None
        if not match:
            continue
        name = match.group(1)
        if name in rows:
            raise ValueError(f"Suite {name} is listed twice")
        labels_text = match.group(2).strip()
        labels = set(re.findall(r"`([^`]+)`", labels_text))
        if not labels and labels_text != "none":
            raise ValueError(f"Suite {name}: labels must be backticked or 'none'")
        rows[name] = (labels, match.group(3).strip())
    if not found_section or not rows:
        raise ValueError(f"{agents.name} has no '## Test Suites' list")
    return rows


def expected_suites(
    listed: Dict[str, Tuple[Set[str], str]], platform: str
) -> Dict[str, Set[str]]:
    expected = {}
    for name, (labels, condition) in listed.items():
        if condition not in ("all", "Apple"):
            raise ValueError(f"Suite {name}: platform must be 'all' or 'Apple'")
        if condition == "all" or platform == "darwin":
            expected[name] = labels
    return expected


def registered_suites(listing: dict) -> Dict[str, Set[str]]:
    """Maps suite name to labels from `ctest --show-only=json-v1` output."""
    suites = {}
    for test in listing["tests"]:
        labels: Set[str] = set()
        for prop in test.get("properties", []):
            if prop["name"] == "LABELS":
                labels = set(prop["value"])
        suites[test["name"]] = labels
    return suites


def suite_differences(
    documented: Dict[str, Set[str]], registered: Dict[str, Set[str]]
) -> List[str]:
    problems = [
        f"{name}: registered but missing from the AGENTS.md suite list"
        for name in sorted(registered.keys() - documented.keys())
    ]
    problems += [
        f"{name}: in the AGENTS.md suite list but not registered"
        for name in sorted(documented.keys() - registered.keys())
    ]
    problems += [
        f"{name}: labels {sorted(documented[name])} != registered {sorted(registered[name])}"
        for name in sorted(documented.keys() & registered.keys())
        if documented[name] != registered[name]
    ]
    return problems


def read_registration(ctest: str, build_dir: Path, config: str = "") -> dict:
    """Lists the build's tests from a copy of its CTestTestfile.cmake tree."""
    with tempfile.TemporaryDirectory() as scratch:
        pending = [Path(".")]
        while pending:
            relative = pending.pop()
            source = build_dir / relative / "CTestTestfile.cmake"
            if not source.exists():
                continue
            text = source.read_text(encoding="utf-8")
            for match in re.finditer(r'^subdirs\("([^"]+)"\)', text, re.MULTILINE):
                child = Path(match.group(1))
                if child.is_absolute():
                    child = child.resolve().relative_to(build_dir.resolve())
                    copy = (Path(scratch) / child).as_posix()
                    text = text.replace(match.group(0), f'subdirs("{copy}")')
                else:
                    child = relative / child
                pending.append(child)
            destination = Path(scratch) / relative / "CTestTestfile.cmake"
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_text(text, encoding="utf-8")
        if not (Path(scratch) / "CTestTestfile.cmake").exists():
            raise ValueError(
                f"{build_dir} has no CTestTestfile.cmake; configure it first"
            )
        command = [ctest, "--test-dir", scratch, "--show-only=json-v1"]
        if config:
            command += ["-C", config]
        output = subprocess.run(
            command, check=True, capture_output=True, text=True
        ).stdout
    return json.loads(output)


def documents(root: Path) -> Tuple[List[Path], List[Path]]:
    """(path-checked documents, link-checked documents)."""
    docs = root / "docs"
    path_checked = [root / "AGENTS.md", root / "README.md"] + sorted(docs.glob("*.md"))
    link_checked = (
        [root / "AGENTS.md", root / "README.md"]
        + sorted(docs.rglob("*.md"))
        + sorted((root / "test").rglob("*.md"))
    )
    return path_checked, link_checked
