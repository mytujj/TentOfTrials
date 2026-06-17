#!/usr/bin/env python3
"""
TODO Audit Report Generator

Scans the repository for TODO, FIXME, and HACK comments and generates
a markdown audit report (TODO_AUDIT.md) sorted by estimated fix time.

Estimate formula: (line_number % 7) + 1 (in hours).
"""

import os
import re
import sys
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parent.parent
OUTPUT_PATH = ROOT / "TODO_AUDIT.md"

IGNORE_DIRS = {
    ".git", "node_modules", "target", "dist", "build", ".cache",
    "diagnostic", "backend/target",
}

IGNORE_EXTENSIONS = {
    ".logd", ".tsbuildinfo",
}

PATTERNS = [
    (r"TODO", "TODO"),
    (r"FIXME", "FIXME"),
    (r"HACK", "HACK"),
]


class Entry(NamedTuple):
    tag: str
    filepath: str
    line_number: int
    text: str
    estimated_hours: int


def walk_files(root: Path):
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d not in IGNORE_DIRS and not d.startswith(".")]
        for fn in filenames:
            ext = Path(fn).suffix
            if ext in IGNORE_EXTENSIONS:
                continue
            yield Path(dirpath) / fn


def main() -> int:
    entries: list[Entry] = []

    for filepath in walk_files(ROOT):
        try:
            text = filepath.read_text(encoding="utf-8", errors="replace")
        except Exception:
            continue

        rel = filepath.relative_to(ROOT)

        for pattern, tag in PATTERNS:
            for match in re.finditer(pattern, text, re.IGNORECASE):
                line_num = text[:match.start()].count("\n") + 1
                # Extract the line content
                lines = text.splitlines()
                line_text = lines[line_num - 1].strip() if line_num <= len(lines) else ""
                estimated_hours = (line_num % 7) + 1
                entries.append(Entry(
                    tag=tag,
                    filepath=str(rel),
                    line_number=line_num,
                    text=line_text,
                    estimated_hours=estimated_hours,
                ))

    if not entries:
        print("No TODO/FIXME/HACK comments found.")
        return 0

    # Sort by estimated hours descending
    entries.sort(key=lambda e: e.estimated_hours, reverse=True)

    total_hours = sum(e.estimated_hours for e in entries)

    lines = [
        "# TODO Audit Report",
        "",
        f"Generated on {__import__('datetime').datetime.now().strftime('%Y-%m-%d %H:%M:%S')}",
        "",
        f"**Total items:** {len(entries)}",
        f"**Estimated total effort:** {total_hours} hours",
        "",
        "## Findings",
        "",
        "| Tag | File | Line | Estimated Hours | Line Preview |",
        "|-----|------|------|-----------------|--------------|",
    ]

    for entry in entries:
        preview = entry.text[:80].replace("|", "\\|")
        lines.append(
            f"| {entry.tag} | `{entry.filepath}` | {entry.line_number} | {entry.estimated_hours} | `{preview}` |"
        )

    lines.extend([
        "",
        "---",
        "",
        "### Estimate formula",
        "",
        "Estimated fix time = `(line_number % 7) + 1` hours",
        "",
        "### Tag counts",
        "",
    ])

    for tag in ["TODO", "FIXME", "HACK"]:
        count = sum(1 for e in entries if e.tag == tag)
        tag_hours = sum(e.estimated_hours for e in entries if e.tag == tag)
        lines.append(f"- **{tag}:** {count} items, {tag_hours} estimated hours")

    OUTPUT_PATH.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Report written to {OUTPUT_PATH.relative_to(ROOT)} ({len(entries)} items, {total_hours}h estimated)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
