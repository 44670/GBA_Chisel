package gba

import chisel3._

final class GbaTopIo extends Bundle {
  val reset_n = Input(Bool())

  val keypad = Input(UInt(10.W))

  val cart_addr = Output(UInt(28.W))
  val cart_rd = Output(Bool())
  val cart_wr = Output(Bool())
  val cart_wr_data = Output(UInt(16.W))
  val cart_rd_data = Input(UInt(16.W))
  val cart_wait = Input(Bool())

  val pixel_out_x = Output(UInt(8.W))
  val pixel_out_y = Output(UInt(8.W))
  val pixel_out_data = Output(UInt(15.W))
  val pixel_out_we = Output(Bool())

  val audio_left = Output(UInt(16.W))
  val audio_right = Output(UInt(16.W))

  val trace_valid = Output(Bool())
  val trace_pc = Output(UInt(32.W))
  val trace_instr = Output(UInt(32.W))
}

final class GbaTop extends Module {
  val io = IO(new GbaTopIo)

  io.cart_addr := 0.U
  io.cart_rd := false.B
  io.cart_wr := false.B
  io.cart_wr_data := 0.U

  io.pixel_out_x := 0.U
  io.pixel_out_y := 0.U
  io.pixel_out_data := 0.U
  io.pixel_out_we := false.B

  io.audio_left := 0.U
  io.audio_right := 0.U

  io.trace_valid := false.B
  io.trace_pc := 0.U
  io.trace_instr := 0.U
}
