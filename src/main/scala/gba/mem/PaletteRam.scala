package gba.mem

import chisel3._
import gba.common._

final class PaletteRamIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
}

final class PaletteRam extends Module {
  val io = IO(new PaletteRamIo)

  val hit = io.req.enable && io.req.addr(27, 24) === "h5".U
  val ram = Module(new MaskedRam(words = 256, addressWidth = 8))
  ram.io.enable := hit
  ram.io.write := !io.req.readNotWrite
  ram.io.addr := io.req.addr(9, 2)
  ram.io.writeData := WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  ram.io.byteEnable := AccessSize.byteEnable(io.req.addr(1, 0), io.req.access)

  val accessReg = RegNext(io.req.access, AccessSize.word)
  val addrLowReg = RegNext(io.req.addr(1, 0), 0.U)
  val accessReg2 = RegNext(accessReg, AccessSize.word)
  val addrLowReg2 = RegNext(addrLowReg, 0.U)
  val doneReg = RegNext(ram.io.done, false.B)

  io.resp.readData := WorkRamReadData.rotate(ram.io.readData, addrLowReg2, accessReg2)
  io.resp.done := doneReg
  io.resp.unread := io.req.enable && !hit
}

final class PaletteRamCheck extends Module {
  val io = IO(new PaletteRamIo)
  val ram = Module(new PaletteRam)
  ram.io <> io
}
