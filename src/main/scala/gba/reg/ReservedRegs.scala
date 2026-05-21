package gba.reg

import chisel3._
import chisel3.util.Cat

object ReservedRegs {
  def isReservedOffset(offset: UInt): Bool = {
    val wordOffset = Cat(offset(11, 2), 0.U(2.W))
    wordOffset === "h058".U ||
    wordOffset === "h05c".U ||
    wordOffset === "h08c".U ||
    wordOffset === "h0a8".U ||
    wordOffset === "h0ac".U ||
    (wordOffset >= "h0e0".U && wordOffset <= "h0fc".U)
  }
}
