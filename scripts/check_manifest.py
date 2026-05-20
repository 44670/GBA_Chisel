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

    if missing:
        print("manifest is missing qip-listed files:", file=sys.stderr)
        for name in missing:
            print(f"  {name}", file=sys.stderr)
        return 1

    print(f"manifest covers {len(required)} qip-listed VHDL files")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
