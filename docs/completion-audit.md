# Completion Audit

This audit maps the project objective to concrete artifacts in this repository.
It records the file-closure evidence for the GoodBoy-first Chisel core and the
remaining validation risk outside that target.

## Working Rule

The project now uses reference-file closure as the implementation unit. A future
commit should not close only one small edge case inside a `partial` VHDL row.
When a file is selected, the whole VHDL file must be audited, all true GBA
behavior from that file must be aligned in Chisel, and validation must cover the
completed file behavior through generated Verilog before the row can move to
`complete`. Dependency-locked files may be closed together, but the combined
file set must be named before implementation and verified as one batch.

## CPU File Audit

Selected row: `rtl/gba_cpu.vhd`.

Reference material read for this batch: `ref/GBA_MiSTer/rtl/gba_cpu.vhd`,
`src/main/scala/gba/cpu/GbaCpu.scala`, all current Chisel CPU helper modules,
the CPU-focused Verilator tests, and the existing SystemVerilog translation
`../GBA_SystemVerilog/rtl_sv/gba_cpu.sv` as a line-by-line behavioral aid.

The CPU closure checklist is:

- Account for reset/default state, CPSR flags, CPU mode, Thumb state, HALT,
  WAITCNT-derived wait tables, PC, visible r0-r14 debug state, SPSR banks, and
  FIQ/IRQ/SVC/abort/undefined banked registers.
- Preserve the VHDL fetch/decode/execute contract: fetch request holding,
  pending fetch cancellation on jumps, decode staging, condition-skip behavior,
  execute-start/calc-done ordering, CPU bus idle visibility during DMA, and
  execute-bus arbitration against the instruction fetch buffer.
- Cover all ARM decode classes: data processing, MRS/MSR, multiply and long
  multiply, SWP/SWPB, halfword/signed transfers, single data transfers, block
  transfers, B/BL/BX, SWI, undefined instructions, and absent coprocessor
  exceptions.
- Cover all Thumb decode classes by their VHDL mappings: format 0
  shift/add/sub, immediate operations, ALU/multiply, high-register/BX,
  PC-relative load, register-offset load/store, signed load/halfword store,
  immediate load/store, SP-relative load/store, load address, SP adjust,
  PUSH/POP, multiple transfer, conditional/unconditional branches, SWI, and
  long branch with link.
- Match bus-visible effects: address alignment and `bus_lowbits`, access size,
  byte enables, read/write direction, store data including PC-relative store
  values, writeback suppression, open-bus `lastread` updates, `PC_in_BIOS`,
  `done`, `jump_out`, and DMA-visible CPU bus busy/idle.
- Match timing-visible behavior: WAITCNT updates including SRAM and Game Pak
  regions, DMA cycle metadata, HALT six-cycle pulses, IRQ delay advancement,
  code/data/block cycle totals, branch refill totals, register-shift and
  multiply internal cycles, prefetch enable/counter add/sub/clear behavior, and
  generated `new_cycles_out` pulses.
- Match interrupt and exception side effects: delayed IRQ trigger/hold, SWI,
  undefined instruction, coprocessor-absent vectoring, LR/SPSR saves, CPSR
  restore paths through data-processing `S` PC writes and LDM `S` PC loads, and
  HALT wake on enabled pending interrupts independent of IME.
- Keep trace/debug-visible behavior coherent with the VHDL CPU debug outputs:
  fetched opcode, trace PC/status, current PC, visible registers, branch/jump
  state, and any top-level debug signal that remains exposed through Chisel.
- Exclude only platform persistence or simulation glue: VHDL savestate load/save
  buses, text-file debug writers, and `Underclock` speed-throttle input are not
  true GBA hardware behavior and must be documented as exclusions if left out.
- Focused evidence must include generated-RTL CPU instruction tests, register
  file tests, boundary/timing tests, dialect checks on `GbaCpu.v` and
  `GbaTop.v`, `test-memorymux`, `test-gba-top-debug-bus`, and GoodBoy with CPU
  trace because CPU timing affects timers, DMA, display, audio, and top-level
  execution.

## Top-Level File Audit

Selected row: `rtl/gba_top.vhd`.

Reference material read for this batch: `ref/GBA_MiSTer/rtl/gba_top.vhd`,
`src/main/scala/gba/GbaTop.scala`, completed subordinate manifest rows,
`sim/verilator/runner.cpp`, `sim/verilator/gba_top_debug_bus_test.cpp`, and
`docs/top-boundary.md`.

The top-level closure checklist is:

- Account for the public boundary: reset/on, ROM/cache, save memory, BIOS load,
  keypad, GPIO/RTC/solar/tilt/rumble, video pixels, audio, debug bus, debug
  words, CPU register state, and CPU trace outputs.
- Preserve CPU/DMA/debug bus arbitration, held memory responses, CPU bus-idle
  DMA admission, DMA cycle metadata routing, and the VHDL `last_access_dma`
  latch used for CPU/DMA open-bus source selection.
- Wire top-level timing and side effects: WAITCNT updates, halt pulses,
  interrupt flags/wake/pending, `vram_cycle` as a shared timer/APU/display cycle
  pulse, DMA settle, HBlank/VBlank/video-DMA triggers, Direct Sound requests,
  timer ticks, display status, and audio outputs.
- Wire memory and cartridge effects: Game Pak ROM reads, cache hits/misses,
  external save-memory bus, `MaxPakAddr`, `memory_remap`, save-type flags,
  BIOS writes, GPIO/RTC/solar/tilt access, and debug-visible memory state.
- Wire pixel composition: BG/bitmap scan ports, OBJ scan ports, double-buffered
  tagged OBJ overlay, OBJ windows, blend metadata, drawer merge, backdrop/color
  effects, forced blank, and RGB18 `pixel_out_*` capture.
- Exclude only non-GBA platform glue: savestates, rewind/statemanager,
  save/load bus ports, cheats, speed throttling, underclock/turbo controls,
  cycle counters, turbo-sound buffering, raw MiSTer SDRAM/softmap plumbing,
  HD/large-image output, interframe blend, maxpixels, and shade mode.
- Focused evidence must include generated-RTL top debug-bus tests, full
  generated-Verilog dialect checks, manifest checks, focused regressions,
  GoodBoy PNG/state/trace output checks, and the self-contained Verilator runner.

## Objective Checklist

| Requirement | Current evidence | Status |
|---|---|---|
| Primary implementation is Chisel/Scala | Sources live under `src/main/scala/`; `sbt 'runMain gba.Elaborate'` emits FIRRTL/Verilog from these sources. | Complete |
| Reference GBA VHDL files are accounted for | `docs/translation-manifest.md`; `scripts/check_manifest.py` reports all 44 qip-listed VHDL files covered. | Accounted |
| Non-GBA platform features are excluded | Manifest and top-boundary docs mark cheats, savestates, rewind/statemanager, savestate registers, MiSTer display shader/color-output enhancements, speed/turbo controls, and HD/large-image output as excluded with reasons. | Accounted |
| `ref/` is read-only reference material | No tracked edits under `ref/`; it is untracked reference input in this workspace. | Accounted |
| Generated RTL is Verilog `.v`, not `.sv` | `src/main/scala/gba/Elaborate.scala` invokes `firtool --verilog --lowering-options=disallowPackedArrays,disallowLocalVariables,disallowPortDeclSharing`; `scripts/check_verilog_dialect.py` rejects `.sv` files and common SystemVerilog-only constructs. | Accounted |
| Verilator validates Chisel-generated RTL | `sim/verilator/Makefile` builds from `../../generated/*.v`; no VHDL files are used by the Verilator targets. | Accounted |
| CLI runner is self-contained in this repo | `sim/verilator/runner.cpp`, `sim/verilator/Makefile`, and root `gba-chisel-run` wrapper. | Accounted |
| Required GoodBoy CLI shape runs | `./gba-chisel-run --rom samples/goodBoyAdv.gba --frames 180 --screenshot out/goodboy.png --state out/goodboy.json --trace out/goodboy_trace.csv --trace-limit 200` completed and `scripts/check_goodboy_outputs.py` passed. | Passed |
| PNG screenshot comes from real pixel signals | Runner only writes a non-placeholder PNG after observing `io_pixel_out_we`; checker validates PNG dimensions and non-flat pixels. | Passed |
| State snapshot comes from real core state | Runner JSON records visible CPU registers, PC, debug words, frame counts, and observed pixel status. | Passed |
| Trace comes from real CPU trace signals | Runner CSV records `io_trace_valid`, `io_trace_pc`, `io_trace_instr`, mixed CPU status, and visible registers. | Passed |
| CPU true behavior is fully translated | Manifest CPU row is `complete`; CPU instruction-family tests cover the implemented ARM/Thumb decode and execute surface, and the current CPU timing/fetch batch adds WAITCNT bit-14 prefetch enable, prefetch counter add/sub/clear for internal, data/SWP, and block-transfer timing, VHDL-style prefetch priority, Thumb fetch `lastread` updates, `done` pulse shaping, `PC_in_BIOS` region reporting, held fetch buffering across DMA/settle/`do_step` stalls, DMA-visible CPU bus idle from fetch-hold readiness, HALT-plus-DMA pending-fetch fill, top-level DMA admission from `!cpu.io.busIdle`, VHDL privileged `LDM^` user-bank low-register/PC suppression, and ARM `MSR CPSR_c` Thumb-bit-change jump/flush behavior. Additional generated-RTL boundary coverage now checks that DMA does not see the CPU idle before the held fetch response is buffered and that a held branch ignores a coincident stale bus response when DMA releases it. `sbt 'runMain gba.Elaborate'`, `scripts/check_verilog_dialect.py generated/GbaCpu.v generated/GbaTop.v`, `make -C sim/verilator test-cpu-boundary`, `make -C sim/verilator test-focused`, `make -C sim/verilator test-goodboy`, `scripts/check_manifest.py`, and `git diff --check` pass for this batch. The CPU file is closed: the final fetch/decode/execute proof reconciles the remaining VHDL `fetch_available`, `decode_request`, jump flush/cancel, and DMA-visible `CPU_bus_idle` paths, including HALT-plus-DMA ahead-fetch grant and `new_halt` request-latch suppression. | Complete |
| GPU/video true behavior is fully translated | Dedicated GPU/video manifest rows are closed: `rtl/reggba_display.vhd`, `rtl/gba_gpu_timing.vhd`, `rtl/gba_gpu_drawer.vhd`, `rtl/gba_gpu.vhd`, `rtl/gba_gpu_colorshade.vhd` as an excluded MiSTer post-drawer display shader, `rtl/gba_drawer_merge.vhd`, `rtl/gba_drawer_mode345.vhd`, `rtl/gba_drawer_mode0.vhd`, `rtl/gba_drawer_mode2.vhd`, and `rtl/gba_drawer_obj.vhd`. The closure covers display IO registers, timing pulses, IRQ/video-DMA pulses, low-VRAM block feedback, regular/affine/bitmap BG rendering, scanline-oriented OBJ scan/render, OBJ windows, palette-backed backdrop, windows, color effects, forced blank, double-buffered tagged OBJ overlay storage, RGB18 `pixel_out_*` capture, and wrapper-level composition. GoodBoy 180-frame screenshot evidence shows the lower-left OBJ sprite visible after the OBJ scheduling fix. | Complete |
| APU/audio true behavior is fully translated | All sound rows are now closed with full-file audit evidence and generated-RTL tests: `rtl/gba_sound.vhd`, `rtl/gba_sound_ch1.vhd`, `rtl/gba_sound_ch3.vhd`, `rtl/gba_sound_ch4.vhd`, `rtl/gba_sound_dma.vhd`, and `rtl/reggba_sound.vhd`. Non-GBA savestate persistence and turbo/fixed-rate audio buffering are documented exclusions. | Complete |
| DMA/timers/interrupt behavior is fully translated | Timer wrapper/module/register rows and DMA integration/per-channel rows are `complete`. The DMA closure covers register-visible state, delayed starts, repeat/reload, Direct Sound/video triggers, CPU-busy arbitration, VHDL-style `dma_idle`/`dma_switch` locking and debug bits, IRQ pulses, stale-response suppression, DMA cycle metadata, and top-level `last_access_dma` open-bus source selection through generated-RTL tests plus GoodBoy evidence. | Complete |
| Memory map/cartridge behavior is fully translated | Memory and cartridge rows are closed: `rtl/gba_memorymux.vhd`, `rtl/cache.vhd`, `rtl/gba_bios.vhd`, RAM helpers, reserved/system IO helpers, and GPIO/RTC/solar/tilt cartridge peripheral rows are `complete`. The closure covers memory map decode, BIOS/WRAM/IWRAM/video RAM/OAM/palette access and mirrors, IO routing and open-bus handling, ROM/cache/minicache handshakes, after-pak reads, `memory_remap` ROM folding, save-memory SRAM/Flash/EEPROM behavior, tilt/GPIO decode, low-VRAM write blocking and `vram_cycle`, and MemoryMux debug-state exposure through generated-RTL tests plus GoodBoy smoke evidence. | Complete |
| Top-level integration behavior is fully translated | Manifest top row is `complete`; `GbaTop` wires CPU, DMA, MemoryMux, ROM cache, BIOS load, save-memory, GPIO/RTC/solar/tilt, keypad, display scan/render/merge, audio, IRQ/halt/timer cycle paths, debug bus, debug words, CPU registers, trace, and runner-visible pixel/audio/state outputs. The final top closure adds the VHDL `last_access_dma` latch and a generated-RTL top test that executes a BIOS DMA program, verifies the DMA copy, then verifies an unmapped read sources DMA last-read open bus. | Complete |
| Real ROM support beyond GoodBoy is proven | Current evidence is GoodBoy-focused plus generated-RTL unit and integration tests. Broader ROM compatibility is a remaining validation risk, not a listed missing VHDL behavior. | Not broadly proven |

## Final Gates

The final file-closure gate set is:

```sh
scripts/check_manifest.py
scripts/manifest_summary.py
scripts/check_verilog_dialect.py
make -C sim/verilator test-focused
make -C sim/verilator test-goodboy
scripts/check_goodboy_outputs.py \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv \
  --frames 180
```

## Completion Decision

The GoodBoy-first file-closure objective is complete when the final gates above
pass: every qip-listed VHDL file is either `complete` or explicitly `excluded`,
and no manifest row tracks remaining true GBA behavior as missing. The remaining
risk is compatibility breadth beyond `samples/goodBoyAdv.gba`, which should be
handled as future validation expansion rather than a known untranslated
reference-file gap.
