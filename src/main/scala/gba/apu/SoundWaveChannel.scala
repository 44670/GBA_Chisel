package gba.apu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

final class SoundWaveChannelIo extends Bundle {
  val gbOn = Input(Bool())
  val coreReset = Input(Bool())
  val chOnSaveState = Input(Bool())
  val loadingSaveState = Input(Bool())
  val newCyclesValid = Input(Bool())
  val waveRamDimension = Input(Bool())
  val waveRamBank = Input(Bool())
  val channelEnable = Input(Bool())
  val soundLength = Input(UInt(8.W))
  val soundVolume = Input(UInt(2.W))
  val forceVolume = Input(Bool())
  val sampleRate = Input(UInt(11.W))
  val lengthEnable = Input(Bool())
  val initial = Input(Bool())
  val waveRamBankWritten = Input(Bool())
  val channelEnableWritten = Input(Bool())
  val soundLengthWritten = Input(Bool())
  val soundVolumeWritten = Input(Bool())
  val sampleRateWritten = Input(Bool())
  val waveRam0 = Input(UInt(32.W))
  val waveRam1 = Input(UInt(32.W))
  val waveRam2 = Input(UInt(32.W))
  val waveRam3 = Input(UInt(32.W))
  val waveRam0Written = Input(Bool())
  val waveRam1Written = Input(Bool())
  val waveRam2Written = Input(Bool())
  val waveRam3Written = Input(Bool())
  val soundOut = Output(SInt(16.W))
  val soundOn = Output(Bool())
  val debug = Output(UInt(32.W))
}

final class SoundWaveChannel extends Module {
  val io = IO(new SoundWaveChannelIo)

  val waveRam = RegInit(VecInit(Seq.fill(2)(VecInit(Seq.fill(32)(0.U(4.W))))))
  val bankPlay = RegInit(false.B)
  val channelOutputOn = RegInit(false.B)
  val wavetablePtr = RegInit(0.U(5.W))
  val waveVol = RegInit(0.S(6.W))
  val lengthLeft = RegInit(0.U(9.W))
  val volumeShift = RegInit(0.U(2.W))
  val waveVolShifted = RegInit(0.S(6.W))
  val freqDivider = RegInit(0.U(12.W))
  val freqCheck = RegInit(0.U(12.W))
  val lengthOn = RegInit(false.B)
  val channelOn = RegInit(false.B)
  val freqCount = RegInit(0.U(12.W))
  val soundCyclesFreq = RegInit(0.U(8.W))
  val soundCyclesLength = RegInit(0.U(17.W))
  val soundOutReg = RegInit(0.S(16.W))
  val soundOnReg = RegInit(false.B)

  val bankAccess = !bankPlay

  def writeWaveWord(wordIndex: Int, data: UInt): Unit = {
    for (i <- 0 until 4) {
      waveRam(bankAccess)(wordIndex * 8 + i * 2) := data(i * 8 + 7, i * 8 + 4)
      waveRam(bankAccess)(wordIndex * 8 + i * 2 + 1) := data(i * 8 + 3, i * 8)
    }
  }

  when(io.waveRam0Written) {
    writeWaveWord(0, io.waveRam0)
  }
  when(io.waveRam1Written) {
    writeWaveWord(1, io.waveRam1)
  }
  when(io.waveRam2Written) {
    writeWaveWord(2, io.waveRam2)
  }
  when(io.waveRam3Written) {
    writeWaveWord(3, io.waveRam3)
  }

  when(!io.gbOn) {
    bankPlay := false.B
    channelOutputOn := false.B
    wavetablePtr := 0.U
    waveVol := 0.S
    lengthLeft := 0.U
    volumeShift := 0.U
    waveVolShifted := 0.S
    freqDivider := 0.U
    freqCheck := 0.U
    lengthOn := false.B
    channelOn := false.B
    freqCount := 0.U
    soundCyclesFreq := 0.U
    soundCyclesLength := 0.U
    soundOutReg := 0.S
    soundOnReg := false.B
  }.elsewhen(io.coreReset) {
    soundOutReg := 0.S
    channelOn := io.chOnSaveState
  }.otherwise {
    when(io.channelEnableWritten) {
      channelOutputOn := io.channelEnable
    }
    when(io.soundLengthWritten) {
      lengthLeft := 256.U - io.soundLength
    }
    when(io.soundVolumeWritten) {
      volumeShift := io.soundVolume
    }
    when(io.sampleRateWritten) {
      freqDivider := Cat(0.U(1.W), io.sampleRate)
      lengthOn := io.lengthEnable
      when(io.initial) {
        channelOn := !io.loadingSaveState
        freqCount := 0.U
        wavetablePtr := 0.U
      }
    }
    when(io.waveRamBankWritten) {
      bankPlay := io.waveRamBank
    }

    when(channelOn) {
      when(io.newCyclesValid) {
        soundCyclesFreq := soundCyclesFreq + 1.U
        soundCyclesLength := soundCyclesLength + 1.U
      }.otherwise {
        when(soundCyclesFreq >= 2.U) {
          freqCount := freqCount + 1.U
          soundCyclesFreq := soundCyclesFreq - 2.U
        }

        freqCheck := 2048.U - freqDivider
        when(freqCount >= freqCheck) {
          freqCount := freqCount - freqCheck
          wavetablePtr := wavetablePtr + 1.U
          when(wavetablePtr === 31.U && io.waveRamDimension && !io.waveRamBankWritten) {
            bankPlay := !bankPlay
          }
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

        val rawSample = waveRam(bankPlay)(wavetablePtr)
        waveVol := ((rawSample.zext - 8.S) << 1).asSInt
        waveVolShifted := Mux(
          io.forceVolume,
          ((waveVol * 3.S) / 4.S).asSInt,
          MuxLookup(volumeShift, 0.S(6.W))(
            Seq(
              0.U -> 0.S(6.W),
              1.U -> waveVol,
              2.U -> (waveVol / 2.S).asSInt,
              3.U -> (waveVol / 4.S).asSInt
            )
          )
        )

        soundOutReg := Mux(channelOutputOn, waveVolShifted, 0.S)
        soundOnReg := channelOutputOn
      }
    }.otherwise {
      soundOutReg := 0.S
      soundOnReg := false.B
    }
  }

  io.soundOut := soundOutReg
  io.soundOn := soundOnReg
  io.debug := Cat(bankPlay, channelOutputOn, wavetablePtr, lengthLeft, freqCount, waveVol.asUInt(5, 0))
}

final class SoundWaveChannelCheck extends Module {
  val io = IO(new SoundWaveChannelIo)
  val channel = Module(new SoundWaveChannel)
  channel.io <> io
}
