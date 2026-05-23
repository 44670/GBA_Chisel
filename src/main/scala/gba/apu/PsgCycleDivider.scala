package gba.apu

import chisel3._

final class PsgCycleDividerIo extends Bundle {
  val newCycles = Input(UInt(8.W))
  val newCyclesValid = Input(Bool())
  val tick = Output(Bool())
  val debugCycleSum = Output(UInt(8.W))
}

final class PsgCycleDivider extends Module {
  val io = IO(new PsgCycleDividerIo)

  val cycleSum = RegInit(0.U(8.W))
  val tickReg = RegInit(false.B)

  tickReg := false.B
  when(io.newCyclesValid) {
    cycleSum := (cycleSum +& io.newCycles)(7, 0)
  }.elsewhen(cycleSum >= 4.U) {
    tickReg := true.B
    cycleSum := cycleSum - 4.U
  }

  io.tick := tickReg
  io.debugCycleSum := cycleSum
}

final class PsgCycleDividerCheck extends Module {
  val io = IO(new PsgCycleDividerIo)
  val divider = Module(new PsgCycleDivider)
  divider.io.newCycles := io.newCycles
  divider.io.newCyclesValid := io.newCyclesValid
  io.tick := divider.io.tick
  io.debugCycleSum := divider.io.debugCycleSum
}
