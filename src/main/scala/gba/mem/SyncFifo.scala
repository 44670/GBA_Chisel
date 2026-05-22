package gba.mem

import chisel3._
import chisel3.util.log2Ceil

final class SyncFifoIo(dataWidth: Int) extends Bundle {
  val din = Input(UInt(dataWidth.W))
  val wr = Input(Bool())
  val full = Output(Bool())
  val nearFull = Output(Bool())
  val dout = Output(UInt(dataWidth.W))
  val rd = Input(Bool())
  val empty = Output(Bool())
}

final class SyncFifo(size: Int, dataWidth: Int, nearFullDistance: Int) extends Module {
  require(size > 1)
  require(dataWidth > 0)
  require(nearFullDistance >= 0)

  val io = IO(new SyncFifoIo(dataWidth))
  val pointerWidth = log2Ceil(size)
  val countWidth = log2Ceil(size + 1)
  val memory = Reg(Vec(size, UInt(dataWidth.W)))
  val writePtrReg = RegInit(0.U(pointerWidth.W))
  val readPtrReg = RegInit(0.U(pointerWidth.W))
  val countReg = RegInit(0.U(countWidth.W))
  val doutReg = RegInit(0.U(dataWidth.W))
  val nearFullReg = RegInit(false.B)

  val fullWire = countReg === (size - 1).U
  val emptyWire = countReg === 0.U
  val doWrite = io.wr && !fullWire
  val doRead = io.rd && !emptyWire

  when(doWrite) {
    memory(writePtrReg) := io.din
    writePtrReg := Mux(writePtrReg === (size - 1).U, 0.U, writePtrReg + 1.U)
  }
  when(doRead) {
    doutReg := memory(readPtrReg)
    readPtrReg := Mux(readPtrReg === (size - 1).U, 0.U, readPtrReg + 1.U)
  }

  when(doWrite && !doRead) {
    countReg := countReg + 1.U
  }.elsewhen(doRead && !doWrite) {
    countReg := countReg - 1.U
  }
  nearFullReg := countReg >= nearFullDistance.U

  io.full := fullWire
  io.nearFull := nearFullReg
  io.dout := doutReg
  io.empty := emptyWire
}

final class SyncFifoCheck extends Module {
  val io = IO(new SyncFifoIo(32))
  val fifo = Module(new SyncFifo(size = 8, dataWidth = 32, nearFullDistance = 4))
  fifo.io <> io
}

final class SyncFifoNearZeroCheck extends Module {
  val io = IO(new SyncFifoIo(32))
  val fifo = Module(new SyncFifo(size = 8, dataWidth = 32, nearFullDistance = 0))
  fifo.io <> io
}
