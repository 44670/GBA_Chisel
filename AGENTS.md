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

- The unit of implementation is now a VHDL reference file, not a single missing
  edge case. Pick one `partial` or `planned` qip-listed VHDL file from
  `docs/translation-manifest.md`, audit that file completely, then align all
  true GBA behavior from that file in Chisel before validation and commit.
- Do not make commits that only close one small sub-behavior inside a still
  partial file. A normal implementation commit should move at least one
  manifest row from `planned` or `partial` to `complete`, or should explicitly
  reclassify a whole file/module as `excluded` with a non-GBA reason.
- Before editing production RTL, read the full selected VHDL file and its
  current Chisel counterpart(s). Write the file-level checklist in the manifest
  notes or audit notes: registers, state machines, timing pulses, bus effects,
  memory effects, interrupts, debug-visible state, generated outputs, and
  platform-only exclusions.
- Implement the selected file to completion in one work batch. Related files may
  be edited only when they are required to expose, integrate, or verify the
  selected file's behavior; list those integration dependencies in the manifest.
- Validate only after the selected file has been fully aligned. Focused tests
  should cover the complete file behavior, and integration/GoodBoy gates must be
  run when the file can affect top-level execution.
- If a selected file cannot be completed because another incomplete VHDL file is
  a hard dependency, switch the work unit to that dependency or define a combined
  file-closure batch. Do not commit a knowingly partial translation unless the
  user explicitly asks for an intermediate checkpoint.
- Avoid declaring a row complete unless the row has no remaining true GBA
  behavior listed as missing and the verification evidence covers the full file,
  not just elaboration, a narrow unit test, or a GoodBoy smoke run.
- Commit every completed file-closure batch separately. Each commit should
  include the Chisel implementation, generated Verilog, focused tests, manifest
  and audit updates, and GoodBoy smoke evidence when the change can affect
  end-to-end execution.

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
