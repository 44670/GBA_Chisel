package gba.reg

import chisel3._
import chisel3.util.Cat
import gba.common._
import gba.mem.WorkRamWriteData

object ProcRegAccess {
  val readwrite = 0
  val readonly = 1
  val writeonly = 2
  val writeDone = 3
}

final class ProcRegIo(width: Int) extends Bundle {
  val req = Input(new ProcBusRequest)
  val readValue = Input(UInt(width.W))
  val writeValue = Output(UInt(width.W))
  val written = Output(Bool())
  val byteEnableWritten = Output(UInt(4.W))
  val resp = Output(new ProcBusResponse)
}

final class ProcReg(
    address: Int,
    upper: Int,
    lower: Int,
    default: BigInt,
    access: Int
) extends Module {
  require(upper >= lower)
  require(lower >= 0 && upper < 32)

  private val width = upper - lower + 1
  val io = IO(new ProcRegIo(width))

  val writeValueReg = RegInit(default.U(width.W))
  val alignedWriteData = WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  val alignedAddress = Cat(io.req.addr(11, 2), 0.U(2.W))
  val inLowIo = io.req.addr(27, 0) < "h4000400".U(28.W)
  val hit = io.req.enable && io.req.addr(27, 24) === "h4".U && inLowIo && alignedAddress === address.U(12.W)
  val canWrite = access == ProcRegAccess.readwrite || access == ProcRegAccess.writeonly || access == ProcRegAccess.writeDone
  val canRead = access == ProcRegAccess.readwrite || access == ProcRegAccess.readonly
  val write = hit && !io.req.readNotWrite && canWrite.B
  val nextBits = Wire(Vec(width, Bool()))

  for (bit <- 0 until width) {
    val absoluteBit = lower + bit
    nextBits(bit) := writeValueReg(bit)
    when(io.req.byteEnable(absoluteBit / 8)) {
      nextBits(bit) := alignedWriteData(absoluteBit)
    }
  }

  io.written := false.B
  io.byteEnableWritten := 0.U
  when(io.req.reset) {
    writeValueReg := default.U
  }.elsewhen(write) {
    writeValueReg := nextBits.asUInt
    io.written := true.B
    io.byteEnableWritten := io.req.byteEnable
  }

  io.writeValue := writeValueReg
  io.resp.readData := Mux(canRead.B, io.readValue << lower, 0.U)
  io.resp.done := hit && (lower == 0).B && (access != ProcRegAccess.writeonly).B
  io.resp.unread := io.req.enable && !hit
}

final class ProcRegCheckIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val readonlyValue = Input(UInt(8.W))
  val lowResp = Output(new ProcBusResponse)
  val highWriteOnlyResp = Output(new ProcBusResponse)
  val readonlyResp = Output(new ProcBusResponse)
  val writeDoneResp = Output(new ProcBusResponse)
  val lowValue = Output(UInt(16.W))
  val highWriteOnlyValue = Output(UInt(8.W))
  val readonlyValueStored = Output(UInt(8.W))
  val writeDoneValue = Output(UInt(8.W))
  val lowWritten = Output(Bool())
  val highWriteOnlyWritten = Output(Bool())
  val readonlyWritten = Output(Bool())
  val writeDoneWritten = Output(Bool())
  val lowByteEnableWritten = Output(UInt(4.W))
  val highByteEnableWritten = Output(UInt(4.W))
  val readonlyByteEnableWritten = Output(UInt(4.W))
  val writeDoneByteEnableWritten = Output(UInt(4.W))
}

final class ProcRegCheck extends Module {
  val io = IO(new ProcRegCheckIo)

  val low = Module(new ProcReg(0x100, 15, 0, 0x1234, ProcRegAccess.readwrite))
  val highWriteOnly = Module(new ProcReg(0x104, 15, 8, 0x5a, ProcRegAccess.writeonly))
  val readonly = Module(new ProcReg(0x108, 7, 0, 0, ProcRegAccess.readonly))
  val writeDone = Module(new ProcReg(0x10c, 7, 0, 0, ProcRegAccess.writeDone))

  low.io.req := io.req
  low.io.readValue := low.io.writeValue
  highWriteOnly.io.req := io.req
  highWriteOnly.io.readValue := 0.U
  readonly.io.req := io.req
  readonly.io.readValue := io.readonlyValue
  writeDone.io.req := io.req
  writeDone.io.readValue := 0.U

  io.lowResp := low.io.resp
  io.highWriteOnlyResp := highWriteOnly.io.resp
  io.readonlyResp := readonly.io.resp
  io.writeDoneResp := writeDone.io.resp
  io.lowValue := low.io.writeValue
  io.highWriteOnlyValue := highWriteOnly.io.writeValue
  io.readonlyValueStored := readonly.io.writeValue
  io.writeDoneValue := writeDone.io.writeValue
  io.lowWritten := low.io.written
  io.highWriteOnlyWritten := highWriteOnly.io.written
  io.readonlyWritten := readonly.io.written
  io.writeDoneWritten := writeDone.io.written
  io.lowByteEnableWritten := low.io.byteEnableWritten
  io.highByteEnableWritten := highWriteOnly.io.byteEnableWritten
  io.readonlyByteEnableWritten := readonly.io.byteEnableWritten
  io.writeDoneByteEnableWritten := writeDone.io.byteEnableWritten
}
