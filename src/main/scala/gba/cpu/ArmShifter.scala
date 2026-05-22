package gba.cpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

object ArmShiftType {
  val lsl: UInt = 0.U(2.W)
  val lsr: UInt = 1.U(2.W)
  val asr: UInt = 2.U(2.W)
  val ror: UInt = 3.U(2.W)
}

final class ArmShifterResult extends Bundle {
  val value = UInt(32.W)
  val carry = Bool()
}

object ArmShifter {
  def compute(
      value: UInt,
      shiftType: UInt,
      rawAmount: UInt,
      registerShift: Bool,
      carryIn: Bool
  ): ArmShifterResult = {
    val result = Wire(new ArmShifterResult)

    val rawAmount8 = rawAmount(7, 0)
    val immAmount5 = rawAmount(4, 0)
    val immZero = !registerShift && immAmount5 === 0.U
    val rrx = immZero && shiftType === ArmShiftType.ror
    val immLongShift = immZero && (shiftType === ArmShiftType.lsr || shiftType === ArmShiftType.asr)
    val rorRegisterWrap = registerShift && shiftType === ArmShiftType.ror && rawAmount8 > 32.U
    val amount = Mux(immLongShift, 32.U(8.W), Mux(rorRegisterWrap, rawAmount8(4, 0), rawAmount8))

    val amountIsZero = amount === 0.U
    val amountIs32 = amount === 32.U
    val amountAtLeast32 = amount >= 32.U
    val amountBelow32 = !amountAtLeast32
    val amountMinusOne = amount - 1.U
    val leftCarry = ((value >> (32.U - amount))(0)).asBool
    val rightCarry = ((value >> amountMinusOne)(0)).asBool

    val signFill = Cat(Seq.fill(32)(value(31)))
    val asrValue = (value.asSInt >> amount).asUInt
    val rotateAmount = amount(4, 0)
    val rorValue = (value >> rotateAmount) | (value << (32.U - rotateAmount))

    val lslValue = Mux(amountAtLeast32, 0.U(32.W), Mux(amountIsZero, value, value << amount))
    val lslCarry = Mux(amountAtLeast32, amountIs32 && value(0), Mux(amountIsZero, carryIn, leftCarry))
    val lsrValue = Mux(amountAtLeast32, 0.U(32.W), Mux(amountIsZero, value, value >> amount))
    val lsrCarry = Mux(amountAtLeast32, amountIs32 && value(31), Mux(amountIsZero, carryIn, rightCarry))
    val asrResultValue = Mux(amountAtLeast32, signFill, Mux(amountIsZero, value, asrValue))
    val asrCarry = Mux(amountAtLeast32, value(31), Mux(amountIsZero, carryIn, rightCarry))
    val rorResultValue = Mux(amountBelow32 && !amountIsZero, rorValue, value)
    val rorRegisterZeroModulo = registerShift && rawAmount8 =/= 0.U && rawAmount8(4, 0) === 0.U
    val rorCarry = Mux(amountAtLeast32 || rorRegisterZeroModulo, value(31), Mux(amountIsZero, carryIn, rightCarry))
    val rrxValue = Cat(carryIn, value(31, 1))

    result.value := Mux(
      rrx,
      rrxValue,
      MuxLookup(shiftType, value)(
        Seq(
          ArmShiftType.lsl -> lslValue,
          ArmShiftType.lsr -> lsrValue,
          ArmShiftType.asr -> asrResultValue,
          ArmShiftType.ror -> rorResultValue
        )
      )
    )
    result.carry := Mux(
      rrx,
      value(0),
      MuxLookup(shiftType, carryIn)(
        Seq(
          ArmShiftType.lsl -> lslCarry,
          ArmShiftType.lsr -> lsrCarry,
          ArmShiftType.asr -> asrCarry,
          ArmShiftType.ror -> rorCarry
        )
      )
    )

    result
  }
}

final class ArmShifterCheck extends Module {
  val io = IO(new Bundle {
    val value = Input(UInt(32.W))
    val shiftType = Input(UInt(2.W))
    val rawAmount = Input(UInt(8.W))
    val registerShift = Input(Bool())
    val carryIn = Input(Bool())
    val result = Output(new ArmShifterResult)
  })

  io.result := ArmShifter.compute(io.value, io.shiftType, io.rawAmount, io.registerShift, io.carryIn)
}
