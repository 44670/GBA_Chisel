#!/usr/bin/env python3
"""Reject generated RTL constructs that are not allowed in Verilog output."""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
GENERATED = ROOT / "generated"

PATTERNS: list[tuple[str, re.Pattern[str]]] = [
    ("always_ff", re.compile(r"\balways_ff\b")),
    ("logic", re.compile(r"\blogic\b")),
    ("typedef", re.compile(r"\btypedef\b")),
    ("struct", re.compile(r"\bstruct\b")),
    ("package", re.compile(r"\bpackage\b")),
    ("interface", re.compile(r"\binterface\b")),
    ("bit", re.compile(r"\bbit\b")),
    (
        "multi-dimensional net/reg declaration",
        re.compile(r"\b(?:input|output|inout|wire|reg)\b(?:\s+(?:signed|unsigned))?\s*(?:\[[^\]\n;]+\]\s*){2,}"),
    ),
    (
        "unpacked declaration array",
        re.compile(r"\b(?:input|output|inout|wire|reg)\b[^\n;]*\b[A-Za-z_][A-Za-z0-9_$]*\s+\[[^\]\n;]+\]\s*(?:;|=)"),
    ),
]


def main() -> int:
    if not GENERATED.exists():
        print(f"missing generated directory: {GENERATED}", file=sys.stderr)
        return 2

    sv_files = sorted(GENERATED.glob("*.sv"))
    if sv_files:
        print("generated RTL must use .v files, not .sv:", file=sys.stderr)
        for path in sv_files:
            print(f"  {path.relative_to(ROOT)}", file=sys.stderr)
        return 1

    findings: list[tuple[Path, int, str, str]] = []
    for path in sorted(GENERATED.glob("*.v")):
        for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
            for name, pattern in PATTERNS:
                if pattern.search(line):
                    findings.append((path, line_number, name, line.strip()))

    if findings:
        print("generated RTL contains disallowed SystemVerilog-style constructs:", file=sys.stderr)
        for path, line_number, name, line in findings:
            rel = path.relative_to(ROOT)
            print(f"  {rel}:{line_number}: {name}: {line}", file=sys.stderr)
        return 1

    print("generated RTL dialect check passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
