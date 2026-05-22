package gba.mem

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup
import gba.common._

object WorkRamReadData {
  def rotate(word: UInt, addrLow: UInt, access: UInt): UInt = {
    val selectedByte = MuxLookup(addrLow, word(7, 0))(
      Seq(
        0.U -> word(7, 0),
        1.U -> word(15, 8),
        2.U -> word(23, 16),
        3.U -> word(31, 24)
      )
    )
    val selectedHalf = MuxLookup(addrLow, word(15, 0))(
      Seq(
        0.U -> Cat(0.U(16.W), word(15, 0)),
        1.U -> Cat(word(7, 0), 0.U(16.W), word(15, 8)),
        2.U -> Cat(0.U(16.W), word(31, 16)),
        3.U -> Cat(word(23, 16), 0.U(16.W), word(31, 24))
      )
    )
    val selectedWord = MuxLookup(addrLow, word)(
      Seq(
        0.U -> word,
        1.U -> Cat(word(7, 0), word(31, 8)),
        2.U -> Cat(word(15, 0), word(31, 16)),
        3.U -> Cat(word(23, 0), word(31, 24))
      )
    )
    MuxLookup(access, selectedWord)(
      Seq(
        AccessSize.byte -> Cat(0.U(24.W), selectedByte),
        AccessSize.halfword -> selectedHalf,
        AccessSize.word -> selectedWord
      )
    )
  }
}

object WorkRamWriteData {
  def align(data: UInt, addrLow: UInt, access: UInt): UInt = {
    val byteData = MuxLookup(addrLow, data)(
      Seq(
        0.U -> Cat(0.U(24.W), data(7, 0)),
        1.U -> Cat(0.U(16.W), data(7, 0), 0.U(8.W)),
        2.U -> Cat(0.U(8.W), data(7, 0), 0.U(16.W)),
        3.U -> Cat(data(7, 0), 0.U(24.W))
      )
    )
    val halfData = Mux(addrLow(1), Cat(data(15, 0), 0.U(16.W)), Cat(0.U(16.W), data(15, 0)))
    MuxLookup(access, data)(
      Seq(
        AccessSize.byte -> byteData,
        AccessSize.halfword -> halfData,
        AccessSize.word -> data
      )
    )
  }
}

final class WorkRamIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
}

final class WorkRam extends Module {
  val io = IO(new WorkRamIo)

  val region = io.req.addr(27, 24)
  val hitEwram = io.req.enable && region === "h2".U
  val hitIwram = io.req.enable && region === "h3".U
  val hit = hitEwram || hitIwram
  val requestInFlight = RegInit(false.B)
  val accept = hit && !requestInFlight
  val write = !io.req.readNotWrite
  val addrLow = io.req.addr(1, 0)
  val alignedWriteData = WorkRamWriteData.align(io.req.writeData, addrLow, io.req.access)
  val byteEnable = AccessSize.byteEnable(addrLow, io.req.access)

  val ewram = Module(new MaskedRam(words = 65536, addressWidth = 16))
  ewram.io.enable := accept && region === "h2".U
  ewram.io.write := write
  ewram.io.addr := io.req.addr(17, 2)
  ewram.io.writeData := alignedWriteData
  ewram.io.byteEnable := byteEnable

  val iwram = Module(new MaskedRam(words = 8192, addressWidth = 13))
  iwram.io.enable := accept && region === "h3".U
  iwram.io.write := write
  iwram.io.addr := io.req.addr(14, 2)
  iwram.io.writeData := alignedWriteData
  iwram.io.byteEnable := byteEnable

  val accessReg = RegNext(io.req.access, AccessSize.word)
  val addrLowReg = RegNext(addrLow, 0.U)
  val accessReg2 = RegNext(accessReg, AccessSize.word)
  val addrLowReg2 = RegNext(addrLowReg, 0.U)
  val ewramDoneReg = RegNext(ewram.io.done, false.B)
  val iwramDoneReg = RegNext(iwram.io.done, false.B)
  val doneReg = RegNext(ewramDoneReg || iwramDoneReg, false.B)

  when(accept) {
    requestInFlight := true.B
  }.elsewhen(doneReg) {
    requestInFlight := false.B
  }

  val readDataReg = RegInit(0.U(32.W))
  when(ewramDoneReg) {
    readDataReg := WorkRamReadData.rotate(ewram.io.readData, addrLowReg2, accessReg2)
  }.elsewhen(iwramDoneReg) {
    readDataReg := WorkRamReadData.rotate(iwram.io.readData, addrLowReg2, accessReg2)
  }

  io.resp.readData := readDataReg
  io.resp.unread := io.req.enable && !hit
  io.resp.done := doneReg && !io.resp.unread
}

final class WorkRamCheck extends Module {
  val io = IO(new WorkRamIo)
  val workRam = Module(new WorkRam)
  workRam.io <> io
}
