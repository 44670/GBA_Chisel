package gba.mem

import chisel3._
import chisel3.util.Cat

final class MaskedRamIo(addressWidth: Int) extends Bundle {
  val enable = Input(Bool())
  val write = Input(Bool())
  val addr = Input(UInt(addressWidth.W))
  val writeData = Input(UInt(32.W))
  val byteEnable = Input(UInt(4.W))
  val readData = Output(UInt(32.W))
  val done = Output(Bool())
}

final class MaskedRam(words: Int, addressWidth: Int) extends Module {
  val io = IO(new MaskedRamIo(addressWidth))
  val mem = SyncReadMem(words, Vec(4, UInt(8.W)))
  val writeBytes = Wire(Vec(4, UInt(8.W)))
  writeBytes(0) := io.writeData(7, 0)
  writeBytes(1) := io.writeData(15, 8)
  writeBytes(2) := io.writeData(23, 16)
  writeBytes(3) := io.writeData(31, 24)

  val readBytes = mem.read(io.addr, io.enable && !io.write)
  when(io.enable && io.write) {
    mem.write(
      io.addr,
      writeBytes,
      Seq(io.byteEnable(0), io.byteEnable(1), io.byteEnable(2), io.byteEnable(3))
    )
  }

  val readReg = RegInit(0.U(32.W))
  when(RegNext(io.enable && !io.write, false.B)) {
    readReg := Cat(readBytes(3), readBytes(2), readBytes(1), readBytes(0))
  }

  io.readData := readReg
  io.done := RegNext(io.enable, false.B)
}

final class MaskedRamCheck extends Module {
  val io = IO(new MaskedRamIo(4))
  val ram = Module(new MaskedRam(words = 16, addressWidth = 4))
  ram.io <> io
}
