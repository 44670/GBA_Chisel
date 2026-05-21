package gba.mem

import chisel3._
import chisel3.util.Cat
import chisel3.util.log2Ceil

final class SyncRamIo(dataWidth: Int, addressWidth: Int) extends Bundle {
  val addr = Input(UInt(addressWidth.W))
  val datain = Input(UInt(dataWidth.W))
  val dataout = Output(UInt(dataWidth.W))
  val we = Input(Bool())
}

final class SyncRam(dataWidth: Int, addressWidth: Int) extends Module {
  val io = IO(new SyncRamIo(dataWidth, addressWidth))
  private val wordCount = 1 << addressWidth
  private val mem = RegInit(VecInit(Seq.fill(wordCount)(0.U(dataWidth.W))))
  private val dataoutReg = RegInit(0.U(dataWidth.W))

  when(io.we) {
    mem(io.addr) := io.datain
    dataoutReg := io.datain
  }.otherwise {
    dataoutReg := mem(io.addr)
  }

  io.dataout := dataoutReg
}

final class SyncRamDualPortIo(dataWidth: Int, addressWidth: Int) extends Bundle {
  val addr = Input(UInt(addressWidth.W))
  val datain = Input(UInt(dataWidth.W))
  val dataout = Output(UInt(dataWidth.W))
  val we = Input(Bool())
  val re = Input(Bool())
}

final class SyncRamDualIo(dataWidth: Int, addressWidth: Int) extends Bundle {
  val a = new SyncRamDualPortIo(dataWidth, addressWidth)
  val b = new SyncRamDualPortIo(dataWidth, addressWidth)
}

final class SyncRamDual(dataWidth: Int, addressWidth: Int) extends Module {
  val io = IO(new SyncRamDualIo(dataWidth, addressWidth))
  private val wordCount = 1 << addressWidth
  private val mem = RegInit(VecInit(Seq.fill(wordCount)(0.U(dataWidth.W))))
  private val outA = RegInit(0.U(dataWidth.W))
  private val outB = RegInit(0.U(dataWidth.W))

  when(io.a.re) {
    outA := mem(io.a.addr)
  }
  when(io.b.re) {
    outB := mem(io.b.addr)
  }
  when(io.a.we) {
    mem(io.a.addr) := io.a.datain
  }
  when(io.b.we) {
    mem(io.b.addr) := io.b.datain
  }

  io.a.dataout := outA
  io.b.dataout := outB
}

final class SyncRamDualNotPow2Io(dataWidth: Int, addressWidth: Int) extends Bundle {
  val a = new SyncRamDualPortIo(dataWidth, addressWidth)
  val b = new SyncRamDualPortIo(dataWidth, addressWidth)
}

final class SyncRamDualNotPow2(dataWidth: Int, dataCount: Int) extends Module {
  private val addressWidth = log2Ceil(dataCount)
  val io = IO(new SyncRamDualNotPow2Io(dataWidth, addressWidth))
  private val mem = RegInit(VecInit(Seq.fill(dataCount)(0.U(dataWidth.W))))
  private val outA = RegInit(0.U(dataWidth.W))
  private val outB = RegInit(0.U(dataWidth.W))
  private val addrAInRange = io.a.addr < dataCount.U
  private val addrBInRange = io.b.addr < dataCount.U

  when(io.a.re) {
    outA := Mux(addrAInRange, mem(io.a.addr), 0.U)
  }
  when(io.b.re) {
    outB := Mux(addrBInRange, mem(io.b.addr), 0.U)
  }
  when(io.a.we && addrAInRange) {
    mem(io.a.addr) := io.a.datain
  }
  when(io.b.we && addrBInRange) {
    mem(io.b.addr) := io.b.datain
  }

  io.a.dataout := outA
  io.b.dataout := outB
}

final class SyncRamDualByteEnablePortIo(byteWidth: Int, addressWidth: Int, bytes: Int) extends Bundle {
  val addr = Input(UInt(addressWidth.W))
  val datain = Input(Vec(bytes, UInt(byteWidth.W)))
  val dataout = Output(UInt((bytes * byteWidth).W))
  val we = Input(Bool())
  val be = Input(UInt(bytes.W))
}

final class SyncRamDualByteEnableIo(byteWidth: Int, addressWidth: Int, bytes: Int) extends Bundle {
  val a = new SyncRamDualByteEnablePortIo(byteWidth, addressWidth, bytes)
  val b = new SyncRamDualByteEnablePortIo(byteWidth, addressWidth, bytes)
}

final class SyncRamDualByteEnable(byteWidth: Int, addressWidth: Int, bytes: Int) extends Module {
  val io = IO(new SyncRamDualByteEnableIo(byteWidth, addressWidth, bytes))
  private val wordCount = 1 << addressWidth
  private val mem = RegInit(VecInit(Seq.fill(wordCount)(VecInit(Seq.fill(bytes)(0.U(byteWidth.W))))))
  private val outA = RegInit(0.U((bytes * byteWidth).W))
  private val outB = RegInit(0.U((bytes * byteWidth).W))

  outA := Cat(mem(io.a.addr).reverse)
  outB := Cat(mem(io.b.addr).reverse)
  when(io.a.we) {
    for (i <- 0 until bytes) {
      when(io.a.be(i)) {
        mem(io.a.addr)(i) := io.a.datain(i)
      }
    }
  }
  when(io.b.we) {
    for (i <- 0 until bytes) {
      when(io.b.be(i)) {
        mem(io.b.addr)(i) := io.b.datain(i)
      }
    }
  }

  io.a.dataout := outA
  io.b.dataout := outB
}

final class SyncRamCheck extends Module {
  val io = IO(new SyncRamIo(dataWidth = 8, addressWidth = 4))
  val ram = Module(new SyncRam(dataWidth = 8, addressWidth = 4))
  ram.io <> io
}

final class SyncRamDualCheck extends Module {
  val io = IO(new SyncRamDualIo(dataWidth = 16, addressWidth = 4))
  val ram = Module(new SyncRamDual(dataWidth = 16, addressWidth = 4))
  ram.io <> io
}

final class SyncRamDualNotPow2Check extends Module {
  val io = IO(new SyncRamDualNotPow2Io(dataWidth = 16, addressWidth = 4))
  val ram = Module(new SyncRamDualNotPow2(dataWidth = 16, dataCount = 10))
  ram.io <> io
}

final class SyncRamDualByteEnableCheck extends Module {
  val io = IO(new SyncRamDualByteEnableIo(byteWidth = 8, addressWidth = 4, bytes = 4))
  val ram = Module(new SyncRamDualByteEnable(byteWidth = 8, addressWidth = 4, bytes = 4))
  ram.io <> io
}
