package gba.cpu

import chisel3._
import chisel3.util.MuxLookup

object ArmCondition {
  def shouldExecute(cond: UInt, status: CpuStatus): Bool = {
    MuxLookup(cond, false.B)(
      Seq(
        "h0".U -> status.zero,
        "h1".U -> !status.zero,
        "h2".U -> status.carry,
        "h3".U -> !status.carry,
        "h4".U -> status.negative,
        "h5".U -> !status.negative,
        "h6".U -> status.overflow,
        "h7".U -> !status.overflow,
        "h8".U -> (status.carry && !status.zero),
        "h9".U -> (!status.carry || status.zero),
        "hA".U -> (status.negative === status.overflow),
        "hB".U -> (status.negative =/= status.overflow),
        "hC".U -> (!status.zero && status.negative === status.overflow),
        "hD".U -> (status.zero || status.negative =/= status.overflow),
        "hE".U -> true.B
      )
    )
  }
}

final class ArmConditionCheck extends Module {
  val io = IO(new Bundle {
    val cond = Input(UInt(4.W))
    val zero = Input(Bool())
    val carry = Input(Bool())
    val negative = Input(Bool())
    val overflow = Input(Bool())
    val execute = Output(Bool())
  })

  val status = Wire(new CpuStatus)
  status.halt := false.B
  status.zero := io.zero
  status.carry := io.carry
  status.negative := io.negative
  status.overflow := io.overflow
  status.thumb := false.B
  status.mode := CpuMode.supervisor
  status.irqDisable := true.B
  status.fiqDisable := true.B

  io.execute := ArmCondition.shouldExecute(io.cond, status)
}
