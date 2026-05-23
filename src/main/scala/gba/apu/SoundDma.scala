package gba.apu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

final class SoundDmaIo extends Bundle {
  val fifoWriteData = Input(UInt(32.W))
  val fifoWriteEnable = Input(Bool())
  val fifoByteEnable = Input(UInt(4.W))
  val coreReset = Input(Bool())
  val settingsNew = Input(Bool())
  val masterEnable = Input(Bool())
  val enableRight = Input(Bool())
  val enableLeft = Input(Bool())
  val timerSelect = Input(Bool())
  val resetFifo = Input(Bool())
  val volumeHigh = Input(Bool())
  val timer0Tick = Input(Bool())
  val timer1Tick = Input(Bool())
  val dmaReq = Output(Bool())
  val soundOutLeft = Output(UInt(16.W))
  val soundOutRight = Output(UInt(16.W))
  val soundOn = Output(Bool())
  val newSample = Output(Bool())
  val fifoCount = Output(UInt(4.W))
}

final class SoundDma extends Module {
  val io = IO(new SoundDmaIo)

  val fifo = Reg(Vec(8, UInt(32.W)))
  val writePtrReg = RegInit(0.U(3.W))
  val readPtrReg = RegInit(0.U(3.W))
  val fifoCountReg = RegInit(0.U(4.W))
  val fifoDinReg = RegInit(0.U(32.W))
  val fifoDoutReg = RegInit(0.U(32.W))
  val fifoReadReg = RegInit(false.B)
  val fifoValidReg = RegInit(false.B)
  val afterFifoCountReg = RegInit(0.U(2.W))
  val afterFifoDataReg = RegInit(0.U(32.W))
  val soundRawReg = RegInit(0.U(8.W))
  val soundOutReg = RegInit(0.S(16.W))
  val sampleRequestReg = RegInit(false.B)
  val dmaReqReg = RegInit(false.B)

  val anyOn = io.enableLeft || io.enableRight
  val selectedTimerTick = Mux(io.timerSelect, io.timer1Tick, io.timer0Tick)
  val nextFifoDin = Cat(
    Mux(io.fifoByteEnable(3), io.fifoWriteData(31, 24), fifoDinReg(31, 24)),
    Mux(io.fifoByteEnable(2), io.fifoWriteData(23, 16), fifoDinReg(23, 16)),
    Mux(io.fifoByteEnable(1), io.fifoWriteData(15, 8), fifoDinReg(15, 8)),
    Mux(io.fifoByteEnable(0), io.fifoWriteData(7, 0), fifoDinReg(7, 0))
  )
  val currentByte = MuxLookup(afterFifoCountReg, afterFifoDataReg(7, 0))(
    Seq(
      0.U -> afterFifoDataReg(7, 0),
      1.U -> afterFifoDataReg(15, 8),
      2.U -> afterFifoDataReg(23, 16),
      3.U -> afterFifoDataReg(31, 24)
    )
  )
  val signedSample = soundRawReg.asSInt.pad(16)
  val scaledSample = Mux(
    io.volumeHigh,
    (signedSample << 2).asSInt,
    (signedSample << 1).asSInt
  )

  when(io.coreReset) {
    writePtrReg := 0.U
    readPtrReg := 0.U
    fifoCountReg := 0.U
    fifoDinReg := 0.U
    fifoDoutReg := 0.U
    fifoReadReg := false.B
    fifoValidReg := false.B
    afterFifoCountReg := 0.U
    afterFifoDataReg := 0.U
    soundRawReg := 0.U
    soundOutReg := 0.S
    sampleRequestReg := false.B
    dmaReqReg := false.B
  }.otherwise {
    dmaReqReg := false.B
    fifoReadReg := false.B
    fifoValidReg := fifoReadReg
    when(!fifoReadReg && !fifoValidReg) {
      soundRawReg := currentByte
    }
    soundOutReg := scaledSample
    when(fifoValidReg) {
      afterFifoDataReg := fifoDoutReg
    }

    when(io.settingsNew && io.resetFifo) {
      writePtrReg := 0.U
      readPtrReg := 0.U
      fifoCountReg := 0.U
      afterFifoCountReg := 0.U
    }

    when(anyOn && selectedTimerTick) {
      sampleRequestReg := true.B
    }

    when(io.fifoWriteEnable) {
      fifoDinReg := nextFifoDin
      when(fifoCountReg < 7.U) {
        fifo(writePtrReg) := nextFifoDin
        writePtrReg := writePtrReg + 1.U
        fifoCountReg := fifoCountReg + 1.U
      }
    }.elsewhen(sampleRequestReg) {
      sampleRequestReg := false.B
      when(fifoCountReg <= 3.U) {
        dmaReqReg := true.B
      }
      when(afterFifoCountReg < 3.U) {
        afterFifoCountReg := afterFifoCountReg + 1.U
      }.elsewhen(fifoCountReg =/= 0.U) {
        afterFifoCountReg := 0.U
        fifoDoutReg := fifo(readPtrReg)
        fifoReadReg := true.B
        readPtrReg := readPtrReg + 1.U
        fifoCountReg := fifoCountReg - 1.U
      }
    }
  }

  io.dmaReq := dmaReqReg
  io.soundOn := anyOn
  io.newSample := sampleRequestReg
  io.soundOutLeft := Mux(io.enableLeft, soundOutReg.asUInt, 0.U)
  io.soundOutRight := Mux(io.enableRight, soundOutReg.asUInt, 0.U)
  io.fifoCount := fifoCountReg
}

final class SoundDmaCheck extends Module {
  val io = IO(new SoundDmaIo)
  val dma = Module(new SoundDma)
  dma.io <> io
}
