package gba.cpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.Fill

final class ThumbBranchControl extends Bundle {
  val armInstruction = UInt(32.W)
  val condition = UInt(4.W)
  val softwareInterrupt = Bool()
  val longBranchWithLink = Bool()
}

object ThumbBranchDecode {
  def decode(instruction: UInt): ThumbBranchControl = {
    val top = instruction(15, 13)
    val isConditionalGroup = top === "b110".U
    val condition = instruction(11, 8)
    val isSoftwareInterrupt = isConditionalGroup && condition === "hF".U
    val isUnconditional = top === "b111".U && !instruction(12)
    val isLongBranchWithLink = top === "b111".U && instruction(12)
    val conditionalImm24 = Cat(Fill(16, instruction(7)), instruction(7, 0))
    val unconditionalImm24 = Cat(Fill(13, instruction(10)), instruction(10, 0))
    val imm24 = Mux(isConditionalGroup, conditionalImm24, unconditionalImm24)

    val result = Wire(new ThumbBranchControl)
    result.armInstruction := Cat(0.U(4.W), "b101".U(3.W), 0.U(1.W), imm24)
    result.condition := Mux(isConditionalGroup, condition, "hE".U)
    result.softwareInterrupt := isSoftwareInterrupt
    result.longBranchWithLink := isLongBranchWithLink
    result
  }
}

final class ThumbBranchDecodeCheck extends Module {
  val io = IO(new Bundle {
    val instruction = Input(UInt(16.W))
    val control = Output(new ThumbBranchControl)
  })

  io.control := ThumbBranchDecode.decode(io.instruction)
}
