# AGENTS.md

## Goal

Build a Chisel-based GBA core by completely re-implementing the VHDL GBA
reference behavior in Chisel, generate Verilog with CIRCT/firtool,
and validate the generated RTL with a Verilator CLI runner that can load
`samples/goodBoyAdv.gba`, run deterministically, and emit a screenshot, CPU state
snapshot, and optional CPU trace.

## Hard Constraints

- The primary source for the new core must be Chisel/Scala.
- Every VHDL file required by the GBA core must be accounted for and translated
  into equivalent Chisel behavior; do not omit CPU, GPU, APU, memory, DMA,
  timers, keypad, cartridge hardware, debug behavior, or other true GBA
  hardware behavior that exists in the reference core.
- Exclude non-GBA platform/emulator convenience features such as cheats,
  real-time save, rewind, savestates, and MiSTer/vendor UI glue. Excluded
  features must still be listed in the translation manifest with the source
  file/module and exclusion reason.
- Do not modify `ref/`; treat it as read-only reference material.
- Verilator validation must use generated Verilog from Chisel, not VHDL sources
  or hand-written replacement RTL.
- The generated RTL target is Verilog (`.v`), not SystemVerilog (`.sv`).
  Use firtool Verilog lowering options to keep generated RTL Verilog-compatible;
  do not work around FIRRTL lowering issues by distorting otherwise reasonable
  Chisel structure unless the firtool options are insufficient. The baseline
  firtool invocation must include `--verilog` and
  `--lowering-options=disallowPackedArrays,disallowLocalVariables,disallowPortDeclSharing`.
  `always_comb` output is acceptable. Any other unavoidable SystemVerilog-only
  construct emitted by firtool must be documented as a deviation with the reason
  and validation status. Run `scripts/check_verilog_dialect.py` after
  elaboration to gate generated RTL dialect drift.
- No feature may be stubbed, simplified, or removed unless it is platform-only
  MiSTer/vendor glue outside the GBA core and is explicitly isolated.
- Target `samples/goodBoyAdv.gba` first.
- Prefer a CLI runner before any WebSocket or GUI debugger.

## Reference Resources

- `ref/GBA_MiSTer/rtl/gba.qip`: main GBA VHDL core file list.
- `ref/GBA_MiSTer/rtl/mem.qip`: memory helper file list.
- `ref/GBA_MiSTer/rtl/gba_top.vhd`: core integration boundary.
- `ref/GBA_MiSTer/rtl/gba_cpu.vhd`: CPU implementation and debug signals.
- `ref/GBA_MiSTer/rtl/gba_gpu*.vhd`: framebuffer/pixel pipeline.
- `ref/GBA_MiSTer/sim/`: original VHDL simulation reference.
- `ref/GBA_MiSTer/GBA.sv`: MiSTer platform integration reference.
- `../GBA_SystemVerilog/`: existing SystemVerilog translation project.
- `../GBA_SystemVerilog/sim/verilator/`: Verilator CLI harness and output
  capture reference.
- `../GBA_SystemVerilog/scripts/`: regression and validation script reference.
- `../GBA_SystemVerilog/docs/`: translation status and GoodBoy validation notes.

## Execution Strategy

- Do not spend future work cycles only adding small edge-case tests around
  already-translated behavior. Focus on closing substantive `partial` rows from
  `docs/translation-manifest.md` and `docs/completion-audit.md`.
- For each milestone, choose one meaningful missing behavior from CPU, GPU/PPU,
  APU, DMA/timing, memory map, cartridge, or top-level integration, then
  implement the Chisel behavior and validate it. A milestone should normally
  include production RTL changes, not only a new focused test, unless the test
  exposes or protects a newly completed behavior.
- Prefer vertical slices that move real ROM execution closer to reference
  behavior, such as DMA wait scheduling, CPU/display cycle accounting, PPU
  layer/window/blend completeness, PSG frame-sequencer timing, cartridge
  wait/prefetch/open-bus behavior, or broader real-ROM compatibility.
- Before editing, inspect the relevant VHDL source and current Chisel module,
  identify the exact missing behavior, and keep the change scoped to that
  behavior. Update `docs/translation-manifest.md` when the translated coverage
  changes or when a deviation/exclusion is clarified.
- Avoid declaring a broad row complete unless the row has no remaining true GBA
  behavior listed as missing and the verification evidence covers the full row,
  not just elaboration or a GoodBoy smoke run.
- Commit every completed milestone separately. Each commit should represent a
  coherent translated behavior or validation improvement, with the relevant
  focused test(s), manifest updates, and GoodBoy smoke evidence when the change
  can affect end-to-end execution.

## Project Design

- Put Chisel source under `src/main/scala/`.
- Put Chisel tests under `src/test/scala/`.
- Put generated Verilog under `generated/`.
- Put Verilator harness code under `sim/verilator/`.
- Put generated screenshots, traces, and state dumps under `out/`.
- Keep the public generated core boundary close to `gba_top.vhd`.
- Replace VHDL records and internal tri-state buses with Chisel Bundles,
  explicit muxes, and explicit bus response logic.
- Add Verilator-only CPU trace ports instead of relying on private internals.
- Capture frames from generated equivalents of `pixel_out_x`, `pixel_out_y`,
  `pixel_out_data`, and `pixel_out_we`.

## Verilator Validation

- Use Verilator as the primary end-to-end validator for generated RTL.
- The validation approach may reference the existing
  `../GBA_SystemVerilog/sim/verilator/` harness, CLI shape, screenshot writing,
  CPU state dumping, trace formatting, and GoodBoy checks.
- Keep this project's Verilator harness self-contained under `sim/verilator/`;
  do not depend on build artifacts inside `../GBA_SystemVerilog/`.
- Preserve deterministic run limits by frames, milliseconds, or cycles.
- Write screenshots as PNG files directly.
- Validate GoodBoy runner artifacts with `scripts/check_goodboy_outputs.py`
  after producing screenshot/state/trace files.

Expected CLI shape:

```sh
gba-chisel-run \
  --rom samples/goodBoyAdv.gba \
  --frames 180 \
  --screenshot out/goodboy.png \
  --state out/goodboy.json \
  --trace out/goodboy_trace.csv
```

## Translation Tracking

- Maintain a manifest mapping each required VHDL file to its Chisel module(s).
- Keep generated RTL reproducible from checked-in Chisel sources.
- Any behavioral deviation from the reference must be documented with the source
  VHDL signal/module, reason, and validation status.
- Do not treat successful elaboration as successful translation; require
  Verilator simulation evidence and GoodBoy screen/state checks.
