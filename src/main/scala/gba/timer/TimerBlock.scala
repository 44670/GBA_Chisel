package gba.timer

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup
import gba.common._
import gba.mem.WorkRamReadData
import gba.mem.WorkRamWriteData

final class TimerBlockIo extends Bundle {
  val gbOn = Input(Bool())
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val newCycles = Input(UInt(8.W))
  val newCyclesValid = Input(Bool())
  val irqFlags = Output(UInt(16.W))
  val timer0Tick = Output(Bool())
  val timer1Tick = Output(Bool())
  val debug0 = Output(UInt(32.W))
  val debug1 = Output(UInt(32.W))
  val debug2 = Output(UInt(32.W))
  val debug3 = Output(UInt(32.W))
}

final class TimerBlock extends Module {
  val io = IO(new TimerBlockIo)

  val reloadRegs = RegInit(VecInit(Seq.fill(4)(0.U(16.W))))
  val controlRegs = RegInit(VecInit(Seq.fill(4)(0.U(16.W))))
  val timerOnRegs = RegInit(VecInit(Seq.fill(4)(false.B)))
  val timerOnNextRegs = RegInit(VecInit(Seq.fill(4)(false.B)))
  val counterRegs = RegInit(VecInit(Seq.fill(4)(0.U(17.W))))
  val counterReadbackRegs = RegInit(VecInit(Seq.fill(4)(0.U(16.W))))
  val prescaleRegs = RegInit(VecInit(Seq.fill(4)(0.U(11.W))))
  val prescaleBorderRegs = RegInit(VecInit(Seq.fill(4)(1.U(11.W))))
  val tickRegs = RegInit(VecInit(Seq.fill(4)(false.B)))
  tickRegs.foreach(_ := false.B)

  val inLowIo = io.req.addr(27, 0) < "h4000400".U(28.W)
  val hit = io.req.enable && io.req.addr(27, 24) === "h4".U && inLowIo && io.req.addr(11, 4) === "h10".U
  val write = hit && !io.req.readNotWrite
  val regWrite = write && !io.req.reset
  val timerIndex = io.req.addr(3, 2)
  val alignedWriteData = WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  val writeBytes = Wire(Vec(4, UInt(8.W)))
  writeBytes(0) := alignedWriteData(7, 0)
  writeBytes(1) := alignedWriteData(15, 8)
  writeBytes(2) := alignedWriteData(23, 16)
  writeBytes(3) := alignedWriteData(31, 24)

  def merged16(oldValue: UInt, lowByte: UInt, highByte: UInt, lowEnable: Bool, highEnable: Bool): UInt = {
    Cat(Mux(highEnable, highByte, oldValue(15, 8)), Mux(lowEnable, lowByte, oldValue(7, 0)))
  }

  val writeReload = regWrite && (io.req.byteEnable(0) || io.req.byteEnable(1))
  val writeControl = regWrite && (io.req.byteEnable(2) || io.req.byteEnable(3))
  val nextReload = merged16(
    reloadRegs(timerIndex),
    writeBytes(0),
    writeBytes(1),
    io.req.byteEnable(0),
    io.req.byteEnable(1)
  )
  val nextControlRaw = merged16(
    controlRegs(timerIndex),
    writeBytes(2),
    writeBytes(3),
    io.req.byteEnable(2),
    io.req.byteEnable(3)
  )
  val nextControl = nextControlRaw & "h00c7".U

  when(io.req.reset) {
    reloadRegs.foreach(_ := 0.U)
    controlRegs.foreach(_ := 0.U)
  }.elsewhen(writeReload) {
    reloadRegs(timerIndex) := nextReload
  }
  when(writeControl) {
    val wasStopped = !timerOnRegs(timerIndex)
    controlRegs(timerIndex) := nextControl
    when(io.gbOn) {
      timerOnNextRegs(timerIndex) := nextControl(7)
      when(nextControl(7) && wasStopped) {
        counterRegs(timerIndex) := Cat(0.U(1.W), Mux(writeReload, nextReload, reloadRegs(timerIndex)))
        prescaleRegs(timerIndex) := 0.U
      }
    }
  }

  def prescaleBorder(control: UInt): UInt = {
    MuxLookup(control(1, 0), 1.U(11.W))(
      Seq(
        0.U -> 1.U(11.W),
        1.U -> 64.U(11.W),
        2.U -> 256.U(11.W),
        3.U -> 1024.U(11.W)
      )
    )
  }

  for (i <- 0 until 4) {
    val control = controlRegs(i)
    val timerOn = timerOnRegs(i)
    val timerOnNext = timerOnNextRegs(i)
    val countUp = control(2) && i.U =/= 0.U
    val previousTick = if (i == 0) false.B else tickRegs(i - 1)
    val active = timerOn && timerOnNext
    val incomingCycles = Mux(io.newCyclesValid, io.newCycles, 0.U(8.W))
    val startCycle = io.newCyclesValid && !timerOn && timerOnNext && !countUp && io.newCycles >= 2.U
    val countUpCycle = active && countUp && previousTick
    val border = prescaleBorderRegs(i)
    val startCycles = io.newCycles - 2.U
    val counterPlusStartCycles = counterRegs(i) +& startCycles
    val counterPlusIncoming = counterRegs(i) +& incomingCycles
    val counterPlusOne = counterRegs(i) + 1.U
    val prescalePlusStartCycles = prescaleRegs(i) +& startCycles
    val prescalePlusIncoming = prescaleRegs(i) +& incomingCycles
    val reloadAfterOverflow = counterRegs(i) - "h10000".U +& reloadRegs(i)
    val reloadAfterOverflowPlusIncoming = reloadAfterOverflow +& incomingCycles
    val prescaleAfterBorderPlusIncoming = prescaleRegs(i) - border +& incomingCycles

    when(io.gbOn && io.newCyclesValid) {
      timerOnRegs(i) := timerOnNext
    }
    when(io.gbOn) {
      prescaleBorderRegs(i) := prescaleBorder(control)
    }
    when(io.gbOn && timerOnNext) {
      when(startCycle) {
        when(control(1, 0) === 0.U) {
          counterRegs(i) := counterPlusStartCycles(16, 0)
        }.otherwise {
          prescaleRegs(i) := prescalePlusStartCycles(10, 0)
        }
      }.elsewhen(active && counterRegs(i)(16)) {
        when(!countUp && control(1, 0) === 0.U) {
          counterRegs(i) := reloadAfterOverflowPlusIncoming(16, 0)
        }.otherwise {
          counterRegs(i) := reloadAfterOverflow(16, 0)
        }
        tickRegs(i) := true.B
      }.elsewhen(active && countUpCycle) {
        counterRegs(i) := counterPlusOne(16, 0)
      }.elsewhen(active && !countUp && prescaleRegs(i) >= border) {
        prescaleRegs(i) := prescaleAfterBorderPlusIncoming(10, 0)
        counterRegs(i) := counterPlusOne(16, 0)
      }.elsewhen(io.newCyclesValid && active && !countUp) {
        when(control(1, 0) === 0.U) {
          counterRegs(i) := counterPlusIncoming(16, 0)
        }.otherwise {
          prescaleRegs(i) := prescalePlusIncoming(10, 0)
        }
      }
    }
    counterReadbackRegs(i) := counterRegs(i)(15, 0)
  }

  val readWords = Wire(Vec(4, UInt(32.W)))
  for (i <- 0 until 4) {
    readWords(i) := Cat(0.U(8.W), controlRegs(i)(7, 0), counterReadbackRegs(i))
  }
  val readWord = MuxLookup(timerIndex, readWords(0))(Seq(0.U -> readWords(0), 1.U -> readWords(1), 2.U -> readWords(2), 3.U -> readWords(3)))

  io.resp.readData := WorkRamReadData.rotate(readWord, io.req.addr(1, 0), io.req.access)
  io.resp.done := hit
  io.resp.unread := io.req.enable && !hit
  io.irqFlags := Cat(0.U(9.W), tickRegs(3) && controlRegs(3)(6), tickRegs(2) && controlRegs(2)(6), tickRegs(1) && controlRegs(1)(6), tickRegs(0) && controlRegs(0)(6), 0.U(3.W))
  io.timer0Tick := tickRegs(0)
  io.timer1Tick := tickRegs(1)
  io.debug0 := readWords(0)
  io.debug1 := readWords(1)
  io.debug2 := readWords(2)
  io.debug3 := readWords(3)
}

final class TimerBlockCheck extends Module {
  val io = IO(new TimerBlockIo)
  val timers = Module(new TimerBlock)
  timers.io <> io
}
