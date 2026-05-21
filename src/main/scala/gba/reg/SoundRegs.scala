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
}

final class SoundRegsCheck extends Module {
  val io = IO(new SoundRegsIo)
  val regs = Module(new SoundRegs)
  regs.io <> io
}
