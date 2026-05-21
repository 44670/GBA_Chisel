package gba.common

import chisel3._

final class ProcBusHoldIo extends Bundle {
  val in = Input(new ProcBusRequest)
  val out = Output(new ProcBusRequest)
  val respIn = Input(new ProcBusResponse)
  val respOut = Output(new ProcBusResponse)
  val clear = Input(Bool())
}

final class ProcBusHold extends Module {
  val io = IO(new ProcBusHoldIo)

  val busy = RegInit(false.B)
  val heldReq = RegInit(0.U.asTypeOf(new ProcBusRequest))

  val outReq = WireDefault(io.in)
  when(busy) {
    outReq := heldReq
    outReq.enable := true.B
  }

  io.out := outReq
  io.respOut := io.respIn

  when(io.clear || io.in.reset) {
    busy := false.B
  }.elsewhen(busy) {
    when(io.respIn.done) {
      busy := false.B
    }
  }.elsewhen(io.in.enable && !io.respIn.done) {
    heldReq := io.in
    busy := true.B
  }
}

final class ProcBusHoldCheck extends Module {
  val io = IO(new ProcBusHoldIo)
  val hold = Module(new ProcBusHold)
  hold.io <> io
}
