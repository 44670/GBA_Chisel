# GBA Chisel

Chisel/Scala Game Boy Advance core translation in progress.

## Generate Verilog

```sh
sbt 'runMain gba.Elaborate'
```

This writes:

- `generated/GbaTop.fir`
- `generated/GbaTop.v`

The generated RTL target is Verilog `.v`, produced by invoking
`firtool --verilog`. SystemVerilog `.sv` is not the target output format.

## Validate Generated Verilog

```sh
verilator --lint-only generated/GbaTop.v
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
```

The current `GbaTop` is a partial behavioral core. It can boot the open BIOS,
run into `samples/goodBoyAdv.gba`, exercise CPU/DMA/VRAM/BG/OBJ paths, and emit
PNG/state/trace output through the Verilator runner. Many hardware blocks are
still incomplete; see the translation manifest for current coverage.

## Translation Tracking

The reference translation manifest is tracked in
`docs/translation-manifest.md`. It maps required `gba.qip` and `mem.qip`
entries to planned Chisel modules and records excluded non-GBA features such as
cheats, savestates, and rewind.

```sh
scripts/check_manifest.py
```

This checks that every QIP-listed VHDL file has a manifest row and that manifest
status values use the documented vocabulary.

The current top-level boundary is documented in `docs/top-boundary.md`.
Shared Chisel bus and address-map types are under `src/main/scala/gba/common/`.

## Runner Output

The Verilator CLI runner writes PNG screenshots directly from generated
`pixel_out_*` signals once real pixel events are emitted:

```sh
./gba-chisel-run \
  --rom samples/goodBoyAdv.gba \
  --frames 180 \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv
```

`--bios` is optional for the current runner, but real boot behavior requires a
16 KiB GBA BIOS image loaded through the generated core's BIOS write port. If
not supplied, the runner looks for `samples/gba_bios.bin` and then
`../gpsp/bios/open_gba_bios.bin`; it exits with an error if neither exists.
When `--frames` is used, the runner counts VBlank rising edges from the
generated display status and stops after that many observed frames. `--cycles`
still runs for a fixed number of top-level simulation ticks.
