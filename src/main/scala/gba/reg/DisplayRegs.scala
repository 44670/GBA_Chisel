package gba.reg

import chisel3._
import chisel3.util.Cat
import chisel3.util.Enum
import chisel3.util.MuxLookup
import chisel3.util.is
import chisel3.util.switch
import gba.common._
import gba.mem.WorkRamReadData
import gba.mem.WorkRamWriteData

object DisplayRegs {
  def resetValues: Seq[UInt] = Seq.tabulate(48) {
    case 0 => "h0080".U(16.W)
    case 16 | 19 | 24 | 27 => "h0100".U(16.W)
    case _ => 0.U(16.W)
  }

  def isDisplayOffset(offset: UInt): Bool = {
    val wordBase = Cat(offset(7, 2), 0.U(2.W))
    val halfBase = Cat(offset(7, 1), 0.U(1.W))
    wordBase <= "h048".U || wordBase === "h050".U ||
    halfBase === "h04c".U || halfBase === "h054".U
  }
}

final class DisplayState extends Bundle {
  val dispcnt = UInt(16.W)
  val dispstat = UInt(16.W)
  val vcount = UInt(8.W)
  val dot = UInt(11.W)
  val hblank = Bool()
  val vblank = Bool()
  val hblankTrigger = Bool()
  val lineTrigger = Bool()
  val vblankTrigger = Bool()
  val drawline = Bool()
  val refpointUpdate = Bool()
  val newlineInvsync = Bool()
  val pixelpos = UInt(9.W)
  val vramBlocked = Bool()
  val videoDmaStart = Bool()
  val videoDmaStop = Bool()
  val bg0cnt = UInt(16.W)
  val bg0hofs = UInt(9.W)
  val bg0vofs = UInt(9.W)
  val bg1cnt = UInt(16.W)
  val bg1hofs = UInt(9.W)
  val bg1vofs = UInt(9.W)
  val bg2cnt = UInt(16.W)
  val bg2hofs = UInt(9.W)
  val bg2vofs = UInt(9.W)
  val bg2pa = UInt(16.W)
  val bg2pb = UInt(16.W)
  val bg2pc = UInt(16.W)
  val bg2pd = UInt(16.W)
  val bg2x = UInt(28.W)
  val bg2y = UInt(28.W)
  val bg2MosaicX = UInt(28.W)
  val bg2MosaicY = UInt(28.W)
  val bg3cnt = UInt(16.W)
  val bg3hofs = UInt(9.W)
  val bg3vofs = UInt(9.W)
  val bg3pa = UInt(16.W)
  val bg3pb = UInt(16.W)
  val bg3pc = UInt(16.W)
  val bg3pd = UInt(16.W)
  val bg3x = UInt(28.W)
  val bg3y = UInt(28.W)
  val bg3MosaicX = UInt(28.W)
  val bg3MosaicY = UInt(28.W)
  val win0h = UInt(16.W)
  val win1h = UInt(16.W)
  val win0v = UInt(16.W)
  val win1v = UInt(16.W)
  val winin = UInt(16.W)
  val winout = UInt(16.W)
  val mosaic = UInt(16.W)
  val bldcnt = UInt(16.W)
  val bldalpha = UInt(16.W)
  val bldy = UInt(5.W)
}

final class DisplayRegsIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val resp = Output(new ProcBusResponse)
  val gbOn = Input(Bool())
  val lockspeed = Input(Bool())
  val vramBlockMode = Input(Bool())
  val newCycles = Input(UInt(8.W))
  val newCyclesValid = Input(Bool())
  val irqFlags = Output(UInt(16.W))
  val debug = Output(UInt(32.W))
  val state = Output(new DisplayState)
}

final class DisplayRegs extends Module {
  val io = IO(new DisplayRegsIo)

  val halfRegs = RegInit(VecInit(DisplayRegs.resetValues))
  val lineCounter = RegInit(0.U(8.W))
  val cycleCounter = RegInit(0.U(12.W))
  val vblankReg = RegInit(false.B)
  val hblankReg = RegInit(false.B)
  val vcounterReg = RegInit(false.B)
  val visible :: hblank :: vblank :: vblankHblank :: Nil = Enum(4)
  val gpuState = RegInit(visible)

  val vcountSetting = halfRegs(2)(15, 8)
  val hblankEnterReg = RegInit(false.B)
  val vblankEnterReg = RegInit(false.B)
  val vcounterEnterReg = RegInit(false.B)
  val videoDmaStartReg = RegInit(false.B)
  val videoDmaStopReg = RegInit(false.B)
  val lineTriggerReg = RegInit(false.B)
  val visibleHblankEnterReg = RegInit(false.B)
  val vblankTriggerReg = RegInit(false.B)
  val refpointUpdateReg = RegInit(false.B)
  val newlineInvsyncReg = RegInit(false.B)
  val drawLineReg = RegInit(false.B)
  val drawSoonReg = RegInit(false.B)
  val pixelPosReg = RegInit(0.U(9.W))
  val nextLineCounter = lineCounter + 1.U

  hblankEnterReg := false.B
  vblankEnterReg := false.B
  vcounterEnterReg := false.B
  videoDmaStartReg := false.B
  videoDmaStopReg := false.B
  lineTriggerReg := false.B
  visibleHblankEnterReg := false.B
  vblankTriggerReg := false.B
  refpointUpdateReg := false.B
  newlineInvsyncReg := false.B
  drawLineReg := false.B

  val incomingCycles = Mux(io.newCyclesValid, io.newCycles, 0.U(8.W))
  when(io.gbOn) {
    cycleCounter := (cycleCounter +& incomingCycles)(11, 0)

    switch(gpuState) {
      is(visible) {
        when(!io.lockspeed || cycleCounter >= 160.U) {
          when(io.lockspeed) {
            pixelPosReg := ((cycleCounter >> 1) - 80.U)(8, 0)
          }
          when(drawSoonReg) {
            drawLineReg := true.B
            drawSoonReg := false.B
          }
        }
        when(cycleCounter >= 1008.U) {
          pixelPosReg := 240.U
          cycleCounter := (cycleCounter - 1008.U +& incomingCycles)(11, 0)
          gpuState := hblank
          hblankReg := true.B
          hblankEnterReg := true.B
          visibleHblankEnterReg := true.B
          when(lineCounter >= 2.U) {
            videoDmaStartReg := true.B
          }
        }
      }

      is(hblank) {
        when(cycleCounter >= 224.U) {
          cycleCounter := (cycleCounter - 224.U +& incomingCycles)(11, 0)
          lineCounter := nextLineCounter
          val nextVcounter = nextLineCounter === vcountSetting
          vcounterReg := nextVcounter
          vcounterEnterReg := nextVcounter
          hblankReg := false.B
          when(nextLineCounter < 160.U) {
            gpuState := visible
            drawSoonReg := true.B
            pixelPosReg := 0.U
            lineTriggerReg := true.B
          }.otherwise {
            gpuState := vblank
            vblankReg := true.B
            vblankEnterReg := true.B
            vblankTriggerReg := true.B
            refpointUpdateReg := true.B
          }
        }
      }

      is(vblank) {
        when(cycleCounter >= 1008.U) {
          cycleCounter := (cycleCounter - 1008.U +& incomingCycles)(11, 0)
          gpuState := vblankHblank
          hblankReg := true.B
          hblankEnterReg := true.B
          newlineInvsyncReg := true.B
          when(lineCounter < 162.U) {
            videoDmaStartReg := true.B
          }
          when(lineCounter === 162.U) {
            videoDmaStopReg := true.B
          }
        }
      }

      is(vblankHblank) {
        when(cycleCounter >= 224.U) {
          cycleCounter := (cycleCounter - 224.U +& incomingCycles)(11, 0)
          lineCounter := nextLineCounter
          val nextVcounter = nextLineCounter === vcountSetting || (nextLineCounter === 228.U && vcountSetting === 0.U)
          vcounterReg := nextVcounter
          vcounterEnterReg := nextVcounter
          hblankReg := false.B
          lineTriggerReg := true.B
          when(nextLineCounter === 228.U) {
            lineCounter := 0.U
            gpuState := visible
            drawSoonReg := true.B
            pixelPosReg := 0.U
          }.otherwise {
            gpuState := vblank
            when(nextLineCounter === 227.U) {
              vblankReg := false.B
            }
          }
        }
      }
    }
  }

  val inLowIo = io.req.addr(27, 0) < "h4000400".U(28.W)
  val hit = io.req.enable && io.req.addr(27, 24) === "h4".U && inLowIo && io.req.addr(11, 8) === 0.U &&
    DisplayRegs.isDisplayOffset(io.req.addr(7, 0))
  val write = hit && !io.req.readNotWrite
  val regWrite = write && !io.req.reset
  val offset = io.req.addr(7, 0)
  val wordOffset = Cat(offset(7, 2), 0.U(2.W))
  val alignedWriteData = WorkRamWriteData.align(io.req.writeData, io.req.addr(1, 0), io.req.access)
  val writeBytes = Wire(Vec(4, UInt(8.W)))
  writeBytes(0) := alignedWriteData(7, 0)
  writeBytes(1) := alignedWriteData(15, 8)
  writeBytes(2) := alignedWriteData(23, 16)
  writeBytes(3) := alignedWriteData(31, 24)

  for (i <- 0 until 48) {
    val halfBase = i * 2
    val wordBase = halfBase & ~3
    val lane = halfBase & 3
    val canWrite = i != 3 && i != 43
    when(io.req.reset) {
      halfRegs(i) := DisplayRegs.resetValues(i)
    }.elsewhen(regWrite && wordOffset === wordBase.U && canWrite.B) {
      val oldValue = halfRegs(i)
      val lowByte = Mux(io.req.byteEnable(lane), writeBytes(lane), oldValue(7, 0))
      val highByte = Mux(io.req.byteEnable(lane + 1), writeBytes(lane + 1), oldValue(15, 8))
      val merged = Cat(highByte, lowByte)
      if (i == 2) {
        halfRegs(i) := Cat(merged(15, 8), 0.U(2.W), merged(5, 3), vcounterReg, hblankReg, vblankReg)
      } else if (i == 4 || i == 5) {
        halfRegs(i) := merged & "hdfff".U
      } else if (i == 21 || i == 23 || i == 29 || i == 31) {
        halfRegs(i) := merged & "h0fff".U
      } else if (i == 36 || i == 37) {
        halfRegs(i) := merged & "h3f3f".U
      } else if (i == 40) {
        halfRegs(i) := merged & "h3fff".U
      } else if (i == 41) {
        halfRegs(i) := merged & "h1f1f".U
      } else if (i == 42) {
        halfRegs(i) := merged & "h001f".U
      } else {
        halfRegs(i) := merged
      }
    }
  }

  val bg2RefXReg = Cat(halfRegs(21)(11, 0), halfRegs(20))
  val bg2RefYReg = Cat(halfRegs(23)(11, 0), halfRegs(22))
  val bg3RefXReg = Cat(halfRegs(29)(11, 0), halfRegs(28))
  val bg3RefYReg = Cat(halfRegs(31)(11, 0), halfRegs(30))
  val bg2ActiveX = RegInit(0.U(28.W))
  val bg2ActiveY = RegInit(0.U(28.W))
  val bg3ActiveX = RegInit(0.U(28.W))
  val bg3ActiveY = RegInit(0.U(28.W))
  val bg2MosaicX = RegInit(0.U(28.W))
  val bg2MosaicY = RegInit(0.U(28.W))
  val bg3MosaicX = RegInit(0.U(28.W))
  val bg3MosaicY = RegInit(0.U(28.W))
  val bgMosaicVCount = RegInit(0.U(4.W))
  val bg2XReload = RegInit(false.B)
  val bg2YReload = RegInit(false.B)
  val bg3XReload = RegInit(false.B)
  val bg3YReload = RegInit(false.B)

  def wroteHalf(index: Int): Bool = {
    val halfBase = index * 2
    val wordBaseConst = halfBase & ~3
    val lane = halfBase & 3
    regWrite && wordOffset === wordBaseConst.U && (io.req.byteEnable(lane) || io.req.byteEnable(lane + 1))
  }

  def addAffineRef(ref: UInt, delta: UInt): UInt =
    ((ref.asSInt + delta.asSInt).asUInt)(27, 0)

  val wroteBg2RefX = wroteHalf(20) || wroteHalf(21)
  val wroteBg2RefY = wroteHalf(22) || wroteHalf(23)
  val wroteBg3RefX = wroteHalf(28) || wroteHalf(29)
  val wroteBg3RefY = wroteHalf(30) || wroteHalf(31)
  val bgMode = halfRegs(0)(2, 0)
  val bg2Advances = bgMode =/= 0.U && halfRegs(0)(10)
  val bg3Advances = bgMode === 2.U && halfRegs(0)(11)
  val bg2NextX = Mux(bg2Advances, addAffineRef(bg2ActiveX, halfRegs(17)), bg2ActiveX)
  val bg2NextY = Mux(bg2Advances, addAffineRef(bg2ActiveY, halfRegs(19)), bg2ActiveY)
  val bg3NextX = Mux(bg3Advances, addAffineRef(bg3ActiveX, halfRegs(25)), bg3ActiveX)
  val bg3NextY = Mux(bg3Advances, addAffineRef(bg3ActiveY, halfRegs(27)), bg3ActiveY)

  when(wroteBg2RefX) { bg2XReload := true.B }
  when(wroteBg2RefY) { bg2YReload := true.B }
  when(wroteBg3RefX) { bg3XReload := true.B }
  when(wroteBg3RefY) { bg3YReload := true.B }

  when(refpointUpdateReg || (lineTriggerReg && bg2XReload)) {
    bg2ActiveX := bg2RefXReg
    bg2MosaicX := bg2RefXReg
    bg2XReload := false.B
  }.elsewhen(visibleHblankEnterReg && bg2Advances) {
    bg2ActiveX := bg2NextX
  }
  when(refpointUpdateReg || (lineTriggerReg && bg2YReload)) {
    bg2ActiveY := bg2RefYReg
    bg2MosaicY := bg2RefYReg
    bg2YReload := false.B
  }.elsewhen(visibleHblankEnterReg && bg2Advances) {
    bg2ActiveY := bg2NextY
  }
  when(refpointUpdateReg || (lineTriggerReg && bg3XReload)) {
    bg3ActiveX := bg3RefXReg
    bg3MosaicX := bg3RefXReg
    bg3XReload := false.B
  }.elsewhen(visibleHblankEnterReg && bg3Advances) {
    bg3ActiveX := bg3NextX
  }
  when(refpointUpdateReg || (lineTriggerReg && bg3YReload)) {
    bg3ActiveY := bg3RefYReg
    bg3MosaicY := bg3RefYReg
    bg3YReload := false.B
  }.elsewhen(visibleHblankEnterReg && bg3Advances) {
    bg3ActiveY := bg3NextY
  }

  when(refpointUpdateReg) {
    bgMosaicVCount := 0.U
  }.elsewhen(visibleHblankEnterReg) {
    when(bgMosaicVCount >= halfRegs(38)(7, 4)) {
      bgMosaicVCount := 0.U
      bg2MosaicX := bg2NextX
      bg2MosaicY := bg2NextY
      bg3MosaicX := bg3NextX
      bg3MosaicY := bg3NextY
    }.otherwise {
      bgMosaicVCount := bgMosaicVCount + 1.U
    }
  }

  val dispstat = Cat(vcountSetting, 0.U(2.W), halfRegs(2)(5, 3), vcounterReg, hblankReg, vblankReg)
  val lowIndex = wordOffset(6, 1)
  val highIndex = lowIndex + 1.U
  val storedWord = Cat(halfRegs(highIndex), halfRegs(lowIndex))
  val readWord = Mux(wordOffset === "h004".U, Cat(0.U(8.W), lineCounter, dispstat), storedWord)
  val addressedHalfIndex = Cat(offset(7, 1))
  val wordHighHalf = io.req.access === AccessSize.word && isWriteOnlyDisplayHalf(highIndex)
  val writeOnlyAccess = hit && (isWriteOnlyDisplayHalf(addressedHalfIndex) || wordHighHalf)

  io.resp.readData := WorkRamReadData.rotate(readWord, io.req.addr(1, 0), io.req.access)
  io.resp.done := hit && !writeOnlyAccess
  io.resp.unread := io.req.enable && (!hit || writeOnlyAccess)
  io.irqFlags := Cat(
    0.U(13.W),
    vcounterEnterReg && halfRegs(2)(5),
    hblankEnterReg && halfRegs(2)(4),
    vblankEnterReg && halfRegs(2)(3)
  )
  io.debug := Cat(0.U(8.W), lineCounter, dispstat)
  io.state.dispcnt := halfRegs(0)
  val stateDot = Mux(gpuState === hblank || gpuState === vblankHblank, (1008.U + cycleCounter)(10, 0), cycleCounter(10, 0))
  io.state.dispstat := dispstat
  io.state.vcount := lineCounter
  io.state.dot := stateDot
  io.state.hblank := hblankReg
  io.state.vblank := vblankReg
  io.state.hblankTrigger := visibleHblankEnterReg
  io.state.lineTrigger := lineTriggerReg
  io.state.vblankTrigger := vblankTriggerReg
  io.state.drawline := drawLineReg
  io.state.refpointUpdate := refpointUpdateReg
  io.state.newlineInvsync := newlineInvsyncReg
  io.state.pixelpos := pixelPosReg
  io.state.vramBlocked := !hblankReg && !vblankReg && io.vramBlockMode && stateDot < 980.U
  io.state.videoDmaStart := videoDmaStartReg
  io.state.videoDmaStop := videoDmaStopReg
  io.state.bg0cnt := halfRegs(4)
  io.state.bg0hofs := halfRegs(8)(8, 0)
  io.state.bg0vofs := halfRegs(9)(8, 0)
  io.state.bg1cnt := halfRegs(5)
  io.state.bg1hofs := halfRegs(10)(8, 0)
  io.state.bg1vofs := halfRegs(11)(8, 0)
  io.state.bg2cnt := halfRegs(6)
  io.state.bg2hofs := halfRegs(12)(8, 0)
  io.state.bg2vofs := halfRegs(13)(8, 0)
  io.state.bg2pa := halfRegs(16)
  io.state.bg2pb := halfRegs(17)
  io.state.bg2pc := halfRegs(18)
  io.state.bg2pd := halfRegs(19)
  io.state.bg2x := bg2ActiveX
  io.state.bg2y := bg2ActiveY
  io.state.bg2MosaicX := bg2MosaicX
  io.state.bg2MosaicY := bg2MosaicY
  io.state.bg3cnt := halfRegs(7)
  io.state.bg3hofs := halfRegs(14)(8, 0)
  io.state.bg3vofs := halfRegs(15)(8, 0)
  io.state.bg3pa := halfRegs(24)
  io.state.bg3pb := halfRegs(25)
  io.state.bg3pc := halfRegs(26)
  io.state.bg3pd := halfRegs(27)
  io.state.bg3x := bg3ActiveX
  io.state.bg3y := bg3ActiveY
  io.state.bg3MosaicX := bg3MosaicX
  io.state.bg3MosaicY := bg3MosaicY
  io.state.win0h := halfRegs(32)
  io.state.win1h := halfRegs(33)
  io.state.win0v := halfRegs(34)
  io.state.win1v := halfRegs(35)
  io.state.winin := halfRegs(36)
  io.state.winout := halfRegs(37)
  io.state.mosaic := halfRegs(38)
  io.state.bldcnt := halfRegs(40)
  io.state.bldalpha := halfRegs(41)
  io.state.bldy := halfRegs(42)(4, 0)

  private def isWriteOnlyDisplayHalf(index: UInt): Bool = {
    (index >= 8.U && index <= 35.U) || index === 38.U || index === 42.U
  }
}

final class DisplayRegsCheck extends Module {
  val io = IO(new DisplayRegsIo)
  val regs = Module(new DisplayRegs)
  regs.io <> io
}
