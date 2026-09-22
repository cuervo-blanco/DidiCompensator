#!/usr/bin/env python3
"""Check authored diagram inputs and the generated Doxygen narrative pages."""

import argparse
from html.parser import HTMLParser
from pathlib import Path
import re
import sys
from urllib.parse import unquote, urlsplit
import xml.etree.ElementTree as ET


class Page(HTMLParser):
    def __init__(self, text):
        super().__init__()
        self.anchors = set()
        self.links = []
        self.feed(text)

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        for key in ("id", "name") if tag == "a" else ("id",):
            if attrs.get(key):
                self.anchors.add(attrs[key])
        for key in ("href", "src", "data") if tag == "object" else ("href", "src"):
            if attrs.get(key):
                self.links.append(attrs[key])


def diagram_inputs(source):
    """Return DOT files keyed by unique Graphviz graph name."""
    references = set()
    for page in source.glob("*.md"):
        references.update(re.findall(r"@dotfile\s+([\w./-]+\.dot)\b", page.read_text()))
    if not references:
        raise ValueError("No authored @dotfile illustrations found")
    diagrams = {}
    root = (source / "diagrams").resolve()
    for reference in sorted(references):
        path = (root / reference).resolve()
        if root not in path.parents or not path.is_file():
            raise ValueError(f"Missing or out-of-tree diagram: {reference}")
        match = re.search(r"\bdigraph\s+(\w+)\s*\{", path.read_text())
        if not match:
            raise ValueError(f"Expected a named digraph in {path}")
        name = match[1]
        if name in diagrams:
            raise ValueError(f"Duplicate graph name: {name}")
        diagrams[name] = path
    return diagrams


def check_site(html, diagrams):
    html = html.resolve()
    pages = [html / "index.html", *sorted(html.glob("md_*.html"))]
    if len(pages) < 2 or not pages[0].is_file():
        raise ValueError(f"Missing Doxygen narrative output in {html}")
    cache = {}

    def parsed(path):
        if path not in cache:
            cache[path] = Page(path.read_text(encoding="utf-8"))
        return cache[path]

    errors = []
    for path in pages:
        for link in set(parsed(path).links):
            parts = urlsplit(link)
            if parts.scheme or parts.netloc:
                continue
            target = (
                (path.parent / unquote(parts.path)).resolve() if parts.path else path
            )
            if html not in target.parents or not target.is_file():
                errors.append(f"{path.name}: missing local file {link}")
            elif parts.fragment and target.suffix == ".html":
                if unquote(parts.fragment) not in parsed(target).anchors:
                    errors.append(f"{path.name}: missing anchor {link}")

    # Match Graphviz titles, not Doxygen's numbered/hashed output filenames.
    rendered = set()
    for path in html.glob("*.svg"):
        try:
            root = ET.parse(path).getroot()
        except ET.ParseError as error:
            errors.append(f"Invalid SVG {path.name}: {error}")
            continue
        for group in root.findall(".//{*}g[@class='graph']"):
            title = group.find("{*}title")
            if title is not None and title.text in diagrams:
                if group.findall(".//{*}text") and root.get("viewBox"):
                    rendered.add(title.text)
    errors.extend(
        f"Diagram did not produce a labeled SVG: {name}"
        for name in diagrams.keys() - rendered
    )
    if errors:
        raise ValueError("\n".join(errors))
    return len(pages)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--html", type=Path)
    args = parser.parse_args()
    try:
        diagrams = diagram_inputs(args.source)
        print(f"Checked {len(diagrams)} authored diagram inputs")
        if args.html:
            count = check_site(args.html, diagrams)
            print(
                f"Checked {count} narrative pages, local links/anchors and rendered diagrams"
            )
    except (ValueError, OSError) as error:
        print(f"Documentation check failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
