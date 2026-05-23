package gba.reg

import chisel3._
import chisel3.util.Cat
import chisel3.util.Fill
import gba.common._
import gba.mem.WorkRamReadData
import gba.mem.WorkRamWriteData

final class KeypadRegsIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val keypad = Input(UInt(10.W))
  val irqFlags = Output(UInt(16.W))
}

final class KeypadRegs extends Module {
  val io = IO(new KeypadRegsIo)

  val keyCntReg = RegInit(0.U(16.W))
  val keysReg = RegInit(0.U(10.W))
  val keysPrevReg = RegInit(0.U(10.W))
  val keyCntPrevReg = RegInit(0.U(16.W))
  val irqPulseReg = RegInit(false.B)

  val inLowIo = io.req.addr(27, 0) < "h4000400".U(28.W)
  val hit = io.req.enable && io.req.addr(27, 24) === "h4".U && inLowIo && io.req.addr(11, 2) === "h04C".U
  val write = hit && !io.req.readNotWrite
  val regWrite = write && !io.req.reset
  val alignedWriteData = WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  val writeBytes = Wire(Vec(4, UInt(8.W)))
  writeBytes(0) := alignedWriteData(7, 0)
  writeBytes(1) := alignedWriteData(15, 8)
  writeBytes(2) := alignedWriteData(23, 16)
  writeBytes(3) := alignedWriteData(31, 24)

  when(io.req.reset) {
    keyCntReg := 0.U
  }.elsewhen(regWrite) {
    val low = Mux(io.req.byteEnable(2), writeBytes(2), keyCntReg(7, 0))
    val high = Mux(io.req.byteEnable(3), writeBytes(3), keyCntReg(15, 8))
    keyCntReg := Cat(high, low)
  }

  irqPulseReg := false.B
  keysPrevReg := keysReg
  keyCntPrevReg := keyCntReg
  keysReg := io.keypad

  val pressedMask = keysReg & keyCntReg(9, 0)
  val anySelectedPressed = pressedMask =/= 0.U
  val allSelectedPressed = keysReg === keyCntReg(9, 0)
  val irqCondition = keyCntReg(14) && Mux(keyCntReg(15), allSelectedPressed, anySelectedPressed)
  when((keysPrevReg =/= keysReg || keyCntPrevReg =/= keyCntReg) && irqCondition) {
    irqPulseReg := true.B
  }

  val keyInput = Cat(Fill(6, 1.U), keysReg ^ "h3ff".U(10.W))
  val readWord = Cat(keyCntReg, keyInput)

  io.resp.readData := WorkRamReadData.rotate(readWord, io.req.addr(1, 0), io.req.access)
  io.resp.done := hit
  io.resp.unread := io.req.enable && !hit
  io.irqFlags := Cat(0.U(3.W), irqPulseReg, 0.U(12.W))
}

final class KeypadRegsCheck extends Module {
  val io = IO(new KeypadRegsIo)
  val regs = Module(new KeypadRegs)
  regs.io <> io
}
