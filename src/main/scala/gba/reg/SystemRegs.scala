package gba.reg

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup
import chisel3.util.is
import chisel3.util.switch
import gba.common._
import gba.mem.WorkRamReadData
import gba.mem.WorkRamWriteData

final class SystemRegsIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val irqLineFlags = Input(UInt(16.W))
  val irqFlags = Output(UInt(16.W))
  val irqPending = Output(Bool())
  val irqEnable = Output(UInt(16.W))
  val irqMasterEnable = Output(Bool())
  val waitCnt = Output(UInt(15.W))
  val halt = Output(Bool())
}

final class SystemRegs extends Module {
  val io = IO(new SystemRegsIo)

  val ieReg = RegInit(0.U(16.W))
  val ifReg = RegInit(0.U(16.W))
  val waitCntReg = RegInit(0.U(16.W))
  val imeReg = RegInit(false.B)
  val postFlagReg = RegInit(false.B)
  val haltPulseReg = RegInit(false.B)

  ifReg := ifReg | io.irqLineFlags
  haltPulseReg := false.B

  val hit = io.req.enable && io.req.addr(27, 24) === "h4".U
  val write = hit && !io.req.readNotWrite
  val offset = io.req.addr(11, 0)
  val wordOffset = Cat(offset(11, 2), 0.U(2.W))
  val alignedWriteData = WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  val writeBytes = Wire(Vec(4, UInt(8.W)))
  writeBytes(0) := alignedWriteData(7, 0)
  writeBytes(1) := alignedWriteData(15, 8)
  writeBytes(2) := alignedWriteData(23, 16)
  writeBytes(3) := alignedWriteData(31, 24)

  def merged16(oldValue: UInt, lowByte: UInt, highByte: UInt, lowEnable: Bool, highEnable: Bool): UInt = {
    Cat(Mux(highEnable, highByte, oldValue(15, 8)), Mux(lowEnable, lowByte, oldValue(7, 0)))
  }

  when(write) {
    switch(wordOffset) {
      is("h200".U) {
        ieReg := merged16(ieReg, writeBytes(0), writeBytes(1), io.req.byteEnable(0), io.req.byteEnable(1))
        val clearMask = merged16(0.U(16.W), writeBytes(2), writeBytes(3), io.req.byteEnable(2), io.req.byteEnable(3))
        ifReg := (ifReg | io.irqLineFlags) & ~clearMask
      }
      is("h204".U) {
        waitCntReg := merged16(waitCntReg, writeBytes(0), writeBytes(1), io.req.byteEnable(0), io.req.byteEnable(1))
      }
      is("h208".U) {
        when(io.req.byteEnable(0)) {
          imeReg := writeBytes(0)(0)
        }
      }
      is("h300".U) {
        when(io.req.byteEnable(0)) {
          postFlagReg := writeBytes(0)(0)
        }
        when(io.req.byteEnable(1)) {
          haltPulseReg := !writeBytes(1)(7)
        }
      }
    }
  }

  val readWord = MuxLookup(wordOffset, 0.U(32.W))(
    Seq(
      "h200".U -> Cat(ifReg, ieReg),
      "h204".U -> Cat(0.U(16.W), waitCntReg),
      "h208".U -> Cat(0.U(31.W), imeReg),
      "h300".U -> Cat(0.U(16.W), 0.U(8.W), postFlagReg)
    )
  )

  io.resp.readData := WorkRamReadData.rotate(readWord, io.req.addr(1, 0), io.req.access)
  io.resp.done := hit
  io.resp.unread := io.req.enable && !hit
  io.irqFlags := ifReg
  io.irqPending := imeReg && ((ieReg & ifReg) =/= 0.U)
  io.irqEnable := ieReg
  io.irqMasterEnable := imeReg
  io.waitCnt := waitCntReg(14, 0)
  io.halt := haltPulseReg
}

final class SystemRegsCheck extends Module {
  val io = IO(new SystemRegsIo)
  val regs = Module(new SystemRegs)
  regs.io <> io
}
