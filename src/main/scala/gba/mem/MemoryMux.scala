package gba.mem

import chisel3._
import chisel3.util.Cat
import chisel3.util.Fill
import chisel3.util.MuxLookup
import gba.common._
import gba.reg.DisplayRegs
import gba.reg.DisplayState
import gba.reg.KeypadRegs
import gba.reg.SoundRegs
import gba.reg.SystemRegs
import gba.serial.SerialBlock
import gba.timer.TimerBlock

final class RomReadBus extends Bundle {
  val enable = Output(Bool())
  val addr = Output(UInt(25.W))
  val data = Input(UInt(32.W))
  val secondDword = Input(UInt(32.W))
  val done = Input(Bool())
}

final class MemoryMuxIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val rom = new RomReadBus
  val biosLoad = new BiosLoadPort
  val irqLineFlags = Input(UInt(16.W))
  val irqFlags = Output(UInt(16.W))
  val irqPending = Output(Bool())
  val irqEnable = Output(UInt(16.W))
  val irqMasterEnable = Output(Bool())
  val waitCnt = Output(UInt(15.W))
  val halt = Output(Bool())
  val keypad = Input(UInt(10.W))
  val timerNewCycles = Input(UInt(8.W))
  val timerNewCyclesValid = Input(Bool())
  val displayDebug = Output(UInt(32.W))
  val timerDebug0 = Output(UInt(32.W))
  val timerDebug1 = Output(UInt(32.W))
  val timerDebug2 = Output(UInt(32.W))
  val timerDebug3 = Output(UInt(32.W))
  val timer0Tick = Output(Bool())
  val timer1Tick = Output(Bool())
  val displayState = Output(new DisplayState)
  val vramScanAddr = Input(UInt(15.W))
  val vramScanReadData = Output(UInt(32.W))
  val vramScanReadValid = Output(Bool())
  val vramObjScanAddr = Input(UInt(15.W))
  val vramObjScanReadData = Output(UInt(32.W))
  val vramObjScanReadValid = Output(Bool())
  val paletteScanAddr = Input(UInt(8.W))
  val paletteScanReadData = Output(UInt(32.W))
  val paletteScanReadValid = Output(Bool())
  val paletteObjScanAddr = Input(UInt(8.W))
  val paletteObjScanReadData = Output(UInt(32.W))
  val paletteObjScanReadValid = Output(Bool())
  val oamScanAddr = Input(UInt(8.W))
  val oamScanReadData = Output(UInt(32.W))
  val oamScanReadValid = Output(Bool())
}

final class MemoryMux extends Module {
  val io = IO(new MemoryMuxIo)

  val region = io.req.addr(27, 24)
  val isGamePakRom =
    region === "h8".U || region === "h9".U ||
      region === "hA".U || region === "hB".U ||
      region === "hC".U || region === "hD".U
  val isWorkRam = region === "h2".U || region === "h3".U
  val isBios = region === "h0".U && io.req.addr(27, 14) === 0.U
  val isIo = region === "h4".U
  val isDisplayIo = isIo && io.req.addr(11, 8) === 0.U && io.req.addr(7, 0) < "h60".U
  val isSoundIo = isIo && io.req.addr(11, 0) >= "h060".U && io.req.addr(11, 0) < "h0a8".U
  val isTimerIo = isIo && io.req.addr(11, 4) === "h10".U
  val isKeypadIo = isIo && io.req.addr(11, 2) === "h04C".U
  val serialWordOffset = Cat(io.req.addr(11, 2), 0.U(2.W))
  val isSerialIo = isIo && (
    serialWordOffset === "h120".U || serialWordOffset === "h124".U || serialWordOffset === "h128".U ||
      serialWordOffset === "h134".U || serialWordOffset === "h140".U || serialWordOffset === "h150".U ||
      serialWordOffset === "h154".U || serialWordOffset === "h158".U
  )
  val isPalette = region === "h5".U
  val isVram = region === "h6".U
  val isOam = region === "h7".U
  val isRead = io.req.enable && io.req.readNotWrite
  val isUnmapped = io.req.enable && !isBios && !isGamePakRom && !isIo && !isPalette && !isVram && !isOam && !isWorkRam
  val romRead = isRead && isGamePakRom
  val openBusReg = RegInit(0.U(32.W))
  val pendingOpenBusUpdateReg = RegInit(false.B)
  val bios = Module(new Bios)
  bios.io.req := io.req
  bios.io.load.addr := io.biosLoad.addr
  bios.io.load.data := io.biosLoad.data
  bios.io.load.write := io.biosLoad.write

  val workRam = Module(new WorkRam)
  workRam.io.req := io.req

  val paletteRam = Module(new PaletteRam)
  paletteRam.io.req := io.req
  paletteRam.io.scanAddr := io.paletteScanAddr
  paletteRam.io.scanAddr2 := io.paletteObjScanAddr
  val vram = Module(new Vram)
  vram.io.req := io.req
  vram.io.scanAddr := io.vramScanAddr
  vram.io.scanAddr2 := io.vramObjScanAddr
  val oam = Module(new OamRam)
  oam.io.req := io.req
  oam.io.scanAddr := io.oamScanAddr
  oam.io.scanAddr2 := 0.U
  val displayRegs = Module(new DisplayRegs)
  displayRegs.io.req := io.req
  val soundRegs = Module(new SoundRegs)
  soundRegs.io.req := io.req
  val keypadRegs = Module(new KeypadRegs)
  keypadRegs.io.req := io.req
  keypadRegs.io.keypad := io.keypad
  val timerBlock = Module(new TimerBlock)
  timerBlock.io.req := io.req
  timerBlock.io.newCycles := io.timerNewCycles
  timerBlock.io.newCyclesValid := io.timerNewCyclesValid
  val serialBlock = Module(new SerialBlock)
  serialBlock.io.req := io.req
  serialBlock.io.newCycles := io.timerNewCycles
  serialBlock.io.newCyclesValid := io.timerNewCyclesValid
  val systemRegs = Module(new SystemRegs)
  systemRegs.io.req := io.req
  systemRegs.io.irqLineFlags := io.irqLineFlags | displayRegs.io.irqFlags | keypadRegs.io.irqFlags |
    timerBlock.io.irqFlags | serialBlock.io.irqFlags

  io.rom.enable := romRead
  io.rom.addr := Cat(io.req.addr(24, 2), 0.U(2.W))

  val byteLane = io.req.addr(1, 0)
  val halfLane = io.req.addr(1)
  val selectedByte = MuxLookup(byteLane, io.rom.data(7, 0))(
    Seq(
      0.U -> io.rom.data(7, 0),
      1.U -> io.rom.data(15, 8),
      2.U -> io.rom.data(23, 16),
      3.U -> io.rom.data(31, 24)
    )
  )
  val selectedHalf = Mux(halfLane, io.rom.data(31, 16), io.rom.data(15, 0))
  val readData = MuxLookup(io.req.access, io.rom.data)(
    Seq(
      AccessSize.byte -> Cat(0.U(24.W), selectedByte),
      AccessSize.halfword -> Cat(0.U(16.W), selectedHalf),
      AccessSize.word -> io.rom.data
    )
  )

  val mappedReadData =
    Mux(
      isBios,
      bios.io.resp.readData,
      Mux(
        isGamePakRom,
        readData,
        Mux(
          isIo,
          Mux(
            isDisplayIo,
            displayRegs.io.resp.readData,
            Mux(
              isSoundIo,
              soundRegs.io.resp.readData,
              Mux(
                isTimerIo,
                timerBlock.io.resp.readData,
                Mux(
                  isKeypadIo,
                  keypadRegs.io.resp.readData,
                  Mux(isSerialIo, serialBlock.io.resp.readData, systemRegs.io.resp.readData)
                )
              )
            )
          ),
          Mux(
            isPalette,
            paletteRam.io.resp.readData,
            Mux(isVram, vram.io.resp.readData, Mux(isOam, oam.io.resp.readData, workRam.io.resp.readData))
          )
        )
      )
    )
  io.resp.readData := Mux(isUnmapped, openBusReg, mappedReadData)
  io.resp.done := Mux(
    isBios,
    bios.io.resp.done,
    Mux(
      isGamePakRom,
      romRead && io.rom.done,
      Mux(
        isIo,
        Mux(
          isDisplayIo,
          displayRegs.io.resp.done,
          Mux(
            isSoundIo,
            soundRegs.io.resp.done,
            Mux(
              isTimerIo,
              timerBlock.io.resp.done,
              Mux(isKeypadIo, keypadRegs.io.resp.done, Mux(isSerialIo, serialBlock.io.resp.done, systemRegs.io.resp.done))
            )
          )
        ),
        Mux(
          isPalette,
          paletteRam.io.resp.done,
          Mux(isVram, vram.io.resp.done, Mux(isOam, oam.io.resp.done, Mux(isWorkRam, workRam.io.resp.done, io.req.enable)))
        )
      )
    )
  )
  io.resp.unread := isUnmapped
  val mappedReadDone = io.req.enable && io.req.readNotWrite && io.resp.done && !isUnmapped
  when(mappedReadDone || (pendingOpenBusUpdateReg && io.resp.done)) {
    openBusReg := mappedReadData
  }
  pendingOpenBusUpdateReg := (io.req.enable && io.req.readNotWrite && !io.resp.done && !isUnmapped) ||
    (pendingOpenBusUpdateReg && !io.resp.done)
  io.irqFlags := systemRegs.io.irqFlags
  io.irqPending := systemRegs.io.irqPending
  io.irqEnable := systemRegs.io.irqEnable
  io.irqMasterEnable := systemRegs.io.irqMasterEnable
  io.waitCnt := systemRegs.io.waitCnt
  io.halt := systemRegs.io.halt
  io.displayDebug := displayRegs.io.debug
  io.timerDebug0 := timerBlock.io.debug0
  io.timerDebug1 := timerBlock.io.debug1
  io.timerDebug2 := timerBlock.io.debug2
  io.timerDebug3 := timerBlock.io.debug3
  io.timer0Tick := timerBlock.io.timer0Tick
  io.timer1Tick := timerBlock.io.timer1Tick
  io.displayState := displayRegs.io.state
  io.vramScanReadData := vram.io.scanReadData
  io.vramScanReadValid := vram.io.scanReadValid
  io.vramObjScanReadData := vram.io.scanReadData2
  io.vramObjScanReadValid := vram.io.scanReadValid2
  io.paletteScanReadData := paletteRam.io.scanReadData
  io.paletteScanReadValid := paletteRam.io.scanReadValid
  io.paletteObjScanReadData := paletteRam.io.scanReadData2
  io.paletteObjScanReadValid := paletteRam.io.scanReadValid2
  io.oamScanReadData := oam.io.scanReadData
  io.oamScanReadValid := oam.io.scanReadValid
}
