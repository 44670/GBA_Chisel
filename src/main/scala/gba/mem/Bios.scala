package gba.mem

import chisel3._
import gba.common._

final class BiosLoadPort extends Bundle {
  val addr = Input(UInt(12.W))
  val data = Input(UInt(32.W))
  val write = Input(Bool())
}

final class BiosIo extends Bundle {
  val load = new BiosLoadPort
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
}

final class Bios extends Module {
  val io = IO(new BiosIo)

  val mem = SyncReadMem(4096, UInt(32.W))
  val inRange = io.req.enable && io.req.addr(27, 14) === 0.U
  val read = inRange && io.req.readNotWrite
  val ignoredWrite = inRange && !io.req.readNotWrite

  val readAddr = io.req.addr(13, 2)
  val readData = mem.read(readAddr, read && !io.load.write)
  when(io.load.write) {
    mem.write(io.load.addr, io.load.data)
  }

  val readReg = RegInit(0.U(32.W))
  val accessReg = RegNext(io.req.access, AccessSize.word)
  val addrLowReg = RegNext(io.req.addr(1, 0), 0.U)
  val readDoneReg = RegNext(read && !io.load.write, false.B)
  when(readDoneReg) {
    readReg := WorkRamReadData.rotate(readData, addrLowReg, accessReg)
  }

  io.resp.readData := readReg
  io.resp.done := readDoneReg || ignoredWrite
  io.resp.unread := io.req.enable && !inRange
}

final class BiosCheck extends Module {
  val io = IO(new BiosIo)
  val bios = Module(new Bios)
  bios.io <> io
}
