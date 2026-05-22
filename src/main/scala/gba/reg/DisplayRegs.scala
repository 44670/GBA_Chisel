package gba.reg

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup
import gba.common._
import gba.mem.WorkRamReadData
import gba.mem.WorkRamWriteData

final class DisplayState extends Bundle {
  val dispcnt = UInt(16.W)
  val dispstat = UInt(16.W)
  val vcount = UInt(8.W)
  val dot = UInt(11.W)
  val hblank = Bool()
  val vblank = Bool()
  val videoDmaStart = Bool()
  val videoDmaStop = Bool()
  val bg0cnt = UInt(16.W)
  val bg0hofs = UInt(9.W)
  val bg0vofs = UInt(9.W)
  val bg1cnt = UInt(16.W)
  val bg1hofs = UInt(9.W)
  val bg1vofs = UInt(9.W)
  val bg2cnt = UInt(16.W)
  val bg2hofs = UInt(9.W)
  val bg2vofs = UInt(9.W)
  val bg2pa = UInt(16.W)
  val bg2pb = UInt(16.W)
  val bg2pc = UInt(16.W)
  val bg2pd = UInt(16.W)
  val bg2x = UInt(28.W)
  val bg2y = UInt(28.W)
  val bg3cnt = UInt(16.W)
  val bg3hofs = UInt(9.W)
  val bg3vofs = UInt(9.W)
  val bg3pa = UInt(16.W)
  val bg3pb = UInt(16.W)
  val bg3pc = UInt(16.W)
  val bg3pd = UInt(16.W)
  val bg3x = UInt(28.W)
  val bg3y = UInt(28.W)
  val win0h = UInt(16.W)
  val win1h = UInt(16.W)
  val win0v = UInt(16.W)
  val win1v = UInt(16.W)
  val winin = UInt(16.W)
  val winout = UInt(16.W)
  val mosaic = UInt(16.W)
  val bldcnt = UInt(16.W)
  val bldalpha = UInt(16.W)
  val bldy = UInt(5.W)
}

final class DisplayRegsIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val irqFlags = Output(UInt(16.W))
  val debug = Output(UInt(32.W))
  val state = Output(new DisplayState)
}

final class DisplayRegs extends Module {
  val io = IO(new DisplayRegsIo)

  val halfRegInit = Seq.tabulate(48) {
    case 0 => "h0080".U(16.W)
    case 16 | 19 | 24 | 27 => "h0100".U(16.W)
    case _ => 0.U(16.W)
  }
  val halfRegs = RegInit(VecInit(halfRegInit))
  val lineCounter = RegInit(0.U(8.W))
  val dotCounter = RegInit(0.U(11.W))
  val vblankReg = RegInit(false.B)
  val hblankReg = RegInit(false.B)
  val vcounterReg = RegInit(false.B)

  val nextDotWrap = dotCounter === 1231.U
  val nextDot = Mux(nextDotWrap, 0.U, dotCounter + 1.U)
  val nextLine = Mux(nextDotWrap, Mux(lineCounter === 227.U, 0.U, lineCounter + 1.U), lineCounter)
  dotCounter := nextDot
  lineCounter := nextLine

  val vcountSetting = halfRegs(2)(15, 8)
  val nextHblank = nextDot >= 1008.U
  val nextVblank = nextLine >= 160.U && nextLine <= 226.U
  val lineStepVcounter = nextLine === vcountSetting
  val nextVcounter = Mux(nextDotWrap, lineStepVcounter, vcounterReg)
  val hblankEnter = !hblankReg && nextHblank
  val vblankEnter = !vblankReg && nextVblank
  val vcounterEnter = nextDotWrap && !vcounterReg && lineStepVcounter
  val videoDmaStart = hblankEnter && lineCounter >= 2.U && lineCounter < 162.U
  val videoDmaStop = hblankEnter && lineCounter === 162.U
  hblankReg := nextHblank
  vblankReg := nextVblank
  vcounterReg := nextVcounter

  val hit = io.req.enable && io.req.addr(27, 24) === "h4".U && io.req.addr(11, 8) === 0.U && io.req.addr(7, 0) < "h60".U
  val write = hit && !io.req.readNotWrite
  val offset = io.req.addr(7, 0)
  val wordOffset = Cat(offset(7, 2), 0.U(2.W))
  val alignedWriteData = WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  val writeBytes = Wire(Vec(4, UInt(8.W)))
  writeBytes(0) := alignedWriteData(7, 0)
  writeBytes(1) := alignedWriteData(15, 8)
  writeBytes(2) := alignedWriteData(23, 16)
  writeBytes(3) := alignedWriteData(31, 24)

  for (i <- 0 until 48) {
    val halfBase = i * 2
    val wordBase = halfBase & ~3
    val lane = halfBase & 3
    val canWrite = i != 3 && i != 43
    when(write && wordOffset === wordBase.U && canWrite.B) {
      val oldValue = halfRegs(i)
      val lowByte = Mux(io.req.byteEnable(lane), writeBytes(lane), oldValue(7, 0))
      val highByte = Mux(io.req.byteEnable(lane + 1), writeBytes(lane + 1), oldValue(15, 8))
      val merged = Cat(highByte, lowByte)
      if (i == 2) {
        halfRegs(i) := Cat(merged(15, 8), 0.U(2.W), merged(5, 3), vcounterReg, hblankReg, vblankReg)
      } else if (i == 21 || i == 23 || i == 29 || i == 31) {
        halfRegs(i) := merged & "h0fff".U
      } else if (i == 36 || i == 37) {
        halfRegs(i) := merged & "h3f3f".U
      } else if (i == 40) {
        halfRegs(i) := merged & "h3fff".U
      } else if (i == 41) {
        halfRegs(i) := merged & "h1f1f".U
      } else if (i == 42) {
        halfRegs(i) := merged & "h001f".U
      } else {
        halfRegs(i) := merged
      }
    }
  }

  val dispstat = Cat(vcountSetting, 0.U(2.W), halfRegs(2)(5, 3), vcounterReg, hblankReg, vblankReg)
  val lowIndex = wordOffset(6, 1)
  val highIndex = lowIndex + 1.U
  val storedWord = Cat(halfRegs(highIndex), halfRegs(lowIndex))
  val readWord = Mux(wordOffset === "h004".U, Cat(0.U(8.W), lineCounter, dispstat), storedWord)

  io.resp.readData := WorkRamReadData.rotate(readWord, io.req.addr(1, 0), io.req.access)
  io.resp.done := hit
  io.resp.unread := io.req.enable && !hit
  io.irqFlags := Cat(
    0.U(13.W),
    vcounterEnter && halfRegs(2)(5),
    hblankEnter && halfRegs(2)(4),
    vblankEnter && halfRegs(2)(3)
  )
  io.debug := Cat(0.U(8.W), lineCounter, dispstat)
  io.state.dispcnt := halfRegs(0)
  io.state.dispstat := dispstat
  io.state.vcount := lineCounter
  io.state.dot := dotCounter
  io.state.hblank := hblankReg
  io.state.vblank := vblankReg
  io.state.videoDmaStart := videoDmaStart
  io.state.videoDmaStop := videoDmaStop
  io.state.bg0cnt := halfRegs(4)
  io.state.bg0hofs := halfRegs(8)(8, 0)
  io.state.bg0vofs := halfRegs(9)(8, 0)
  io.state.bg1cnt := halfRegs(5)
  io.state.bg1hofs := halfRegs(10)(8, 0)
  io.state.bg1vofs := halfRegs(11)(8, 0)
  io.state.bg2cnt := halfRegs(6)
  io.state.bg2hofs := halfRegs(12)(8, 0)
  io.state.bg2vofs := halfRegs(13)(8, 0)
  io.state.bg2pa := halfRegs(16)
  io.state.bg2pb := halfRegs(17)
  io.state.bg2pc := halfRegs(18)
  io.state.bg2pd := halfRegs(19)
  io.state.bg2x := Cat(halfRegs(21)(11, 0), halfRegs(20))
  io.state.bg2y := Cat(halfRegs(23)(11, 0), halfRegs(22))
  io.state.bg3cnt := halfRegs(7)
  io.state.bg3hofs := halfRegs(14)(8, 0)
  io.state.bg3vofs := halfRegs(15)(8, 0)
  io.state.bg3pa := halfRegs(24)
  io.state.bg3pb := halfRegs(25)
  io.state.bg3pc := halfRegs(26)
  io.state.bg3pd := halfRegs(27)
  io.state.bg3x := Cat(halfRegs(29)(11, 0), halfRegs(28))
  io.state.bg3y := Cat(halfRegs(31)(11, 0), halfRegs(30))
  io.state.win0h := halfRegs(32)
  io.state.win1h := halfRegs(33)
  io.state.win0v := halfRegs(34)
  io.state.win1v := halfRegs(35)
  io.state.winin := halfRegs(36)
  io.state.winout := halfRegs(37)
  io.state.mosaic := halfRegs(38)
  io.state.bldcnt := halfRegs(40)
  io.state.bldalpha := halfRegs(41)
  io.state.bldy := halfRegs(42)(4, 0)
}

final class DisplayRegsCheck extends Module {
  val io = IO(new DisplayRegsIo)
  val regs = Module(new DisplayRegs)
  regs.io <> io
}
