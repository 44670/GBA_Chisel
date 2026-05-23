package gba.reg

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup
import chisel3.util.is
import chisel3.util.switch
import gba.common._
import gba.mem.WorkRamReadData
import gba.mem.WorkRamWriteData

object SystemRegs {
  def isSystemOffset(offset: UInt): Bool = {
    val wordBase = Cat(offset(11, 2), 0.U(2.W))
    val halfBase = Cat(offset(11, 1), 0.U(1.W))
    wordBase === "h200".U || wordBase === "h208".U ||
    wordBase === "h800".U || halfBase === "h204".U ||
    halfBase === "h300".U
  }
}

final class SystemRegsIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val irqLineFlags = Input(UInt(16.W))
  val irqFlags = Output(UInt(16.W))
  val irqWake = Output(Bool())
  val irqPending = Output(Bool())
  val irqEnable = Output(UInt(16.W))
  val irqMasterEnable = Output(Bool())
  val waitCnt = Output(UInt(15.W))
  val waitCntWritten = Output(Bool())
  val halt = Output(Bool())
}

final class SystemRegs extends Module {
  val io = IO(new SystemRegsIo)

  val ieReg = RegInit(0.U(16.W))
  val ifReg = RegInit(0.U(16.W))
  val waitCntReg = RegInit(0.U(16.W))
  val imeReg = RegInit(0.U(32.W))
  val memCtrlReg = RegInit(0.U(32.W))
  val postFlagReg = RegInit(0.U(8.W))
  val haltPulseReg = RegInit(false.B)
  val waitCntWrittenReg = RegInit(false.B)

  val ifClearMask = WireDefault(0.U(16.W))
  haltPulseReg := false.B
  waitCntWrittenReg := false.B

  val inLowIo = io.req.addr(27, 0) < "h4000400".U(28.W)
  val isMemCtrl = Cat(io.req.addr(15, 2), 0.U(2.W)) === "h0800".U(16.W)
  val hit = io.req.enable && io.req.addr(27, 24) === "h4".U &&
    SystemRegs.isSystemOffset(io.req.addr(11, 0)) && (inLowIo || isMemCtrl)
  val write = hit && !io.req.readNotWrite
  val regWrite = write && !io.req.reset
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

  def merged32(oldValue: UInt): UInt = {
    Cat(
      Mux(io.req.byteEnable(3), writeBytes(3), oldValue(31, 24)),
      Mux(io.req.byteEnable(2), writeBytes(2), oldValue(23, 16)),
      Mux(io.req.byteEnable(1), writeBytes(1), oldValue(15, 8)),
      Mux(io.req.byteEnable(0), writeBytes(0), oldValue(7, 0))
    )
  }

  when(io.req.reset) {
    ieReg := 0.U
    waitCntReg := 0.U
    imeReg := 0.U
    memCtrlReg := 0.U
    postFlagReg := 0.U
  }.elsewhen(regWrite) {
    switch(wordOffset) {
      is("h200".U) {
        ieReg := merged16(ieReg, writeBytes(0), writeBytes(1), io.req.byteEnable(0), io.req.byteEnable(1))
        ifClearMask := merged16(0.U(16.W), writeBytes(2), writeBytes(3), io.req.byteEnable(2), io.req.byteEnable(3))
      }
      is("h204".U) {
        waitCntReg := Cat(0.U(1.W), merged16(waitCntReg, writeBytes(0), writeBytes(1), io.req.byteEnable(0), io.req.byteEnable(1))(14, 0))
        waitCntWrittenReg := io.req.byteEnable(0) || io.req.byteEnable(1)
      }
      is("h208".U) {
        imeReg := merged32(imeReg)
      }
      is("h300".U) {
        when(io.req.byteEnable(0)) {
          postFlagReg := writeBytes(0)
        }
        when(io.req.byteEnable(1)) {
          haltPulseReg := !writeBytes(1)(7)
        }
      }
      is("h800".U) {
        memCtrlReg := merged32(memCtrlReg)
      }
    }
  }
  ifReg := (ifReg & ~ifClearMask) | io.irqLineFlags

  val readWord = MuxLookup(wordOffset, 0.U(32.W))(
    Seq(
      "h200".U -> Cat(ifReg, ieReg),
      "h204".U -> Cat(0.U(17.W), waitCntReg(14, 0)),
      "h208".U -> imeReg,
      "h300".U -> Cat(0.U(16.W), 0.U(8.W), postFlagReg),
      "h800".U -> memCtrlReg
    )
  )
  val haltCntByteAccess = hit && io.req.access === AccessSize.byte && offset === "h301".U

  io.resp.readData := WorkRamReadData.rotate(readWord, io.req.addr(1, 0), io.req.access)
  io.resp.done := hit && !haltCntByteAccess
  io.resp.unread := io.req.enable && (!hit || haltCntByteAccess)
  io.irqFlags := ifReg
  io.irqWake := (ieReg & ifReg) =/= 0.U
  io.irqPending := imeReg(0) && io.irqWake
  io.irqEnable := ieReg
  io.irqMasterEnable := imeReg(0)
  io.waitCnt := waitCntReg(14, 0)
  io.waitCntWritten := waitCntWrittenReg
  io.halt := haltPulseReg
}

final class SystemRegsCheck extends Module {
  val io = IO(new SystemRegsIo)
  val regs = Module(new SystemRegs)
  regs.io <> io
}
