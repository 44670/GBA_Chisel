package gba.timer

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup
import gba.common._
import gba.mem.WorkRamReadData
import gba.mem.WorkRamWriteData

final class TimerBlockIo extends Bundle {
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
  val counterRegs = RegInit(VecInit(Seq.fill(4)(0.U(16.W))))
  val prescaleRegs = RegInit(VecInit(Seq.fill(4)(0.U(10.W))))
  val tickWires = Wire(Vec(4, Bool()))
  tickWires.foreach(_ := false.B)

  val hit = io.req.enable && io.req.addr(27, 24) === "h4".U && io.req.addr(11, 4) === "h10".U
  val write = hit && !io.req.readNotWrite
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

  val writeReload = write && (io.req.byteEnable(0) || io.req.byteEnable(1))
  val writeControl = write && (io.req.byteEnable(2) || io.req.byteEnable(3))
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

  when(writeReload) {
    reloadRegs(timerIndex) := nextReload
  }
  when(writeControl) {
    val wasStopped = !controlRegs(timerIndex)(7)
    controlRegs(timerIndex) := nextControl
    when(nextControl(7) && wasStopped) {
      counterRegs(timerIndex) := Mux(writeReload, nextReload, reloadRegs(timerIndex))
      prescaleRegs(timerIndex) := 0.U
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
    val enabled = control(7)
    val countUp = control(2) && i.U =/= 0.U
    val previousTick = if (i == 0) false.B else tickWires(i - 1)
    val normalCycle = io.newCyclesValid && enabled && !countUp
    val countUpCycle = enabled && countUp && previousTick
    val border = prescaleBorder(control)
    val prescaleTotal = prescaleRegs(i) +& io.newCycles
    val prescaleIncrements = Mux(control(1, 0) === 0.U, io.newCycles, (prescaleTotal / border)(7, 0))
    val prescaleNext = Mux(control(1, 0) === 0.U, 0.U(10.W), (prescaleTotal % border)(9, 0))
    val increments = Mux(countUp, 1.U(8.W), prescaleIncrements)
    val counterTotal = counterRegs(i) +& increments
    val overflow = counterTotal(16)
    val overflowRemainder = counterTotal(15, 0)
    val nextCounter = Mux(overflow, (reloadRegs(i) + overflowRemainder)(15, 0), counterTotal(15, 0))

    when(normalCycle || countUpCycle) {
      counterRegs(i) := nextCounter
      prescaleRegs(i) := Mux(countUp, prescaleRegs(i), prescaleNext)
    }
    tickWires(i) := (normalCycle || countUpCycle) && overflow
  }

  val readWords = Wire(Vec(4, UInt(32.W)))
  for (i <- 0 until 4) {
    readWords(i) := Cat(0.U(8.W), controlRegs(i)(7, 0), counterRegs(i))
  }
  val readWord = MuxLookup(timerIndex, readWords(0))(Seq(0.U -> readWords(0), 1.U -> readWords(1), 2.U -> readWords(2), 3.U -> readWords(3)))

  io.resp.readData := WorkRamReadData.rotate(readWord, io.req.addr(1, 0), io.req.access)
  io.resp.done := hit
  io.resp.unread := io.req.enable && !hit
  io.irqFlags := Cat(0.U(9.W), tickWires(3) && controlRegs(3)(6), tickWires(2) && controlRegs(2)(6), tickWires(1) && controlRegs(1)(6), tickWires(0) && controlRegs(0)(6), 0.U(3.W))
  io.timer0Tick := tickWires(0)
  io.timer1Tick := tickWires(1)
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
