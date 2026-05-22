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

Output contracts:

- `--screenshot` writes a PNG image only after real `pixel_out_we` events have
  been observed. The runner must not create placeholder screenshots.
- `--state` writes a JSON CPU state snapshot with the current visible
  `r0`-`r14` values, PC, trace PC/instruction, and core debug words.
- `--trace` optionally writes a CSV CPU trace with PC, instruction, mixed CPU
  status, and the current visible `r0`-`r14` values. By default the trace is
  unbounded after `--trace-start`; use `--trace-limit` for focused debug runs.
- `--bios` optionally loads a 16 KiB BIOS image through the generated top-level
  BIOS write port before reset is released.
- Run limits must be deterministic by frame count, cycle count, or time limit.

Current validation:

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
make -C sim/verilator gba-chisel-run
make -C sim/verilator test-goodboy
make -C sim/verilator test-goodboy GOODBOY_TIMEOUT=480s
sim/verilator/gba-chisel-run \
  --rom samples/goodBoyAdv.gba \
  --frames 180 \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv \
  --trace-limit 200
scripts/check_goodboy_outputs.py \
  --state out/goodboy.json \
  --screenshot out/goodboy.png \
  --trace out/goodboy_trace.csv \
  --frames 180
```

`--cycles` may be supplied with `--frames` as a safety cap; the frame target
remains the normal stopping condition, and the runner exits nonzero if the cap
is reached before the requested frame count.

The current partial core emits real pixels through the generated top-level
pixel ports and the runner writes a PNG only after observing those events. The
core is not yet a complete GBA implementation; see
`docs/translation-manifest.md` for the remaining untranslated behavior.
