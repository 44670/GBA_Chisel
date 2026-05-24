#!/usr/bin/env python3
"""Summarize translation-manifest rows by status.

The completion plan needs an actionable view of incomplete rows: source file,
status, validation commands, and the remaining gap text from the manifest.  The
default output is human-readable; --json is intended for scripts.
"""

from __future__ import annotations

import argparse
from dataclasses import asdict, dataclass
import json
from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "docs" / "translation-manifest.md"
VALID_STATUSES = ("planned", "partial", "complete", "excluded", "generated")
GAP_PATTERNS = (
    r"\bremains?\b",
    r"\bremaining\b",
    r"\bincomplete\b",
    r"\buntranslated\b",
    r"\bmissing\b",
    r"\bgaps?\b",
    r"\bnot implemented\b",
    r"\bnot translated\b",
)


@dataclass(frozen=True)
class ManifestRow:
    reference_file: str
    role: str
    modules: str
    status: str
    validation: list[str]
    notes: str
    gaps: list[str]


def split_markdown_row(line: str) -> list[str]:
    """Split a simple manifest table row.

    The manifest uses one-line table rows and does not escape pipe characters
    inside cell text today. Keep this intentionally strict so malformed rows are
    easy to notice.
    """

    return [column.strip() for column in line.strip().strip("|").split("|")]


def split_validation(cell: str) -> list[str]:
    parts = [part.strip() for part in cell.split(";")]
    return [part for part in parts if part]


def strip_markdown(text: str) -> str:
    text = text.replace("<br>", " ")
    text = re.sub(r"`([^`]*)`", r"\1", text)
    text = re.sub(r"\s+", " ", text)
    return text.strip()


def extract_gaps(notes: str, status: str) -> list[str]:
    clean = strip_markdown(notes)
    if not clean:
        return []

    sentences = re.split(r"(?<=[.!?])\s+", clean)
    gaps = [
        sentence.strip()
        for sentence in sentences
        if any(re.search(pattern, sentence.lower()) for pattern in GAP_PATTERNS)
    ]
    if gaps:
        return gaps
    if status in {"partial", "planned"}:
        return ["No explicit remaining-gap sentence found in manifest notes; inspect this row before completion."]
    return []


def load_rows(path: Path) -> list[ManifestRow]:
    rows: list[ManifestRow] = []
    for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
        if not line.startswith("| `rtl/"):
            continue
        columns = split_markdown_row(line)
        if len(columns) != 6:
            raise ValueError(f"{path}:{line_number}: expected 6 table columns, found {len(columns)}")
        reference_file, role, modules, status, validation, notes = columns
        status = status.strip("`")
        if status not in VALID_STATUSES:
            raise ValueError(f"{path}:{line_number}: invalid status {status!r}")
        rows.append(
            ManifestRow(
                reference_file=reference_file.strip("`"),
                role=strip_markdown(role),
                modules=strip_markdown(modules),
                status=status,
                validation=split_validation(strip_markdown(validation)),
                notes=strip_markdown(notes),
                gaps=extract_gaps(notes, status),
            )
        )
    return rows


def print_text(rows: list[ManifestRow], statuses: set[str]) -> None:
    counts = {status: 0 for status in VALID_STATUSES}
    for row in rows:
        counts[row.status] += 1

    total = sum(counts.values())
    print(f"manifest rows: {total}")
    print(
        "statuses: "
        + ", ".join(f"{status}={counts[status]}" for status in VALID_STATUSES if counts[status])
    )

    selected = [row for row in rows if row.status in statuses]
    print(f"selected rows: {len(selected)} ({', '.join(sorted(statuses))})")
    for row in selected:
        print()
        print(f"- {row.reference_file} [{row.status}]")
        print(f"  role: {row.role}")
        print(f"  modules: {row.modules}")
        if row.validation:
            print("  validation:")
            for command in row.validation:
                print(f"    - {command}")
        if row.gaps:
            print("  remaining gaps:")
            for gap in row.gaps:
                print(f"    - {gap}")


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--manifest",
        type=Path,
        default=MANIFEST,
        help=f"manifest path (default: {MANIFEST.relative_to(ROOT)})",
    )
    parser.add_argument(
        "--status",
        action="append",
        choices=VALID_STATUSES,
        help="status to include; defaults to partial and planned",
    )
    parser.add_argument("--json", action="store_true", help="emit JSON")
    return parser.parse_args(argv)


def main(argv: list[str]) -> int:
    args = parse_args(argv)
    rows = load_rows(args.manifest)
    statuses = set(args.status or ["partial", "planned"])
    selected = [row for row in rows if row.status in statuses]

    if args.json:
        payload = {
            "manifest": str(args.manifest),
            "counts": {status: sum(1 for row in rows if row.status == status) for status in VALID_STATUSES},
            "statuses": sorted(statuses),
            "rows": [asdict(row) for row in selected],
        }
        print(json.dumps(payload, indent=2, sort_keys=True))
    else:
        print_text(rows, statuses)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
