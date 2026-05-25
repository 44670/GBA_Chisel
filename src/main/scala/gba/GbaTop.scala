package gba

import chisel3._
import chisel3.util.Cat
import gba.cart.GpioPeripheral
import gba.common.AccessSize
import gba.common.CpuTracePort
import gba.common.ProcBusHold
import gba.common.ProcBusRequest
import gba.common.ProcBusResponse
import gba.cpu.GbaCpu
import gba.dma.DmaController
import gba.gpu.BitmapRenderer
import gba.gpu.DrawerMerge
import gba.gpu.ObjRenderer
import gba.gpu.PixelOut
import gba.mem.Cache
import gba.mem.MemoryMux

final class RomReadPort extends Bundle {
  val readEna = Output(Bool())
  val readDone = Input(Bool())
  val readAddr = Output(UInt(25.W))
  val readData = Input(UInt(32.W))
  val secondDword = Input(UInt(32.W))
}

final class ExternalMemoryPort extends Bundle {
  val readData = Output(UInt(32.W))
  val writeData = Input(UInt(32.W))
  val addr = Output(UInt(26.W))
  val readNotWrite = Output(Bool())
  val enable = Output(Bool())
  val done = Input(Bool())
}

final class BiosWritePort extends Bundle {
  val addr = Input(UInt(12.W))
  val data = Input(UInt(32.W))
  val write = Input(Bool())
}

final class RtcPort extends Bundle {
  val timestampNew = Input(Bool())
  val timestampIn = Input(UInt(32.W))
  val timestampSaved = Input(UInt(32.W))
  val savedTimeIn = Input(UInt(42.W))
  val saveLoaded = Input(Bool())
  val timestampOut = Output(UInt(32.W))
  val savedTimeOut = Output(UInt(42.W))
  val inUse = Output(Bool())
}

final class DebugBusPort extends Bundle {
  val addr = Input(UInt(28.W))
  val readNotWrite = Input(Bool())
  val access = Input(UInt(2.W))
  val writeData = Input(UInt(32.W))
  val readData = Output(UInt(32.W))
  val written = Input(Bool())
}

final class GbaTopIo extends Bundle {
  val resetN = Input(Bool())
  val gbaOn = Input(Bool())

  val cartFlash1m = Input(Bool())
  val cartSaveEnable = Input(Bool())
  val cartMaxAddr = Input(UInt(25.W))
  val memoryRemap = Input(Bool())

  val rom = new RomReadPort
  val externalMem = new ExternalMemoryPort
  val biosWrite = new BiosWritePort

  val saveEeprom = Output(Bool())
  val saveSram = Output(Bool())
  val saveFlash = Output(Bool())

  val keypad = Input(UInt(10.W))
  val analogTiltX = Input(SInt(8.W))
  val analogTiltY = Input(SInt(8.W))
  val rumble = Output(Bool())

  val cartGpioEnable = Input(Bool())
  val solarIn = Input(UInt(3.W))
  val tiltEnable = Input(Bool())
  val rtc = new RtcPort

  val debugBus = new DebugBusPort

  val pixel_out_x = Output(UInt(8.W))
  val pixel_out_y = Output(UInt(8.W))
  val pixel_out_addr = Output(UInt(16.W))
  val pixel_out_data = Output(UInt(18.W))
  val pixel_out_we = Output(Bool())

  val audio_left = Output(UInt(16.W))
  val audio_right = Output(UInt(16.W))

  val debug_irq = Output(UInt(32.W))
  val debug_system = Output(UInt(32.W))
  val debug_dma = Output(UInt(32.W))
  val debug_display = Output(UInt(32.W))
  val debug_bitmap = Output(UInt(32.W))
  val debug_obj = Output(UInt(32.W))
  val debug_mem = Output(UInt(32.W))
  val debug_bus_addr = Output(UInt(28.W))
  val debug_bus_write = Output(Bool())
  val debug_bus_writeData = Output(UInt(32.W))
  val debug_bus_readData = Output(UInt(32.W))
  val debug_bus_done = Output(Bool())
  val debug_bus_access = Output(UInt(2.W))
  val debug_bus_byteEnable = Output(UInt(4.W))
  val debug_cpu_pc = Output(UInt(32.W))
  val debug_cpu_regs = Output(Vec(15, UInt(32.W)))
  val trace = new CpuTracePort
}

final class GbaTop extends Module {
  val io = IO(new GbaTopIo)

  val coreReset = !io.resetN || !io.gbaOn
  val cpu = Module(new GbaCpu)
  val dma = Module(new DmaController)
  val busHold = Module(new ProcBusHold)
  val memoryMux = Module(new MemoryMux)
  val romCache = Module(new Cache(entries = 16))
  val gpio = Module(new GpioPeripheral)
  val bitmapRenderer = Module(new BitmapRenderer)
  val drawerMerge = Module(new DrawerMerge)
  val objRenderer = Module(new ObjRenderer)
  val effectiveNewCycles = Mux(memoryMux.io.vramCycle, 1.U, cpu.io.newCycles)
  val effectiveNewCyclesValid = memoryMux.io.vramCycle || cpu.io.newCyclesValid

  cpu.io.gbaOn := io.gbaOn
  cpu.io.coreReset := coreReset
  cpu.io.waitCntValue := memoryMux.io.waitCnt
  cpu.io.waitCntUpdate := memoryMux.io.waitCntUpdate
  cpu.io.settle := memoryMux.io.settle || (dma.io.soon && effectiveNewCyclesValid)
  cpu.io.dmaOn := dma.io.active
  cpu.io.doStep := true.B
  cpu.io.dmaCycles.newCycles := dma.io.dmaNewCycles
  cpu.io.dmaCycles.firstCycles := dma.io.dmaFirstCycles
  cpu.io.dmaCycles.dwordCycles := dma.io.dmaDwordCycles
  cpu.io.dmaCycles.toRom := dma.io.dmaToRom
  cpu.io.dmaCycles.initCycles := dma.io.dmaInitCycles
  cpu.io.dmaCycles.addrUp := dma.io.dmaCyclesAddrUp
  cpu.io.irqFlags := memoryMux.io.irqFlags
  cpu.io.irqWake := memoryMux.io.irqWake
  cpu.io.irqPending := memoryMux.io.irqPending
  cpu.io.newHalt := memoryMux.io.halt
  cpu.io.debugIn.dispstat := memoryMux.io.displayDebug
  cpu.io.debugIn.fifoCount := Cat(0.U(8.W), memoryMux.io.soundFifoCount)
  cpu.io.debugIn.timer0 := memoryMux.io.timerDebug0
  cpu.io.debugIn.timer1 := memoryMux.io.timerDebug1
  cpu.io.debugIn.timer2 := memoryMux.io.timerDebug2
  cpu.io.debugIn.timer3 := memoryMux.io.timerDebug3

  dma.io.cpuReq := cpu.io.busReq
  dma.io.cpuLastRead := cpu.io.lastRead
  dma.io.cpuBusBusy := !cpu.io.busIdle
  dma.io.cpuNewCycles := effectiveNewCycles
  dma.io.cpuNewCyclesValid := effectiveNewCyclesValid
  dma.io.soundDmaReq := memoryMux.io.soundDmaReq
  dma.io.displayHblank := memoryMux.io.displayState.hblankTrigger
  dma.io.displayVblank := memoryMux.io.displayState.vblank
  dma.io.videoDmaStart := memoryMux.io.displayState.videoDmaStart
  dma.io.videoDmaStop := memoryMux.io.displayState.videoDmaStop
  val debugReq = WireDefault(0.U.asTypeOf(new ProcBusRequest))
  debugReq.addr := io.debugBus.addr
  debugReq.writeData := io.debugBus.writeData
  debugReq.readNotWrite := io.debugBus.readNotWrite
  debugReq.enable := true.B
  debugReq.access := io.debugBus.access
  debugReq.byteEnable := AccessSize.byteEnable(io.debugBus.addr(1, 0), io.debugBus.access)
  debugReq.reset := false.B
  val debugReqReg = RegInit(0.U.asTypeOf(new ProcBusRequest))
  val debugActiveReg = RegInit(false.B)
  val debugReadDataReg = RegInit(0.U(32.W))
  val debugStart = io.debugBus.written && !debugActiveReg
  val debugSelected = debugActiveReg
  val debugMuxReq = debugReqReg
  val debugMaskedResp = WireDefault(0.U.asTypeOf(new ProcBusResponse))

  busHold.io.in := Mux(dma.io.busActive, dma.io.busReq, cpu.io.busReq)
  busHold.io.respIn := Mux(debugSelected, debugMaskedResp, memoryMux.io.resp)
  busHold.io.clear := coreReset
  memoryMux.io.req := Mux(debugSelected, debugMuxReq, busHold.io.out)
  memoryMux.io.coreReset := coreReset
  memoryMux.io.pcInBios := cpu.io.pcInBios
  memoryMux.io.busLowBits := Mux(debugSelected || dma.io.busActive, 0.U, cpu.io.busLowBits)
  memoryMux.io.lastRead := cpu.io.lastRead
  memoryMux.io.lastReadDma := dma.io.lastRead
  val lastAccessDmaReg = RegInit(false.B)
  when(coreReset) {
    lastAccessDmaReg := false.B
  }.elsewhen(cpu.io.done) {
    lastAccessDmaReg := false.B
  }.elsewhen(dma.io.busReq.enable) {
    lastAccessDmaReg := true.B
  }
  memoryMux.io.lastAccessDma := lastAccessDmaReg
  memoryMux.io.keypad := io.keypad
  memoryMux.io.timerNewCycles := effectiveNewCycles
  memoryMux.io.timerNewCyclesValid := effectiveNewCyclesValid
  dma.io.busResp := busHold.io.respOut
  memoryMux.io.irqLineFlags := dma.io.irqFlags
  bitmapRenderer.io.display := memoryMux.io.displayState
  bitmapRenderer.io.vramScanReadData := memoryMux.io.vramScanReadData
  bitmapRenderer.io.vramScanReadValid := memoryMux.io.vramScanReadValid
  bitmapRenderer.io.paletteScanReadData := memoryMux.io.paletteScanReadData
  bitmapRenderer.io.paletteScanReadValid := memoryMux.io.paletteScanReadValid
  objRenderer.io.display := memoryMux.io.displayState
  objRenderer.io.oamScanReadData := memoryMux.io.oamScanReadData
  objRenderer.io.oamScanReadValid := memoryMux.io.oamScanReadValid
  objRenderer.io.vramScanReadData := memoryMux.io.vramObjScanReadData
  objRenderer.io.vramScanReadValid := memoryMux.io.vramObjScanReadValid
  objRenderer.io.paletteScanReadData := memoryMux.io.paletteObjScanReadData
  objRenderer.io.paletteScanReadValid := memoryMux.io.paletteObjScanReadValid
  memoryMux.io.vramScanAddr := bitmapRenderer.io.vramScanAddr
  memoryMux.io.vramObjScanAddr := objRenderer.io.vramScanAddr
  memoryMux.io.paletteScanAddr := bitmapRenderer.io.paletteScanAddr
  memoryMux.io.paletteObjScanAddr := objRenderer.io.paletteScanAddr
  memoryMux.io.oamScanAddr := objRenderer.io.oamScanAddr
  gpio.io.gbaOn := io.gbaOn
  val cpuVisibleResp = Mux(dma.io.cpuResp.done, dma.io.cpuResp, busHold.io.respOut)
  cpu.io.busResp.readData := cpuVisibleResp.readData
  cpu.io.busResp.done := cpuVisibleResp.done && !dma.io.busActive
  cpu.io.busResp.unread := cpuVisibleResp.unread && !dma.io.busActive

  romCache.io.gbOn := !coreReset
  romCache.io.readEnable := memoryMux.io.rom.enable
  romCache.io.readAddr := Cat(0.U(2.W), memoryMux.io.rom.addr(24, 2))
  romCache.io.memReadDone := io.rom.readDone
  romCache.io.memReadData := io.rom.readData
  romCache.io.memReadData2 := io.rom.secondDword
  io.rom.readEna := romCache.io.memReadEna
  io.rom.readAddr := Cat(romCache.io.memReadAddr(22, 0), 0.U(2.W))
  val romMissPending = RegInit(false.B)
  val romExternalDone = io.rom.readDone && (romMissPending || romCache.io.memReadEna)
  when(coreReset) {
    romMissPending := false.B
  }.elsewhen(io.rom.readDone) {
    romMissPending := false.B
  }.elsewhen(romCache.io.memReadEna) {
    romMissPending := true.B
  }
  memoryMux.io.rom.data := Mux(romCache.io.readDone, romCache.io.readData, io.rom.readData)
  memoryMux.io.rom.secondDword := Mux(
    romCache.io.readDone,
    Mux(memoryMux.io.rom.addr(2), romCache.io.readFull(31, 0), romCache.io.readFull(63, 32)),
    io.rom.secondDword
  )
  memoryMux.io.rom.done := romCache.io.readDone || romExternalDone
  memoryMux.io.cartFlash1m := io.cartFlash1m
  memoryMux.io.cartSaveEnable := io.cartSaveEnable
  memoryMux.io.cartMaxAddr := io.cartMaxAddr
  memoryMux.io.memoryRemap := io.memoryRemap
  memoryMux.io.dmaEepromCount := dma.io.eepromCount
  memoryMux.io.cartGpioEnable := io.cartGpioEnable
  memoryMux.io.tiltEnable := io.tiltEnable
  memoryMux.io.analogTiltX := io.analogTiltX
  memoryMux.io.analogTiltY := io.analogTiltY
  gpio.io.gpio <> memoryMux.io.gpio
  gpio.io.solarIn := io.solarIn
  gpio.io.analogX := Mux(io.tiltEnable, io.analogTiltX, 0.S)
  gpio.io.rtc <> io.rtc
  memoryMux.io.biosLoad.addr := io.biosWrite.addr
  memoryMux.io.biosLoad.data := io.biosWrite.data
  memoryMux.io.biosLoad.write := io.biosWrite.write

  io.externalMem.readData := memoryMux.io.saveMemory.readData
  io.externalMem.addr := memoryMux.io.saveMemory.addr
  io.externalMem.readNotWrite := memoryMux.io.saveMemory.readNotWrite
  io.externalMem.enable := memoryMux.io.saveMemory.enable
  memoryMux.io.saveMemory.writeData := io.externalMem.writeData
  memoryMux.io.saveMemory.done := io.externalMem.done

  io.saveEeprom := memoryMux.io.saveEeprom
  io.saveSram := memoryMux.io.saveSram
  io.saveFlash := memoryMux.io.saveFlash

  io.rumble := gpio.io.rumble

  when(coreReset) {
    debugActiveReg := false.B
    debugReadDataReg := 0.U
  }.elsewhen(debugActiveReg && memoryMux.io.resp.done) {
    debugActiveReg := false.B
    debugReadDataReg := memoryMux.io.resp.readData
  }.elsewhen(debugStart) {
    debugActiveReg := true.B
    debugReqReg := debugReq
  }

  io.debugBus.readData := debugReadDataReg

  val overlayWords = 240 * 160
  val objOverlay = SyncReadMem(overlayWords, UInt(19.W))
  val objWindowOverlay = SyncReadMem(overlayWords, Bool())
  val overlayClearAddr = RegInit(0.U(16.W))
  val overlayClearing = RegInit(true.B)
  val displayVblankPrev = RegNext(memoryMux.io.displayState.vblank, false.B)
  val displayVblankEnter = memoryMux.io.displayState.vblank && !displayVblankPrev
  val overlayReadData = objOverlay.read(bitmapRenderer.io.pixel.addr, bitmapRenderer.io.pixel.we && !overlayClearing)
  val objWindowReadData = objWindowOverlay.read(bitmapRenderer.io.pixel.addr, bitmapRenderer.io.pixel.we && !overlayClearing)
  val objOverlayReadData = objOverlay.read(objRenderer.io.pixel.addr, objRenderer.io.pixel.we && !overlayClearing)
  val bitmapPixelReg = RegNext(bitmapRenderer.io.pixel, 0.U.asTypeOf(new PixelOut))
  val bgPixelRegs = RegNext(bitmapRenderer.io.bgPixels, VecInit(Seq.fill(4)(0.U.asTypeOf(new PixelOut))))
  val objPixelWriteReg = RegNext(objRenderer.io.pixel, 0.U.asTypeOf(new PixelOut))
  val objOverlayOccupied = objOverlayReadData(18)
  val objOverlayPriority = objOverlayReadData(16, 15)
  val objWindowShouldWrite = objPixelWriteReg.we && objPixelWriteReg.objWindow
  val objOverlayShouldWrite = objPixelWriteReg.we && !objPixelWriteReg.objWindow && (!objOverlayOccupied || objPixelWriteReg.priority < objOverlayPriority)

  when(displayVblankEnter) {
    overlayClearing := true.B
    overlayClearAddr := 0.U
  }.elsewhen(overlayClearing) {
    objOverlay.write(overlayClearAddr, 0.U)
    objWindowOverlay.write(overlayClearAddr, false.B)
    when(overlayClearAddr === (overlayWords - 1).U) {
      overlayClearing := false.B
    }.otherwise {
      overlayClearAddr := overlayClearAddr + 1.U
    }
  }.elsewhen(objWindowShouldWrite) {
    objWindowOverlay.write(objPixelWriteReg.addr, true.B)
  }.elsewhen(objOverlayShouldWrite) {
    objOverlay.write(
      objPixelWriteReg.addr,
      Cat(
        1.U(1.W),
        objPixelWriteReg.semiTransparent,
        objPixelWriteReg.priority,
        objPixelWriteReg.color15
      )
    )
  }

  for (i <- 0 until 4) {
    drawerMerge.io.bg(i).valid := bgPixelRegs(i).we
    drawerMerge.io.bg(i).color := bgPixelRegs(i).color15
    drawerMerge.io.bg(i).layer := i.U
    drawerMerge.io.bg(i).priority := bgPixelRegs(i).priority
    drawerMerge.io.bg(i).semiTransparent := false.B
  }
  drawerMerge.io.bgPriority(0) := memoryMux.io.displayState.bg0cnt(1, 0)
  drawerMerge.io.bgPriority(1) := memoryMux.io.displayState.bg1cnt(1, 0)
  drawerMerge.io.bgPriority(2) := memoryMux.io.displayState.bg2cnt(1, 0)
  drawerMerge.io.bgPriority(3) := memoryMux.io.displayState.bg3cnt(1, 0)
  drawerMerge.io.obj.valid := overlayReadData(18)
  drawerMerge.io.obj.color := overlayReadData(14, 0)
  drawerMerge.io.obj.layer := 4.U
  drawerMerge.io.obj.priority := overlayReadData(16, 15)
  drawerMerge.io.obj.semiTransparent := overlayReadData(17)
  drawerMerge.io.backdrop := memoryMux.io.paletteBackdropColor
  drawerMerge.io.bldcnt := memoryMux.io.displayState.bldcnt
  drawerMerge.io.bldalpha := memoryMux.io.displayState.bldalpha
  drawerMerge.io.bldy := memoryMux.io.displayState.bldy
  drawerMerge.io.hblank := RegNext(memoryMux.io.displayState.hblankTrigger, false.B)
  drawerMerge.io.enable := bitmapPixelReg.we && !overlayClearing
  drawerMerge.io.x := bitmapPixelReg.x
  drawerMerge.io.y := bitmapPixelReg.y
  drawerMerge.io.addr := bitmapPixelReg.addr
  drawerMerge.io.forcedBlank := memoryMux.io.displayState.dispcnt(7)
  drawerMerge.io.dispcnt := memoryMux.io.displayState.dispcnt
  drawerMerge.io.win0h := memoryMux.io.displayState.win0h
  drawerMerge.io.win1h := memoryMux.io.displayState.win1h
  drawerMerge.io.win0v := memoryMux.io.displayState.win0v
  drawerMerge.io.win1v := memoryMux.io.displayState.win1v
  drawerMerge.io.winin := memoryMux.io.displayState.winin
  drawerMerge.io.winout := memoryMux.io.displayState.winout
  drawerMerge.io.objWindow := objWindowReadData

  io.pixel_out_x := drawerMerge.io.pixelX
  io.pixel_out_y := drawerMerge.io.pixelY
  io.pixel_out_addr := drawerMerge.io.pixelAddr
  io.pixel_out_data := drawerMerge.io.pixelRgb18
  io.pixel_out_we := drawerMerge.io.pixelWe

  io.audio_left := memoryMux.io.audioLeft
  io.audio_right := memoryMux.io.audioRight

  io.debug_irq := Cat(0.U(14.W), memoryMux.io.irqMasterEnable, memoryMux.io.irqPending, memoryMux.io.irqFlags)
  io.debug_system := Cat(memoryMux.io.irqEnable, memoryMux.io.irqFlags)
  io.debug_dma := dma.io.debug
  io.debug_display := memoryMux.io.displayDebug
  io.debug_bitmap := bitmapRenderer.io.debug
  io.debug_obj := objRenderer.io.debug
  io.debug_mem := memoryMux.io.debugState
  io.debug_bus_addr := memoryMux.io.req.addr
  io.debug_bus_write := memoryMux.io.req.enable && !memoryMux.io.req.readNotWrite
  io.debug_bus_writeData := memoryMux.io.req.writeData
  io.debug_bus_readData := memoryMux.io.resp.readData
  io.debug_bus_done := memoryMux.io.resp.done
  io.debug_bus_access := memoryMux.io.req.access
  io.debug_bus_byteEnable := memoryMux.io.req.byteEnable
  io.debug_cpu_pc := cpu.io.debugPc
  io.debug_cpu_regs := cpu.io.debugRegs
  io.trace <> cpu.io.trace
}
