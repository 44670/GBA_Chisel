# Verilator Runner Plan

The Verilator runner will validate Chisel-generated Verilog, not VHDL sources
and not hand-written replacement RTL.

The runner is implemented under `sim/verilator/` and targets PNG screenshot
output directly. PPM is not the intended screenshot format for this project.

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

- `--screenshot` writes a PNG image only after real `pixel_out_we` events have
  been observed. The runner must not create placeholder screenshots.
- `--state` writes a JSON CPU state snapshot.
- `--trace` optionally writes a CSV CPU trace.
- `--bios` optionally loads a 16 KiB BIOS image through the generated top-level
  BIOS write port before reset is released.
- Run limits must be deterministic by frame count, cycle count, or time limit.

Current skeleton validation:

```sh
make -C sim/verilator
make -C sim/verilator test-arm-alu
make -C sim/verilator test-arm-branch
make -C sim/verilator test-arm-condition
make -C sim/verilator test-arm-data-processing-decode
make -C sim/verilator test-arm-data-processing-execute
make -C sim/verilator test-arm-immediate
make -C sim/verilator test-arm-shifter
make -C sim/verilator test-bios
make -C sim/verilator test-cpu-boundary
make -C sim/verilator test-cpu-register-file
make -C sim/verilator test-masked-ram
make -C sim/verilator test-memorymux
make -C sim/verilator test-workram
make -C sim/verilator test-thumb-alu-decode
make -C sim/verilator test-thumb-branch-decode
make -C sim/verilator test-thumb-format0-decode
make -C sim/verilator test-thumb-immediate-decode
sim/verilator/gba-chisel-run \
  --rom samples/goodBoyAdv.gba \
  --cycles 16 \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv
```

The current placeholder core does not emit pixels, so the full command with
`--screenshot out/goodboy.png` intentionally refuses to write a fake PNG until
the GPU path is translated.
