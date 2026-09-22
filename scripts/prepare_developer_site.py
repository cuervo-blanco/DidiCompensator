#!/usr/bin/env python3
"""Finish generated Doxygen output with static, responsive diagram images."""

import argparse
import html
from html.parser import HTMLParser
from pathlib import Path
import re
import shutil


class Frame(HTMLParser):
    def __init__(self, markup):
        super().__init__()
        self.attrs = {}
        self.feed(markup)

    def handle_starttag(self, tag, attrs):
        if tag == "iframe":
            self.attrs = dict(attrs)


def responsive_diagrams(text):
    def replace(match):
        attrs = Frame(match[1]).attrs
        source = attrs.get("src", "")
        if not re.fullmatch(r"dot_[\w.-]+\.svg", source):
            return match[0]
        caption = html.unescape(re.sub(r"<[^>]+>", "", match[3])).strip()
        # Intrinsic dimensions reserve space before a lazy image loads. CSS
        # constrains its display width and preserves this aspect ratio.
        dimensions = "".join(
            f' {key}="{attrs[key]}"'
            for key in ("width", "height")
            if re.fullmatch(r"[1-9]\d*", attrs.get(key, ""))
        )
        return (
            f'<a class="diagram-link" href="{html.escape(source, quote=True)}">'
            f'<img src="{html.escape(source, quote=True)}" '
            f'alt="{html.escape(caption, quote=True)}" loading="lazy" '
            f'decoding="async"{dimensions}></a>'
            f"{match[2]}{match[3]}</div>"
        )

    return re.sub(
        r"(<iframe\b[^>]*>.*?</iframe>)(\s*<div class=\"caption\">)(.*?)</div>",
        replace,
        text,
        flags=re.DOTALL,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--html", type=Path, required=True)
    args = parser.parse_args()
    if not (args.html / "index.html").is_file():
        parser.error("Expected a generated Doxygen site containing index.html")
    for page in [args.html / "index.html", *args.html.glob("md_*.html")]:
        text = page.read_text(encoding="utf-8")
        updated = responsive_diagrams(text)
        if updated != text:
            page.write_text(updated, encoding="utf-8")
    shutil.copytree(
        args.source / "performance-data",
        args.html / "performance-data",
        dirs_exist_ok=True,
    )


if __name__ == "__main__":
    main()
