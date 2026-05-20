package gba.cpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

final class ThumbImmediateControl extends Bundle {
  val armInstruction = UInt(32.W)
}

object ThumbImmediateDecode {
  def decode(instruction: UInt): ThumbImmediateControl = {
    val opcode = instruction(12, 11)
    val rd = instruction(10, 8)
    val imm8 = instruction(7, 0)
    val armOpcode = MuxLookup(opcode, "hD".U)(
      Seq(
        "b00".U -> "hD".U,
        "b01".U -> "hA".U,
        "b10".U -> "h4".U,
        "b11".U -> "h2".U
      )
    )

    val result = Wire(new ThumbImmediateControl)
    result.armInstruction := Cat(
      0.U(6.W),
      1.U(1.W),
      armOpcode,
      1.U(1.W),
      Cat(0.U(1.W), rd),
      Cat(0.U(1.W), rd),
      0.U(4.W),
      imm8
    )
    result
  }
}

final class ThumbImmediateDecodeCheck extends Module {
  val io = IO(new Bundle {
    val instruction = Input(UInt(16.W))
    val control = Output(new ThumbImmediateControl)
  })

  io.control := ThumbImmediateDecode.decode(io.instruction)
}
