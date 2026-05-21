# Translation Manifest

This manifest accounts for the VHDL files listed by:

- `ref/GBA_MiSTer/rtl/gba.qip`
- `ref/GBA_MiSTer/rtl/mem.qip`

Scope rule: translate true GBA hardware behavior into Chisel. Exclude MiSTer or
emulator convenience features that are not part of the original GBA hardware,
including cheats, real-time save, rewind, and savestates. Excluded features stay
tracked here with an explicit reason.

Status values:

- `planned`: required GBA behavior, not translated yet
- `excluded`: intentionally not part of this Chisel core
- `generated`: Chisel placeholder/build-flow artifact exists

## Core Integration and Buses

| Reference file | Role | Planned Chisel module(s) | Status | Validation | Notes |
|---|---|---|---|---|---|
| `rtl/gba_top.vhd` | Main GBA core integration boundary | `gba.GbaTop` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator gba-chisel-run`; `sim/verilator/gba-chisel-run --bios ../gpsp/bios/open_gba_bios.bin --rom samples/goodBoyAdv.gba --frames 180 --screenshot out/goodboy_frames180.png --state out/goodboy_frames180.json --trace out/goodboy_frames180_trace.csv --trace-start 50000000 --trace-limit 2000` | Current Chisel top instantiates CPU, DMA, memory mux, display register state, BG renderer, basic OBJ renderer, initial OBJ overlay composition, and Verilator trace/debug outputs. The 180-frame GoodBoy run emits PNG/state/trace from generated Verilog, but the boundary is still incomplete: audio is tied off, many IO/device paths are absent, and full PPU/APU/cartridge behavior remains untranslated. |
| `rtl/proc_bus_gba.vhd` | Internal processor bus package and proc-register helper using VHDL records/inout tri-state style | `gba.common.ProcBus`, `gba.reg.ProcReg` | `planned` | `sbt 'runMain gba.Elaborate'` compiles initial shared bus types | Initial Chisel bus Bundles and access-size constants exist. Register helper behavior is not translated yet. |
| `rtl/gba_memorymux.vhd` | Main memory map, timing, cartridge/save-memory access, BIOS/WRAM/VRAM/OAM/palette routing | `gba.mem.MemoryMux`, `gba.mem.Bios`, `gba.mem.WorkRam`, `gba.mem.PaletteRam`, `gba.mem.Vram`, `gba.mem.OamRam`, `gba.reg.SystemRegs` | `planned` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-memorymux`; `make -C sim/verilator test-workram`; `make -C sim/verilator test-palette-ram`; `make -C sim/verilator test-vram`; `make -C sim/verilator test-oam-ram`; `make -C sim/verilator test-bios`; `make -C sim/verilator test-system-regs`; GoodBoy BIOS probe reaches `0x08000000` and continues into ROM Thumb code | Initial BIOS, Game Pak ROM, EWRAM, IWRAM, palette RAM, VRAM, OAM, and system IO register paths are wired through `MemoryMux`. BIOS load/read, zero-latency BIOS fetch for the current CPU bus contract, word-aligned Game Pak ROM port requests with zero-extended byte/halfword lane selection, WRAM byte/halfword/word writes, read rotation, IWRAM mirroring, palette halfword/word access, VRAM/OAM word and halfword storage, VRAM 96 KiB mirror behavior, read-only scanout ports for VRAM and palette RAM, aligned IO register writes, unmapped read/write completion with diagnostic `unread`, a first open-bus latch for unmapped reads, and first IE/IF/IME/WAITCNT/HALTCNT register behavior are covered by Verilator tests. Save-memory timing, cartridge timing/cache behavior, video port arbitration, OAM byte-write hardware edge cases, and more accurate per-region open-bus data values remain untranslated. Savestate hooks excluded; real save-memory behavior remains in scope. |
| `rtl/cache.vhd` | Cartridge/prefetch cache used by memory path | `gba.mem.Cache` | `planned` | Not started | Required if reference memory timing/cache behavior depends on it. |

## CPU, DMA, Timers, Interrupt-Visible Registers

| Reference file | Role | Planned Chisel module(s) | Status | Validation | Notes |
|---|---|---|---|---|---|
| `rtl/gba_cpu.vhd` | ARM7TDMI-like CPU implementation and debug outputs | `gba.cpu.GbaCpu` | `planned` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-cpu-boundary`; `make -C sim/verilator test-cpu-arm-bl`; `make -C sim/verilator test-cpu-arm-block`; `make -C sim/verilator test-cpu-arm-halfword`; `make -C sim/verilator test-cpu-arm-long-multiply`; `make -C sim/verilator test-cpu-arm-loop`; `make -C sim/verilator test-cpu-arm-multiply`; `make -C sim/verilator test-cpu-arm-psr`; `make -C sim/verilator test-cpu-arm-swap`; `make -C sim/verilator test-cpu-arm-writeback`; `make -C sim/verilator test-cpu-irq`; `make -C sim/verilator test-cpu-swi`; `make -C sim/verilator test-thumb-bl`; `make -C sim/verilator test-thumb-block`; `make -C sim/verilator test-thumb-stack`; `make -C sim/verilator test-arm-branch`; `make -C sim/verilator test-thumb-branch-decode`; `make -C sim/verilator test-thumb-immediate-decode`; `make -C sim/verilator test-thumb-format0-decode`; `make -C sim/verilator test-thumb-alu-decode`; `make -C sim/verilator test-arm-data-processing-execute`; `make -C sim/verilator test-arm-shifter`; `make -C sim/verilator test-cpu-register-file`; GoodBoy BIOS probe returns from `0x16e4` to `0x258` and enters ROM | Initial CPU boundary, sequential ARM/Thumb fetch loop, one-shot bus request issue for synchronous memories, fetched-instruction trace, ARM/Thumb SWI entry to the supervisor vector with LR/SPSR save, Thumb SWI LR value suitable for BIOS immediate decode and return, IRQ entry to vector 0x18 from ARM and Thumb states with LR/SPSR save, ARM data-processing `S` write to PC restores CPSR from SPSR for exception return, ARM LDM with `S` and PC restores CPSR from SPSR for exception return, ARM immediate data-processing decode when immediate bits `7:4` match the register multiply pattern, ARM B/BL/BX target update with ARM BL LR writeback, ARM MRS reads from CPSR/SPSR, ARM MSR register/immediate writes to CPSR/SPSR field masks, ARM LDM/STM non-empty register-list transfers with basic writeback and synchronous-memory beat gaps, ARM MUL/MLA and UMULL/UMLAL/SMULL/SMLAL long multiply with N/Z flag update, ARM SWP/SWPB read-write exchange, ARM halfword/signed immediate and register-offset transfers, Thumb conditional/unconditional branch target update, Thumb long branch with link, Thumb register BX, Thumb high-register ADD/CMP/MOV, Thumb MOV/CMP/ADD/SUB immediate, format0 shift/add/sub, ALU-register execution, Thumb PC-relative LDR, Thumb ADD Rd from PC/SP, Thumb register-offset word/byte LDR/STR, Thumb register-offset STRH/LDRH/LDRSB/LDRSH, Thumb SP-relative LDR/STR, Thumb PUSH/POP with LR/PC inclusion, Thumb LDMIA/STMIA non-empty low-register transfers with writeback, Thumb ADD/SUB SP immediate, Thumb halfword immediate LDRH/STRH, first Thumb immediate-offset LDR/STR, first ARM data-processing register-file writeback, immediate/register-offset ARM LDR/STR bus requests, ARM store/load post-index/writeback, and BIC immediate cases used by the BIOS setup path are wired without savestate ports. Empty block-transfer lists, user-register block transfers, FIQ/abort/undefined exception entry, most ARM/Thumb execution, exact bus timing, and full trace behavior are not translated yet. |
| `rtl/gba_dma.vhd` | DMA controller integration | `gba.dma.DmaController` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-dma-controller`; GoodBoy DMA3 register/read/write probes using runner `--watch-write-*` and `--watch-read-*` | Initial top-level DMA bus arbitration and immediate-start copy state machine are present for CPU-visible DMA register writes. GoodBoy DMA3 ROM-to-VRAM tilemap copy at source `0x0829934c`, destination `0x0600c000`, control/count `0x84000200` was observed writing nonzero words such as `0x00020001` through generated Verilog. Immediate DMA completion IRQ pulses for IF bits 8..11, first count/control register response/readback, channel address masking, transfer-width bus address alignment, last-read fallback for invalid/unread sources, ROM-source increment override, VBlank/HBlank starts, non-sound repeat with destination reload, and DMA1/DMA2 Direct Sound special-start 4-word fixed-destination transfers with source continuation on repeat are implemented. Full DMA priority, exact bus timing, video-triggered DMA, and full register side effects remain untranslated. Remove savestate load/store hooks. |
| `rtl/gba_dma_module.vhd` | Per-channel DMA behavior | `gba.dma.DmaChannel` | `planned` | Not started | Required GBA hardware. |
| `rtl/gba_timer.vhd` | Timer block integration | `gba.timer.TimerBlock` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-timer-block`; `make -C sim/verilator test-memorymux` | Four timer channels, overflow chaining, and IRQ flags are implemented; savestate hooks are excluded by project policy. CPU cycle production still needs timing work before full top-level timer validation. |
| `rtl/gba_timer_module.vhd` | Per-timer behavior | `gba.timer.TimerBlock` | `partial` | `make -C sim/verilator test-timer-block` | Counter reload, start load, prescaler, count-up, and IRQ pulse covered by focused Verilator tests. |
| `rtl/reggba_dma.vhd` | DMA IO register definitions/access | `gba.dma.DmaController` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-dma-controller` | Initial register path covers CPU writes to SAD/DAD/CNT_L/CNT_H, write-only source/destination behavior through the top-level open-bus path, count/control bus completion, and readable masked CNT_H control bits. Complete read/open-bus behavior, DMA3 DRQ details, and delayed/event-triggered register side effects remain untranslated. |
| `rtl/reggba_timer.vhd` | Timer IO register definitions/access | `gba.timer.TimerBlock` | `partial` | `make -C sim/verilator test-timer-block` | TM0-TM3 low counter/reload and high control register access implemented at `0x04000100..0x0400010f`. |
| `rtl/reggba_system.vhd` | System/interrupt/waitstate IO registers | `gba.reg.SystemRegs` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-system-regs`; `make -C sim/verilator test-memorymux` | First Chisel register block covers IE, IF write-one-to-clear including halfword writes at `0x04000202`, IME IRQ gate, WAITCNT storage/output, POSTFLG, and HALTCNT halt bit with IO bus completion. Device interrupt sources, WAITCNT timing effects, full HALT/STOP behavior, undocumented/open-bus details, and all non-system IO register ownership remain to be translated. |
| `rtl/gba_reservedregs.vhd` | Reserved IO register bus behavior | `gba.reg.ReservedRegs` | `planned` | Not started | Required for reference-compatible IO behavior. |

## Video

| Reference file | Role | Planned Chisel module(s) | Status | Validation | Notes |
|---|---|---|---|---|---|
| `rtl/gba_gpu.vhd` | GPU integration, video registers, pixel output | `gba.gpu.BitmapRenderer`, `gba.gpu.ObjRenderer` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-bitmap-renderer`; `make -C sim/verilator test-obj-renderer`; GoodBoy 180-frame PNG/state/trace run | Initial top-level pixel path emits real `pixel_out_*` events for bitmap modes 3/4/5, BG0 tile rendering, and a basic OBJ path. BG/OBJ scan reads now account for the generated synchronous RAM latency, and the top has an initial OBJ overlay buffer so generated sprite pixels can appear in the runner framebuffer. Full GPU integration, additional BG layers, accurate object priority/compositing, windows, blending, timing arbitration, and complete mode dispatch remain untranslated. Remove savestate hooks and non-core HD output paths. |
| `rtl/gba_gpu_timing.vhd` | PPU timing, HBlank/VBlank, IRQ timing | `gba.gpu.GpuTiming` | `planned` | Not started | Required GBA hardware. |
| `rtl/gba_gpu_drawer.vhd` | Pixel pipeline/drawer integration | `gba.gpu.GpuDrawer` | `planned` | Not started | Required GBA hardware. |
| `rtl/gba_gpu_colorshade.vhd` | Color effects/shading | `gba.gpu.ColorEffects` | `planned` | Not started | Translate GBA color effects; exclude MiSTer display-only shade modes if separate from GBA registers. |
| `rtl/gba_drawer_merge.vhd` | Layer/object merge and priority | `gba.gpu.DrawerMerge` | `planned` | Not started | Required GBA PPU behavior. |
| `rtl/gba_drawer_mode0.vhd` | BG modes 0/1 tile rendering path | `gba.gpu.BitmapRenderer`, `gba.gpu.DrawerMode0` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-bitmap-renderer`; GoodBoy `out/goodboy_bg_latency_146m.png` shows recognizable BG tile scene | Initial Chisel renderer covers BG0 regular 256x256 tile rendering for 4bpp and 8bpp, including screen-entry fetch, char-block tile byte fetch, palette lookup, scroll offsets, and two-cycle VRAM/palette scan latency. BG1-BG3, larger/affine maps, priority, transparency/merge behavior, mosaic, windows, and reference line scheduling remain untranslated. |
| `rtl/gba_drawer_mode2.vhd` | Affine BG mode 2 path | `gba.gpu.DrawerMode2` | `planned` | Not started | Required GBA PPU behavior. |
| `rtl/gba_drawer_mode345.vhd` | Bitmap modes 3/4/5 path | `gba.gpu.BitmapRenderer` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-bitmap-renderer` | Initial Chisel path covers direct mode 3/5 VRAM pixels, mode 4 palette lookup, frame-page select, BG2 enable, forced blank suppression, and real `pixel_out_*` generation. Affine reference coordinates, mosaic, line-trigger scheduling, cache/wait-state details, and integration with the full layer merge remain untranslated. |
| `rtl/gba_drawer_obj.vhd` | Sprite/object rendering path | `gba.gpu.ObjRenderer`, `gba.gpu.DrawerObj` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-obj-renderer`; GoodBoy OBJ debug and PNG runs | Initial Chisel OBJ renderer scans OAM through a dedicated scan port and supports enabled, non-affine, normal OBJ mode 0 sprites with 4bpp/8bpp tile fetch and OBJ palette lookup through two-cycle scan reads. Top-level overlay composition can make generated OBJ pixels visible in PNG output. Affine OBJ, OBJ modes, priority, OBJ windows, mosaic, exact line scheduling, and full merge behavior remain untranslated. |
| `rtl/reggba_display.vhd` | Display IO register definitions/access | `gba.reg.DisplayRegs` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-display-regs`; `make -C sim/verilator test-memorymux`; `make -C sim/verilator test-bitmap-renderer` | Initial Chisel display register block covers DISPCNT storage, BG0CNT/BG0 scroll exposure for the renderer, DISPSTAT writable IRQ/match fields with read-only status flags, VCOUNT reads, basic 228-line visible/VBlank/HBlank timing, structured display state for the renderer, and VBlank/HBlank/VCounter IRQ flag pulses into the system IRQ register block. This is enough for the open BIOS VCOUNT wait at `0x238` to reach line 160 and leave the loop. Full GPU timing coupling to CPU cycle accounting, pixel pipeline triggers, VRAM blocking, DMA trigger timing, and complete display register side effects remain to be translated. |

## Audio

| Reference file | Role | Planned Chisel module(s) | Status | Validation | Notes |
|---|---|---|---|---|---|
| `rtl/gba_sound.vhd` | APU integration/mixer/FIFOs/DMA requests | `gba.apu.Apu` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-memorymux`; GoodBoy 180-frame PNG/state/trace run | First MemoryMux-level Direct Sound A/B FIFO instances are wired from sound registers and timer tick sources, with FIFO counts, preliminary audio outputs, and DMA request lines exposed to top/DMA. PSG channels, full mixer, master enable behavior, exact DMA timing, and exact output scaling remain untranslated. Remove savestate/turbosound-only hooks. |
| `rtl/gba_sound_ch1.vhd` | Square channel 1 | `gba.apu.SoundChannel1` | `planned` | Not started | Required GBA hardware. |
| `rtl/gba_sound_ch3.vhd` | Wave channel 3 | `gba.apu.SoundChannel3` | `planned` | Not started | Required GBA hardware. |
| `rtl/gba_sound_ch4.vhd` | Noise channel 4 | `gba.apu.SoundChannel4` | `planned` | Not started | Required GBA hardware. |
| `rtl/gba_sound_dma.vhd` | Direct Sound FIFO/DMA audio path | `gba.apu.SoundDma` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-sound-dma`; `make -C sim/verilator test-memorymux`; `make -C sim/verilator test-dma-controller` | Initial Direct Sound FIFO path covers FIFO writes, FIFO reset, timer-selected sample requests, low-count DMA requests, byte sample sequencing, signed volume scaling, left/right output gates, MemoryMux-level wiring to `SoundRegs`/timer ticks, and DMA1/DMA2 special-start trigger/repeat path. Exact DMA wait-cycle timing, full mixer, and final top-level audio behavior remain untranslated. |
| `rtl/reggba_sound.vhd` | Sound IO register definitions/access | `gba.reg.SoundRegs` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-sound-regs`; `make -C sim/verilator test-memorymux` | Initial CPU-visible sound register storage, read masks for write-only/zero fields, SOUNDBIAS default, wave RAM readback, FIFO write-only reads, Direct Sound control outputs, FIFO write pulses, and MemoryMux routing are implemented. Actual APU channels, mixer, FIFO drain integration, DMA requests, and audio output remain untranslated. |

## Input, Serial, BIOS, Cartridge Peripherals

| Reference file | Role | Planned Chisel module(s) | Status | Validation | Notes |
|---|---|---|---|---|---|
| `rtl/gba_bios.vhd` | BIOS ROM storage/access | `gba.mem.Bios` | `planned` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-bios`; `make -C sim/verilator test-memorymux` | Initial loadable BIOS storage is wired into `MemoryMux` and supports zero-latency processor reads with byte/halfword/word rotation. PC-in-BIOS open-bus behavior remains untranslated. |
| `rtl/gba_joypad.vhd` | Key input and keypad IRQ behavior | `gba.reg.KeypadRegs` | `partial` | KEYINPUT active-low input and KEYCNT IRQ condition implemented; external controller mapping still direct top-level input | Required GBA hardware. |
| `rtl/reggba_keypad.vhd` | Keypad IO register definitions/access | `gba.reg.KeypadRegs` | `partial` | KEYINPUT/KEYCNT register read/write and keypad IRQ pulse implemented | Required GBA IO registers. |
| `rtl/gba_serial.vhd` | Serial/SIO register behavior | `gba.serial.SerialBlock` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-serial-block` | SIO/JOY register storage, SIOCNT start readback, timed transfer completion, and Serial IRQ pulse implemented. External serial/link transport remains untranslated. |
| `rtl/reggba_serial.vhd` | Serial IO register definitions/access | `gba.serial.SerialBlock` | `partial` | `make -C sim/verilator test-serial-block` | Defined SIO/JOY IO addresses from `0x04000120..0x0400015b` are mapped, excluding keypad-owned `0x04000130..0x04000133`. |
| `rtl/gba_gpioRTCSolarGyro.vhd` | Game Pak GPIO peripherals: RTC, solar sensor, gyro/tilt hooks | `gba.cart.GpioPeripheral` | `planned` | Not started | Real cartridge peripherals, not MiSTer convenience features. May be staged after GoodBoy if ROM does not require them. |

## Memory Helper Library

| Reference file | Role | Planned Chisel module(s) | Status | Validation | Notes |
|---|---|---|---|---|---|
| `rtl/SyncFifo.vhd` | Synchronous FIFO helper | `gba.mem.SyncFifo` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-sync-fifo` | Initial synchronous FIFO helper implements reset, one-slot-empty full/empty behavior, ordered readout, ignored writes when full, and near-full threshold coverage for the Direct Sound FIFO path. |
| `rtl/SyncRam.vhd` | Single-port synchronous RAM helper | `gba.mem.SyncRam` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-sync-ram` | Initial helper covers synchronous write/read behavior and the reference write-first same-address output case. |
| `rtl/SyncRamDual.vhd` | Dual-port synchronous RAM helper | `gba.mem.SyncRamDual` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-sync-ram-dual` | Initial helper covers synchronous dual-port reads/writes, read-enable output hold, old-data read-during-write behavior, and same-address write ordering. |
| `rtl/SyncRamDualNotPow2.vhd` | Dual-port RAM helper for non-power-of-two depth | `gba.mem.SyncRamDualNotPow2` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-sync-ram-dual-notpow2` | Initial helper covers synchronous dual-port access for non-power-of-two depths with explicit out-of-range read zeroing and write ignore guards for Chisel hardware bounds. |
| `rtl/SyncRamDualByteEnable.vhd` | Dual-port RAM helper with byte enables | `gba.mem.SyncRamDualByteEnable` | `partial` | `sbt 'runMain gba.Elaborate'`; `make -C sim/verilator test-sync-ram-dual-byteenable` | Initial helper covers four-byte word storage, per-byte write enables, old-data read-during-write behavior, and dual-port readback. Cyclone V vendor-specific `altsyncram` instantiation is intentionally replaced by portable Chisel behavior. |

## Excluded Non-GBA Features

| Reference file | Role | Planned Chisel module(s) | Status | Validation | Exclusion reason |
|---|---|---|---|---|---|
| `rtl/gba_cheats.vhd` | Cheat engine that watches/applies memory patches | None | `excluded` | Manifest only | Not original GBA hardware; explicit user exclusion. |
| `rtl/gba_savestates.vhd` | Save/load complete emulator state to external storage | None | `excluded` | Manifest only | Real-time save/savestate convenience feature, not original GBA hardware. |
| `rtl/gba_statemanager.vhd` | Savestate/rewind request manager | None | `excluded` | Manifest only | Rewind/savestate convenience feature, not original GBA hardware. |
| `rtl/reg_savestates.vhd` | Savestate register package/map | None | `excluded` | Manifest only | Only supports excluded savestate machinery. |

## QIP Entries Not In Scope

These files exist under `ref/GBA_MiSTer/rtl/` but are not listed by
`gba.qip` or `mem.qip`, so they are not part of the required VHDL translation
set for this core milestone:

- `rtl/ddram.sv`
- `rtl/sdram.sv`
- `rtl/savestate_ui.sv`
- `rtl/gba_gpiodummy.vhd`
- `rtl/pll.qip`
- `rtl/pll.v`
- `rtl/pll/pll_0002.qip`
- `rtl/pll/pll_0002.v`
