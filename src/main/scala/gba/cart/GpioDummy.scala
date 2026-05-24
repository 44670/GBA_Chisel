package gba.cart

import chisel3._
import chisel3.util.Cat
import chisel3.util.Enum
import chisel3.util.is
import chisel3.util.log2Ceil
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

final class GpioPeripheral(rtcCyclesPerSecond: Int = 100000000) extends Module {
  require(rtcCyclesPerSecond > 0)

  val io = IO(new Bundle {
    val gbaOn = Input(Bool())
    val gpio = new GpioPeripheralBus
    val solarIn = Input(UInt(3.W))
    val analogX = Input(SInt(8.W))
    val rtc = new gba.RtcPort
    val rumble = Output(Bool())
  })

  val enableReg = RegInit(false.B)
  val selectedReg = RegInit(0.U(4.W))
  val clockSlowReg = RegInit(0.U(8.W))
  val rumbleReg = RegInit(false.B)
  val doneReg = RegInit(false.B)
  val dinReg = RegInit(0.U(4.W))
  val retvalReg = RegInit(0.U(4.W))
  val commandReg = RegInit(0.U(8.W))
  val dataLenReg = RegInit(0.U(3.W))
  val bitsReg = RegInit(0.U(6.W))
  val sIdle :: sCommand :: sData :: sReadData :: Nil = Enum(4)
  val stateReg = RegInit(sIdle)
  val dataRegs = RegInit(VecInit(Seq.fill(7)(0.U(8.W))))
  val ctlReg = RegInit("h40".U(8.W))
  val saveRtcReg = RegInit(false.B)
  val saveCtlReg = RegInit(false.B)
  val saveRtcCommitReg = RegInit(false.B)
  val saveCtlCommitReg = RegInit(false.B)
  val rtcTimestampReg = RegInit(0.U(32.W))
  val rtcTimestampNewReg = RegInit(false.B)
  val rtcSaveLoadedReg = RegInit(false.B)
  val rtcInUseReg = RegInit(false.B)
  val rtcSecondCounterReg = RegInit(0.U(log2Ceil(rtcCyclesPerSecond).max(1).W))
  val rtcDiffSecondsReg = RegInit(0.U(32.W))
  val rtcChangeReg = RegInit(false.B)
  val tmYearReg = RegInit("h09".U(8.W))
  val tmMonReg = RegInit("h12".U(5.W))
  val tmMdayReg = RegInit("h31".U(6.W))
  val tmWdayReg = RegInit("h6".U(3.W))
  val tmHourReg = RegInit("h23".U(6.W))
  val tmMinReg = RegInit("h59".U(7.W))
  val tmSecReg = RegInit("h45".U(7.W))
  val bufTmYearReg = RegInit("h09".U(8.W))
  val bufTmMonReg = RegInit("h12".U(5.W))
  val bufTmMdayReg = RegInit("h31".U(6.W))
  val bufTmWdayReg = RegInit("h6".U(3.W))
  val bufTmHourReg = RegInit("h23".U(6.W))
  val bufTmMinReg = RegInit("h59".U(7.W))
  val bufTmSecReg = RegInit("h45".U(7.W))

  val solarThresholdNext = MuxLookup(io.solarIn, "hfa".U(8.W))(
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
  val solarThresholdReg = RegInit("hfa".U(8.W))
  val analogPositiveHalf = Cat(0.U(9.W), io.analogX.asUInt(7, 1))
  val analogMagnitudeHalf = Cat(0.U(9.W), (-io.analogX).asUInt(7, 1))
  val gyroValueNext = Wire(UInt(16.W))
  when(io.analogX < -110.S) {
    gyroValueNext := "h0bc1".U
  }.elsewhen(io.analogX > 110.S) {
    gyroValueNext := "h0eff".U
  }.elsewhen(io.analogX > 5.S) {
    gyroValueNext := "h0d80".U(16.W) + analogPositiveHalf
  }.elsewhen(io.analogX < -5.S) {
    gyroValueNext := "h0d80".U(16.W) - analogMagnitudeHalf
  }.otherwise {
    gyroValueNext := "h0d80".U
  }
  val gyroValueReg = RegInit("h0d80".U(16.W))
  val solarHigh = selectedReg === 7.U && clockSlowReg >= solarThresholdReg
  val gyroHigh = selectedReg === "hb".U && gyroValueReg(clockSlowReg(3, 0))
  val gpioDataRead = Mux(
    enableReg,
    Mux(selectedReg(2), retvalReg, 0.U(4.W)) |
      Cat(Mux(solarHigh, 1.U, 0.U), Mux(gyroHigh, 1.U, 0.U), 0.U(2.W)),
    0.U(4.W)
  )
  val dataIndex = bitsReg(5, 3)
  val dataBitIndex = bitsReg(2, 0)
  val dataBitCheck = (Cat(dataLenReg, 0.U(3.W)) - 1.U)(5, 0)
  val commandNext = commandReg | Mux(io.gpio.dout(1), (1.U(8.W) << (7.U - bitsReg(2, 0)))(7, 0), 0.U(8.W))
  val shiftedDataByte = Cat(io.gpio.dout(1), dataRegs(dataIndex)(7, 1))
  val rtcDateTime = Wire(Vec(7, UInt(8.W)))
  rtcDateTime(0) := bufTmYearReg
  rtcDateTime(1) := Cat(0.U(3.W), bufTmMonReg)
  rtcDateTime(2) := Cat(0.U(2.W), bufTmMdayReg)
  rtcDateTime(3) := Cat(0.U(5.W), bufTmWdayReg)
  rtcDateTime(4) := Cat(0.U(2.W), bufTmHourReg)
  rtcDateTime(5) := Cat(0.U(1.W), bufTmMinReg)
  rtcDateTime(6) := Cat(0.U(1.W), bufTmSecReg)

  def loadDateTimeData(): Unit = {
    for (i <- 0 until 7) {
      dataRegs(i) := rtcDateTime(i)
    }
  }

  val rtcSecondTick = rtcSecondCounterReg === (rtcCyclesPerSecond - 1).U
  val rtcSaveLoadedRise = !rtcSaveLoadedReg && io.rtc.saveLoaded
  val rtcCatchUpTick = !rtcSecondTick && rtcDiffSecondsReg =/= 0.U && !rtcChangeReg
  val rtcAdvanceSecond = rtcSecondTick || rtcCatchUpTick
  val monthIs30Days = tmMonReg === "h04".U || tmMonReg === "h06".U || tmMonReg === "h09".U || tmMonReg === "h11".U
  val monthIs31Days =
    tmMonReg === "h01".U || tmMonReg === "h03".U || tmMonReg === "h05".U || tmMonReg === "h07".U ||
      tmMonReg === "h08".U || tmMonReg === "h10".U || tmMonReg === "h12".U
  val monthHasDayLimit = monthIs31Days || monthIs30Days || tmMonReg === "h02".U
  val monthMaxDay = Mux(tmMonReg === "h02".U, "h28".U(6.W), Mux(monthIs30Days, "h30".U(6.W), "h31".U(6.W)))

  def incWrap(value: UInt, width: Int): UInt = (value +& 1.U)(width - 1, 0)

  var normYear = tmYearReg
  var normMon = tmMonReg
  var normMday = tmMdayReg
  var normWday = tmWdayReg
  var normHour = tmHourReg
  var normMin = tmMinReg
  var normSec = tmSecReg
  var rtcChanged = false.B

  def markRtcChanged(cond: Bool): Unit = {
    rtcChanged = rtcChanged || cond
  }
  def setYear(cond: Bool, value: UInt): Unit = {
    normYear = Mux(cond, value, normYear)
    markRtcChanged(cond)
  }
  def setYearLow(cond: Bool, value: UInt): Unit = setYear(cond, Cat(normYear(7, 4), value(3, 0)))
  def setMon(cond: Bool, value: UInt): Unit = {
    normMon = Mux(cond, value, normMon)
    markRtcChanged(cond)
  }
  def setMonLow(cond: Bool, value: UInt): Unit = setMon(cond, Cat(normMon(4), value(3, 0)))
  def setMday(cond: Bool, value: UInt): Unit = {
    normMday = Mux(cond, value, normMday)
    markRtcChanged(cond)
  }
  def setMdayLow(cond: Bool, value: UInt): Unit = setMday(cond, Cat(normMday(5, 4), value(3, 0)))
  def setWday(cond: Bool, value: UInt): Unit = {
    normWday = Mux(cond, value, normWday)
    markRtcChanged(cond)
  }
  def setHour(cond: Bool, value: UInt): Unit = {
    normHour = Mux(cond, value, normHour)
    markRtcChanged(cond)
  }
  def setHourLow(cond: Bool, value: UInt): Unit = setHour(cond, Cat(normHour(5, 4), value(3, 0)))
  def setMin(cond: Bool, value: UInt): Unit = {
    normMin = Mux(cond, value, normMin)
    markRtcChanged(cond)
  }
  def setMinLow(cond: Bool, value: UInt): Unit = setMin(cond, Cat(normMin(6, 4), value(3, 0)))
  def setSec(cond: Bool, value: UInt): Unit = {
    normSec = Mux(cond, value, normSec)
    markRtcChanged(cond)
  }
  def setSecLow(cond: Bool, value: UInt): Unit = setSec(cond, Cat(normSec(6, 4), value(3, 0)))

  setYear(tmYearReg(7, 4) > 9.U, Cat(0.U(4.W), normYear(3, 0)))
  setYear(tmYearReg(3, 0) > 9.U, Cat(incWrap(tmYearReg(7, 4), 4), 0.U(4.W)))
  setMon(tmMonReg > "h12".U, "h01".U(5.W))
  setYearLow(tmMonReg > "h12".U, incWrap(tmYearReg(3, 0), 4))
  setMon(tmMonReg(3, 0) > 9.U, Cat(1.U(1.W), 0.U(4.W)))

  val dayOverMonth = monthHasDayLimit && tmMdayReg > monthMaxDay
  setMday(dayOverMonth, "h01".U(6.W))
  setMonLow(dayOverMonth, incWrap(tmMonReg(3, 0), 4))
  setMday(tmMdayReg(3, 0) > 9.U, Cat(incWrap(tmMdayReg(5, 4), 2), 0.U(4.W)))
  setWday(tmWdayReg > 6.U, 0.U(3.W))

  setHour(tmHourReg > "h23".U, 0.U(6.W))
  setWday(tmHourReg > "h23".U, incWrap(tmWdayReg, 3))
  setMdayLow(tmHourReg > "h23".U, incWrap(tmMdayReg(3, 0), 4))
  setHour(tmHourReg(3, 0) > 9.U, Cat(incWrap(tmHourReg(5, 4), 2), 0.U(4.W)))

  setMin(tmMinReg(6, 4) > 5.U, Cat(0.U(3.W), normMin(3, 0)))
  setHourLow(tmMinReg(6, 4) > 5.U, incWrap(tmHourReg(3, 0), 4))
  setMin(tmMinReg(3, 0) > 9.U, Cat(incWrap(tmMinReg(6, 4), 3), 0.U(4.W)))

  setSec(tmSecReg(6, 4) > 5.U, Cat(0.U(3.W), normSec(3, 0)))
  setMinLow(tmSecReg(6, 4) > 5.U, incWrap(tmMinReg(3, 0), 4))
  setSec(tmSecReg(3, 0) > 9.U, Cat(incWrap(tmSecReg(6, 4), 3), 0.U(4.W)))
  setSecLow(rtcAdvanceSecond, incWrap(tmSecReg(3, 0), 4))

  doneReg := false.B
  solarThresholdReg := solarThresholdNext
  gyroValueReg := gyroValueNext
  rtcTimestampNewReg := io.rtc.timestampNew
  rtcSaveLoadedReg := io.rtc.saveLoaded
  saveRtcCommitReg := false.B
  saveCtlCommitReg := false.B
  when(!rtcChangeReg) {
    bufTmYearReg := tmYearReg
    bufTmMonReg := tmMonReg
    bufTmMdayReg := tmMdayReg
    bufTmWdayReg := tmWdayReg
    bufTmHourReg := tmHourReg
    bufTmMinReg := tmMinReg
    bufTmSecReg := tmSecReg
  }
  rtcChangeReg := false.B
  when(saveCtlCommitReg) {
    ctlReg := dataRegs(0)
  }
  when(rtcSecondTick) {
    rtcSecondCounterReg := 0.U
  }.otherwise {
    rtcSecondCounterReg := rtcSecondCounterReg + 1.U
  }
  when(rtcSecondTick) {
    rtcTimestampReg := rtcTimestampReg + 1.U
  }.elsewhen(rtcCatchUpTick) {
    rtcDiffSecondsReg := rtcDiffSecondsReg - 1.U
  }
  when(io.rtc.timestampNew =/= rtcTimestampNewReg) {
    rtcTimestampReg := io.rtc.timestampIn
  }
  when(rtcSaveLoadedRise) {
    rtcInUseReg := true.B
    rtcDiffSecondsReg := Mux(rtcTimestampReg > io.rtc.timestampSaved, rtcTimestampReg - io.rtc.timestampSaved, 0.U)
    tmYearReg := io.rtc.savedTimeIn(41, 34)
    tmMonReg := io.rtc.savedTimeIn(33, 29)
    tmMdayReg := io.rtc.savedTimeIn(28, 23)
    tmWdayReg := io.rtc.savedTimeIn(22, 20)
    tmHourReg := io.rtc.savedTimeIn(19, 14)
    tmMinReg := io.rtc.savedTimeIn(13, 7)
    tmSecReg := io.rtc.savedTimeIn(6, 0)
  }.elsewhen(saveRtcCommitReg) {
    tmYearReg := dataRegs(0)
    tmMonReg := dataRegs(1)(4, 0)
    tmMdayReg := dataRegs(2)(5, 0)
    tmWdayReg := dataRegs(3)(2, 0)
    tmHourReg := dataRegs(4)(5, 0)
    tmMinReg := dataRegs(5)(6, 0)
    tmSecReg := dataRegs(6)(6, 0)
  }.otherwise {
    rtcChangeReg := rtcChanged
    tmYearReg := normYear
    tmMonReg := normMon
    tmMdayReg := normMday
    tmWdayReg := normWday
    tmHourReg := normHour
    tmMinReg := normMin
    tmSecReg := normSec
  }

  when(io.gbaOn && io.gpio.writeEna) {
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
        when(stateReg === sIdle && retvalReg === 1.U && io.gpio.dout === 5.U) {
          stateReg := sCommand
          bitsReg := 0.U
          commandReg := 0.U
          rtcInUseReg := true.B
        }.elsewhen(!retvalReg(0) && io.gpio.dout(0)) {
          retvalReg := io.gpio.dout
          switch(stateReg) {
            is(sCommand) {
              commandReg := commandNext
              bitsReg := bitsReg + 1.U
              when(bitsReg === 7.U) {
                bitsReg := 0.U
                stateReg := sIdle
                switch(commandNext) {
                  is("h60".U) {
                    stateReg := sIdle
                  }
                  is("h62".U) {
                    stateReg := sReadData
                    dataLenReg := 1.U
                    saveCtlReg := true.B
                  }
                  is("h63".U) {
                    stateReg := sData
                    dataLenReg := 1.U
                    dataRegs(0) := ctlReg
                  }
                  is("h64".U) {
                    stateReg := sReadData
                    dataLenReg := 7.U
                    saveRtcReg := true.B
                  }
                  is("h65".U) {
                    stateReg := sData
                    dataLenReg := 7.U
                    loadDateTimeData()
                  }
                  is("h67".U) {
                    stateReg := sData
                    dataLenReg := 3.U
                    dataRegs(0) := Cat(0.U(2.W), bufTmHourReg)
                    dataRegs(1) := Cat(0.U(1.W), bufTmMinReg)
                    dataRegs(2) := Cat(0.U(1.W), bufTmSecReg)
                  }
                  is("h66".U) {
                    stateReg := sIdle
                  }
                }
              }
            }
            is(sData) {
              when(!selectedReg(1) && selectedReg(2)) {
                retvalReg := Cat(io.gpio.dout(3, 2), dataRegs(dataIndex)(dataBitIndex), io.gpio.dout(0))
                bitsReg := bitsReg + 1.U
                when(bitsReg === dataBitCheck) {
                  bitsReg := 0.U
                  stateReg := sIdle
                }
              }
            }
            is(sReadData) {
              when(selectedReg(1)) {
                dataRegs(dataIndex) := shiftedDataByte
                bitsReg := bitsReg + 1.U
                when(bitsReg === dataBitCheck) {
                  bitsReg := 0.U
                  stateReg := sIdle
                  saveCtlCommitReg := saveCtlReg
                  saveRtcCommitReg := saveRtcReg
                  saveCtlReg := false.B
                  saveRtcReg := false.B
                }
              }
            }
          }
        }.otherwise {
          retvalReg := Mux(selectedReg === "hb".U, io.gpio.dout & selectedReg, io.gpio.dout)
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

  when(io.gbaOn && io.gpio.readEna) {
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
  io.rtc.timestampOut := rtcTimestampReg
  io.rtc.savedTimeOut := Cat(bufTmYearReg, bufTmMonReg, bufTmMdayReg, bufTmWdayReg, bufTmHourReg, bufTmMinReg, bufTmSecReg)
  io.rtc.inUse := rtcInUseReg
}

final class GpioPeripheralCheck extends Module {
  val io = IO(new Bundle {
    val gbaOn = Input(Bool())
    val gpio = new GpioPeripheralBus
    val solarIn = Input(UInt(3.W))
    val analogX = Input(SInt(8.W))
    val rtc = new gba.RtcPort
    val rumble = Output(Bool())
  })
  val peripheral = Module(new GpioPeripheral(rtcCyclesPerSecond = 512))
  peripheral.io <> io
}
