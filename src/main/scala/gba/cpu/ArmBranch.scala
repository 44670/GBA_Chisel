package gba.cpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.Fill

final class ArmBranchResult extends Bundle {
  val target = UInt(32.W)
  val linkValue = UInt(32.W)
  val writeLink = Bool()
  val thumb = Bool()
}

object ArmBranch {
  def execute(
      instruction: UInt,
      pc: UInt,
      thumbMode: Bool,
      useRegister: Bool,
      registerValue: UInt,
      setThumbMode: Bool
  ): ArmBranchResult = {
    val imm24 = instruction(23, 0)
    val armOffset = Cat(Fill(6, imm24(23)), imm24, 0.U(2.W)).asSInt.asUInt
    val thumbOffset = Cat(Fill(7, imm24(23)), imm24, 0.U(1.W)).asSInt.asUInt
    val immediateTarget = pc + Mux(thumbMode, thumbOffset, armOffset)
    val rawTarget = Mux(useRegister, registerValue, immediateTarget)
    val nextThumb = Mux(setThumbMode, rawTarget(0), thumbMode)
    val alignedTarget = Mux(nextThumb, Cat(rawTarget(31, 1), 0.U(1.W)), Cat(rawTarget(31, 2), 0.U(2.W)))

    val result = Wire(new ArmBranchResult)
    result.target := alignedTarget
    result.linkValue := pc
    result.writeLink := instruction(24) && !useRegister
    result.thumb := nextThumb
    result
  }
}

final class ArmBranchCheck extends Module {
  val io = IO(new Bundle {
    val instruction = Input(UInt(32.W))
    val pc = Input(UInt(32.W))
    val thumbMode = Input(Bool())
    val useRegister = Input(Bool())
    val registerValue = Input(UInt(32.W))
    val setThumbMode = Input(Bool())
    val result = Output(new ArmBranchResult)
  })

  io.result := ArmBranch.execute(
    io.instruction,
    io.pc,
    io.thumbMode,
    io.useRegister,
    io.registerValue,
    io.setThumbMode
  )
}
