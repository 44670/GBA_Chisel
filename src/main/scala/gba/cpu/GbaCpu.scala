package gba.cpu

import chisel3._
import gba.common._

final class DmaCycleInputs extends Bundle {
  val newCycles = Input(Bool())
  val firstCycles = Input(Bool())
  val dwordCycles = Input(Bool())
  val toRom = Input(Bool())
  val initCycles = Input(Bool())
  val addrUp = Input(UInt(4.W))
}

final class CpuDebugInputs extends Bundle {
  val dispstat = Input(UInt(32.W))
  val fifoCount = Input(UInt(16.W))
  val timer0 = Input(UInt(32.W))
  val timer1 = Input(UInt(32.W))
  val timer2 = Input(UInt(32.W))
  val timer3 = Input(UInt(32.W))
}

final class GbaCpuIo extends Bundle {
  val gbaOn = Input(Bool())
  val coreReset = Input(Bool())

  val busReq = Output(new ProcBusRequest)
  val busResp = Input(new ProcBusResponse)

  val waitCntValue = Input(UInt(15.W))
  val waitCntUpdate = Input(Bool())
  val busLowBits = Output(UInt(2.W))

  val settle = Input(Bool())
  val dmaOn = Input(Bool())
  val doStep = Input(Bool())
  val done = Output(Bool())
  val busIdle = Output(Bool())
  val pcInBios = Output(Bool())
  val lastRead = Output(UInt(32.W))
  val jump = Output(Bool())

  val newCycles = Output(UInt(8.W))
  val newCyclesValid = Output(Bool())
  val dmaCycles = new DmaCycleInputs

  val irqFlags = Input(UInt(16.W))
  val irqPending = Input(Bool())
  val newHalt = Input(Bool())

  val debugIn = new CpuDebugInputs
  val trace = new CpuTracePort
}

final class GbaCpu extends Module {
  val io = IO(new GbaCpuIo)
  val status = CpuStatus.reset

  io.busReq.addr := 0.U
  io.busReq.writeData := 0.U
  io.busReq.readNotWrite := true.B
  io.busReq.enable := false.B
  io.busReq.access := AccessSize.word
  io.busReq.byteEnable := "b1111".U
  io.busReq.reset := io.coreReset

  io.busLowBits := 0.U
  io.done := false.B
  io.busIdle := true.B
  io.pcInBios := false.B
  io.lastRead := 0.U
  io.jump := false.B

  io.newCycles := 0.U
  io.newCyclesValid := false.B

  io.trace.valid := false.B
  io.trace.pc := 0.U
  io.trace.instr := 0.U
  io.trace.mixed := status.asDebugMixed
}
