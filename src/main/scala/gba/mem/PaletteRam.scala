package gba.mem

import chisel3._
import chisel3.util.Cat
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
  val backdropColor = Output(UInt(15.W))
}

final class PaletteRam extends Module {
  val io = IO(new PaletteRamIo)

  val hit = io.req.enable && io.req.addr(27, 24) === "h5".U
  val duplicatedByte = Cat(io.req.writeData(7, 0), io.req.writeData(7, 0))
  val byteWriteData = Mux(io.req.addr(1), Cat(duplicatedByte, 0.U(16.W)), Cat(0.U(16.W), duplicatedByte))
  val alignedWriteData = WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  val writeData = Mux(io.req.access === AccessSize.byte, byteWriteData, alignedWriteData)
  val byteEnable =
    Mux(
      io.req.access === AccessSize.byte,
      Mux(io.req.addr(1), "b1100".U, "b0011".U),
      AccessSize.byteEnable(io.req.addr(1, 0), io.req.access)
    )
  val ram = Module(new ScannableMaskedRam(words = 256, addressWidth = 8))
  ram.io.cpu.enable := hit
  ram.io.cpu.write := !io.req.readNotWrite
  ram.io.cpu.addr := io.req.addr(9, 2)
  ram.io.cpu.writeData := writeData
  ram.io.cpu.byteEnable := byteEnable
  ram.io.scanAddr := io.scanAddr
  ram.io.scanAddr2 := io.scanAddr2

  val accessReg = RegNext(io.req.access, AccessSize.word)
  val addrLowReg = RegNext(io.req.addr(1, 0), 0.U)
  val accessReg2 = RegNext(accessReg, AccessSize.word)
  val addrLowReg2 = RegNext(addrLowReg, 0.U)
  val doneReg = RegNext(ram.io.cpu.done, false.B)
  val backdropReg = RegInit(0.U(15.W))
  val oldBackdropHalf = Cat(0.U(1.W), backdropReg)
  val nextBackdropHalf = Cat(
    Mux(ram.io.cpu.byteEnable(1), ram.io.cpu.writeData(15, 8), oldBackdropHalf(15, 8)),
    Mux(ram.io.cpu.byteEnable(0), ram.io.cpu.writeData(7, 0), oldBackdropHalf(7, 0))
  )

  when(ram.io.cpu.enable && ram.io.cpu.write && ram.io.cpu.addr === 0.U && (ram.io.cpu.byteEnable(0) || ram.io.cpu.byteEnable(1))) {
    backdropReg := nextBackdropHalf(14, 0)
  }

  io.resp.readData := WorkRamReadData.rotate(ram.io.cpu.readData, addrLowReg2, accessReg2)
  io.resp.done := doneReg
  io.resp.unread := io.req.enable && !hit
  io.scanReadData := ram.io.scanReadData
  io.scanReadValid := ram.io.scanReadValid
  io.scanReadData2 := ram.io.scanReadData2
  io.scanReadValid2 := ram.io.scanReadValid2
  io.backdropColor := backdropReg
}

final class PaletteRamCheck extends Module {
  val io = IO(new PaletteRamIo)
  val ram = Module(new PaletteRam)
  ram.io <> io
}
