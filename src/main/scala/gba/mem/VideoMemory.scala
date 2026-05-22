package gba.mem

import chisel3._
import chisel3.util.Cat
import gba.common._

final class VramIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val bitmapMode = Input(Bool())
  val resp = Output(new ProcBusResponse)
  val scanAddr = Input(UInt(15.W))
  val scanReadData = Output(UInt(32.W))
  val scanReadValid = Output(Bool())
  val scanAddr2 = Input(UInt(15.W))
  val scanReadData2 = Output(UInt(32.W))
  val scanReadValid2 = Output(Bool())
}

final class Vram extends Module {
  val io = IO(new VramIo)

  val hit = io.req.enable && io.req.addr(27, 24) === "h6".U
  val offset = io.req.addr(16, 0)
  val mirroredOffset = Mux(offset >= "h18000".U, offset - "h8000".U, offset)
  val byteWriteAllowed =
    Mux(io.bitmapMode, offset <= "h13fff".U, offset <= "h0ffff".U)
  val wideWriteAllowed = !io.bitmapMode || io.req.addr(16, 14) =/= "b110".U
  val alignedWriteData = WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  val duplicatedByte = Cat(io.req.writeData(7, 0), io.req.writeData(7, 0))
  val byteWriteData = Mux(io.req.addr(1), Cat(duplicatedByte, 0.U(16.W)), Cat(0.U(16.W), duplicatedByte))
  val writeData = Mux(io.req.access === AccessSize.byte, byteWriteData, alignedWriteData)
  val rawByteEnable =
    Mux(io.req.access === AccessSize.byte, Mux(io.req.addr(1), "b1100".U, "b0011".U), AccessSize.byteEnable(io.req.addr(1, 0), io.req.access))
  val writeAllowed = Mux(io.req.access === AccessSize.byte, byteWriteAllowed, wideWriteAllowed)
  val byteEnable = Mux(writeAllowed, rawByteEnable, 0.U(4.W))
  val ram = Module(new ScannableMaskedRam(words = 24576, addressWidth = 15))
  ram.io.cpu.enable := hit
  ram.io.cpu.write := !io.req.readNotWrite
  ram.io.cpu.addr := mirroredOffset(16, 2)
  ram.io.cpu.writeData := writeData
  ram.io.cpu.byteEnable := byteEnable
  ram.io.scanAddr := io.scanAddr
  ram.io.scanAddr2 := io.scanAddr2

  val accessReg = RegNext(io.req.access, AccessSize.word)
  val addrLowReg = RegNext(io.req.addr(1, 0), 0.U)
  val accessReg2 = RegNext(accessReg, AccessSize.word)
  val addrLowReg2 = RegNext(addrLowReg, 0.U)
  val doneReg = RegNext(ram.io.cpu.done, false.B)

  io.resp.readData := WorkRamReadData.rotate(ram.io.cpu.readData, addrLowReg2, accessReg2)
  io.resp.done := doneReg
  io.resp.unread := io.req.enable && !hit
  io.scanReadData := ram.io.scanReadData
  io.scanReadValid := ram.io.scanReadValid
  io.scanReadData2 := ram.io.scanReadData2
  io.scanReadValid2 := ram.io.scanReadValid2
}

final class OamRamIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val scanAddr = Input(UInt(8.W))
  val scanReadData = Output(UInt(32.W))
  val scanReadValid = Output(Bool())
  val scanAddr2 = Input(UInt(8.W))
  val scanReadData2 = Output(UInt(32.W))
  val scanReadValid2 = Output(Bool())
}

final class OamRam extends Module {
  val io = IO(new OamRamIo)

  val hit = io.req.enable && io.req.addr(27, 24) === "h7".U
  val ram = Module(new ScannableMaskedRam(words = 256, addressWidth = 8))
  ram.io.cpu.enable := hit
  ram.io.cpu.write := !io.req.readNotWrite && io.req.access =/= AccessSize.byte
  ram.io.cpu.addr := io.req.addr(9, 2)
  ram.io.cpu.writeData := WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  ram.io.cpu.byteEnable := AccessSize.byteEnable(io.req.addr(1, 0), io.req.access)
  ram.io.scanAddr := io.scanAddr
  ram.io.scanAddr2 := io.scanAddr2

  val accessReg = RegNext(io.req.access, AccessSize.word)
  val addrLowReg = RegNext(io.req.addr(1, 0), 0.U)
  val accessReg2 = RegNext(accessReg, AccessSize.word)
  val addrLowReg2 = RegNext(addrLowReg, 0.U)
  val doneReg = RegNext(ram.io.cpu.done, false.B)

  io.resp.readData := WorkRamReadData.rotate(ram.io.cpu.readData, addrLowReg2, accessReg2)
  io.resp.done := doneReg
  io.resp.unread := io.req.enable && !hit
  io.scanReadData := ram.io.scanReadData
  io.scanReadValid := ram.io.scanReadValid
  io.scanReadData2 := ram.io.scanReadData2
  io.scanReadValid2 := ram.io.scanReadValid2
}

final class VramCheck extends Module {
  val io = IO(new VramIo)
  val ram = Module(new Vram)
  ram.io <> io
}

final class OamRamCheck extends Module {
  val io = IO(new OamRamIo)
  val ram = Module(new OamRam)
  ram.io <> io
}
