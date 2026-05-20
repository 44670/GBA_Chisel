package gba.cpu

import chisel3._
import chisel3.util.MuxLookup

final class ArmDataProcessingControl extends Bundle {
  val aluOp = UInt(4.W)
  val updateFlags = Bool()
  val writeBack = Bool()
  val switchOperands = Bool()
  val useImmediate = Bool()
  val useShift = Bool()
}

object ArmDataProcessingDecode {
  def decode(instruction: UInt): ArmDataProcessingControl = {
    val control = Wire(new ArmDataProcessingControl)
    val opcode = instruction(24, 21)
    val useImmediate = instruction(25)

    control.aluOp := MuxLookup(opcode, ArmAluOp.and)(
      Seq(
        "h0".U -> ArmAluOp.and,
        "h1".U -> ArmAluOp.eor,
        "h2".U -> ArmAluOp.sub,
        "h3".U -> ArmAluOp.sub,
        "h4".U -> ArmAluOp.add,
        "h5".U -> ArmAluOp.adc,
        "h6".U -> ArmAluOp.sbc,
        "h7".U -> ArmAluOp.sbc,
        "h8".U -> ArmAluOp.and,
        "h9".U -> ArmAluOp.eor,
        "hA".U -> ArmAluOp.sub,
        "hB".U -> ArmAluOp.add,
        "hC".U -> ArmAluOp.orr,
        "hD".U -> ArmAluOp.mov,
        "hE".U -> ArmAluOp.bic,
        "hF".U -> ArmAluOp.mvn
      )
    )
    control.updateFlags := instruction(20)
    control.writeBack := opcode < 8.U || opcode >= 12.U
    control.switchOperands := opcode === "h3".U || opcode === "h7".U
    control.useImmediate := useImmediate
    control.useShift := !useImmediate

    control
  }
}

final class ArmDataProcessingDecodeCheck extends Module {
  val io = IO(new Bundle {
    val instruction = Input(UInt(32.W))
    val control = Output(new ArmDataProcessingControl)
  })

  io.control := ArmDataProcessingDecode.decode(io.instruction)
}
