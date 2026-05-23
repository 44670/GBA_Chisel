package gba.apu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

final class SoundNoiseChannelIo extends Bundle {
  val gbOn = Input(Bool())
  val coreReset = Input(Bool())
  val newCyclesValid = Input(Bool())
  val soundLength = Input(UInt(6.W))
  val envelopeStepTime = Input(UInt(3.W))
  val envelopeIncrease = Input(Bool())
  val initialVolume = Input(UInt(4.W))
  val dividingRatio = Input(UInt(3.W))
  val counterStepWidth = Input(Bool())
  val shiftClockFrequency = Input(UInt(4.W))
  val lengthEnable = Input(Bool())
  val initial = Input(Bool())
  val soundLengthWritten = Input(Bool())
  val initialVolumeWritten = Input(Bool())
  val dividingRatioWritten = Input(Bool())
  val initialWritten = Input(Bool())
  val soundOut = Output(SInt(16.W))
  val soundOn = Output(Bool())
  val debug = Output(UInt(32.W))
}

final class SoundNoiseChannel extends Module {
  val io = IO(new SoundNoiseChannelIo)

  val lengthLeft = RegInit(0.U(7.W))
  val envelopeCount = RegInit(0.U(6.W))
  val envelopeAdd = RegInit(0.U(6.W))
  val volume = RegInit(0.U(4.W))
  val waveOn = RegInit(false.B)
  val freqDivider = RegInit(0.U(24.W))
  val lengthOn = RegInit(false.B)
  val channelOn = RegInit(false.B)
  val lfsr7Bit = RegInit(false.B)
  val lfsr = RegInit(0.U(15.W))
  val soundCyclesFreq = RegInit(0.U(24.W))
  val soundCyclesEnvelope = RegInit(0.U(18.W))
  val soundCyclesLength = RegInit(0.U(17.W))
  val soundOutReg = RegInit(0.S(16.W))
  val soundOnReg = RegInit(false.B)

  val dividerBase = MuxLookup(io.dividingRatio, 8.U(24.W))(
    Seq(
      0.U -> 8.U(24.W),
      1.U -> 16.U(24.W),
      2.U -> 32.U(24.W),
      3.U -> 48.U(24.W),
      4.U -> 64.U(24.W),
      5.U -> 80.U(24.W),
      6.U -> 96.U(24.W),
      7.U -> 112.U(24.W)
    )
  )
  val feedback = lfsr(1) ^ lfsr(0)

  when(!io.gbOn) {
    lengthLeft := 0.U
    envelopeCount := 0.U
    envelopeAdd := 0.U
    volume := 0.U
    waveOn := false.B
    freqDivider := 0.U
    lengthOn := false.B
    channelOn := false.B
    lfsr7Bit := false.B
    lfsr := 0.U
    soundCyclesFreq := 0.U
    soundCyclesEnvelope := 0.U
    soundCyclesLength := 0.U
    soundOutReg := 0.S
    soundOnReg := false.B
  }.elsewhen(io.coreReset) {
    soundOutReg := 0.S
    channelOn := false.B
    soundOnReg := false.B
  }.otherwise {
    soundOnReg := channelOn
    when(io.soundLengthWritten) {
      lengthLeft := 64.U - io.soundLength
    }
    when(io.initialVolumeWritten) {
      envelopeCount := 0.U
      envelopeAdd := 0.U
      volume := io.initialVolume
    }
    when(io.dividingRatioWritten) {
      lfsr7Bit := io.counterStepWidth
      freqDivider := dividerBase << io.shiftClockFrequency
    }
    when(io.initialWritten) {
      lengthOn := io.lengthEnable
      when(io.initial) {
        envelopeCount := 0.U
        envelopeAdd := 0.U
        channelOn := true.B
        waveOn := true.B
        lfsr := Mux(io.counterStepWidth, "h007f".U, "h7fff".U)
      }
    }

    when(channelOn) {
      when(io.newCyclesValid) {
        soundCyclesFreq := soundCyclesFreq + 1.U
        soundCyclesEnvelope := soundCyclesEnvelope + 1.U
        soundCyclesLength := soundCyclesLength + 1.U
      }.otherwise {
        waveOn := !lfsr(0)

        when(soundCyclesFreq >= freqDivider) {
          soundCyclesFreq := soundCyclesFreq - freqDivider
          lfsr := Mux(lfsr7Bit, Cat(0.U(8.W), feedback, lfsr(6, 1)), Cat(feedback, lfsr(14, 1)))
        }

        when(soundCyclesEnvelope >= 65536.U) {
          soundCyclesEnvelope := soundCyclesEnvelope - 65536.U
          when(io.envelopeStepTime =/= 0.U) {
            envelopeCount := envelopeCount + 1.U
          }
        }
        when(io.envelopeStepTime =/= 0.U && envelopeCount >= io.envelopeStepTime) {
          envelopeCount := 0.U
          when(envelopeAdd < 15.U) {
            envelopeAdd := envelopeAdd + 1.U
          }
        }
        when(io.envelopeStepTime =/= 0.U) {
          val nextVolume = Mux(io.envelopeIncrease, io.initialVolume + envelopeAdd, io.initialVolume - envelopeAdd)
          volume := Mux(
            io.envelopeIncrease,
            Mux(io.initialVolume + envelopeAdd <= 15.U, nextVolume(3, 0), 15.U),
            Mux(io.initialVolume >= envelopeAdd, nextVolume(3, 0), 0.U)
          )
        }

        when(soundCyclesLength >= 16384.U) {
          soundCyclesLength := soundCyclesLength - 16384.U
          when(lengthLeft > 0.U && lengthOn) {
            lengthLeft := lengthLeft - 1.U
            when(lengthLeft === 1.U) {
              channelOn := false.B
            }
          }
        }
      }

      val magnitude = volume.zext
      soundOutReg := Mux(waveOn, magnitude, -magnitude)
    }.otherwise {
      soundOutReg := 0.S
    }
  }

  io.soundOut := soundOutReg
  io.soundOn := soundOnReg
  io.debug := Cat(lfsr7Bit, volume, lengthLeft, lfsr, soundCyclesFreq(4, 0))
}

final class SoundNoiseChannelCheck extends Module {
  val io = IO(new SoundNoiseChannelIo)
  val channel = Module(new SoundNoiseChannel)
  channel.io <> io
}
