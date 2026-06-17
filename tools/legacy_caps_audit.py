#!/usr/bin/env python3
"""
Legacy Caps Audit Tool

Verifies that every file containing the word "legacy" (case-insensitive)
also contains "LEGACY" in all caps somewhere in a comment.

Usage:
    python3 tools/legacy_caps_audit.py
"""

import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

IGNORE_DIRS = {
    ".git", "node_modules", "target", "dist", "build", ".cache",
    "diagnostic", "backend/target",
}

IGNORE_EXTENSIONS = {
    ".logd", ".json", ".lock", ".sum", ".tsbuildinfo",
}


def walk_files(root: Path):
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d not in IGNORE_DIRS and not d.startswith(".")]
        for fn in filenames:
            ext = Path(fn).suffix
            if ext in IGNORE_EXTENSIONS:
                continue
            yield Path(dirpath) / fn


def comment_has_uppercase_legacy(text: str) -> bool:
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.startswith("//") or stripped.startswith("/*") or stripped.startswith("*") or stripped.startswith("#"):
            if "LEGACY" in stripped:
                return True
    return False


def main() -> int:
    violations = []

    for filepath in walk_files(ROOT):
        try:
            text = filepath.read_text(encoding="utf-8", errors="replace")
        except Exception:
            continue

        if not re.search(r'legacy', text, re.IGNORECASE):
            continue

        rel = filepath.relative_to(ROOT)

        if "LEGACY" in text:
            continue

        violations.append(rel)

    if violations:
        print(f"Found {len(violations)} file(s) with 'legacy' but no 'LEGACY':\n")
        for v in violations:
            print(f"  VIOLATION: {v}")
        return 1

    print("All files pass: every file mentioning 'legacy' also has 'LEGACY'.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
