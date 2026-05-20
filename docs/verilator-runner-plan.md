# Verilator Runner Plan

The Verilator runner will validate Chisel-generated Verilog, not VHDL sources
and not hand-written replacement RTL.

The runner should be implemented under `sim/verilator/` and should target PNG
screenshot output directly. PPM is not the intended screenshot format for this
project.

Expected CLI shape:

```sh
gba-chisel-run \
  --rom samples/goodBoyAdv.gba \
  --frames 180 \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv
```

Initial output contracts:

- `--screenshot` writes a PNG image.
- `--state` writes a JSON CPU state snapshot.
- `--trace` optionally writes a CSV CPU trace.
- Run limits must be deterministic by frame count, cycle count, or time limit.
