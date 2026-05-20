package gba

import chisel3._

final class RomReadPort extends Bundle {
  val readEna = Output(Bool())
  val readDone = Input(Bool())
  val readAddr = Output(UInt(25.W))
  val readData = Input(UInt(32.W))
  val secondDword = Input(UInt(32.W))
}

final class ExternalMemoryPort extends Bundle {
  val readData = Output(UInt(32.W))
  val writeData = Input(UInt(32.W))
  val addr = Output(UInt(26.W))
  val readNotWrite = Output(Bool())
  val enable = Output(Bool())
  val done = Input(Bool())
}

final class BiosWritePort extends Bundle {
  val addr = Input(UInt(12.W))
  val data = Input(UInt(32.W))
  val write = Input(Bool())
}

final class RtcPort extends Bundle {
  val timestampNew = Input(Bool())
  val timestampIn = Input(UInt(32.W))
  val timestampSaved = Input(UInt(32.W))
  val savedTimeIn = Input(UInt(42.W))
  val saveLoaded = Input(Bool())
  val timestampOut = Output(UInt(32.W))
  val savedTimeOut = Output(UInt(42.W))
  val inUse = Output(Bool())
}

final class DebugBusPort extends Bundle {
  val addr = Input(UInt(28.W))
  val readNotWrite = Input(Bool())
  val access = Input(UInt(2.W))
  val writeData = Input(UInt(32.W))
  val readData = Output(UInt(32.W))
  val written = Input(Bool())
}

final class CpuTracePort extends Bundle {
  val valid = Output(Bool())
  val pc = Output(UInt(32.W))
  val instr = Output(UInt(32.W))
  val mixed = Output(UInt(32.W))
}

final class GbaTopIo extends Bundle {
  val resetN = Input(Bool())
  val gbaOn = Input(Bool())

  val cartFlash1m = Input(Bool())
  val cartMaxAddr = Input(UInt(25.W))

  val rom = new RomReadPort
  val externalMem = new ExternalMemoryPort
  val biosWrite = new BiosWritePort

  val saveEeprom = Output(Bool())
  val saveSram = Output(Bool())
  val saveFlash = Output(Bool())

  val keypad = Input(UInt(10.W))
  val analogTiltX = Input(SInt(8.W))
  val analogTiltY = Input(SInt(8.W))
  val rumble = Output(Bool())

  val cartGpioEnable = Input(Bool())
  val solarIn = Input(UInt(3.W))
  val tiltEnable = Input(Bool())
  val rtc = new RtcPort

  val debugBus = new DebugBusPort

  val pixel_out_x = Output(UInt(8.W))
  val pixel_out_y = Output(UInt(8.W))
  val pixel_out_addr = Output(UInt(16.W))
  val pixel_out_data = Output(UInt(18.W))
  val pixel_out_we = Output(Bool())

  val audio_left = Output(UInt(16.W))
  val audio_right = Output(UInt(16.W))

  val debug_irq = Output(UInt(32.W))
  val debug_dma = Output(UInt(32.W))
  val debug_mem = Output(UInt(32.W))
  val trace = new CpuTracePort
}

final class GbaTop extends Module {
  val io = IO(new GbaTopIo)

  io.rom.readEna := false.B
  io.rom.readAddr := 0.U

  io.externalMem.readData := 0.U
  io.externalMem.addr := 0.U
  io.externalMem.readNotWrite := true.B
  io.externalMem.enable := false.B

  io.saveEeprom := false.B
  io.saveSram := false.B
  io.saveFlash := false.B

  io.rumble := false.B

  io.rtc.timestampOut := 0.U
  io.rtc.savedTimeOut := 0.U
  io.rtc.inUse := false.B

  io.debugBus.readData := 0.U

  io.pixel_out_x := 0.U
  io.pixel_out_y := 0.U
  io.pixel_out_addr := 0.U
  io.pixel_out_data := 0.U
  io.pixel_out_we := false.B

  io.audio_left := 0.U
  io.audio_right := 0.U

  io.debug_irq := 0.U
  io.debug_dma := 0.U
  io.debug_mem := 0.U
  io.trace.valid := false.B
  io.trace.pc := 0.U
  io.trace.instr := 0.U
  io.trace.mixed := 0.U
}
