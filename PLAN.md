# GBA Chisel File-Closure Plan

This plan is the execution contract for finishing the Chisel GBA core. It is not
a completion claim. The project is complete only when every required qip-listed
VHDL file in `docs/translation-manifest.md` is either:

- fully translated into Chisel and validated through generated Verilog, or
- explicitly excluded because it is non-GBA platform/emulator glue.

The implementation unit is a whole VHDL reference file. Do not continue with
one-edge-case commits inside files that still remain `partial`.

## Objective

Complete the Chisel/Scala implementation of the MiSTer GBA VHDL reference core
while keeping `ref/` read-only, generating Verilog `.v` through CIRCT/firtool,
and validating generated RTL through the self-contained Verilator harness.

Final deliverables:

- Chisel source under `src/main/scala/` for all true GBA hardware behavior.
- Focused generated-RTL tests for every closed VHDL file.
- Reproducible generated Verilog under `generated/`.
- A self-contained `gba-chisel-run` runner that can execute
  `samples/goodBoyAdv.gba` and emit PNG, JSON state, and optional CPU trace
  artifacts under `out/`.
- `docs/translation-manifest.md` with no required row left as `planned` or
  `partial`.
- `docs/completion-audit.md` with no missing true GBA hardware behavior.
- One commit per completed VHDL file closure, or per explicitly named
  dependency-locked file set.

## Core Rule

For each selected VHDL file:

1. Read the full reference file, not only the suspected missing block.
2. Read every package, register map, helper, and current Chisel module needed to
   understand that file's observable behavior.
3. Produce a file-level checklist of all remaining behavior.
4. Implement all true GBA behavior from that checklist in Chisel.
5. Add generated-RTL tests that prove the whole selected file, not just one
   newly fixed edge case.
6. Regenerate Verilog.
7. Run the file's focused gates and any required integration gates.
8. Update the manifest row to `complete`, or document a non-GBA exclusion.
9. Commit the completed file closure.

If the file cannot be proven without another incomplete file, stop and declare a
combined file-closure set before implementation. The combined set must finish
all included files before commit.

## Not Allowed

- Do not commit a narrow timing/latch/register fix while the selected file still
  knowingly remains partial.
- Do not add only tests around behavior that is already translated unless those
  tests are part of closing the whole selected file.
- Do not mark a broad row complete because elaboration passes or GoodBoy smokes.
- Do not edit `ref/`.
- Do not replace generated-Verilog validation with VHDL simulation or
  hand-written replacement RTL.
- Do not distort reasonable Chisel structure only to avoid firtool issues unless
  the required Verilog lowering options are insufficient and the deviation is
  documented.

## File Audit Template

Before editing production RTL for a selected file, record this checklist in the
manifest notes, audit notes, or a temporary working note that is folded into the
manifest before commit:

- Reference file and related package/register files read.
- Current Chisel modules that implement the file.
- Registers and reset/default behavior.
- State machines and process ordering.
- Bus request, response, wait, unread/open-bus, and byte-lane behavior.
- Memory effects and arbitration behavior.
- Timing pulses, counters, and delayed/staged signals.
- IRQ, DMA, timer, audio, video, or debug-visible side effects.
- Pixel, audio, trace, or state outputs that expose the behavior.
- Non-GBA platform hooks to exclude with source signal/module and reason.
- Focused tests required to prove the whole file.
- Integration gates required because the file affects top-level execution.

## Standard Gates

Always run these for any file closure that changes Chisel:

```sh
sbt 'runMain gba.Elaborate'
scripts/check_manifest.py
git diff --check
```

Run dialect checks on every generated file affected by the closure, always
including `generated/GbaTop.v` when the top-level elaboration changed:

```sh
scripts/check_verilog_dialect.py generated/<affected>.v generated/GbaTop.v
```

Run `make -C sim/verilator test-goodboy` when the file can affect CPU progress,
DMA, memory timing, display output, audio timing, cartridge behavior, or
top-level integration.

Before final completion, run the full gate set:

```sh
sbt 'runMain gba.Elaborate'
scripts/check_verilog_dialect.py generated/*.v
scripts/check_manifest.py
make -C sim/verilator test
make -C sim/verilator test-goodboy
scripts/check_goodboy_outputs.py \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv \
  --frames 180
git diff --check
```

## Completion Criteria For One File

A manifest row may move to `complete` only when all conditions are true:

- The full VHDL file has been audited against Chisel.
- No true GBA behavior from that file remains listed as missing.
- Any omitted behavior is documented as non-GBA platform glue with a source file
  or signal and an exclusion reason.
- The Chisel implementation matches VHDL-observable behavior at the relevant
  boundaries: registers, bus timing, memory effects, interrupts, DMA requests,
  pixel output, audio output, trace/debug state, and reset behavior.
- Focused generated-RTL Verilator tests cover the file behavior.
- Required integration gates pass.
- Generated RTL passes the Verilog dialect checker.
- `docs/translation-manifest.md` and `docs/completion-audit.md` agree with the
  new status.

## Current Partial File Queue

The queue below is ordered to maximize complete-file progress while respecting
dependencies. A later file may move earlier only if it can be closed end to end
without creating a partial intermediate commit.

| Order | File or file set | Closure target | Required evidence |
|---|---|---|---|
| 1 | `rtl/cache.vhd` | Complete cartridge cache and prefetch helper behavior, including wait-state interaction and CPU-visible timing hooks. | `test-cache`, `test-cache-softmap`, `test-memorymux`, `test-cpu-boundary`, dialect on cache/top, GoodBoy if timing changes. |
| 2 | `rtl/gba_reservedregs.vhd` | Complete reserved IO done/unread/open-bus behavior for all decoded holes and access sizes. | `test-memorymux`, any reserved-reg focused test, dialect on `MemoryMux.v` and `GbaTop.v`. |
| 3 | `rtl/gba_dma_module.vhd` plus `rtl/gba_dma.vhd` | Complete per-channel DMA state, register-visible side effects, start/repeat rules, arbitration, bus timing, IRQ, and cycle metadata as one dependency-locked DMA closure. | `test-dma-controller`, `test-memorymux`, `test-sound-dma`, dialect on DMA/top, GoodBoy. |
| 4 | `rtl/gba_sound_dma.vhd` | Complete Direct Sound FIFO, timer tick, DMA request, reset, output latency, and integration timing. | `test-sound-dma`, `test-dma-controller`, `test-memorymux`, dialect on sound/top, GoodBoy if DMA/audio timing changes. |
| 5 | `rtl/gba_sound_ch1.vhd` | Complete square channel 1/2 behavior including sweep, envelope, length, trigger, frequency, reset, status, and audio-rate timing. | `test-sound-square`, `test-sound-regs`, `test-memorymux`, dialect on square/top. |
| 6 | `rtl/gba_sound_ch3.vhd` | Complete wave channel behavior including banked wave RAM, output enable, length, sample stepping, volume, bank switching, reset, status, and audio-rate timing. | `test-sound-wave`, `test-sound-regs`, `test-memorymux`, dialect on wave/top. |
| 7 | `rtl/gba_sound_ch4.vhd` | Complete noise channel behavior including LFSR modes, frequency divider, envelope, length, trigger, polarity staging, reset, status, and audio-rate timing. | `test-sound-noise`, `test-sound-regs`, `test-memorymux`, dialect on noise/top. |
| 8 | `rtl/gba_sound.vhd` | Complete top-level APU integration, PSG cycle divider usage, mixer pipeline, Direct Sound subtraction, master enable, audio output timing, and DMA request plumbing. | `test-psg-cycle-divider`, all sound tests, `test-memorymux`, dialect on APU/top, GoodBoy. |
| 9 | `rtl/gba_gpu_colorshade.vhd` | Complete color effects and brightness/alpha math for all target combinations. | `test-color-effects`, `test-drawer-merge`, dialect on colorshade/top. |
| 10 | `rtl/gba_drawer_merge.vhd` | Complete layer/OBJ/backdrop priority, target selection, windows, OBJ-window, semi-transparent OBJ, forced blank, and RGB15/RGB18 output behavior. | `test-drawer-merge`, `test-color-effects`, `test-gba-top-debug-bus`, dialect on merge/top, GoodBoy if visible output changes. |
| 11 | `rtl/gba_drawer_mode345.vhd` | Complete bitmap modes 3/4/5 including mosaic, frame select, VRAM gaps, wrapping, transparency, and debug-seeded top output. | `test-bitmap-renderer`, `test-gba-top-debug-bus`, dialect on bitmap/top, GoodBoy. |
| 12 | `rtl/gba_drawer_mode0.vhd` | Complete regular BG tile rendering for modes 0/1 including map/tile fetch, affine interactions where referenced, mosaic, windows, priority, and transparency. | BG focused tests, `test-drawer-merge`, `test-gba-top-debug-bus`, dialect on BG/top, GoodBoy. |
| 13 | `rtl/gba_drawer_mode2.vhd` | Complete affine BG mode 2 behavior including transform stepping, wrapping, mosaic, transparency, and priority interaction. | Affine BG focused tests, `test-drawer-merge`, dialect on affine/top, GoodBoy. |
| 14 | `rtl/gba_drawer_obj.vhd` | Complete OBJ scan/render behavior including OAM order, priority, affine/double-size edges, mosaic reset/timing, OBJ-window lifetime, bitmap gaps, and same-coordinate collisions. | `test-obj-renderer`, `test-drawer-merge`, `test-gba-top-debug-bus`, dialect on OBJ/top, GoodBoy. |
| 15 | `rtl/reggba_display.vhd` | Complete display register read/write masks, byte lanes, reset/defaults, IRQ/status side effects, and unmapped display holes. | `test-display-regs`, `test-memorymux`, dialect on display regs/top. |
| 16 | `rtl/gba_gpu_timing.vhd` | Complete PPU timing, HBlank/VBlank/VCOUNT, IRQ pulses, DMA trigger timing, and display-cycle coupling. | `test-display-regs`, `test-dma-controller`, `test-gba-top-debug-bus`, dialect on timing/top, GoodBoy. |
| 17 | `rtl/gba_gpu_drawer.vhd` | Complete drawer integration and drawline scheduling across BG, OBJ, merge, memory arbitration, and output staging. | All drawer tests, `test-gba-top-debug-bus`, dialect on drawer/top, GoodBoy. |
| 18 | `rtl/gba_gpu.vhd` | Complete GPU integration across timing, registers, memory ports, drawer outputs, frame output, and top-visible video behavior. | All video tests, `test-memorymux`, `test-gba-top-debug-bus`, dialect on GPU/top, GoodBoy. |
| 19 | `rtl/gba_memorymux.vhd` | Complete memory map, open bus, wait states, cartridge/save hardware integration, video-memory arbitration, IO routing, and CPU/DMA request holding. | `test-memorymux`, memory helper tests, `test-cache`, `test-dma-controller`, `test-gba-top-debug-bus`, dialect on `MemoryMux.v`/top, GoodBoy. |
| 20 | `rtl/gba_cpu.vhd` | Complete ARM7TDMI instruction behavior, exceptions, banked state, debug outputs, prefetch, and wait-state/cycle accounting. | All CPU tests, `test-memorymux`, dialect on CPU/top, GoodBoy with trace. |
| 21 | `rtl/gba_top.vhd` | Complete top-level integration boundary after all subordinate rows are closed. | `test-gba-top-debug-bus`, `test-focused`, `test-goodboy`, final GoodBoy artifact check, dialect on all generated RTL. |

## Dependency Rules

- `rtl/gba_top.vhd` is last. It cannot be complete while CPU, DMA, memory, PPU,
  or APU rows remain partial.
- `rtl/gba_memorymux.vhd` should be closed after `rtl/cache.vhd`,
  `rtl/gba_reservedregs.vhd`, and the video/DMA interfaces it arbitrates are
  stable enough to verify.
- `rtl/gba_gpu.vhd` should be closed after its drawer, timing, color, and display
  register files are closed.
- `rtl/gba_sound.vhd` should be closed after channel and Direct Sound files are
  closed.
- `rtl/gba_cpu.vhd` should be closed after memory/cache/DMA wait behavior is
  stable enough to validate instruction timing.
- If a dependency blocks proof of the selected file, close the dependency first
  or declare a combined file set. Do not commit a partial workaround.

## Commit Shape

Every implementation commit should contain:

- Chisel source changes for one completed VHDL file or declared file set.
- Focused generated-RTL tests for that file or set.
- Regenerated Verilog for affected modules.
- Manifest update moving the row(s) to `complete` or documenting exclusions.
- Completion audit update when a top-level gap is removed.
- GoodBoy evidence when the file can affect end-to-end execution.

Commit messages should name the closed reference file, for example:

```text
Close rtl/gba_sound_ch4.vhd noise channel behavior
Close rtl/cache.vhd cartridge cache timing
Close DMA reference files
```

## Final Completion Audit

Only after all queued rows are closed should the project be described as
complete. Final audit requirements:

- `scripts/check_manifest.py` reports all 44 qip-listed VHDL files covered.
- No required row in `docs/translation-manifest.md` is `planned` or `partial`.
- Every `excluded` row has a clear non-GBA reason.
- `docs/completion-audit.md` maps every objective requirement to concrete
  evidence and lists no missing true GBA behavior.
- Generated RTL is regenerated from checked-in Chisel sources.
- `scripts/check_verilog_dialect.py generated/*.v` passes.
- `make -C sim/verilator test` passes from generated Verilog.
- GoodBoy PNG/state/trace artifacts pass `scripts/check_goodboy_outputs.py`.
- `git status --short` shows only intentional tracked changes before the final
  commit.
