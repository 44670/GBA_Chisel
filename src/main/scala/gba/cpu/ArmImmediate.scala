package gba.cpu

import chisel3._

final class ArmImmediateResult extends Bundle {
  val value = UInt(32.W)
  val carry = Bool()
  val useOldCarry = Bool()
}

object ArmImmediate {
  def expand(op2: UInt): ArmImmediateResult = {
    val result = Wire(new ArmImmediateResult)
    val rotateAmount = op2(11, 8) ## 0.U(1.W)
    val base = op2(7, 0).asUInt.pad(32)
    val rotated = (base >> rotateAmount) | (base << (32.U - rotateAmount))

    result.useOldCarry := rotateAmount === 0.U
    result.carry := Mux(result.useOldCarry, false.B, ((base >> (rotateAmount - 1.U))(0)).asBool)
    result.value := Mux(result.useOldCarry, base, rotated)

    result
  }
}

final class ArmImmediateCheck extends Module {
  val io = IO(new Bundle {
    val op2 = Input(UInt(12.W))
    val result = Output(new ArmImmediateResult)
  })

  io.result := ArmImmediate.expand(io.op2)
}
