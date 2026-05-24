package gba.dma

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup
import chisel3.util.is
import chisel3.util.switch
import gba.common._
import gba.mem.WorkRamReadData
import gba.mem.WorkRamWriteData

final class DmaControllerIo extends Bundle {
  val cpuReq = Input(new ProcBusRequest)
  val cpuLastRead = Input(UInt(32.W))
  val cpuBusBusy = Input(Bool())
  val cpuNewCycles = Input(UInt(8.W))
  val cpuNewCyclesValid = Input(Bool())
  val cpuResp = Output(new ProcBusResponse)
  val soundDmaReq = Input(UInt(2.W))
  val displayHblank = Input(Bool())
  val displayVblank = Input(Bool())
  val videoDmaStart = Input(Bool())
  val videoDmaStop = Input(Bool())
  val busReq = Output(new ProcBusRequest)
  val busResp = Input(new ProcBusResponse)
  val active = Output(Bool())
  val busActive = Output(Bool())
  val soon = Output(Bool())
  val irqFlags = Output(UInt(16.W))
  val eepromCount = Output(UInt(17.W))
  val dmaNewCycles = Output(Bool())
  val dmaFirstCycles = Output(Bool())
  val dmaDwordCycles = Output(Bool())
  val dmaToRom = Output(Bool())
  val dmaInitCycles = Output(Bool())
  val dmaCyclesAddrUp = Output(UInt(4.W))
  val lastRead = Output(UInt(32.W))
  val debug = Output(UInt(32.W))
}

final class DmaController extends Module {
  val io = IO(new DmaControllerIo)

  val srcRegs = RegInit(VecInit(Seq.fill(4)(0.U(32.W))))
  val dstRegs = RegInit(VecInit(Seq.fill(4)(0.U(32.W))))
  val countRegs = RegInit(VecInit(Seq.fill(4)(0.U(16.W))))
  val controlRegs = RegInit(VecInit(Seq.fill(4)(0.U(16.W))))
  val startSrcRegs = RegInit(VecInit(Seq.fill(4)(0.U(28.W))))
  val startDstRegs = RegInit(VecInit(Seq.fill(4)(0.U(28.W))))
  val startCountRegs = RegInit(VecInit(Seq.fill(4)(0.U(16.W))))
  val startControlRegs = RegInit(VecInit(Seq.fill(4)(0.U(16.W))))

  val activeReg = RegInit(false.B)
  val readPhaseReg = RegInit(true.B)
  val requestIssuedReg = RegInit(false.B)
  val channelReg = RegInit(0.U(2.W))
  val dmaIdleReg = RegInit(true.B)
  val dmaSwitchReg = RegInit(0.U(2.W))
  val srcAddrReg = RegInit(0.U(28.W))
  val dstAddrReg = RegInit(0.U(28.W))
  val remainingReg = RegInit(0.U(17.W))
  val accessReg = RegInit(AccessSize.halfword)
  val readDataReg = RegInit(0.U(32.W))
  val lastDmaValueReg = RegInit(0.U(32.W))
  val srcStepReg = RegInit(0.S(4.W))
  val dstStepReg = RegInit(0.S(4.W))
  val firstCycleReg = RegInit(false.B)
  val interTransferWaitReg = RegInit(false.B)
  val pendingBlankRegs = RegInit(VecInit(Seq.fill(4)(false.B)))
  val pendingSoundReg = RegInit(0.U(2.W))
  val pendingVideoReg = RegInit(false.B)
  val eepromCountReg = RegInit(0.U(17.W))
  val waitArmedRegs = RegInit(VecInit(Seq.fill(4)(false.B)))
  val waitTicksRegs = RegInit(VecInit(Seq.fill(4)(0.U(2.W))))
  val startReadyRegs = RegInit(VecInit(Seq.fill(4)(false.B)))
  val pausedRegs = RegInit(VecInit(Seq.fill(4)(false.B)))
  val pausedSrcAddrRegs = RegInit(VecInit(Seq.fill(4)(0.U(28.W))))
  val pausedDstAddrRegs = RegInit(VecInit(Seq.fill(4)(0.U(28.W))))
  val pausedRemainingRegs = RegInit(VecInit(Seq.fill(4)(0.U(17.W))))
  val pausedAccessRegs = RegInit(VecInit(Seq.fill(4)(AccessSize.halfword)))
  val pausedSrcStepRegs = RegInit(VecInit(Seq.fill(4)(0.S(4.W))))
  val pausedDstStepRegs = RegInit(VecInit(Seq.fill(4)(0.S(4.W))))
  val pausedFirstCycleRegs = RegInit(VecInit(Seq.fill(4)(false.B)))
  val irqPulse = WireDefault(0.U(16.W))
  val dmaInitPulse = WireDefault(false.B)

  val hit = io.cpuReq.enable && io.cpuReq.addr(27, 24) === "h4".U &&
    io.cpuReq.addr(27, 0) < "h4000400".U(28.W)
  val offset = io.cpuReq.addr(11, 0)
  val dmaHit = hit && offset >= "h0b0".U && offset < "h0e0".U
  val dmaRelativeOffset = offset - "h0b0".U
  val dmaChannel = Mux(
    dmaRelativeOffset < 12.U,
    0.U(2.W),
    Mux(dmaRelativeOffset < 24.U, 1.U(2.W), Mux(dmaRelativeOffset < 36.U, 2.U(2.W), 3.U(2.W)))
  )
  val dmaRegOffset = dmaRelativeOffset - MuxLookup(dmaChannel, 36.U)(Seq(0.U -> 0.U, 1.U -> 12.U, 2.U -> 24.U, 3.U -> 36.U))
  val dmaCountControlHit = dmaHit && dmaRegOffset >= 8.U
  val dmaWriteOnlyRead = dmaHit && io.cpuReq.readNotWrite && dmaRegOffset < 8.U
  val dmaWrite = dmaHit && !io.cpuReq.readNotWrite && !io.cpuReq.reset
  val alignedWriteData = WorkRamWriteData.align(io.cpuReq.writeData, io.cpuReq.addr(1, 0), io.cpuReq.access)
  val writeBytes = Wire(Vec(4, UInt(8.W)))
  writeBytes(0) := alignedWriteData(7, 0)
  writeBytes(1) := alignedWriteData(15, 8)
  writeBytes(2) := alignedWriteData(23, 16)
  writeBytes(3) := alignedWriteData(31, 24)

  def merged16(oldValue: UInt, lowByte: UInt, highByte: UInt, lowEnable: Bool, highEnable: Bool): UInt = {
    Cat(Mux(highEnable, highByte, oldValue(15, 8)), Mux(lowEnable, lowByte, oldValue(7, 0)))
  }

  def merged32(oldValue: UInt): UInt = {
    Cat(
      Mux(io.cpuReq.byteEnable(3), writeBytes(3), oldValue(31, 24)),
      Mux(io.cpuReq.byteEnable(2), writeBytes(2), oldValue(23, 16)),
      Mux(io.cpuReq.byteEnable(1), writeBytes(1), oldValue(15, 8)),
      Mux(io.cpuReq.byteEnable(0), writeBytes(0), oldValue(7, 0))
    )
  }

  def stepFor(ctrl: UInt, isWord: Bool): SInt = {
    val amount = Mux(isWord, 4.S(4.W), 2.S(4.W))
    MuxLookup(ctrl, amount)(Seq(0.U -> amount, 1.U -> (-amount), 2.U -> 0.S(4.W), 3.U -> amount))
  }

  def sourceStepFor(ctrl: UInt, isWord: Bool, sourceAddr: UInt): SInt = {
    val amount = Mux(isWord, 4.S(4.W), 2.S(4.W))
    val sourceIsRom = sourceAddr >= "h8000000".U && sourceAddr < "he000000".U
    Mux(sourceIsRom, amount, stepFor(ctrl, isWord))
  }

  def maskedSourceAddr(channel: UInt, addr: UInt): UInt = {
    Mux(channel === 0.U, Cat(0.U(1.W), addr(26, 0)), addr)
  }

  def maskedDestAddr(channel: UInt, addr: UInt): UInt = {
    Mux(channel === 3.U, addr, Cat(0.U(1.W), addr(26, 0)))
  }

  def alignedTransferAddr(addr: UInt, access: UInt): UInt = {
    MuxLookup(access, addr)(
      Seq(
        AccessSize.halfword -> Cat(addr(27, 1), 0.U(1.W)),
        AccessSize.word -> Cat(addr(27, 2), 0.U(2.W))
      )
    )
  }

  def fullCountFor(channel: UInt, rawCount: UInt): UInt = {
    val count14 = rawCount(13, 0)
    Mux(
      channel === 3.U,
      Mux(rawCount === 0.U, "h10000".U(17.W), rawCount),
      Mux(count14 === 0.U, "h4000".U(17.W), count14)
    )
  }

  def startDmaFrom(channel: UInt, control: UInt, rawCount: UInt, rawSource: UInt, rawDest: UInt, initPulse: Bool = true.B): Unit = {
    val isWord = control(10)
    val startSource = maskedSourceAddr(channel, rawSource)
    val videoSpecialDestReload = channel === 3.U && control(13, 12) === 3.U && control(6, 5) === 3.U
    activeReg := true.B
    readPhaseReg := true.B
    requestIssuedReg := false.B
    interTransferWaitReg := false.B
    channelReg := channel
    srcAddrReg := startSource
    dstAddrReg := maskedDestAddr(channel, rawDest)
    remainingReg := fullCountFor(channel, rawCount)
    accessReg := Mux(isWord, AccessSize.word, AccessSize.halfword)
    srcStepReg := sourceStepFor(control(8, 7), isWord, startSource)
    dstStepReg := Mux(videoSpecialDestReload, 0.S, stepFor(control(6, 5), isWord))
    firstCycleReg := true.B
    dmaInitPulse := initPulse
    when(channel === 3.U) {
      eepromCountReg := fullCountFor(channel, rawCount)
    }
  }

  def startDma(channel: UInt, control: UInt, rawCount: UInt, initPulse: Bool = true.B): Unit = {
    startDmaFrom(channel, control, rawCount, startSrcRegs(channel), startDstRegs(channel), initPulse)
  }

  def resumeDma(channel: UInt): Unit = {
    activeReg := true.B
    readPhaseReg := true.B
    requestIssuedReg := false.B
    interTransferWaitReg := false.B
    channelReg := channel
    srcAddrReg := pausedSrcAddrRegs(channel)
    dstAddrReg := pausedDstAddrRegs(channel)
    remainingReg := pausedRemainingRegs(channel)
    accessReg := pausedAccessRegs(channel)
    srcStepReg := pausedSrcStepRegs(channel)
    dstStepReg := pausedDstStepRegs(channel)
    firstCycleReg := pausedFirstCycleRegs(channel)
    pausedRegs(channel) := false.B
  }

  when(dmaWrite) {
    switch(Mux(dmaRegOffset < 4.U, 0.U, Mux(dmaRegOffset < 8.U, 1.U, 2.U))) {
      is(0.U) {
        srcRegs(dmaChannel) := merged32(srcRegs(dmaChannel))
      }
      is(1.U) {
        dstRegs(dmaChannel) := merged32(dstRegs(dmaChannel))
      }
      is(2.U) {
        val nextCount = merged16(
          countRegs(dmaChannel),
          writeBytes(0),
          writeBytes(1),
          io.cpuReq.byteEnable(0),
          io.cpuReq.byteEnable(1)
        )
        when(!io.cpuReq.addr(1)) {
          countRegs(dmaChannel) := nextCount
        }
        when(io.cpuReq.addr(1) || io.cpuReq.byteEnable(2) || io.cpuReq.byteEnable(3)) {
          val nextControl = merged16(
            controlRegs(dmaChannel),
            writeBytes(2),
            writeBytes(3),
            io.cpuReq.byteEnable(2),
            io.cpuReq.byteEnable(3)
          )
          val enableRising = !controlRegs(dmaChannel)(15) && nextControl(15)
          val rawCount = Mux(io.cpuReq.addr(1), countRegs(dmaChannel), nextCount)
          controlRegs(dmaChannel) := nextControl
          when(enableRising) {
            startSrcRegs(dmaChannel) := srcRegs(dmaChannel)(27, 0)
            startDstRegs(dmaChannel) := dstRegs(dmaChannel)(27, 0)
            startCountRegs(dmaChannel) := rawCount
            startControlRegs(dmaChannel) := nextControl
          }
          when(!nextControl(15) && activeReg && dmaChannel === channelReg) {
            activeReg := false.B
            requestIssuedReg := false.B
            readPhaseReg := true.B
            interTransferWaitReg := false.B
          }
          when(!nextControl(15)) {
            pausedRegs(dmaChannel) := false.B
          }
        }
      }
    }
  }

  val hblankPrev = RegNext(io.displayHblank, false.B)
  val vblankPrev = RegNext(io.displayVblank, false.B)
  val hblankTrigger = io.displayHblank && !hblankPrev
  val vblankTrigger = io.displayVblank && !vblankPrev
  val channelEventBlocked = Wire(Vec(4, Bool()))
  for (i <- 0 until 4) {
    channelEventBlocked(i) := pausedRegs(i) ||
      (activeReg && channelReg === i.U) ||
      waitArmedRegs(i) ||
      startReadyRegs(i)
  }
  val channelCanLatchEvent = Wire(Vec(4, Bool()))
  for (i <- 0 until 4) {
    channelCanLatchEvent(i) := controlRegs(i)(15) && !channelEventBlocked(i)
  }
  val blankTrigger = Wire(Vec(4, Bool()))
  val startBlank = Wire(Vec(4, Bool()))
  for (i <- 0 until 4) {
    blankTrigger(i) := (startControlRegs(i)(13, 12) === 1.U && vblankTrigger) ||
      (startControlRegs(i)(13, 12) === 2.U && hblankTrigger)
    val acceptedBlankTrigger = blankTrigger(i) && channelCanLatchEvent(i)
    startBlank(i) := pendingBlankRegs(i) || acceptedBlankTrigger
    when(acceptedBlankTrigger) {
      pendingBlankRegs(i) := true.B
    }
    when(!controlRegs(i)(15)) {
      pendingBlankRegs(i) := false.B
    }
  }
  val soundEnabledMask =
    Cat(
      controlRegs(2)(15) && startControlRegs(2)(13, 12) === 3.U,
      controlRegs(1)(15) && startControlRegs(1)(13, 12) === 3.U
    )
  val soundCanLatchMask = Cat(channelCanLatchEvent(2), channelCanLatchEvent(1))
  val nextPendingSound = (pendingSoundReg | (io.soundDmaReq & soundCanLatchMask)) & soundEnabledMask
  pendingSoundReg := nextPendingSound
  val startSound = nextPendingSound
  val acceptedVideoTrigger = io.videoDmaStart && channelCanLatchEvent(3)
  when(acceptedVideoTrigger) {
    pendingVideoReg := true.B
  }
  when(!controlRegs(3)(15)) {
    pendingVideoReg := false.B
  }
  val startVideo = pendingVideoReg || acceptedVideoTrigger
  val channelStartRequest = Wire(Vec(4, Bool()))
  channelStartRequest(0) := controlRegs(0)(15) && (startControlRegs(0)(13, 12) === 0.U || startBlank(0))
  channelStartRequest(1) := controlRegs(1)(15) &&
    (startControlRegs(1)(13, 12) === 0.U || startBlank(1) || (startControlRegs(1)(13, 12) === 3.U && startSound(0)))
  channelStartRequest(2) := controlRegs(2)(15) &&
    (startControlRegs(2)(13, 12) === 0.U || startBlank(2) || (startControlRegs(2)(13, 12) === 3.U && startSound(1)))
  channelStartRequest(3) := controlRegs(3)(15) &&
    (startControlRegs(3)(13, 12) === 0.U || startBlank(3) || (startControlRegs(3)(13, 12) === 3.U && startVideo))
  val noLowerPending0 = !(channelStartRequest(1) || channelStartRequest(2) || channelStartRequest(3))
  val noLowerPending1 = !(channelStartRequest(2) || channelStartRequest(3))
  val noLowerPending2 = !channelStartRequest(3)

  for (i <- 0 until 4) {
    val startTrigger = channelStartRequest(i) && !channelEventBlocked(i)
    when(startTrigger) {
      waitArmedRegs(i) := true.B
      waitTicksRegs(i) := 3.U
      if (i == 3) {
        eepromCountReg := fullCountFor(3.U, startCountRegs(3))
      }
    }
    when(waitArmedRegs(i) && io.cpuNewCyclesValid) {
      when(io.cpuNewCycles >= waitTicksRegs(i)) {
        waitArmedRegs(i) := false.B
        waitTicksRegs(i) := 0.U
        startReadyRegs(i) := true.B
      }.otherwise {
        waitTicksRegs(i) := waitTicksRegs(i) - io.cpuNewCycles(1, 0)
      }
    }
    when(!controlRegs(i)(15)) {
      waitArmedRegs(i) := false.B
      waitTicksRegs(i) := 0.U
      startReadyRegs(i) := false.B
    }
  }

  when(io.videoDmaStop && controlRegs(3)(15) && startControlRegs(3)(13, 12) === 3.U) {
    controlRegs(3) := controlRegs(3) & "h7fff".U
    pendingVideoReg := false.B
    waitArmedRegs(3) := false.B
    waitTicksRegs(3) := 0.U
    startReadyRegs(3) := false.B
    pausedRegs(3) := false.B
    when(activeReg && channelReg === 3.U) {
      activeReg := false.B
      requestIssuedReg := false.B
      readPhaseReg := true.B
      interTransferWaitReg := false.B
    }
  }

  when(io.cpuReq.reset) {
    for (i <- 0 until 4) {
      srcRegs(i) := 0.U
      dstRegs(i) := 0.U
      countRegs(i) := 0.U
      controlRegs(i) := 0.U
    }
  }

  when(interTransferWaitReg) {
    interTransferWaitReg := false.B
  }

  val channelDmaOn = Wire(Vec(4, Bool()))
  for (i <- 0 until 4) {
    channelDmaOn(i) := pausedRegs(i) || (activeReg && channelReg === i.U) || startReadyRegs(i)
  }
  val noLowerPendingRuntime0 = !(channelDmaOn(1) || channelDmaOn(2) || channelDmaOn(3))
  val noLowerPendingRuntime1 = !(channelDmaOn(2) || channelDmaOn(3))
  val noLowerPendingRuntime2 = !channelDmaOn(3)
  val busRequestEnable = activeReg && !requestIssuedReg && !interTransferWaitReg
  val completedWriteResponse = activeReg && (requestIssuedReg || busRequestEnable) && io.busResp.done && !readPhaseReg
  val pendingSwitch = WireDefault(0.U(2.W))
  when(channelDmaOn(0)) {
    pendingSwitch := 0.U
  }.elsewhen(channelDmaOn(1)) {
    pendingSwitch := 1.U
  }.elsewhen(channelDmaOn(2)) {
    pendingSwitch := 2.U
  }.elsewhen(channelDmaOn(3)) {
    pendingSwitch := 3.U
  }
  val selectedChannelDmaOn = MuxLookup(dmaSwitchReg, channelDmaOn(3))(
    Seq(0.U -> channelDmaOn(0), 1.U -> channelDmaOn(1), 2.U -> channelDmaOn(2), 3.U -> channelDmaOn(3))
  )
  val selectedSwitch = Mux(dmaIdleReg, pendingSwitch, dmaSwitchReg)
  val selectedSwitchDmaOn = MuxLookup(selectedSwitch, channelDmaOn(3))(
    Seq(0.U -> channelDmaOn(0), 1.U -> channelDmaOn(1), 2.U -> channelDmaOn(2), 3.U -> channelDmaOn(3))
  )

  when(io.cpuReq.reset) {
    dmaIdleReg := true.B
    dmaSwitchReg := 0.U
  }.elsewhen(dmaIdleReg) {
    when(channelDmaOn.asUInt.orR) {
      dmaSwitchReg := pendingSwitch
      dmaIdleReg := false.B
    }
  }.elsewhen(completedWriteResponse || !selectedChannelDmaOn) {
    dmaIdleReg := true.B
  }

  val selectedAllow = selectedSwitchDmaOn && !io.cpuReq.enable && !io.cpuBusBusy
  when(selectedAllow && !activeReg) {
    switch(selectedSwitch) {
      is(0.U) {
        when(pausedRegs(0)) {
          resumeDma(0.U)
        }.elsewhen(controlRegs(0)(15) && startReadyRegs(0) && startControlRegs(0)(13, 12) === 0.U) {
          startReadyRegs(0) := false.B
          startDma(0.U, startControlRegs(0), startCountRegs(0), noLowerPendingRuntime0)
        }.elsewhen(controlRegs(0)(15) && startReadyRegs(0) && startBlank(0)) {
          startReadyRegs(0) := false.B
          pendingBlankRegs(0) := false.B
          startDma(0.U, startControlRegs(0), startCountRegs(0), noLowerPendingRuntime0)
        }
      }
      is(1.U) {
        when(pausedRegs(1)) {
          resumeDma(1.U)
        }.elsewhen(controlRegs(1)(15) && startReadyRegs(1) && startControlRegs(1)(13, 12) === 0.U) {
          startReadyRegs(1) := false.B
          startDma(1.U, startControlRegs(1), startCountRegs(1), noLowerPendingRuntime1)
        }.elsewhen(controlRegs(1)(15) && startReadyRegs(1) && startBlank(1)) {
          startReadyRegs(1) := false.B
          pendingBlankRegs(1) := false.B
          startDma(1.U, startControlRegs(1), startCountRegs(1), noLowerPendingRuntime1)
        }.elsewhen(controlRegs(1)(15) && startReadyRegs(1) && startControlRegs(1)(13, 12) === 3.U && startSound(0)) {
          startReadyRegs(1) := false.B
          pendingSoundReg := nextPendingSound & "b10".U
          activeReg := true.B
          readPhaseReg := true.B
          requestIssuedReg := false.B
          interTransferWaitReg := false.B
          channelReg := 1.U
          srcAddrReg := maskedSourceAddr(1.U, startSrcRegs(1))
          dstAddrReg := maskedDestAddr(1.U, startDstRegs(1))
          remainingReg := 4.U
          accessReg := AccessSize.word
          srcStepReg := sourceStepFor(startControlRegs(1)(8, 7), true.B, maskedSourceAddr(1.U, startSrcRegs(1)))
          dstStepReg := 0.S
          firstCycleReg := true.B
          dmaInitPulse := noLowerPendingRuntime1
        }
      }
      is(2.U) {
        when(pausedRegs(2)) {
          resumeDma(2.U)
        }.elsewhen(controlRegs(2)(15) && startReadyRegs(2) && startControlRegs(2)(13, 12) === 0.U) {
          startReadyRegs(2) := false.B
          startDma(2.U, startControlRegs(2), startCountRegs(2), noLowerPendingRuntime2)
        }.elsewhen(controlRegs(2)(15) && startReadyRegs(2) && startBlank(2)) {
          startReadyRegs(2) := false.B
          pendingBlankRegs(2) := false.B
          startDma(2.U, startControlRegs(2), startCountRegs(2), noLowerPendingRuntime2)
        }.elsewhen(controlRegs(2)(15) && startReadyRegs(2) && startControlRegs(2)(13, 12) === 3.U && startSound(1)) {
          startReadyRegs(2) := false.B
          pendingSoundReg := nextPendingSound & "b01".U
          activeReg := true.B
          readPhaseReg := true.B
          requestIssuedReg := false.B
          interTransferWaitReg := false.B
          channelReg := 2.U
          srcAddrReg := maskedSourceAddr(2.U, startSrcRegs(2))
          dstAddrReg := maskedDestAddr(2.U, startDstRegs(2))
          remainingReg := 4.U
          accessReg := AccessSize.word
          srcStepReg := sourceStepFor(startControlRegs(2)(8, 7), true.B, maskedSourceAddr(2.U, startSrcRegs(2)))
          dstStepReg := 0.S
          firstCycleReg := true.B
          dmaInitPulse := noLowerPendingRuntime2
        }
      }
      is(3.U) {
        when(pausedRegs(3)) {
          resumeDma(3.U)
        }.elsewhen(controlRegs(3)(15) && startReadyRegs(3) && startControlRegs(3)(13, 12) === 0.U) {
          startReadyRegs(3) := false.B
          startDma(3.U, startControlRegs(3), startCountRegs(3))
        }.elsewhen(controlRegs(3)(15) && startReadyRegs(3) && startBlank(3)) {
          startReadyRegs(3) := false.B
          pendingBlankRegs(3) := false.B
          startDma(3.U, startControlRegs(3), startCountRegs(3))
        }.elsewhen(controlRegs(3)(15) && startReadyRegs(3) && startControlRegs(3)(13, 12) === 3.U && startVideo) {
          startReadyRegs(3) := false.B
          pendingVideoReg := false.B
          startDma(3.U, startControlRegs(3), startCountRegs(3))
        }
      }
    }
  }

  when(busRequestEnable) {
    requestIssuedReg := true.B
    when(readPhaseReg) {
      firstCycleReg := false.B
    }
  }

  when(activeReg && (requestIssuedReg || busRequestEnable) && io.busResp.done) {
    requestIssuedReg := false.B
    when(readPhaseReg) {
      val validDmaRead = srcAddrReg >= "h2000000".U && !io.busResp.unread
      val lastReadValue = Mux(
        accessReg === AccessSize.halfword,
        Cat(io.busResp.readData(15, 0), io.busResp.readData(15, 0)),
        io.busResp.readData
      )
      readDataReg := Mux(validDmaRead, io.busResp.readData, lastDmaValueReg)
      when(validDmaRead) {
        lastDmaValueReg := lastReadValue
      }
      readPhaseReg := false.B
    }.otherwise {
      val nextRemaining = remainingReg - 1.U
      val nextSrcAddr = (srcAddrReg.asSInt + srcStepReg).asUInt
      val nextDstAddr = (dstAddrReg.asSInt + dstStepReg).asUInt
      val latchedControl = startControlRegs(channelReg)
      val soundSpecialActive = channelReg =/= 0.U && channelReg =/= 3.U && latchedControl(13, 12) === 3.U
      val repeatActive = latchedControl(9) && latchedControl(13, 12) =/= 0.U
      val destReload = latchedControl(6, 5) === 3.U && !soundSpecialActive
      remainingReg := nextRemaining
      srcAddrReg := nextSrcAddr
      dstAddrReg := nextDstAddr
      readPhaseReg := true.B
      when(nextRemaining === 0.U) {
        activeReg := false.B
        interTransferWaitReg := false.B
        when(controlRegs(channelReg)(14)) {
          irqPulse := 1.U(16.W) << (channelReg + 8.U)
        }
        when(repeatActive) {
          startSrcRegs(channelReg) := nextSrcAddr(27, 0)
          startCountRegs(channelReg) := countRegs(channelReg)
          when(!destReload) {
            startDstRegs(channelReg) := nextDstAddr(27, 0)
          }.otherwise {
            startDstRegs(channelReg) := dstRegs(channelReg)(27, 0)
          }
        }.otherwise {
          controlRegs(channelReg) := controlRegs(channelReg) & "h7fff".U
        }
      }.otherwise {
        activeReg := false.B
        readPhaseReg := true.B
        interTransferWaitReg := false.B
        pausedRegs(channelReg) := true.B
        pausedSrcAddrRegs(channelReg) := nextSrcAddr(27, 0)
        pausedDstAddrRegs(channelReg) := nextDstAddr(27, 0)
        pausedRemainingRegs(channelReg) := nextRemaining
        pausedAccessRegs(channelReg) := accessReg
        pausedSrcStepRegs(channelReg) := srcStepReg
        pausedDstStepRegs(channelReg) := dstStepReg
        pausedFirstCycleRegs(channelReg) := false.B
      }
    }
  }

  val rawBusAddr = Mux(readPhaseReg, srcAddrReg, dstAddrReg)
  val alignedBusAddr = alignedTransferAddr(rawBusAddr, accessReg)
  io.busReq.addr := alignedBusAddr
  io.busReq.writeData := readDataReg
  io.busReq.readNotWrite := readPhaseReg
  io.busReq.enable := busRequestEnable
  io.busReq.access := accessReg
  io.busReq.byteEnable := AccessSize.byteEnable(alignedBusAddr(1, 0), accessReg)
  io.busReq.reset := false.B
  val dmaReadCyclePulse = io.busReq.enable && readPhaseReg
  val dmaWriteCyclePulse = io.busReq.enable && !readPhaseReg
  val dmaCyclePulse = dmaReadCyclePulse || dmaWriteCyclePulse
  io.dmaNewCycles := dmaReadCyclePulse || dmaWriteCyclePulse
  io.dmaFirstCycles := dmaReadCyclePulse && firstCycleReg
  io.dmaDwordCycles := dmaCyclePulse && accessReg === AccessSize.word
  io.dmaToRom := dmaReadCyclePulse && srcAddrReg(27) === 0.U && dstAddrReg(27) === 1.U
  io.dmaInitCycles := dmaInitPulse
  io.dmaCyclesAddrUp := Mux(dmaCyclePulse, Mux(dmaWriteCyclePulse, dstAddrReg(27, 24), srcAddrReg(27, 24)), 0.U)
  io.lastRead := lastDmaValueReg
  val readableControlMask = Mux(dmaChannel === 3.U, "hffe0".U(16.W), "hf7e0".U(16.W))
  val cpuReadWord = Cat(controlRegs(dmaChannel) & readableControlMask, io.cpuLastRead(15, 0))
  io.cpuResp.readData := WorkRamReadData.rotate(cpuReadWord, io.cpuReq.addr(1, 0), io.cpuReq.access)
  io.cpuResp.done := dmaCountControlHit
  io.cpuResp.unread := dmaWriteOnlyRead
  io.active := channelDmaOn.asUInt.orR
  io.busActive := activeReg
  io.soon := waitArmedRegs.asUInt.orR
  io.irqFlags := irqPulse
  io.eepromCount := eepromCountReg
  val debugBits = Wire(Vec(32, Bool()))
  for (i <- 0 until 32) {
    debugBits(i) := false.B
  }
  debugBits(0) := dmaIdleReg
  debugBits(1) := dmaSwitchReg(0)
  debugBits(2) := dmaSwitchReg(1)
  for (i <- 0 until 4) {
    debugBits(3 + i) := channelDmaOn(i)
    debugBits(8 + i) := !dmaIdleReg && !io.cpuReq.enable && !io.cpuBusBusy && dmaSwitchReg === i.U
    debugBits(12 + i) := !pausedRegs(i) && !(activeReg && channelReg === i.U)
  }
  io.debug := debugBits.asUInt
}

final class DmaControllerCheck extends Module {
  val io = IO(new DmaControllerIo)
  val dma = Module(new DmaController)
  dma.io <> io
}
