package gba.common

import chisel3._
import chisel3.util.MuxLookup

object AccessSize {
  val byte: UInt = "b00".U(2.W)
  val halfword: UInt = "b01".U(2.W)
  val word: UInt = "b10".U(2.W)

  def bytes(access: UInt): UInt = MuxLookup(access, 4.U)(
    Seq(
      byte -> 1.U,
      halfword -> 2.U,
      word -> 4.U
    )
  )

  def byteEnable(addrLow: UInt, access: UInt): UInt = {
    val byteMask = "b0001".U(4.W) << addrLow(1, 0)
    val halfMask = Mux(addrLow(1), "b1100".U(4.W), "b0011".U(4.W))
    MuxLookup(access, "b1111".U(4.W))(
      Seq(
        byte -> byteMask,
        halfword -> halfMask,
        word -> "b1111".U
      )
    )
  }
}

object GbaAddress {
  val width = 28

  val biosBase: UInt = "h0000000".U(width.W)
  val ewramBase: UInt = "h0200000".U(width.W)
  val iwramBase: UInt = "h0300000".U(width.W)
  val ioBase: UInt = "h0400000".U(width.W)
  val paletteBase: UInt = "h0500000".U(width.W)
  val vramBase: UInt = "h0600000".U(width.W)
  val oamBase: UInt = "h0700000".U(width.W)
  val gamePak0Base: UInt = "h0800000".U(width.W)
  val gamePak1Base: UInt = "h0A00000".U(width.W)
  val gamePak2Base: UInt = "h0C00000".U(width.W)
  val sramBase: UInt = "h0E00000".U(width.W)
}

final class ProcBusRequest extends Bundle {
  val addr = UInt(28.W)
  val writeData = UInt(32.W)
  val readNotWrite = Bool()
  val enable = Bool()
  val access = UInt(2.W)
  val byteEnable = UInt(4.W)
  val reset = Bool()
}

final class ProcBusResponse extends Bundle {
  val readData = UInt(32.W)
  val done = Bool()
  val unread = Bool()
}

final class ProcBus extends Bundle {
  val req = new ProcBusRequest
  val resp = Flipped(new ProcBusResponse)
}

final class PixelOut extends Bundle {
  val x = UInt(8.W)
  val y = UInt(8.W)
  val addr = UInt(16.W)
  val data = UInt(18.W)
  val writeEnable = Bool()
}

final class AudioOut extends Bundle {
  val left = UInt(16.W)
  val right = UInt(16.W)
}

final class CpuTracePort extends Bundle {
  val valid = Output(Bool())
  val pc = Output(UInt(32.W))
  val instr = Output(UInt(32.W))
  val mixed = Output(UInt(32.W))
}

final class InterruptLines extends Bundle {
  val flags = UInt(16.W)
  val ime = Bool()
}
