#!/usr/bin/env python3
"""Check that qip-listed VHDL files are accounted for in the manifest."""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
QIP_FILES = [
    ROOT / "ref" / "GBA_MiSTer" / "rtl" / "gba.qip",
    ROOT / "ref" / "GBA_MiSTer" / "rtl" / "mem.qip",
]
MANIFEST = ROOT / "docs" / "translation-manifest.md"
VALID_STATUSES = {"planned", "partial", "complete", "excluded", "generated"}


def qip_vhdl_files(path: Path) -> set[str]:
    text = path.read_text(encoding="utf-8")
    return set(re.findall(r"([A-Za-z0-9_]+\.vhd)", text))


def main() -> int:
    required: set[str] = set()
    for qip in QIP_FILES:
        if not qip.exists():
            print(f"missing qip file: {qip}", file=sys.stderr)
            return 2
        required.update(qip_vhdl_files(qip))

    if not MANIFEST.exists():
        print(f"missing manifest: {MANIFEST}", file=sys.stderr)
        return 2

    manifest_text = MANIFEST.read_text(encoding="utf-8")
    missing = sorted(name for name in required if f"`rtl/{name}`" not in manifest_text)
    invalid_statuses: list[tuple[int, str, str]] = []

    for line_number, line in enumerate(manifest_text.splitlines(), start=1):
        if not line.startswith("| `rtl/"):
            continue
        columns = [column.strip() for column in line.strip().strip("|").split("|")]
        if len(columns) < 4:
            continue
        reference_file = columns[0].strip("`")
        status = columns[3].strip("`")
        if status not in VALID_STATUSES:
            invalid_statuses.append((line_number, reference_file, status))

    if missing:
        print("manifest is missing qip-listed files:", file=sys.stderr)
        for name in missing:
            print(f"  {name}", file=sys.stderr)
        return 1
    if invalid_statuses:
        print("manifest has invalid status values:", file=sys.stderr)
        for line_number, reference_file, status in invalid_statuses:
            print(f"  line {line_number}: {reference_file}: {status}", file=sys.stderr)
        return 1

    print(f"manifest covers {len(required)} qip-listed VHDL files")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
