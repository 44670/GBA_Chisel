package gba.cpu

import chisel3._
import chisel3.util.Cat

final class ThumbFormat0Control extends Bundle {
  val armInstruction = UInt(32.W)
}

object ThumbFormat0Decode {
  def decode(instruction: UInt): ThumbFormat0Control = {
    val shiftOrAddSub = instruction(12, 11)
    val isAddSub = shiftOrAddSub === "b11".U
    val useImmediate = instruction(10)
    val isSub = instruction(9)
    val rn = instruction(5, 3)
    val rd = instruction(2, 0)
    val rmOrImm3 = instruction(8, 6)

    val shiftedOp2 = Cat(instruction(10, 6), instruction(12, 11), 0.U(1.W), Cat(0.U(1.W), rn))
    val addSubOp2 = Mux(useImmediate, Cat(0.U(9.W), rmOrImm3), Cat(0.U(9.W), rmOrImm3))
    val op2 = Mux(isAddSub, addSubOp2, shiftedOp2)
    val opcode = Mux(isAddSub, Mux(isSub, "h2".U, "h4".U), "hD".U)
    val firstOperand = Mux(isAddSub, Cat(0.U(1.W), rn), 0.U(4.W))

    val result = Wire(new ThumbFormat0Control)
    result.armInstruction := Cat(
      0.U(6.W),
      isAddSub && useImmediate,
      opcode,
      1.U(1.W),
      firstOperand,
      Cat(0.U(1.W), rd),
      op2
    )
    result
  }
}

final class ThumbFormat0DecodeCheck extends Module {
  val io = IO(new Bundle {
    val instruction = Input(UInt(16.W))
    val control = Output(new ThumbFormat0Control)
  })

  io.control := ThumbFormat0Decode.decode(io.instruction)
}
