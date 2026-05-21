package gba.cart

import chisel3._
import chisel3.util.Cat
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

final class GpioPeripheral extends Module {
  val io = IO(new Bundle {
    val gpio = new GpioPeripheralBus
    val solarIn = Input(UInt(3.W))
    val analogX = Input(SInt(8.W))
    val rumble = Output(Bool())
  })

  val enableReg = RegInit(false.B)
  val selectedReg = RegInit(0.U(4.W))
  val clockSlowReg = RegInit(0.U(8.W))
  val rumbleReg = RegInit(false.B)
  val doneReg = RegInit(false.B)
  val dinReg = RegInit(0.U(4.W))

  val solarThreshold = MuxLookup(io.solarIn, "hfa".U(8.W))(
    Seq(
      0.U -> "hfa".U,
      1.U -> "hf0".U,
      2.U -> "he9".U,
      3.U -> "hd5".U,
      4.U -> "hb4".U,
      5.U -> "ha7".U,
      6.U -> "h75".U,
      7.U -> "h44".U
    )
  )
  val solarHigh = selectedReg === 7.U && clockSlowReg >= solarThreshold
  val analogPositiveHalf = Cat(0.U(9.W), io.analogX.asUInt(7, 1))
  val analogMagnitudeHalf = Cat(0.U(9.W), (-io.analogX).asUInt(7, 1))
  val gyroValue = Wire(UInt(16.W))
  when(io.analogX < -110.S) {
    gyroValue := "h0bc1".U
  }.elsewhen(io.analogX > 110.S) {
    gyroValue := "h0eff".U
  }.elsewhen(io.analogX > 5.S) {
    gyroValue := "h0d80".U(16.W) + analogPositiveHalf
  }.elsewhen(io.analogX < -5.S) {
    gyroValue := "h0d80".U(16.W) - analogMagnitudeHalf
  }.otherwise {
    gyroValue := "h0d80".U
  }
  val gyroHigh = selectedReg === "hb".U && gyroValue(clockSlowReg(3, 0))
  val gpioDataRead = Mux(enableReg, Cat(Mux(solarHigh, 1.U, 0.U), Mux(gyroHigh, 1.U, 0.U), 0.U(2.W)), 0.U(4.W))

  doneReg := false.B

  when(io.gpio.writeEna) {
    switch(io.gpio.addr) {
      is(0.U) {
        when(selectedReg(3)) {
          rumbleReg := io.gpio.dout(3)
        }
        when(selectedReg === 7.U) {
          when(io.gpio.dout(1)) {
            clockSlowReg := 0.U
          }.elsewhen(io.gpio.dout(0)) {
            clockSlowReg := clockSlowReg + 1.U
          }
        }
        when(selectedReg === "hb".U) {
          when(io.gpio.dout(0)) {
            clockSlowReg := 15.U
          }.elsewhen(io.gpio.dout(1)) {
            clockSlowReg := clockSlowReg - 1.U
          }
        }
      }
      is(1.U) {
        selectedReg := io.gpio.dout
        when(!io.gpio.dout(3)) {
          rumbleReg := false.B
        }
      }
      is(2.U) {
        enableReg := io.gpio.dout(0)
      }
    }
  }

  when(io.gpio.readEna) {
    doneReg := true.B
    dinReg := MuxLookup(io.gpio.addr, 0.U(4.W))(
      Seq(
        0.U -> gpioDataRead,
        1.U -> selectedReg,
        2.U -> Cat(0.U(3.W), enableReg)
      )
    )
  }

  io.gpio.done := doneReg
  io.gpio.din := dinReg
  io.rumble := rumbleReg
}

final class GpioPeripheralCheck extends Module {
  val io = IO(new Bundle {
    val gpio = new GpioPeripheralBus
    val solarIn = Input(UInt(3.W))
    val analogX = Input(SInt(8.W))
    val rumble = Output(Bool())
  })
  val peripheral = Module(new GpioPeripheral)
  peripheral.io <> io
}
