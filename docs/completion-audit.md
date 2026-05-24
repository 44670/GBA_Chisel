# Completion Audit

This audit maps the project objective to concrete artifacts in this repository.
It is not a completion claim; it records the current evidence and the known gaps
that prevent declaring the Chisel core complete.

## Working Rule

The project now uses reference-file closure as the implementation unit. A future
commit should not close only one small edge case inside a `partial` VHDL row.
When a file is selected, the whole VHDL file must be audited, all true GBA
behavior from that file must be aligned in Chisel, and validation must cover the
completed file behavior through generated Verilog before the row can move to
`complete`. Dependency-locked files may be closed together, but the combined
file set must be named before implementation and verified as one batch.

## Objective Checklist

| Requirement | Current evidence | Status |
|---|---|---|
| Primary implementation is Chisel/Scala | Sources live under `src/main/scala/`; `sbt 'runMain gba.Elaborate'` emits FIRRTL/Verilog from these sources. | Partial |
| Reference GBA VHDL files are accounted for | `docs/translation-manifest.md`; `scripts/check_manifest.py` reports all 44 qip-listed VHDL files covered. | Accounted |
| Non-GBA platform features are excluded | Manifest marks cheats, savestates, rewind/statemanager, savestate registers, and MiSTer display shader/color-output enhancement paths as excluded with reasons. | Accounted |
| `ref/` is read-only reference material | No tracked edits under `ref/`; it is untracked reference input in this workspace. | Accounted |
| Generated RTL is Verilog `.v`, not `.sv` | `src/main/scala/gba/Elaborate.scala` invokes `firtool --verilog --lowering-options=disallowPackedArrays,disallowLocalVariables,disallowPortDeclSharing`; `scripts/check_verilog_dialect.py` rejects `.sv` files and common SystemVerilog-only constructs. | Accounted |
| Verilator validates Chisel-generated RTL | `sim/verilator/Makefile` builds from `../../generated/*.v`; no VHDL files are used by the Verilator targets. | Accounted |
| CLI runner is self-contained in this repo | `sim/verilator/runner.cpp`, `sim/verilator/Makefile`, and root `gba-chisel-run` wrapper. | Accounted |
| Required GoodBoy CLI shape runs | `./gba-chisel-run --rom samples/goodBoyAdv.gba --frames 180 --screenshot out/goodboy.png --state out/goodboy.json --trace out/goodboy_trace.csv --trace-limit 200` completed and `scripts/check_goodboy_outputs.py` passed. | Smoke passed |
| PNG screenshot comes from real pixel signals | Runner only writes a non-placeholder PNG after observing `io_pixel_out_we`; checker validates PNG dimensions and non-flat pixels. | Smoke passed |
| State snapshot comes from real core state | Runner JSON records visible CPU registers, PC, debug words, frame counts, and observed pixel status. | Smoke passed |
| Trace comes from real CPU trace signals | Runner CSV records `io_trace_valid`, `io_trace_pc`, `io_trace_instr`, mixed CPU status, and visible registers. | Smoke passed |
| CPU true behavior is fully translated | Manifest CPU row remains `partial`; exported cycle metadata now includes VHDL-style data-transfer overhead, branch/refill additions for PC-changing flows, data-processing register-shift internal cycles for ARM/Thumb, and operand-dependent multiply/long-multiply timing metadata including deferred long-multiply cycle export, but most ARM/Thumb execution, full prefetch/instruction execute-cycle accumulation, and exact wait-state timing are still incomplete. | Missing |
| GPU/video true behavior is fully translated | Manifest video rows remain `partial` because `rtl/gba_gpu.vhd` is still open; `rtl/reggba_display.vhd` is complete for the display IO register package, `rtl/gba_gpu_timing.vhd` is complete for the PPU timing helper, `rtl/gba_gpu_drawer.vhd` is complete for drawer integration, `rtl/gba_gpu_colorshade.vhd` is accounted for as an excluded MiSTer post-drawer display shader, `rtl/gba_drawer_merge.vhd` is complete for layer/OBJ/backdrop priority, windows, color effects, forced blank, and final pixel-output staging, `rtl/gba_drawer_mode345.vhd` is complete for bitmap modes 3/4/5 pixel generation, `rtl/gba_drawer_mode0.vhd` is complete for regular BG tile pixel generation, `rtl/gba_drawer_mode2.vhd` is complete for affine BG pixel generation, and `rtl/gba_drawer_obj.vhd` is complete for OBJ scan/render behavior. Mode-2 low-VRAM write completion blocking now uses delayed BG2/BG3 enable state, emits `vram_cycle` while held, OBJ scan observes the visible-line HBlank-enter trigger plus live HBlank-held suppression, OBJ vertical mosaic now derives source Y from screen-line mosaic groups, BG tile and bitmap horizontal mosaic repeats now keep the source path active before cached output, regular/affine tile cache and horizontal mosaic repeat state now reset at line boundaries, OBJ horizontal mosaic repeat pixels now keep the source tile/palette pipeline active before cached output, drawer merge pixel output now uses the reference five-edge event latency, the top-level merge latch uses the delayed HBlank trigger, and the BG renderer emits every merge-visible BG lane for the current coordinate so alpha/window/lower-layer interactions are available to `DrawerMerge`. CPU wait-state and prefetch precision still affects display phase but is tracked by the CPU/MemoryMux rows, and remaining GPU wrapper integration is tracked by `rtl/gba_gpu.vhd`. | Missing |
| APU/audio true behavior is fully translated | All sound rows are now closed with full-file audit evidence and generated-RTL tests: `rtl/gba_sound.vhd`, `rtl/gba_sound_ch1.vhd`, `rtl/gba_sound_ch3.vhd`, `rtl/gba_sound_ch4.vhd`, `rtl/gba_sound_dma.vhd`, and `rtl/reggba_sound.vhd`. Non-GBA savestate persistence and turbo/fixed-rate audio buffering are documented exclusions. | Complete |
| DMA/timers/interrupt behavior is fully translated | Timer wrapper/module/register rows and DMA integration/per-channel rows are now `complete`. The DMA closure covers register-visible state, delayed starts, repeat/reload, Direct Sound/video triggers, CPU-busy arbitration, VHDL-style `dma_idle`/`dma_switch` locking and debug bits, IRQ pulses, stale-response suppression, and DMA cycle metadata through generated-RTL tests plus GoodBoy smoke evidence. Remaining CPU/display wait-state and cycle-accounting precision is tracked by the CPU, GPU timing, and MemoryMux rows rather than the closed DMA rows. | Partial |
| Memory map/cartridge behavior is fully translated | GPIO/RTC/solar/tilt cartridge peripheral, `rtl/cache.vhd`, and `rtl/gba_reservedregs.vhd` rows are now `complete`; MemoryMux remains `partial`. Visible-line low-VRAM write blocking is implemented with delayed BG enable gating and VHDL-style `vram_cycle` timing feedback, the Game Pak cache helper now matches the reference hit-only `read_done`, selected-dword miss address, invalidation, and even/odd paired-dword fill behavior, and reserved IO holes are isolated with a documented GoodBoy-compatible open-bus completion deviation from the VHDL dummy no-done helper. Exact cartridge wait-state/prefetch timing in CPU/MemoryMux, remaining video port arbitration details, and precise open-bus values remain incomplete. | Missing |
| Real ROM support beyond GoodBoy is proven | Current evidence is GoodBoy-focused plus unit tests; broader ROM compatibility is not demonstrated. | Missing |

## Current Gates

The following gates are useful evidence, but they do not prove full completion:

```sh
scripts/check_manifest.py
scripts/manifest_summary.py
scripts/check_verilog_dialect.py
make -C sim/verilator test-focused
make -C sim/verilator test-goodboy
make -C sim/verilator test
scripts/check_goodboy_outputs.py \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv \
  --frames 180
```

## Completion Decision

The objective is not complete. The strongest current evidence is that the
Chisel-generated Verilog can run `samples/goodBoyAdv.gba` for 180 frames and
emit real PNG/state/trace artifacts, but the manifest still records major
CPU/GPU/APU/DMA/memory behavior as partial or weakly verified. Do not mark the
goal complete until those manifest gaps are translated, verified, and no row
has remaining true GBA behavior listed as missing.
