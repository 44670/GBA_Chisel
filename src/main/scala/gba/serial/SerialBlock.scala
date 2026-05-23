package gba.serial

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup
import gba.common._
import gba.mem.WorkRamReadData
import gba.mem.WorkRamWriteData

object SerialBlock {
  def resetValues: Seq[UInt] = Seq.fill(8)(0.U(32.W))

  def isSerialOffset(offset: UInt): Bool = {
    val wordBase = Cat(offset(11, 2), 0.U(2.W))
    val halfBase = Cat(offset(11, 1), 0.U(1.W))
    wordBase === "h120".U || wordBase === "h124".U ||
    wordBase === "h150".U || wordBase === "h154".U ||
    halfBase === "h128".U || halfBase === "h12a".U ||
    halfBase === "h134".U || halfBase === "h136".U ||
    halfBase === "h140".U || halfBase === "h158".U
  }
}

final class SerialBlockIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val newCycles = Input(UInt(8.W))
  val newCyclesValid = Input(Bool())
  val irqFlags = Output(UInt(16.W))
}

final class SerialBlock extends Module {
  val io = IO(new SerialBlockIo)

  val regs = RegInit(VecInit(SerialBlock.resetValues))
  val startReg = RegInit(false.B)
  val startPendingReg = RegInit(false.B)
  val cyclesReg = RegInit(0.U(12.W))
  val bitCountReg = RegInit(0.U(5.W))
  val irqPulseReg = RegInit(false.B)

  irqPulseReg := false.B

  val offset = io.req.addr(11, 0)
  val wordOffset = Cat(offset(11, 2), 0.U(2.W))
  val slot = MuxLookup(wordOffset, 7.U(3.W))(
    Seq(
      "h120".U -> 0.U,
      "h124".U -> 1.U,
      "h128".U -> 2.U,
      "h134".U -> 3.U,
      "h140".U -> 4.U,
      "h150".U -> 5.U,
      "h154".U -> 6.U,
      "h158".U -> 7.U
    )
  )
  val hit =
    io.req.enable && io.req.addr(27, 24) === "h4".U &&
      io.req.addr(27, 0) < "h4000400".U(28.W) &&
      SerialBlock.isSerialOffset(offset)
  val write = hit && !io.req.readNotWrite
  val regWrite = write && !io.req.reset
  val alignedWriteData = WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  val writeBytes = Wire(Vec(4, UInt(8.W)))
  writeBytes(0) := alignedWriteData(7, 0)
  writeBytes(1) := alignedWriteData(15, 8)
  writeBytes(2) := alignedWriteData(23, 16)
  writeBytes(3) := alignedWriteData(31, 24)

  val mergedWrite = Cat(
    Mux(io.req.byteEnable(3), writeBytes(3), regs(slot)(31, 24)),
    Mux(io.req.byteEnable(2), writeBytes(2), regs(slot)(23, 16)),
    Mux(io.req.byteEnable(1), writeBytes(1), regs(slot)(15, 8)),
    Mux(io.req.byteEnable(0), writeBytes(0), regs(slot)(7, 0))
  )

  when(startReg) {
    val bitCycles = Mux(regs(2)(1), 8.U(13.W), 64.U(13.W))
    when(io.newCyclesValid) {
      cyclesReg := (cyclesReg +& io.newCycles)(11, 0)
    }.otherwise {
      when(cyclesReg >= bitCycles) {
        cyclesReg := (cyclesReg - bitCycles)(11, 0)
        val lastBit = Mux(regs(2)(12), bitCountReg === 31.U, bitCountReg === 7.U)
        when(lastBit) {
          startReg := false.B
          irqPulseReg := regs(2)(14)
        }.otherwise {
          bitCountReg := bitCountReg + 1.U
        }
      }
    }
  }

  when(startPendingReg) {
    startReg := true.B
    cyclesReg := 0.U
    bitCountReg := 0.U
    startPendingReg := false.B
  }

  when(io.req.reset) {
    regs := VecInit(SerialBlock.resetValues)
    startPendingReg := false.B
  }.elsewhen(regWrite) {
    regs(slot) := mergedWrite
    when(slot === 2.U && (io.req.byteEnable(0) || io.req.byteEnable(1)) && mergedWrite(7)) {
      startPendingReg := true.B
    }
  }

  val readWords = Wire(Vec(8, UInt(32.W)))
  for (i <- 0 until 8) {
    readWords(i) := regs(i)
  }
  readWords(2) := Cat(regs(2)(31, 8), startReg, regs(2)(6, 0))
  val readWord = MuxLookup(slot, 0.U(32.W))(
    Seq(
      0.U -> readWords(0),
      1.U -> readWords(1),
      2.U -> readWords(2),
      3.U -> readWords(3),
      4.U -> readWords(4),
      5.U -> readWords(5),
      6.U -> readWords(6),
      7.U -> readWords(7)
    )
  )

  io.resp.readData := WorkRamReadData.rotate(readWord, io.req.addr(1, 0), io.req.access)
  io.resp.done := hit
  io.resp.unread := io.req.enable && !hit
  io.irqFlags := Cat(0.U(8.W), irqPulseReg, 0.U(7.W))
}

final class SerialBlockCheck extends Module {
  val io = IO(new SerialBlockIo)
  val serial = Module(new SerialBlock)
  serial.io <> io
}
