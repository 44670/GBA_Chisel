package gba.gpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

object ColorEffects {
  private def capCoeff(value: UInt): UInt = Mux(value > 16.U, 16.U(5.W), value)

  private def brightenChannel(channel: UInt, coeff: UInt): UInt = {
    val delta = ((31.U - channel) * coeff)(8, 0) >> 4
    val bright = channel +& delta
    Mux(bright > 31.U, 31.U(5.W), bright(4, 0))
  }

  private def darkenChannel(channel: UInt, coeff: UInt): UInt = {
    val delta = (channel * coeff)(8, 0) >> 4
    Mux(channel > delta, (channel - delta)(4, 0), 0.U(5.W))
  }

  def applyBrightness(color: UInt, bldcnt: UInt, bldy: UInt, firstTarget: Bool): UInt = {
    val coeff = capCoeff(bldy)
    val mode = bldcnt(7, 6)
    val red = color(14, 10)
    val green = color(9, 5)
    val blue = color(4, 0)
    val brighter = Cat(brightenChannel(red, coeff), brightenChannel(green, coeff), brightenChannel(blue, coeff))
    val darker = Cat(darkenChannel(red, coeff), darkenChannel(green, coeff), darkenChannel(blue, coeff))
    Mux(firstTarget, MuxLookup(mode, color)(Seq(2.U -> brighter, 3.U -> darker)), color)
  }
}
