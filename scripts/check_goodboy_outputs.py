#!/usr/bin/env python3
"""Validate GoodBoy runner PNG/state/trace artifacts."""

from argparse import ArgumentParser
from pathlib import Path
import csv
import json
import struct
import sys


EXPECTED_TRACE_COLUMNS = [
    "cycle",
    "valid",
    "pc",
    "instr",
    "mixed",
    "r0",
    "r1",
    "r2",
    "r3",
    "r4",
    "r5",
    "r6",
    "r7",
    "r8",
    "r9",
    "r10",
    "r11",
    "r12",
    "r13",
    "r14",
]


def check_png(path: Path, width: int, height: int) -> list[str]:
    errors: list[str] = []
    data = path.read_bytes()
    if len(data) < 33 or data[:8] != b"\x89PNG\r\n\x1a\n":
        return [f"{path}: not a PNG file"]
    ihdr_length = struct.unpack(">I", data[8:12])[0]
    ihdr_type = data[12:16]
    if ihdr_length != 13 or ihdr_type != b"IHDR":
        return [f"{path}: missing PNG IHDR chunk"]
    actual_width, actual_height, bit_depth, color_type = struct.unpack(">IIBB", data[16:26])
    if actual_width != width or actual_height != height:
        errors.append(f"{path}: expected {width}x{height}, got {actual_width}x{actual_height}")
    if bit_depth != 8 or color_type != 2:
        errors.append(f"{path}: expected 8-bit RGB PNG, got bit_depth={bit_depth} color_type={color_type}")
    return errors


def check_state(path: Path, frames: int) -> list[str]:
    errors: list[str] = []
    state = json.loads(path.read_text(encoding="utf-8"))
    if state.get("frames_requested") != frames:
        errors.append(f"{path}: expected frames_requested={frames}, got {state.get('frames_requested')}")
    if state.get("frames_observed") != frames:
        errors.append(f"{path}: expected frames_observed={frames}, got {state.get('frames_observed')}")
    if state.get("pixels_observed") is not True:
        errors.append(f"{path}: pixels_observed is not true")
    if state.get("trace_rows", 0) <= 0:
        errors.append(f"{path}: trace_rows must be positive")
    return errors


def check_trace(path: Path) -> list[str]:
    with path.open(newline="", encoding="utf-8") as handle:
        reader = csv.reader(handle)
        header = next(reader, None)
    if header != EXPECTED_TRACE_COLUMNS:
        return [f"{path}: unexpected trace header: {header}"]
    return []


def main() -> int:
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--state", required=True, type=Path)
    parser.add_argument("--screenshot", required=True, type=Path)
    parser.add_argument("--trace", required=True, type=Path)
    parser.add_argument("--frames", type=int, default=180)
    parser.add_argument("--width", type=int, default=240)
    parser.add_argument("--height", type=int, default=160)
    args = parser.parse_args()

    errors: list[str] = []
    for path in (args.state, args.screenshot, args.trace):
        if not path.exists():
            errors.append(f"missing file: {path}")
    if not errors:
        errors.extend(check_state(args.state, args.frames))
        errors.extend(check_png(args.screenshot, args.width, args.height))
        errors.extend(check_trace(args.trace))

    if errors:
        for error in errors:
            print(error, file=sys.stderr)
        return 1

    print("GoodBoy output check passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
