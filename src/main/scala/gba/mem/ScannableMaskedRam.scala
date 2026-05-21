package gba.mem

import chisel3._
import chisel3.util.Cat

final class ScannableMaskedRamIo(addressWidth: Int) extends Bundle {
  val cpu = new MaskedRamIo(addressWidth)
  val scanAddr = Input(UInt(addressWidth.W))
  val scanReadData = Output(UInt(32.W))
  val scanReadValid = Output(Bool())
  val scanAddr2 = Input(UInt(addressWidth.W))
  val scanReadData2 = Output(UInt(32.W))
  val scanReadValid2 = Output(Bool())
}

final class ScannableMaskedRam(words: Int, addressWidth: Int) extends Module {
  val io = IO(new ScannableMaskedRamIo(addressWidth))
  val mem = SyncReadMem(words, Vec(4, UInt(8.W)))
  val writeBytes = Wire(Vec(4, UInt(8.W)))
  writeBytes(0) := io.cpu.writeData(7, 0)
  writeBytes(1) := io.cpu.writeData(15, 8)
  writeBytes(2) := io.cpu.writeData(23, 16)
  writeBytes(3) := io.cpu.writeData(31, 24)

  val cpuReadBytes = mem.read(io.cpu.addr, io.cpu.enable && !io.cpu.write)
  val scanReadBytes = mem.read(io.scanAddr, true.B)
  val scanReadBytes2 = mem.read(io.scanAddr2, true.B)
  when(io.cpu.enable && io.cpu.write) {
    mem.write(
      io.cpu.addr,
      writeBytes,
      Seq(io.cpu.byteEnable(0), io.cpu.byteEnable(1), io.cpu.byteEnable(2), io.cpu.byteEnable(3))
    )
  }

  val cpuReadReg = RegInit(0.U(32.W))
  when(RegNext(io.cpu.enable && !io.cpu.write, false.B)) {
    cpuReadReg := Cat(cpuReadBytes(3), cpuReadBytes(2), cpuReadBytes(1), cpuReadBytes(0))
  }

  val scanReadReg = RegInit(0.U(32.W))
  scanReadReg := Cat(scanReadBytes(3), scanReadBytes(2), scanReadBytes(1), scanReadBytes(0))
  val scanReadReg2 = RegInit(0.U(32.W))
  scanReadReg2 := Cat(scanReadBytes2(3), scanReadBytes2(2), scanReadBytes2(1), scanReadBytes2(0))

  io.cpu.readData := cpuReadReg
  io.cpu.done := RegNext(io.cpu.enable, false.B)
  io.scanReadData := scanReadReg
  io.scanReadValid := RegNext(true.B, false.B)
  io.scanReadData2 := scanReadReg2
  io.scanReadValid2 := RegNext(true.B, false.B)
}
