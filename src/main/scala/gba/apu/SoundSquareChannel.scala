package gba.apu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

final class SoundSquareChannelIo extends Bundle {
  val gbOn = Input(Bool())
  val coreReset = Input(Bool())
  val newCyclesValid = Input(Bool())
  val sweepShift = Input(UInt(3.W))
  val sweepDecrease = Input(Bool())
  val sweepTime = Input(UInt(3.W))
  val soundLength = Input(UInt(6.W))
  val waveDuty = Input(UInt(2.W))
  val envelopeStepTime = Input(UInt(3.W))
  val envelopeIncrease = Input(Bool())
  val initialVolume = Input(UInt(4.W))
  val frequency = Input(UInt(11.W))
  val lengthEnable = Input(Bool())
  val initial = Input(Bool())
  val soundLengthWritten = Input(Bool())
  val waveDutyWritten = Input(Bool())
  val initialVolumeWritten = Input(Bool())
  val frequencyLowWritten = Input(Bool())
  val frequencyHighWritten = Input(Bool())
  val initialWritten = Input(Bool())
  val soundOut = Output(SInt(16.W))
  val soundOn = Output(Bool())
  val debug = Output(UInt(32.W))
}

final class SoundSquareChannel(hasSweep: Boolean) extends Module {
  val io = IO(new SoundSquareChannelIo)

  val wavetablePtr = RegInit(0.U(3.W))
  val sweepCount = RegInit(0.U(8.W))
  val lengthLeft = RegInit(0.U(7.W))
  val envelopeCount = RegInit(0.U(6.W))
  val envelopeAdd = RegInit(0.U(5.W))
  val volume = RegInit(0.U(4.W))
  val freqDivider = RegInit(0.U(12.W))
  val freqCount = RegInit(0.U(12.W))
  val sweepNextReg = RegInit(0.U(12.W))
  val lengthOn = RegInit(false.B)
  val channelOn = RegInit(false.B)
  val soundCyclesFreq = RegInit(0.U(8.W))
  val soundCyclesSweep = RegInit(0.U(17.W))
  val soundCyclesEnvelope = RegInit(0.U(18.W))
  val soundCyclesLength = RegInit(0.U(17.W))
  val wavetable = RegInit(0.U(8.W))
  val waveOnReg = RegInit(false.B)
  val soundOutReg = RegInit(0.S(16.W))
  val soundOnReg = RegInit(false.B)

  val dutyPattern = MuxLookup(io.waveDuty, "b00000001".U(8.W))(
    Seq(
      0.U -> "b00000001".U(8.W),
      1.U -> "b10000001".U(8.W),
      2.U -> "b10000111".U(8.W),
      3.U -> "b01111110".U(8.W)
    )
  )
  val sweepDelta = freqDivider >> io.sweepShift
  val sweepNext = Mux(io.sweepDecrease, freqDivider - sweepNextReg, freqDivider + sweepNextReg)
  val sweepOverflow = Mux(io.sweepDecrease, sweepNextReg > freqDivider, freqDivider + sweepNextReg >= 2048.U)
  val frequencyWritten = io.frequencyLowWritten || io.frequencyHighWritten
  val nextFreqHigh = Mux(io.frequencyHighWritten, Cat(0.U(1.W), io.frequency(10, 8)), freqDivider(11, 8))
  val nextFreqLow = Mux(io.frequencyLowWritten, io.frequency(7, 0), freqDivider(7, 0))
  val nextFreqDivider = Cat(nextFreqHigh, nextFreqLow)

  when(!io.gbOn) {
    wavetablePtr := 0.U
    sweepCount := 0.U
    lengthLeft := 0.U
    envelopeCount := 0.U
    envelopeAdd := 0.U
    volume := 0.U
    freqDivider := 0.U
    freqCount := 0.U
    sweepNextReg := 0.U
    lengthOn := false.B
    channelOn := false.B
    soundCyclesFreq := 0.U
    soundCyclesSweep := 0.U
    soundCyclesEnvelope := 0.U
    soundCyclesLength := 0.U
    wavetable := 0.U
    waveOnReg := false.B
    soundOutReg := 0.S
    soundOnReg := false.B
  }.elsewhen(io.coreReset) {
    soundOutReg := 0.S
    channelOn := false.B
    soundOnReg := false.B
  }.otherwise {
    soundOnReg := channelOn
    when(io.waveDutyWritten) {
      sweepCount := 0.U
    }
    when(io.soundLengthWritten) {
      lengthLeft := 64.U - io.soundLength
    }
    when(io.initialVolumeWritten) {
      envelopeCount := 0.U
      envelopeAdd := 0.U
      volume := io.initialVolume
    }
    when(frequencyWritten) {
      freqDivider := nextFreqDivider
    }
    lengthOn := io.lengthEnable
    when(io.initialWritten && io.initial) {
      sweepCount := 0.U
      envelopeCount := 0.U
      envelopeAdd := 0.U
      channelOn := true.B
      freqCount := freqDivider
      wavetablePtr := 0.U
    }

    when(channelOn) {
      when(io.newCyclesValid) {
        soundCyclesFreq := soundCyclesFreq + 1.U
        soundCyclesSweep := soundCyclesSweep + 1.U
        soundCyclesEnvelope := soundCyclesEnvelope + 1.U
        soundCyclesLength := soundCyclesLength + 1.U
      }.otherwise {
        sweepNextReg := sweepDelta

        when(soundCyclesFreq >= 4.U) {
          soundCyclesFreq := soundCyclesFreq - 4.U
          when(freqCount === 2047.U) {
            freqCount := freqDivider
            wavetablePtr := wavetablePtr + 1.U
          }.otherwise {
            freqCount := freqCount + 1.U
          }
        }

        if (hasSweep) {
          when(soundCyclesSweep >= 32768.U) {
            soundCyclesSweep := soundCyclesSweep - 32768.U
            when(io.sweepTime =/= 0.U) {
              sweepCount := sweepCount + 1.U
            }
          }
          when(io.sweepTime =/= 0.U && sweepCount >= io.sweepTime) {
            sweepCount := 0.U
            freqDivider := sweepNext
            when(sweepOverflow) {
              channelOn := false.B
            }
          }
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

      wavetable := dutyPattern
      waveOnReg := wavetable(7.U - wavetablePtr)
      val magnitude = volume.zext
      soundOutReg := Mux(waveOnReg, magnitude, -magnitude)
    }.otherwise {
      soundOutReg := 0.S
    }
  }

  io.soundOut := soundOutReg
  io.soundOn := soundOnReg
  io.debug := Cat(wavetablePtr, volume, lengthLeft, freqCount, soundCyclesFreq(5, 0))
}

final class SoundSquareChannelCheck extends Module {
  val io = IO(new SoundSquareChannelIo)
  val noSweepSoundOut = IO(Output(SInt(16.W)))
  val noSweepSoundOn = IO(Output(Bool()))
  val channel = Module(new SoundSquareChannel(hasSweep = true))
  val noSweepChannel = Module(new SoundSquareChannel(hasSweep = false))

  def connectInputs(target: SoundSquareChannel): Unit = {
    target.io.gbOn := io.gbOn
    target.io.coreReset := io.coreReset
    target.io.newCyclesValid := io.newCyclesValid
    target.io.sweepShift := io.sweepShift
    target.io.sweepDecrease := io.sweepDecrease
    target.io.sweepTime := io.sweepTime
    target.io.soundLength := io.soundLength
    target.io.waveDuty := io.waveDuty
    target.io.envelopeStepTime := io.envelopeStepTime
    target.io.envelopeIncrease := io.envelopeIncrease
    target.io.initialVolume := io.initialVolume
    target.io.frequency := io.frequency
    target.io.lengthEnable := io.lengthEnable
    target.io.initial := io.initial
    target.io.soundLengthWritten := io.soundLengthWritten
    target.io.waveDutyWritten := io.waveDutyWritten
    target.io.initialVolumeWritten := io.initialVolumeWritten
    target.io.frequencyLowWritten := io.frequencyLowWritten
    target.io.frequencyHighWritten := io.frequencyHighWritten
    target.io.initialWritten := io.initialWritten
  }

  connectInputs(channel)
  connectInputs(noSweepChannel)
  io.soundOut := channel.io.soundOut
  io.soundOn := channel.io.soundOn
  io.debug := channel.io.debug
  noSweepSoundOut := noSweepChannel.io.soundOut
  noSweepSoundOn := noSweepChannel.io.soundOn
}
