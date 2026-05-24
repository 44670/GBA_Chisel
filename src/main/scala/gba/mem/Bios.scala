package gba.mem

import chisel3._
import chisel3.util.experimental.loadMemoryFromFileInline
import gba.common._

object Bios {
  val defaultInitFile = "../../src/main/resources/gba/bios_words.hex"
}

final class BiosLoadPort extends Bundle {
  val addr = Input(UInt(12.W))
  val data = Input(UInt(32.W))
  val write = Input(Bool())
}

final class BiosIo extends Bundle {
  val load = new BiosLoadPort
  val pcInBios = Input(Bool())
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
}

final class Bios extends Module {
  val io = IO(new BiosIo)

  val mem = Mem(4096, UInt(32.W))
  loadMemoryFromFileInline(mem, Bios.defaultInitFile)
  val inRange = io.req.enable && io.req.addr(27, 14) === 0.U
  val read = inRange && io.req.readNotWrite
  val ignoredWrite = inRange && !io.req.readNotWrite

  val readAddr = io.req.addr(13, 2)
  val readData = mem.read(readAddr)
  val lastReadData = RegInit(0.U(32.W))
  when(io.load.write) {
    mem.write(io.load.addr, io.load.data)
  }
  when(read && io.pcInBios) {
    lastReadData := readData
  }

  val selectedReadData = Mux(io.pcInBios, readData, lastReadData)
  io.resp.readData := WorkRamReadData.rotate(selectedReadData, io.req.addr(1, 0), io.req.access)
  io.resp.done := read || ignoredWrite
  io.resp.unread := io.req.enable && !inRange
}

final class BiosCheck extends Module {
  val io = IO(new BiosIo)
  val bios = Module(new Bios)
  bios.io <> io
}
