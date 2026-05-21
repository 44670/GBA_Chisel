package gba.cpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

final class ThumbAluControl extends Bundle {
  val armInstruction = UInt(32.W)
  val isMultiply = Bool()
}

object ThumbAluDecode {
  def decode(instruction: UInt): ThumbAluControl = {
    val opcode = instruction(9, 6)
    val rs = instruction(5, 3)
    val rd = instruction(2, 0)

    val aluOpcode = MuxLookup(opcode, opcode)(
      Seq(
        "h2".U -> "hD".U,
        "h3".U -> "hD".U,
        "h4".U -> "hD".U,
        "h7".U -> "hD".U,
        "h9".U -> "h3".U
      )
    )
    val shiftOp2 = MuxLookup(opcode, Cat(0.U(9.W), rs))(
      Seq(
        "h2".U -> Cat(0.U(1.W), rs, "b0001".U(4.W), 0.U(1.W), rd),
        "h3".U -> Cat(0.U(1.W), rs, "b0011".U(4.W), 0.U(1.W), rd),
        "h4".U -> Cat(0.U(1.W), rs, "b0101".U(4.W), 0.U(1.W), rd),
        "h7".U -> Cat(0.U(1.W), rs, "b0111".U(4.W), 0.U(1.W), rd),
        "h9".U -> 0.U(12.W)
      )
    )
    val rn = Mux(opcode === "h9".U, Cat(0.U(1.W), rs), Cat(0.U(1.W), rd))
    val rdest = Cat(0.U(1.W), rd)
    val dataProcessing = Cat(
      0.U(6.W),
      opcode === "h9".U,
      aluOpcode,
      1.U(1.W),
      rn,
      rdest,
      shiftOp2
    )
    val multiply = "h00100090".U | (rd << 16) | (rs << 8) | rd
    val arm = Mux(opcode === "hD".U, multiply, dataProcessing)

    val result = Wire(new ThumbAluControl)
    result.armInstruction := arm
    result.isMultiply := opcode === "hD".U
    result
  }
}

final class ThumbAluDecodeCheck extends Module {
  val io = IO(new Bundle {
    val instruction = Input(UInt(16.W))
    val control = Output(new ThumbAluControl)
  })

  io.control := ThumbAluDecode.decode(io.instruction)
}
