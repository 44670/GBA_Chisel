#!/usr/bin/env python3
"""Validate GoodBoy runner PNG/state/trace artifacts."""

from argparse import ArgumentParser
from pathlib import Path
import csv
import json
import struct
import sys
import zlib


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
    if not errors:
        errors.extend(check_png_pixels(path, data, width, height))
    return errors


def paeth(left: int, up: int, up_left: int) -> int:
    estimate = left + up - up_left
    dist_left = abs(estimate - left)
    dist_up = abs(estimate - up)
    dist_up_left = abs(estimate - up_left)
    if dist_left <= dist_up and dist_left <= dist_up_left:
        return left
    if dist_up <= dist_up_left:
        return up
    return up_left


def check_png_pixels(path: Path, data: bytes, width: int, height: int) -> list[str]:
    chunks: list[bytes] = []
    offset = 8
    while offset + 8 <= len(data):
        length = struct.unpack(">I", data[offset:offset + 4])[0]
        chunk_type = data[offset + 4:offset + 8]
        chunk_data_start = offset + 8
        chunk_data_end = chunk_data_start + length
        if chunk_data_end + 4 > len(data):
            return [f"{path}: truncated PNG chunk"]
        if chunk_type == b"IDAT":
            chunks.append(data[chunk_data_start:chunk_data_end])
        offset = chunk_data_end + 4

    if not chunks:
        return [f"{path}: missing PNG IDAT data"]

    try:
        raw = zlib.decompress(b"".join(chunks))
    except zlib.error as exc:
        return [f"{path}: failed to decompress PNG IDAT data: {exc}"]

    bytes_per_pixel = 3
    stride = width * bytes_per_pixel
    expected_size = (stride + 1) * height
    if len(raw) != expected_size:
        return [f"{path}: expected {expected_size} decompressed bytes, got {len(raw)}"]

    previous = bytearray(stride)
    unique_colors: set[bytes] = set()
    cursor = 0
    for _ in range(height):
        filter_type = raw[cursor]
        cursor += 1
        row = bytearray(raw[cursor:cursor + stride])
        cursor += stride

        for index, value in enumerate(row):
            left = row[index - bytes_per_pixel] if index >= bytes_per_pixel else 0
            up = previous[index]
            up_left = previous[index - bytes_per_pixel] if index >= bytes_per_pixel else 0
            if filter_type == 0:
                predictor = 0
            elif filter_type == 1:
                predictor = left
            elif filter_type == 2:
                predictor = up
            elif filter_type == 3:
                predictor = (left + up) // 2
            elif filter_type == 4:
                predictor = paeth(left, up, up_left)
            else:
                return [f"{path}: unsupported PNG filter type {filter_type}"]
            row[index] = (value + predictor) & 0xff

        for index in range(0, stride, bytes_per_pixel):
            unique_colors.add(bytes(row[index:index + bytes_per_pixel]))
            if len(unique_colors) > 1:
                return []
        previous = row

    return [f"{path}: screenshot is a single flat color"]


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


def check_trace(path: Path, expected_rows: int) -> list[str]:
    errors: list[str] = []
    with path.open(newline="", encoding="utf-8") as handle:
        reader = csv.reader(handle)
        header = next(reader, None)
        if header != EXPECTED_TRACE_COLUMNS:
            return [f"{path}: unexpected trace header: {header}"]

        previous_cycle = -1
        rows = 0
        for row_number, row in enumerate(reader, start=2):
            rows += 1
            if len(row) != len(EXPECTED_TRACE_COLUMNS):
                errors.append(f"{path}:{row_number}: expected {len(EXPECTED_TRACE_COLUMNS)} columns, got {len(row)}")
                continue
            try:
                cycle = int(row[0], 0)
                if cycle <= previous_cycle:
                    errors.append(f"{path}:{row_number}: cycle {cycle} did not increase after {previous_cycle}")
                previous_cycle = cycle
            except ValueError:
                errors.append(f"{path}:{row_number}: invalid cycle value {row[0]!r}")
            if row[1] != "1":
                errors.append(f"{path}:{row_number}: expected valid column to be 1, got {row[1]!r}")
            for column_name, value in zip(EXPECTED_TRACE_COLUMNS[2:], row[2:]):
                try:
                    int(value, 0)
                except ValueError:
                    errors.append(f"{path}:{row_number}: invalid {column_name} value {value!r}")

    if rows == 0:
        errors.append(f"{path}: trace has no data rows")
    if rows != expected_rows:
        errors.append(f"{path}: expected {expected_rows} trace rows from state, got {rows}")
    return errors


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
        state = json.loads(args.state.read_text(encoding="utf-8"))
        errors.extend(check_trace(args.trace, state.get("trace_rows", 0)))

    if errors:
        for error in errors:
            print(error, file=sys.stderr)
        return 1

    print("GoodBoy output check passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
