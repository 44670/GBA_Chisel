# Top-Level Boundary

`gba.GbaTop` is the public Chisel boundary for the translated GBA core. It is
shaped from `ref/GBA_MiSTer/rtl/gba_top.vhd`, but excludes non-GBA
platform/emulator convenience ports.

## Included Boundary Groups

- Core control: reset and GBA on/off control.
- Cartridge ROM: read request, DWORD address, primary data, second DWORD, and
  read completion.
- Cartridge/save memory: external SRAM/Flash/EEPROM-style bus, save-memory type
  outputs, Flash 1M configuration, and max ROM address.
- BIOS load path: write address, data, and write enable for loading BIOS
  contents before simulation.
- Keypad: ten digital GBA buttons.
- Cartridge peripherals: GPIO enable, solar input, tilt enable, analog tilt,
  and RTC timestamp/state signals. These are cartridge hardware features rather
  than MiSTer convenience features.
- Video: `pixel_out_x`, `pixel_out_y`, `pixel_out_addr`, `pixel_out_data`, and
  `pixel_out_we` equivalents used by the Verilator runner for PNG capture.
- Audio: left and right 16-bit sample outputs.
- Debug/trace: debug bus, IRQ/DMA/memory debug words, and CPU trace outputs for
  Verilator state/CSV capture.

## Excluded Reference Port Groups

- Cheats: `cheat_clear`, `cheats_enabled`, `cheat_on`, `cheat_in`,
  `cheats_active`.
- Savestates and rewind: `save_state`, `load_state`,
  `increaseSSHeaderCount`, `savestate_number`, `SAVE_out_*`, `load_done`,
  `rewind_on`, `rewind_active`.
- MiSTer/display enhancements: HD 2x image output, interframe blend, shade mode,
  max-pixels limiting, large-image output.
- Platform speed/debug controls: lockspeed, CPU turbo, underclock,
  cycle-precalculation, and speed measurement outputs.
- Platform SDRAM pinout details are represented as a simpler ROM read port for
  the Verilator runner boundary.

## Closure Status

`gba.GbaTop` closes the `rtl/gba_top.vhd` integration row. The subordinate CPU,
DMA, memory, PPU, APU, timer, keypad, serial, and cartridge rows are either
complete or explicitly excluded as non-GBA platform glue in the manifest.

The top boundary includes the VHDL-visible CPU/DMA/memory arbitration contract,
including debug-bus priority, CPU-visible DMA idle admission, `vram_cycle`
cycle-pulse routing, and the `last_access_dma` open-bus source latch. The
self-contained Verilator runner loads `samples/goodBoyAdv.gba`, counts generated
VBlank edges, and emits PNG/state/CSV artifacts from generated Verilog.
