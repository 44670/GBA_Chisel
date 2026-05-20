package gba.cpu

import chisel3._
import chisel3.util.Cat

object CpuMode {
  val user: UInt = "h0".U(4.W)
  val fiq: UInt = "h1".U(4.W)
  val irq: UInt = "h2".U(4.W)
  val supervisor: UInt = "h3".U(4.W)
  val abort: UInt = "h7".U(4.W)
  val undefined: UInt = "hB".U(4.W)
  val system: UInt = "hF".U(4.W)
}

final class CpuStatus extends Bundle {
  val halt = Bool()
  val zero = Bool()
  val carry = Bool()
  val negative = Bool()
  val overflow = Bool()
  val thumb = Bool()
  val mode = UInt(4.W)
  val irqDisable = Bool()
  val fiqDisable = Bool()

  def asDebugMixed: UInt = Cat(
    0.U(20.W),
    fiqDisable,
    irqDisable,
    mode,
    thumb,
    overflow,
    negative,
    carry,
    zero,
    halt
  )

  def asCpsr: UInt = Cat(
    negative,
    zero,
    carry,
    overflow,
    0.U(20.W),
    irqDisable,
    fiqDisable,
    thumb,
    1.U(1.W),
    mode
  )
}

object CpuStatus {
  def reset: CpuStatus = {
    val status = Wire(new CpuStatus)
    status.halt := false.B
    status.zero := false.B
    status.carry := false.B
    status.negative := false.B
    status.overflow := false.B
    status.thumb := false.B
    status.mode := CpuMode.supervisor
    status.irqDisable := true.B
    status.fiqDisable := true.B
    status
  }
}
