package gba.gpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

object ColorEffects {
  private def capCoeff(value: UInt): UInt = Mux(value > 16.U, 16.U(5.W), value)

  private def blendChannel(first: UInt, second: UInt, firstCoeff: UInt, secondCoeff: UInt): UInt = {
    val mixed = ((first * firstCoeff) +& (second * secondCoeff)) >> 4
    Mux(mixed > 31.U, 31.U(5.W), mixed(4, 0))
  }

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

  def alphaBlend(first: UInt, second: UInt, bldalpha: UInt): UInt = {
    val firstCoeff = capCoeff(bldalpha(4, 0))
    val secondCoeff = capCoeff(bldalpha(12, 8))
    val firstRed = first(14, 10)
    val firstGreen = first(9, 5)
    val firstBlue = first(4, 0)
    val secondRed = second(14, 10)
    val secondGreen = second(9, 5)
    val secondBlue = second(4, 0)
    Cat(
      blendChannel(firstRed, secondRed, firstCoeff, secondCoeff),
      blendChannel(firstGreen, secondGreen, firstCoeff, secondCoeff),
      blendChannel(firstBlue, secondBlue, firstCoeff, secondCoeff)
    )
  }
}

class ColorEffectsCheck extends Module {
  val io = IO(new Bundle {
    val first = Input(UInt(15.W))
    val second = Input(UInt(15.W))
    val bldalpha = Input(UInt(16.W))
    val color = Input(UInt(15.W))
    val bldcnt = Input(UInt(16.W))
    val bldy = Input(UInt(5.W))
    val firstTarget = Input(Bool())
    val blended = Output(UInt(15.W))
    val brightness = Output(UInt(15.W))
  })

  io.blended := ColorEffects.alphaBlend(io.first, io.second, io.bldalpha)
  io.brightness := ColorEffects.applyBrightness(io.color, io.bldcnt, io.bldy, io.firstTarget)
}
