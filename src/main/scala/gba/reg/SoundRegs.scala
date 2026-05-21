package gba.reg

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup
import gba.common._
import gba.mem.WorkRamReadData
import gba.mem.WorkRamWriteData

final class SoundRegsIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val soundCntHWritten = Output(Bool())
  val masterEnable = Output(Bool())
  val ch1SweepShift = Output(UInt(3.W))
  val ch1SweepDecrease = Output(Bool())
  val ch1SweepTime = Output(UInt(3.W))
  val ch1SoundLength = Output(UInt(6.W))
  val ch1WaveDuty = Output(UInt(2.W))
  val ch1EnvelopeStepTime = Output(UInt(3.W))
  val ch1EnvelopeIncrease = Output(Bool())
  val ch1InitialVolume = Output(UInt(4.W))
  val ch1Frequency = Output(UInt(11.W))
  val ch1LengthEnable = Output(Bool())
  val ch1Initial = Output(Bool())
  val ch1SoundLengthWritten = Output(Bool())
  val ch1WaveDutyWritten = Output(Bool())
  val ch1InitialVolumeWritten = Output(Bool())
  val ch1FrequencyLowWritten = Output(Bool())
  val ch1FrequencyHighWritten = Output(Bool())
  val ch1InitialWritten = Output(Bool())
  val ch2SoundLength = Output(UInt(6.W))
  val ch2WaveDuty = Output(UInt(2.W))
  val ch2EnvelopeStepTime = Output(UInt(3.W))
  val ch2EnvelopeIncrease = Output(Bool())
  val ch2InitialVolume = Output(UInt(4.W))
  val ch2Frequency = Output(UInt(11.W))
  val ch2LengthEnable = Output(Bool())
  val ch2Initial = Output(Bool())
  val ch2SoundLengthWritten = Output(Bool())
  val ch2WaveDutyWritten = Output(Bool())
  val ch2InitialVolumeWritten = Output(Bool())
  val ch2FrequencyLowWritten = Output(Bool())
  val ch2FrequencyHighWritten = Output(Bool())
  val ch2InitialWritten = Output(Bool())
  val ch4SoundLength = Output(UInt(6.W))
  val ch4EnvelopeStepTime = Output(UInt(3.W))
  val ch4EnvelopeIncrease = Output(Bool())
  val ch4InitialVolume = Output(UInt(4.W))
  val ch4DividingRatio = Output(UInt(3.W))
  val ch4CounterStepWidth = Output(Bool())
  val ch4ShiftClockFrequency = Output(UInt(4.W))
  val ch4LengthEnable = Output(Bool())
  val ch4Initial = Output(Bool())
  val ch4SoundLengthWritten = Output(Bool())
  val ch4InitialVolumeWritten = Output(Bool())
  val ch4DividingRatioWritten = Output(Bool())
  val ch4InitialWritten = Output(Bool())
  val psgVolumeRight = Output(UInt(3.W))
  val psgVolumeLeft = Output(UInt(3.W))
  val psgCh1EnableRight = Output(Bool())
  val psgCh1EnableLeft = Output(Bool())
  val psgCh2EnableRight = Output(Bool())
  val psgCh2EnableLeft = Output(Bool())
  val psgCh4EnableRight = Output(Bool())
  val psgCh4EnableLeft = Output(Bool())
  val psgMixVolume = Output(UInt(2.W))
  val dmaAEnableRight = Output(Bool())
  val dmaAEnableLeft = Output(Bool())
  val dmaATimerSelect = Output(Bool())
  val dmaAResetFifo = Output(Bool())
  val dmaAVolumeHigh = Output(Bool())
  val dmaBEnableRight = Output(Bool())
  val dmaBEnableLeft = Output(Bool())
  val dmaBTimerSelect = Output(Bool())
  val dmaBResetFifo = Output(Bool())
  val dmaBVolumeHigh = Output(Bool())
  val fifoAWriteData = Output(UInt(32.W))
  val fifoAWriteEnable = Output(Bool())
  val fifoAByteEnable = Output(UInt(4.W))
  val fifoBWriteData = Output(UInt(32.W))
  val fifoBWriteEnable = Output(Bool())
  val fifoBByteEnable = Output(UInt(4.W))
}

final class SoundRegs extends Module {
  val io = IO(new SoundRegsIo)

  val regs = RegInit(
    VecInit(
      Seq(
        0.U(32.W), // 0x060 SOUND1CNT_L/H
        0.U(32.W), // 0x064 SOUND1CNT_X
        0.U(32.W), // 0x068 SOUND2CNT_L
        0.U(32.W), // 0x06c SOUND2CNT_H
        0.U(32.W), // 0x070 SOUND3CNT_L/H
        0.U(32.W), // 0x074 SOUND3CNT_X
        0.U(32.W), // 0x078 SOUND4CNT_L
        0.U(32.W), // 0x07c SOUND4CNT_H
        0.U(32.W), // 0x080 SOUNDCNT_L/H
        0.U(32.W), // 0x084 SOUNDCNT_X
        "h00000200".U(32.W), // 0x088 SOUNDBIAS
        0.U(32.W), // 0x08c reserved in the sound register gap
        0.U(32.W), // 0x090 WAVE_RAM
        0.U(32.W), // 0x094 WAVE_RAM2
        0.U(32.W), // 0x098 WAVE_RAM3
        0.U(32.W), // 0x09c WAVE_RAM4
        0.U(32.W), // 0x0a0 FIFO_A
        0.U(32.W) // 0x0a4 FIFO_B
      )
    )
  )

  val hit = io.req.enable && io.req.addr(27, 24) === "h4".U && io.req.addr(11, 0) >= "h060".U && io.req.addr(11, 0) < "h0a8".U
  val write = hit && !io.req.readNotWrite
  val slot = ((Cat(0.U(1.W), io.req.addr(7, 2)) - "h18".U)(4, 0))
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

  val writeMask = MuxLookup(slot, "hffffffff".U(32.W))(
      Seq(
        9.U -> "h00000080".U(32.W),
        11.U -> 0.U(32.W),
        16.U -> "hffffffff".U(32.W),
        17.U -> "hffffffff".U(32.W)
    )
  )

  when(write) {
    regs(slot) := (mergedWrite & writeMask) | (regs(slot) & ~writeMask)
  }

  val readMask = MuxLookup(slot, "hffffffff".U(32.W))(
    Seq(
      0.U -> "hffc0007f".U(32.W),
      1.U -> "h00004000".U(32.W),
      2.U -> "h0000ffc0".U(32.W),
      3.U -> "h00004000".U(32.W),
      4.U -> "he00000e0".U(32.W),
      5.U -> "h00004000".U(32.W),
      6.U -> "h0000ff00".U(32.W),
      7.U -> "h000040ff".U(32.W),
      8.U -> "h770fffff".U(32.W),
      9.U -> "h00000080".U(32.W),
      10.U -> "h0000c3ff".U(32.W),
      11.U -> 0.U(32.W),
      16.U -> 0.U(32.W),
      17.U -> 0.U(32.W)
    )
  )
  val readWord = regs(slot) & readMask

  io.resp.readData := WorkRamReadData.rotate(readWord, io.req.addr(1, 0), io.req.access)
  io.resp.done := hit
  io.resp.unread := io.req.enable && !hit
  io.soundCntHWritten := write && slot === 8.U && (io.req.byteEnable(2) || io.req.byteEnable(3))
  io.masterEnable := regs(9)(7)
  val liveSound1Cnt = Mux(write && slot === 0.U, mergedWrite, regs(0))
  val liveSound1CntX = Mux(write && slot === 1.U, mergedWrite, regs(1))
  io.ch1SweepShift := liveSound1Cnt(2, 0)
  io.ch1SweepDecrease := liveSound1Cnt(3)
  io.ch1SweepTime := liveSound1Cnt(6, 4)
  io.ch1SoundLength := liveSound1Cnt(21, 16)
  io.ch1WaveDuty := liveSound1Cnt(23, 22)
  io.ch1EnvelopeStepTime := liveSound1Cnt(26, 24)
  io.ch1EnvelopeIncrease := liveSound1Cnt(27)
  io.ch1InitialVolume := liveSound1Cnt(31, 28)
  io.ch1Frequency := liveSound1CntX(10, 0)
  io.ch1LengthEnable := liveSound1CntX(14)
  io.ch1Initial := liveSound1CntX(15)
  io.ch1SoundLengthWritten := write && slot === 0.U && io.req.byteEnable(2)
  io.ch1WaveDutyWritten := write && slot === 0.U && io.req.byteEnable(2)
  io.ch1InitialVolumeWritten := write && slot === 0.U && io.req.byteEnable(3)
  io.ch1FrequencyLowWritten := write && slot === 1.U && io.req.byteEnable(0)
  io.ch1FrequencyHighWritten := write && slot === 1.U && io.req.byteEnable(1)
  io.ch1InitialWritten := write && slot === 1.U && io.req.byteEnable(1)
  val liveSound2Cnt = Mux(write && slot === 2.U, mergedWrite, regs(2))
  val liveSound2CntH = Mux(write && slot === 3.U, mergedWrite, regs(3))
  io.ch2SoundLength := liveSound2Cnt(5, 0)
  io.ch2WaveDuty := liveSound2Cnt(7, 6)
  io.ch2EnvelopeStepTime := liveSound2Cnt(10, 8)
  io.ch2EnvelopeIncrease := liveSound2Cnt(11)
  io.ch2InitialVolume := liveSound2Cnt(15, 12)
  io.ch2Frequency := liveSound2CntH(10, 0)
  io.ch2LengthEnable := liveSound2CntH(14)
  io.ch2Initial := liveSound2CntH(15)
  io.ch2SoundLengthWritten := write && slot === 2.U && io.req.byteEnable(0)
  io.ch2WaveDutyWritten := write && slot === 2.U && io.req.byteEnable(0)
  io.ch2InitialVolumeWritten := write && slot === 2.U && io.req.byteEnable(1)
  io.ch2FrequencyLowWritten := write && slot === 3.U && io.req.byteEnable(0)
  io.ch2FrequencyHighWritten := write && slot === 3.U && io.req.byteEnable(1)
  io.ch2InitialWritten := write && slot === 3.U && io.req.byteEnable(1)
  val liveSound4Cnt = Mux(write && slot === 6.U, mergedWrite, regs(6))
  val liveSound4CntH = Mux(write && slot === 7.U, mergedWrite, regs(7))
  io.ch4SoundLength := liveSound4Cnt(5, 0)
  io.ch4EnvelopeStepTime := liveSound4Cnt(10, 8)
  io.ch4EnvelopeIncrease := liveSound4Cnt(11)
  io.ch4InitialVolume := liveSound4Cnt(15, 12)
  io.ch4DividingRatio := liveSound4CntH(2, 0)
  io.ch4CounterStepWidth := liveSound4CntH(3)
  io.ch4ShiftClockFrequency := liveSound4CntH(7, 4)
  io.ch4LengthEnable := liveSound4CntH(14)
  io.ch4Initial := liveSound4CntH(15)
  io.ch4SoundLengthWritten := write && slot === 6.U && io.req.byteEnable(0)
  io.ch4InitialVolumeWritten := write && slot === 6.U && io.req.byteEnable(1)
  io.ch4DividingRatioWritten := write && slot === 7.U && io.req.byteEnable(0)
  io.ch4InitialWritten := write && slot === 7.U && io.req.byteEnable(1)
  val liveSoundCnt = Mux(write && slot === 8.U, mergedWrite, regs(8))
  io.psgVolumeRight := liveSoundCnt(2, 0)
  io.psgVolumeLeft := liveSoundCnt(6, 4)
  io.psgCh1EnableRight := liveSoundCnt(8)
  io.psgCh1EnableLeft := liveSoundCnt(12)
  io.psgCh2EnableRight := liveSoundCnt(9)
  io.psgCh2EnableLeft := liveSoundCnt(13)
  io.psgCh4EnableRight := liveSoundCnt(11)
  io.psgCh4EnableLeft := liveSoundCnt(15)
  io.psgMixVolume := liveSoundCnt(17, 16)
  io.dmaAVolumeHigh := liveSoundCnt(18)
  io.dmaBVolumeHigh := liveSoundCnt(19)
  io.dmaAEnableRight := liveSoundCnt(24)
  io.dmaAEnableLeft := liveSoundCnt(25)
  io.dmaATimerSelect := liveSoundCnt(26)
  io.dmaAResetFifo := liveSoundCnt(27)
  io.dmaBEnableRight := liveSoundCnt(28)
  io.dmaBEnableLeft := liveSoundCnt(29)
  io.dmaBTimerSelect := liveSoundCnt(30)
  io.dmaBResetFifo := liveSoundCnt(31)
  io.fifoAWriteData := alignedWriteData
  io.fifoAWriteEnable := write && slot === 16.U
  io.fifoAByteEnable := io.req.byteEnable
  io.fifoBWriteData := alignedWriteData
  io.fifoBWriteEnable := write && slot === 17.U
  io.fifoBByteEnable := io.req.byteEnable
}

final class SoundRegsCheck extends Module {
  val io = IO(new SoundRegsIo)
  val regs = Module(new SoundRegs)
  regs.io <> io
}
