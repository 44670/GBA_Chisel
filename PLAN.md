# GBA Chisel Completion Plan

This plan is the efficient closure path for the Chisel GBA core. It is not a
claim that the core is complete today. The project is complete only when every
required VHDL behavior listed in `docs/translation-manifest.md` is translated,
verified by generated Verilog, and no manifest row still lists remaining true
GBA hardware behavior as missing.

## Objective

Complete the Chisel/Scala implementation of the MiSTer GBA VHDL reference core
while keeping `ref/` read-only, generating Verilog `.v` through CIRCT/firtool,
and validating generated RTL through the self-contained Verilator harness.

The final deliverables are:

- Chisel source under `src/main/scala/` for all required GBA hardware behavior.
- Focused tests under `sim/verilator/` or `src/test/scala/` for each completed
  VHDL file closure.
- Reproducible generated Verilog under `generated/`.
- A self-contained Verilator CLI runner that can run `samples/goodBoyAdv.gba`
  and emit PNG, JSON state, and optional CPU trace artifacts under `out/`.
- `docs/translation-manifest.md` with every qip-listed VHDL file accounted for.
- `docs/completion-audit.md` showing no missing true GBA hardware behavior.
- Separate commits for each completed VHDL file-closure batch.

## Strategy

Do not continue with tiny edge-case patches against files that remain partial.
The efficient unit is a complete reference-file closure: choose one qip-listed
VHDL file, audit the whole file against the current Chisel implementation,
translate every true GBA behavior from that file, then validate the completed
file behavior through generated Verilog.

Some large files require integration with related reference files before they
can be proven. In that case, make the work unit a combined file-closure batch
and name every included VHDL file up front. Do not commit an intentionally
partial subset of one selected file unless the user explicitly requests an
intermediate checkpoint.

Each file-closure batch follows the same loop:

1. Pick one `planned` or `partial` VHDL file from
   `docs/translation-manifest.md`, or a small dependency-locked set of files.
2. Read the full selected VHDL file(s), related packages/register definitions,
   and the current Chisel implementation.
3. Write a file-level checklist of all remaining signals, registers, state
   machines, timing pulses, bus responses, memory effects, interrupts,
   debug-visible state, generated outputs, and non-GBA exclusions.
4. Implement the full checklist in Chisel, keeping unrelated files untouched.
5. Add focused generated-RTL Verilator coverage that exercises the completed
   file behavior, not only one newly fixed edge case.
6. Regenerate Verilog after Chisel changes.
7. Run the selected file's focused tests, required integration tests,
   `scripts/check_verilog_dialect.py`, `scripts/check_manifest.py`, and
   `git diff --check`.
8. Update `docs/translation-manifest.md` so the selected row either becomes
   `complete` or, if it is outside true GBA hardware, `excluded`.
9. Update `docs/completion-audit.md` when the file closure changes a top-level
   objective status or removes a listed gap.
10. Commit the completed file-closure batch separately.

## Global Gates

Run these before claiming any broad completion:

```sh
sbt 'runMain gba.Elaborate'
scripts/check_verilog_dialect.py generated/*.v
scripts/check_manifest.py
git diff --check
make -C sim/verilator test-focused
make -C sim/verilator test-goodboy
make -C sim/verilator test
scripts/check_goodboy_outputs.py \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv \
  --frames 180
```

Run targeted gates during file-closure work. Do not run the full expensive suite
after every edit; run it after the selected VHDL file has been fully aligned and
before commits that touch integration timing.

## Completion Rules

A manifest row may move to `complete` only when all of these are true:

- The row has no remaining true GBA hardware behavior listed as missing.
- Non-GBA platform glue is either absent from the qip scope or explicitly marked
  `excluded` with a reason.
- The Chisel implementation matches the VHDL behavior at observable boundaries:
  registers, bus response, timing pulses, interrupts, memory effects, pixel or
  audio outputs, and debug-visible state where applicable.
- Generated Verilog passes `scripts/check_verilog_dialect.py`.
- Focused Verilator tests cover the translated behavior.
- At least one integration gate covers the row when the row can affect end-to-end
  execution.
- `docs/completion-audit.md` no longer lists the row's behavior as missing.

Passing elaboration, one GoodBoy smoke run, or many focused tests is not enough
by itself. A row stays `partial` until the selected VHDL file has been audited
end to end and every true GBA behavior from that file is either implemented and
verified or explicitly excluded as non-GBA platform glue.

## Phase 0: Baseline And Instrumentation

Goal: make failures local, comparable, and cheap to investigate.

Tasks:

- Add a machine-readable manifest summary script or report that prints all
  `partial` rows, their remaining gaps, and their validation commands.
- Add a lightweight generated-RTL trace comparison workflow against
  `../GBA_SystemVerilog/` for selected cycle windows, without depending on SV
  build artifacts for this repo's normal tests.
- Extend the runner with reusable watchpoints for:
  - CPU PC and instruction windows.
  - DMA bus requests and cycle metadata.
  - VCOUNT/dot/HBlank/VBlank transitions.
  - VRAM/OAM/palette write windows.
  - audio FIFO and PSG tick events.
- Record one current baseline run:

```sh
make -C sim/verilator test-goodboy
./gba-chisel-run \
  --rom samples/goodBoyAdv.gba \
  --frames 180 \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv \
  --trace-limit 200
```

Exit criteria:

- Baseline artifacts exist and pass `scripts/check_goodboy_outputs.py`.
- Current partial rows are summarized in an actionable checklist.
- Future timing regressions can be narrowed to CPU, DMA, display, memory, or APU.

## Phase Planning Rule

The batch headings below are planning clusters that help choose an order of
attack. They are not commit boundaries. Once work starts, the selected unit must
be one complete VHDL file row, or a named set of dependency-locked file rows that
must be finished together. Do not split a selected file into multiple small
behavior commits while its manifest row remains `partial`.

## Phase 1: Timing Spine

Goal: make the shared time base trustworthy before finishing features that rely
on it.

Rows covered:

- `rtl/gba_top.vhd`
- `rtl/gba_cpu.vhd`
- `rtl/gba_dma.vhd`
- `rtl/gba_dma_module.vhd`
- `rtl/gba_timer.vhd`
- `rtl/gba_gpu_timing.vhd`
- `rtl/gba_memorymux.vhd`
- `rtl/cache.vhd`

Batch 1A: CPU/DMA/display cycle accounting

- Audit all producers of `newCycles/newCyclesValid`: CPU completed bus beats,
  HALT pulses, DMA init/read/write pulses, and MemoryMux `vram_cycle`.
- Compare Chisel pulse timing against the VHDL `gba_top.vhd`,
  `gba_cpu.vhd`, `gba_dma.vhd`, and `gba_gpu_timing.vhd` process order.
- Fix off-by-one or stale-pulse cases where display VCOUNT phase diverges from
  the SystemVerilog reference.
- Add focused tests that exercise continuous CPU beat streams, HALT, DMA, and
  held VRAM writes in one display-timing scenario.

Primary gates:

```sh
make -C sim/verilator test-cpu-boundary
make -C sim/verilator test-dma-controller
make -C sim/verilator test-display-regs
make -C sim/verilator test-memorymux
make -C sim/verilator test-goodboy
```

Batch 1B: cartridge wait-state and prefetch timing

- Translate WAITCNT-driven ROM/SRAM wait-state timing from the reference path.
- Connect cache/prefetch timing to CPU-visible cycle accounting instead of only
  data availability.
- Cover first/sequential ROM reads, non-sequential boundaries, 16-bit and
  32-bit accesses, prefetch enable/disable, and region-specific waits.

Primary gates:

```sh
make -C sim/verilator test-cache
make -C sim/verilator test-cache-softmap
make -C sim/verilator test-memorymux
make -C sim/verilator test-cpu-boundary
```

Exit criteria:

- The known GoodBoy long-cycle VCOUNT phase mismatch is either fixed or
  documented with a narrowed remaining cause.
- WAITCNT affects both data-side behavior and exported cycle metadata.
- Timer, display, DMA, and APU-visible cycle paths agree on the same time base.

## Phase 2: DMA Closure

Goal: complete DMA behavior without continuing open-ended DMA exploration.

Rows covered:

- `rtl/gba_dma.vhd`
- `rtl/gba_dma_module.vhd`
- `rtl/reggba_dma.vhd`
- relevant `rtl/gba_top.vhd`, `rtl/gba_memorymux.vhd`, and
  `rtl/gba_sound_dma.vhd` integration points.

Batch 2A: register side effects and bus responses

- Compare `reggba_dma.vhd` and `eProcReg_gba` response timing against current
  `DmaController`.
- Finish any missing count/control readback masks, byte lanes, reset precedence,
  enable-edge capture cases, and write-only/open-bus behavior.
- Cover same-cycle writes that touch CNT_L and CNT_H through unaligned accesses.

Batch 2B: bus timing and priority

- Match VHDL top-level arbitration: per-channel `dma_on`, `allow_on`,
  inter-transfer release, stale response suppression, and priority reselection.
- Cover lower-priority pending init suppression and higher-priority interruption
  opportunities between beats.
- Verify `dma_init_cycles`, `dma_first_cycles`, `dma_dword_cycles`,
  `dma_toROM`, and `dma_cycles_adrup` on read and write phases.

Batch 2C: special starts

- Finish VBlank, HBlank, Direct Sound, and video-capture start/stop behavior.
- Preserve the reference fact that DMA3 Game Pak DRQ is register-visible but its
  trigger path is commented as not implemented in the VHDL.
- Prove DMA1/DMA2 Direct Sound repeat source continuation and fixed FIFO
  destination behavior through generated RTL.

Primary gates:

```sh
make -C sim/verilator test-dma-controller
make -C sim/verilator test-sound-dma
make -C sim/verilator test-memorymux
make -C sim/verilator test-goodboy
```

Exit criteria:

- DMA rows list no remaining register, priority, timing, repeat, special-start,
  IRQ, metadata, or bus-response gaps.
- DMA can only remain partial if a concrete non-DMA dependency is named.

## Phase 3: Memory Map And Cartridge

Goal: close CPU-visible memory behavior and cartridge/save hardware.

Rows covered:

- `rtl/gba_memorymux.vhd`
- `rtl/cache.vhd`
- `rtl/gba_bios.vhd`
- `rtl/reggba_system.vhd`
- `rtl/gba_reservedregs.vhd`
- `rtl/gba_gpioRTCSolarGyro.vhd`

Batch 3A: open bus and reserved IO

- Reconcile `gba_reservedregs.vhd` done/unread behavior with BIOS and GoodBoy.
- Make open-bus values source from the correct CPU or DMA last-read path for all
  regions and access sizes.
- Cover high IO holes, display/sound/system/DMA gaps, unmapped memory, and
  current-access rotation.

Batch 3B: BIOS and internal memory edge closure

- Verify all BIOS readback cases, including PC-in-BIOS gating and final-word
  boundaries.
- Audit EWRAM/IWRAM/VRAM/OAM/palette mirrors against VHDL.
- Close any remaining video memory arbitration details shared with PPU timing.

Batch 3C: cartridge save hardware and GPIO

- Finish SRAM/Flash/EEPROM behavior not already covered, including delayed
  external-memory handshakes and banked Flash edge cases.
- Broaden RTC/calendar coverage and cartridge-specific GPIO interactions that
  are in the VHDL reference.
- Keep cheats, savestates, rewind, and host UI out of scope.

Primary gates:

```sh
make -C sim/verilator test-memorymux
make -C sim/verilator test-bios
make -C sim/verilator test-system-regs
make -C sim/verilator test-gpio-peripheral
make -C sim/verilator test-goodboy
```

Exit criteria:

- Memory, BIOS, system, reserved-register, cache, and GPIO rows either become
  complete or name only excluded host features.
- Real cartridge/save behavior remains in scope and is verified.

## Phase 4: PPU And Video

Goal: finish pixel correctness and video timing after the timing spine is
trustworthy.

Rows covered:

- `rtl/gba_gpu.vhd`
- `rtl/gba_gpu_timing.vhd`
- `rtl/gba_gpu_drawer.vhd`
- `rtl/gba_gpu_colorshade.vhd`
- `rtl/gba_drawer_merge.vhd`
- `rtl/gba_drawer_mode0.vhd`
- `rtl/gba_drawer_mode2.vhd`
- `rtl/gba_drawer_mode345.vhd`
- `rtl/gba_drawer_obj.vhd`
- `rtl/reggba_display.vhd`

Batch 4A: draw scheduling and memory arbitration

- Translate drawline scheduling from the VHDL rather than relying on approximate
  per-dot renderer behavior.
- Complete VRAM/OAM/palette blocking windows and scan/read contention behavior.
- Add top-level tests that seed display registers, VRAM, OAM, and palette
  through the debug bus and verify merged pixel output.

Batch 4B: layer production and merge

- Complete simultaneous BG0-BG3 production, regular/affine mixed stacks, mode
  1/2 fallback behavior, and all mode dispatch interactions.
- Finish `DrawerMerge` target selection for BG0-BG3/OBJ/backdrop with windows,
  OBJ-window, semi-transparent OBJ, and forced blank.
- Validate RGB15 and RGB18 output through the integrated top path, not only
  standalone helpers.

Batch 4C: mosaic, windows, and color effects

- Complete BG and OBJ horizontal/vertical mosaic timing, pixel reuse/cache
  behavior, and window interaction.
- Finish alpha/brightness behavior across all layer combinations.
- Add reference-inspired examples for wrapped windows, zero-size mosaics, and
  transparent fallback through lower layers and backdrop.

Batch 4D: OBJ completion

- Finish exact OBJ scan reset timing, affine/double-size edges, mosaic line
  reset, priority/OAM order, OBJ-window mask lifetime, and bitmap-mode OBJ gaps.
- Verify top-level OBJ overlay behavior across VBlank clear and same-coordinate
  collisions.

Primary gates:

```sh
make -C sim/verilator test-display-regs
make -C sim/verilator test-bitmap-renderer
make -C sim/verilator test-obj-renderer
make -C sim/verilator test-drawer-merge
make -C sim/verilator test-color-effects
make -C sim/verilator test-gba-top-debug-bus
make -C sim/verilator test-goodboy
```

Exit criteria:

- All video rows list no remaining true PPU behavior as missing.
- GoodBoy and debug-seeded top-level pixel tests prove integrated output through
  generated `GbaTop.v`.
- Any non-core MiSTer display-only behavior is explicitly excluded.

## Phase 5: CPU Instruction And Wait-State Closure

Goal: complete ARM7TDMI-visible instruction behavior and tie it to memory timing.

Rows covered:

- `rtl/gba_cpu.vhd`
- CPU-facing parts of `rtl/gba_memorymux.vhd`, `rtl/cache.vhd`,
  `rtl/gba_dma.vhd`, and `rtl/gba_timer.vhd`.

Batch 5A: instruction coverage inventory

- Build an instruction matrix from `gba_cpu.vhd` and current CPU tests:
  ARM data processing, branches, loads/stores, block transfers, multiply,
  halfword/signed transfers, swap, PSR, exceptions, Thumb formats, flags, PC
  pipeline values, and mode/bank behavior.
- Mark each instruction form as covered, uncovered, or weakly covered.

Batch 5B: missing ARM/Thumb behavior

- Implement missing instruction forms in clusters that share decode/execute
  paths.
- Cover PC-relative values, flag writes, skipped conditions, writeback hazards,
  exception return, banked registers, and invalid/reserved behavior that the VHDL
  models.

Batch 5C: CPU wait-state integration

- Make instruction/data access timing depend on MemoryMux/cache/DMA wait
  metadata exactly enough to keep display/audio/timer phase correct.
- Add trace-window comparisons against the SystemVerilog reference for selected
  BIOS and GoodBoy windows.

Primary gates:

```sh
make -C sim/verilator test-cpu-boundary
make -C sim/verilator test-cpu-arm-bl
make -C sim/verilator test-cpu-arm-block
make -C sim/verilator test-cpu-arm-halfword
make -C sim/verilator test-cpu-arm-long-multiply
make -C sim/verilator test-cpu-arm-loop
make -C sim/verilator test-cpu-arm-multiply
make -C sim/verilator test-cpu-arm-psr
make -C sim/verilator test-cpu-arm-swap
make -C sim/verilator test-cpu-arm-writeback
make -C sim/verilator test-cpu-irq
make -C sim/verilator test-cpu-swi
make -C sim/verilator test-thumb-alu
make -C sim/verilator test-thumb-bl
make -C sim/verilator test-thumb-block
make -C sim/verilator test-thumb-loadstore
make -C sim/verilator test-thumb-stack
make -C sim/verilator test-goodboy
```

Exit criteria:

- CPU row has no remaining ARM/Thumb execution or CPU timing gaps.
- Trace output is stable enough for regression comparison windows.

## Phase 6: APU And Audio

Goal: finish PSG, Direct Sound, mixer, and audio timing.

Rows covered:

- `rtl/gba_sound.vhd`
- `rtl/gba_sound_ch1.vhd`
- `rtl/gba_sound_ch3.vhd`
- `rtl/gba_sound_ch4.vhd`
- `rtl/gba_sound_dma.vhd`
- `rtl/reggba_sound.vhd`

Batch 6A: PSG frame sequencer

- Translate exact frame sequencer edges for length, sweep, envelope, and wave
  channel timing.
- Prove channel status bits, muting, trigger timing, and reset behavior through
  generated RTL.

Batch 6B: Direct Sound and DMA timing

- Close remaining FIFO, timer tick, sample request, DMA request, reset, and
  output latency behavior.
- Verify interaction with DMA1/DMA2 special starts and timer overflow ticks.

Batch 6C: top-level mixer

- Finish left/right routing, PSG volume, Direct Sound subtraction, bias/scaling,
  master enable, and registered output timing.
- Add enough audio-state artifacts or runner hooks to validate non-silent
  generated audio behavior deterministically.

Primary gates:

```sh
make -C sim/verilator test-sound-regs
make -C sim/verilator test-sound-dma
make -C sim/verilator test-psg-cycle-divider
make -C sim/verilator test-sound-square
make -C sim/verilator test-sound-wave
make -C sim/verilator test-sound-noise
make -C sim/verilator test-memorymux
make -C sim/verilator test-goodboy
```

Exit criteria:

- Audio rows list no remaining PSG, FIFO, DMA, mixer, register, or timing gaps.
- Savestate and turbosound-only hooks remain excluded.

## Phase 7: Top-Level Integration And ROM Compatibility

Goal: prove the core as a whole, not just individual modules.

Batch 7A: public boundary audit

- Compare `GbaTop` ports and behavior against `gba_top.vhd`.
- Ensure CPU, DMA, memory, PPU, APU, timers, keypad, cartridge, GPIO/RTC/solar,
  save-memory flags, debug bus, trace, pixel output, and audio output are wired.
- Document every omitted MiSTer/vendor host path as excluded.

Batch 7B: runner hardening

- Keep `gba-chisel-run` self-contained.
- Add deterministic caps by frames, cycles, trace range, and optional watchpoints.
- Keep PNG/state/trace validation strict enough to reject blank or placeholder
  output.

Batch 7C: ROM regression set

- Keep `samples/goodBoyAdv.gba` as the first target.
- Add a small legal/local regression list only when ROM artifacts are available
  in this workspace.
- For each ROM, record deterministic run length, screenshot, state, and the
  expected invariant checked by a script.

Primary gates:

```sh
make -C sim/verilator test-gba-top-debug-bus
make -C sim/verilator test-goodboy
make -C sim/verilator test-focused
make -C sim/verilator test
scripts/check_goodboy_outputs.py \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv \
  --frames 180
```

Exit criteria:

- `gba_top.vhd` row has no remaining true GBA integration gaps.
- GoodBoy artifacts are produced by generated Chisel Verilog only.
- Runner output is deterministic and validated.

## Phase 8: Final Completion Audit

Goal: prove that the project objective is actually satisfied.

Checklist:

- `scripts/check_manifest.py` reports all 44 qip-listed VHDL files covered.
- No required row in `docs/translation-manifest.md` is `planned` or `partial`.
- Every `excluded` row has a clear non-GBA reason.
- `docs/completion-audit.md` maps every objective requirement to concrete
  evidence and lists no missing true GBA behavior.
- Generated RTL is regenerated from checked-in Chisel sources.
- `scripts/check_verilog_dialect.py generated/*.v` passes.
- `make -C sim/verilator test` passes from generated Verilog.
- GoodBoy PNG/state/trace artifacts pass `scripts/check_goodboy_outputs.py`.
- `git status --short` shows only intentional tracked changes before commit.

Final command set:

```sh
sbt 'runMain gba.Elaborate'
scripts/check_verilog_dialect.py generated/*.v
scripts/check_manifest.py
make -C sim/verilator test
scripts/check_goodboy_outputs.py \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv \
  --frames 180
git diff --check
```

Only after this audit is green should the project be described as complete.

## Recommended Next File Closures

Start here to maximize progress per validation cost:

1. Close `rtl/gba_dma.vhd`, `rtl/gba_dma_module.vhd`, and `rtl/reggba_dma.vhd`
   as one dependency-locked DMA file batch, because their register behavior,
   start conditions, arbitration, and timing are not independently provable.
2. Close `rtl/cache.vhd` as a full cartridge cache/prefetch file, then close the
   remaining cartridge/open-bus portions of `rtl/gba_memorymux.vhd`.
3. Close one audio file row completely at a time, starting with
   `rtl/gba_sound_ch1.vhd`, `rtl/gba_sound_ch3.vhd`, or
   `rtl/gba_sound_ch4.vhd`; do not commit single envelope/LFSR/waveform edge
   fixes while the selected row still says `partial`.
4. Close one PPU drawer file row at a time, such as `rtl/gba_drawer_obj.vhd` or
   `rtl/gba_drawer_merge.vhd`, with complete pixel, priority, window, mosaic,
   and blend behavior for that selected file before validation.
5. Close `rtl/gba_cpu.vhd` only after an instruction/timing checklist proves the
   whole CPU file can be completed in one batch or after its hard dependencies
   are closed.

This order keeps each patch reviewable while still requiring meaningful
progress: production RTL, generated RTL, focused tests, manifest/audit updates,
and one commit for a completed VHDL file or explicitly declared file batch.
