package gba.cart

import chisel3._
import chisel3.util.is
import chisel3.util.MuxLookup
import chisel3.util.switch

final class GpioPeripheralBus extends Bundle {
  val readEna = Input(Bool())
  val done = Output(Bool())
  val din = Output(UInt(4.W))
  val dout = Input(UInt(4.W))
  val writeEna = Input(Bool())
  val addr = Input(UInt(2.W))
}

final class GpioDummy extends Module {
  val io = IO(new Bundle {
    val gpio = new GpioPeripheralBus
  })

  val output1 = RegInit(0.U(4.W))
  val output2 = RegInit("b0110".U(4.W))
  val output3 = RegInit(0.U(4.W))
  val doneReg = RegInit(false.B)
  val dinReg = RegInit(0.U(4.W))

  doneReg := false.B

  when(io.gpio.writeEna) {
    switch(io.gpio.addr) {
      is(0.U) { output1 := io.gpio.dout + 1.U }
      is(2.U) { output3 := ~io.gpio.dout }
    }
  }

  when(io.gpio.readEna) {
    doneReg := true.B
    dinReg := MuxLookup(io.gpio.addr, dinReg)(
      Seq(
        0.U -> output1,
        1.U -> output2,
        2.U -> output3
      )
    )
  }

  io.gpio.done := doneReg
  io.gpio.din := dinReg
}
