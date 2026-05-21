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
  val liveSoundCnt = Mux(write && slot === 8.U, mergedWrite, regs(8))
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
