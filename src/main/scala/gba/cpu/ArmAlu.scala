package gba.cpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

object ArmAluOp {
  val and: UInt = 0.U(4.W)
  val eor: UInt = 1.U(4.W)
  val sub: UInt = 2.U(4.W)
  val add: UInt = 3.U(4.W)
  val adc: UInt = 4.U(4.W)
  val sbc: UInt = 5.U(4.W)
  val orr: UInt = 6.U(4.W)
  val mov: UInt = 7.U(4.W)
  val bic: UInt = 8.U(4.W)
  val mvn: UInt = 9.U(4.W)
}

final class ArmAluResult extends Bundle {
  val value = UInt(32.W)
  val zero = Bool()
  val carry = Bool()
  val negative = Bool()
  val overflow = Bool()
}

object ArmAlu {
  def compute(op: UInt, op1: UInt, op2: UInt, carryIn: Bool, shifterCarry: Bool): ArmAluResult = {
    val result = Wire(new ArmAluResult)

    val addCarry = Mux(op === ArmAluOp.adc && carryIn, 1.U(33.W), 0.U(33.W))
    val addWide = Cat(0.U(1.W), op1) +& Cat(0.U(1.W), op2) + addCarry
    val subBorrow = Mux(op === ArmAluOp.sbc && !carryIn, 1.U(33.W), 0.U(33.W))
    val subtrahendWide = Cat(0.U(1.W), op2) + subBorrow
    val subValue = op1 - subtrahendWide(31, 0)

    val logicValue = MuxLookup(op, op2)(
      Seq(
        ArmAluOp.and -> (op1 & op2),
        ArmAluOp.eor -> (op1 ^ op2),
        ArmAluOp.orr -> (op1 | op2),
        ArmAluOp.mov -> op2,
        ArmAluOp.bic -> (op1 & ~op2),
        ArmAluOp.mvn -> ~op2
      )
    )

    val isAdd = op === ArmAluOp.add || op === ArmAluOp.adc
    val isSub = op === ArmAluOp.sub || op === ArmAluOp.sbc
    val isLogic = !isAdd && !isSub
    val value = Mux(isAdd, addWide(31, 0), Mux(isSub, subValue, logicValue))

    result.value := value
    result.zero := value === 0.U
    result.negative := value(31)
    result.carry := Mux(isAdd, addWide(32), Mux(isSub, Cat(0.U(1.W), op1) >= subtrahendWide, shifterCarry))
    result.overflow := Mux(
      isAdd,
      (op1(31) === op2(31)) && (op1(31) =/= addWide(31)),
      Mux(isSub, (op1(31) =/= op2(31)) && (op1(31) =/= subValue(31)), false.B)
    )

    result
  }
}

final class ArmAluCheck extends Module {
  val io = IO(new Bundle {
    val op = Input(UInt(4.W))
    val op1 = Input(UInt(32.W))
    val op2 = Input(UInt(32.W))
    val carryIn = Input(Bool())
    val shifterCarry = Input(Bool())
    val result = Output(new ArmAluResult)
  })

  io.result := ArmAlu.compute(io.op, io.op1, io.op2, io.carryIn, io.shifterCarry)
}
