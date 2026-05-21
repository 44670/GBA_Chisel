package gba.mem

import chisel3._
import gba.common._

final class PaletteRamIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val scanAddr = Input(UInt(8.W))
  val scanReadData = Output(UInt(32.W))
  val scanReadValid = Output(Bool())
  val scanAddr2 = Input(UInt(8.W))
  val scanReadData2 = Output(UInt(32.W))
  val scanReadValid2 = Output(Bool())
}

final class PaletteRam extends Module {
  val io = IO(new PaletteRamIo)

  val hit = io.req.enable && io.req.addr(27, 24) === "h5".U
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

final class PaletteRamCheck extends Module {
  val io = IO(new PaletteRamIo)
  val ram = Module(new PaletteRam)
  ram.io <> io
}
