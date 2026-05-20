package gba.cpu

import chisel3._

final class ArmDataProcessingExecuteResult extends Bundle {
  val rd = UInt(4.W)
  val value = UInt(32.W)
  val writeBack = Bool()
  val updateFlags = Bool()
  val zero = Bool()
  val carry = Bool()
  val negative = Bool()
  val overflow = Bool()
}

object ArmDataProcessingExecute {
  def execute(
      instruction: UInt,
      rnValue: UInt,
      rmValue: UInt,
      rsValue: UInt,
      carryIn: Bool
  ): ArmDataProcessingExecuteResult = {
    val control = ArmDataProcessingDecode.decode(instruction)
    val immediate = ArmImmediate.expand(instruction(11, 0))
    val shifter = ArmShifter.compute(
      rmValue,
      instruction(6, 5),
      Mux(instruction(4), rsValue(7, 0), instruction(11, 7)),
      instruction(4),
      carryIn
    )

    val operand2 = Mux(control.useImmediate, immediate.value, shifter.value)
    val shifterCarry = Mux(control.useImmediate, Mux(immediate.useOldCarry, carryIn, immediate.carry), shifter.carry)
    val aluOp1 = Mux(control.switchOperands, operand2, rnValue)
    val aluOp2 = Mux(control.switchOperands, rnValue, operand2)
    val aluResult = ArmAlu.compute(control.aluOp, aluOp1, aluOp2, carryIn, shifterCarry)

    val result = Wire(new ArmDataProcessingExecuteResult)
    result.rd := instruction(15, 12)
    result.value := aluResult.value
    result.writeBack := control.writeBack
    result.updateFlags := control.updateFlags
    result.zero := aluResult.zero
    result.carry := aluResult.carry
    result.negative := aluResult.negative
    result.overflow := aluResult.overflow
    result
  }
}

final class ArmDataProcessingExecuteCheck extends Module {
  val io = IO(new Bundle {
    val instruction = Input(UInt(32.W))
    val rnValue = Input(UInt(32.W))
    val rmValue = Input(UInt(32.W))
    val rsValue = Input(UInt(32.W))
    val carryIn = Input(Bool())
    val result = Output(new ArmDataProcessingExecuteResult)
  })

  io.result := ArmDataProcessingExecute.execute(io.instruction, io.rnValue, io.rmValue, io.rsValue, io.carryIn)
}
