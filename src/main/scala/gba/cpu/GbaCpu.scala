package gba.cpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.Enum
import chisel3.util.Fill
import chisel3.util.MuxLookup
import chisel3.util.PopCount
import chisel3.util.PriorityEncoder
import chisel3.util.is
import chisel3.util.switch
import gba.common._

final class DmaCycleInputs extends Bundle {
  val newCycles = Input(Bool())
  val firstCycles = Input(Bool())
  val dwordCycles = Input(Bool())
  val toRom = Input(Bool())
  val initCycles = Input(Bool())
  val addrUp = Input(UInt(4.W))
}

final class CpuDebugInputs extends Bundle {
  val dispstat = Input(UInt(32.W))
  val fifoCount = Input(UInt(16.W))
  val timer0 = Input(UInt(32.W))
  val timer1 = Input(UInt(32.W))
  val timer2 = Input(UInt(32.W))
  val timer3 = Input(UInt(32.W))
}

final class GbaCpuIo extends Bundle {
  val gbaOn = Input(Bool())
  val coreReset = Input(Bool())

  val busReq = Output(new ProcBusRequest)
  val busResp = Input(new ProcBusResponse)

  val waitCntValue = Input(UInt(15.W))
  val waitCntUpdate = Input(Bool())
  val busLowBits = Output(UInt(2.W))

  val settle = Input(Bool())
  val dmaOn = Input(Bool())
  val doStep = Input(Bool())
  val done = Output(Bool())
  val busIdle = Output(Bool())
  val busBusy = Output(Bool())
  val pcInBios = Output(Bool())
  val lastRead = Output(UInt(32.W))
  val debugPc = Output(UInt(32.W))
  val debugRegs = Output(Vec(15, UInt(32.W)))
  val jump = Output(Bool())

  val newCycles = Output(UInt(8.W))
  val newCyclesValid = Output(Bool())
  val dmaCycles = new DmaCycleInputs

  val irqFlags = Input(UInt(16.W))
  val irqWake = Input(Bool())
  val irqPending = Input(Bool())
  val newHalt = Input(Bool())

  val debugIn = new CpuDebugInputs
  val trace = new CpuTracePort
}

final class GbaCpu extends Module {
  val io = IO(new GbaCpuIo)
  val negativeReg = RegInit(false.B)
  val zeroReg = RegInit(false.B)
  val carryReg = RegInit(false.B)
  val overflowReg = RegInit(false.B)
  val thumbReg = RegInit(false.B)
  val modeReg = RegInit(CpuMode.supervisor)
  val irqDisableReg = RegInit(true.B)
  val fiqDisableReg = RegInit(true.B)
  val haltReg = RegInit(false.B)
  val status = Wire(new CpuStatus)
  status.halt := haltReg
  status.zero := zeroReg
  status.carry := carryReg
  status.negative := negativeReg
  status.overflow := overflowReg
  status.thumb := thumbReg
  status.mode := modeReg
  status.irqDisable := irqDisableReg
  status.fiqDisable := fiqDisableReg

  val sIdle :: sFetch :: sPrefetchBus :: sMem :: sWriteback :: sBlock :: sBlockGap :: sLongMultiplyWriteback :: sSwapStore :: Nil = Enum(9)
  val state = RegInit(sIdle)
  val pc = RegInit(0.U(32.W))
  val memAddrReg = RegInit(0.U(28.W))
  val memWriteDataReg = RegInit(0.U(32.W))
  val memWriteReg = RegInit(false.B)
  val memLoadReg = RegInit(false.B)
  val memLoadSignedReg = RegInit(false.B)
  val memLoadRdReg = RegInit(0.U(4.W))
  val memAccessReg = RegInit(AccessSize.word)
  val memWritebackReg = RegInit(false.B)
  val memWritebackIndexReg = RegInit(0.U(4.W))
  val memWritebackDataReg = RegInit(0.U(32.W))
  val swapPendingReg = RegInit(false.B)
  val blockAddrReg = RegInit(0.U(28.W))
  val blockEndAddrReg = RegInit(0.U(32.W))
  val blockRegListReg = RegInit(0.U(16.W))
  val blockRegIndexReg = RegInit(0.U(4.W))
  val blockLoadReg = RegInit(false.B)
  val blockWritebackReg = RegInit(false.B)
  val blockBaseIndexReg = RegInit(0.U(4.W))
  val blockFirstAccessReg = RegInit(false.B)
  val blockRestoreStatusReg = RegInit(false.B)
  val blockRestoreStatusValueReg = RegInit(0.U(32.W))
  val blockUserBankReg = RegInit(false.B)
  val longMultiplyHighIndexReg = RegInit(0.U(4.W))
  val longMultiplyHighDataReg = RegInit(0.U(32.W))
  val thumbBlBaseReg = RegInit(0.U(32.W))
  val lastReadReg = RegInit(0.U(32.W))
  val traceValidReg = RegInit(false.B)
  val jumpReg = RegInit(false.B)
  val haltCycleReg = RegInit(false.B)
  val internalCycleValidReg = RegInit(false.B)
  val internalCycleReg = RegInit(0.U(8.W))
  val haltCountReg = RegInit(0.U(3.W))
  val settleReg = RegNext(io.settle, false.B)
  val tracePcReg = RegInit(0.U(32.W))
  val traceInstrReg = RegInit(0.U(32.W))
  val requestIssuedReg = RegInit(false.B)
  val waitCntUpdateReg = RegInit(false.B)
  val busPrefetchEnableReg = RegInit(false.B)
  val busPrefetchCntReg = RegInit(0.U(8.W))
  val fetchHoldValidReg = RegInit(false.B)
  val fetchHoldDataReg = RegInit(0.U(32.W))
  val fetchHoldPcReg = RegInit(0.U(32.W))
  val fetchHoldThumbReg = RegInit(false.B)
  val fetchHoldCyclesReg = RegInit(0.U(8.W))
  val fetchHoldCyclesExportedReg = RegInit(false.B)
  val fetchAheadValidReg = RegInit(false.B)
  val fetchAheadDataReg = RegInit(0.U(32.W))
  val fetchAheadPcReg = RegInit(0.U(32.W))
  val fetchAheadThumbReg = RegInit(false.B)
  val fetchAheadCyclesReg = RegInit(0.U(8.W))
  val fetchAheadCyclesExportedReg = RegInit(false.B)
  val heldFetchCycleValidReg = RegInit(false.B)
  val heldFetchCycleCountReg = RegInit(0.U(8.W))
  val prefetchBusTargetBlockReg = RegInit(false.B)
  val irqDelayReg = RegInit(0.U(3.W))
  val irqTriggerReg = RegInit(false.B)
  val memoryWait16Defaults = Seq(0, 0, 2, 0, 0, 0, 0, 0, 4, 4, 4, 4, 4, 4, 4, 0).map(_.U(8.W))
  val memoryWait32Defaults = Seq(0, 0, 5, 0, 0, 1, 1, 0, 7, 7, 9, 9, 13, 13, 4, 0).map(_.U(8.W))
  val memoryWaitSeq16Defaults = Seq(0, 0, 2, 0, 0, 0, 0, 0, 2, 2, 4, 4, 8, 8, 4, 0).map(_.U(8.W))
  val memoryWaitSeq32Defaults = Seq(0, 0, 5, 0, 0, 1, 1, 0, 5, 5, 9, 9, 17, 17, 4, 0).map(_.U(8.W))
  val memoryWait16Regs = RegInit(VecInit(memoryWait16Defaults))
  val memoryWait32Regs = RegInit(VecInit(memoryWait32Defaults))
  val memoryWaitSeq16Regs = RegInit(VecInit(memoryWaitSeq16Defaults))
  val memoryWaitSeq32Regs = RegInit(VecInit(memoryWaitSeq32Defaults))
  val bufferedFetchActive = state === sFetch && fetchHoldValidReg
  val activeThumb = Mux(bufferedFetchActive, fetchHoldThumbReg, thumbReg)
  val activePc = Mux(bufferedFetchActive, fetchHoldPcReg, pc)
  val fetchedInstruction = Mux(bufferedFetchActive, fetchHoldDataReg, io.busResp.readData)
  val fetchedThumbInstruction = fetchedInstruction(15, 0)
  val activeThumbInstruction = fetchedThumbInstruction
  val thumbFormat0 = activeThumb && activeThumbInstruction(15, 13) === "b000".U
  val thumbImmediate = activeThumb && activeThumbInstruction(15, 13) === "b001".U
  val thumbAlu = activeThumb && activeThumbInstruction(15, 10) === "b010000".U
  val thumbHighRegister = activeThumb && activeThumbInstruction(15, 10) === "b010001".U
  val thumbHighRegisterBx = thumbHighRegister && fetchedThumbInstruction(9, 8) === "b11".U
  val thumbHighRegisterData = thumbHighRegister && fetchedThumbInstruction(9, 8) =/= "b11".U
  val thumbHighRegisterHasHighOperand = fetchedThumbInstruction(7) || fetchedThumbInstruction(6)
  val thumbHighRegisterBxValid = thumbHighRegisterBx && !fetchedThumbInstruction(7)
  val thumbPcRelativeLoad = activeThumb && activeThumbInstruction(15, 11) === "b01001".U
  val thumbRegisterOffsetTransfer =
    activeThumb && activeThumbInstruction(15, 12) === "b0101".U && !activeThumbInstruction(9)
  val thumbRegisterOffsetSpecial =
    activeThumb && activeThumbInstruction(15, 12) === "b0101".U && activeThumbInstruction(9)
  val thumbLoadStoreImmediate = activeThumb && activeThumbInstruction(15, 13) === "b011".U
  val thumbHalfwordImmediateTransfer = activeThumb && activeThumbInstruction(15, 12) === "b1000".U
  val thumbSpRelativeTransfer = activeThumb && activeThumbInstruction(15, 12) === "b1001".U
  val thumbLoadAddress = activeThumb && activeThumbInstruction(15, 12) === "b1010".U
  val thumbAdjustSp = activeThumb && activeThumbInstruction(15, 8) === "b10110000".U
  val thumbStackTransfer =
    activeThumb && activeThumbInstruction(15, 12) === "b1011".U && activeThumbInstruction(10, 9) === "b10".U
  val thumbMultipleTransfer = activeThumb && activeThumbInstruction(15, 12) === "b1100".U
  val thumbFormat0Control = ThumbFormat0Decode.decode(activeThumbInstruction)
  val thumbImmediateControl = ThumbImmediateDecode.decode(activeThumbInstruction)
  val thumbAluControl = ThumbAluDecode.decode(activeThumbInstruction)
  val thumbMultiply = thumbAlu && thumbAluControl.isMultiply
  val thumbDataProcessing = thumbFormat0 || thumbImmediate || (thumbAlu && !thumbAluControl.isMultiply)
  val thumbExecuteInstruction = Mux(
    thumbFormat0,
    thumbFormat0Control.armInstruction,
    Mux(thumbImmediate, thumbImmediateControl.armInstruction, thumbAluControl.armInstruction)
  )
  val executeInstruction = Mux(thumbDataProcessing || thumbMultiply, thumbExecuteInstruction, fetchedInstruction)
  val thumbBranchControl = ThumbBranchDecode.decode(activeThumbInstruction)
  val thumbConditionalBranch =
    activeThumb && activeThumbInstruction(15, 12) === "b1101".U && activeThumbInstruction(11, 8) =/= "hF".U
  val thumbUnconditionalBranch =
    activeThumb && activeThumbInstruction(15, 13) === "b111".U && !activeThumbInstruction(12)
  val thumbBranch = thumbConditionalBranch || thumbUnconditionalBranch
  val thumbLongBranchWithLink =
    activeThumb && activeThumbInstruction(15, 12) === "b1111".U
  val thumbSoftwareInterrupt =
    activeThumb && activeThumbInstruction(15, 8) === "b11011111".U
  val thumbConditionPass = ArmCondition.shouldExecute(thumbBranchControl.condition, status)
  val thumbBranchResult = ArmBranch.execute(
    thumbBranchControl.armInstruction,
    activePc + 4.U,
    true.B,
    false.B,
    0.U,
    false.B
  )
  val armBranch = !activeThumb && executeInstruction(27, 25) === "b101".U
  val armBranchExchange = !activeThumb && executeInstruction(27, 4) === "b000100101111111111110001".U
  val armMrs =
    !activeThumb &&
      executeInstruction(27, 23) === "b00010".U &&
      executeInstruction(21, 20) === 0.U &&
      executeInstruction(19, 16) === "b1111".U &&
      executeInstruction(11, 0) === 0.U
  val armMsrRegister =
    !activeThumb &&
      executeInstruction(27, 23) === "b00010".U &&
      executeInstruction(21, 20) === "b10".U &&
      executeInstruction(15, 12) === "b1111".U &&
      executeInstruction(11, 4) === 0.U
  val armMsrImmediate =
    !activeThumb &&
      executeInstruction(27, 23) === "b00110".U &&
      executeInstruction(21, 20) === "b10".U &&
      executeInstruction(15, 12) === "b1111".U
  val armMsr = armMsrRegister || armMsrImmediate
  val armLongMultiply =
    !activeThumb && executeInstruction(27, 23) === "b00001".U && executeInstruction(7, 4) === "b1001".U
  val armSwap =
    !activeThumb &&
      executeInstruction(27, 23) === "b00010".U &&
      executeInstruction(21, 20) === 0.U &&
      executeInstruction(11, 4) === "h09".U
  val armMultiply =
    (!activeThumb || thumbMultiply) && executeInstruction(27, 22) === 0.U && executeInstruction(7, 4) === "b1001".U
  val armHalfwordTransfer =
    !activeThumb &&
      executeInstruction(27, 25) === 0.U &&
      executeInstruction(7) &&
      executeInstruction(4) &&
      executeInstruction(6, 5) =/= 0.U
  val armBlockTransfer = !activeThumb && executeInstruction(27, 25) === "b100".U
  val armSoftwareInterrupt = !activeThumb && executeInstruction(27, 24) === "b1111".U
  val armUndefined = !activeThumb && executeInstruction(27, 25) === "b011".U && executeInstruction(4)
  val armCoprocessorUndefined =
    !activeThumb && (executeInstruction(27, 25) === "b110".U || executeInstruction(27, 24) === "b1110".U)
  val armDataProcessing =
    !activeThumb && executeInstruction(27, 26) === "b00".U &&
      (executeInstruction(25) || executeInstruction(7, 4) =/= "b1001".U) &&
      !armMrs && !armMsr
  val dataProcessingRegisterShift =
    (armDataProcessing || thumbDataProcessing) && !executeInstruction(25) && executeInstruction(4)
  val armSingleDataTransfer = !activeThumb && executeInstruction(27, 26) === "b01".U
  val conditionPass = ArmCondition.shouldExecute(executeInstruction(31, 28), status)
  val branchResult = ArmBranch.execute(
    executeInstruction,
    activePc + 8.U,
    false.B,
    false.B,
    0.U,
    false.B
  )
  val regs = Module(new CpuRegisterFile)
  regs.io.mode := status.mode
  regs.io.cpsr := status.asCpsr
  regs.io.readIndexA := Mux(
    thumbHighRegister,
    Cat(fetchedThumbInstruction(7), fetchedThumbInstruction(2, 0)),
    Mux(
      thumbSpRelativeTransfer || thumbAdjustSp || thumbStackTransfer || thumbMultipleTransfer ||
        (thumbLoadAddress && fetchedThumbInstruction(11)),
      Mux(thumbMultipleTransfer, Cat(0.U(1.W), fetchedThumbInstruction(10, 8)), 13.U),
      Mux(
        armMultiply,
        executeInstruction(15, 12),
        Mux(
          thumbRegisterOffsetTransfer || thumbRegisterOffsetSpecial || thumbLoadStoreImmediate ||
            thumbHalfwordImmediateTransfer,
          Cat(0.U(1.W), fetchedThumbInstruction(5, 3)),
          executeInstruction(19, 16)
        )
      )
    )
  )
  regs.io.readIndexB := Mux(
    state === sBlock,
    blockRegIndexReg,
    Mux(
    thumbHighRegister,
    Cat(fetchedThumbInstruction(6), fetchedThumbInstruction(5, 3)),
    Mux(
      thumbSpRelativeTransfer,
      Cat(0.U(1.W), fetchedThumbInstruction(10, 8)),
      Mux(
        armHalfwordTransfer,
        executeInstruction(15, 12),
        Mux(
          thumbRegisterOffsetTransfer || thumbRegisterOffsetSpecial || thumbLoadStoreImmediate ||
            thumbHalfwordImmediateTransfer,
          Cat(0.U(1.W), fetchedThumbInstruction(2, 0)),
          Mux(armSingleDataTransfer, executeInstruction(15, 12), executeInstruction(3, 0))
        )
      )
    )
    )
  )
  regs.io.readIndexC := Mux(
    thumbRegisterOffsetTransfer || thumbRegisterOffsetSpecial,
    Cat(0.U(1.W), fetchedThumbInstruction(8, 6)),
    Mux(
      armMultiply || armLongMultiply,
      executeInstruction(11, 8),
      Mux(
        (armBlockTransfer && executeInstruction(22)) || ((armMrs || armMsr) && executeInstruction(22)),
        17.U,
        Mux(
          armHalfwordTransfer && !executeInstruction(22),
          executeInstruction(3, 0),
          Mux(
            thumbLongBranchWithLink && fetchedThumbInstruction(11),
            14.U,
            Mux(
              armDataProcessing && executeInstruction(20) && executeInstruction(15, 12) === 15.U,
              17.U,
              Mux(
                dataProcessingRegisterShift,
                executeInstruction(11, 8),
                Mux(armSingleDataTransfer && executeInstruction(25), executeInstruction(3, 0), 0.U)
              )
            )
          )
        )
      )
    )
  )
  regs.io.readIndexD := Mux(armLongMultiply, executeInstruction(15, 12), 0.U)
  regs.io.readUserBank := state === sBlock && blockUserBankReg
  regs.io.writeEnable := false.B
  regs.io.writeMode := status.mode
  regs.io.writeIndex := 0.U
  regs.io.writeData := 0.U
  regs.io.writeUserBank := false.B
  regs.io.spsrWriteEnable := false.B
  regs.io.spsrWriteMode := status.mode
  regs.io.spsrWriteData := 0.U

  val rnValue = Mux(executeInstruction(19, 16) === 15.U, activePc + Mux(activeThumb, 4.U, 8.U), regs.io.readDataA)
  val rmValue = Mux(executeInstruction(3, 0) === 15.U, activePc + Mux(activeThumb, 4.U, 8.U), regs.io.readDataB)
  val rsPcOffset = Mux(activeThumb, 4.U, Mux(dataProcessingRegisterShift, 12.U, 8.U))
  val rsValue = Mux(executeInstruction(11, 8) === 15.U, activePc + rsPcOffset, regs.io.readDataC)
  val rdStoreValue = Mux(executeInstruction(15, 12) === 15.U, activePc + 12.U, regs.io.readDataB)
  val branchExchangeResult = ArmBranch.execute(
    executeInstruction,
    activePc + 8.U,
    false.B,
    true.B,
    rmValue,
    true.B
  )
  val thumbBranchExchangeResult = ArmBranch.execute(
    0.U,
    activePc + 4.U,
    true.B,
    true.B,
    Mux(regs.io.readIndexB === 15.U, activePc + 4.U, regs.io.readDataB),
    true.B
  )
  val thumbHighReadA = Mux(regs.io.readIndexA === 15.U, activePc + 4.U, regs.io.readDataA)
  val thumbHighReadB = Mux(regs.io.readIndexB === 15.U, activePc + 4.U, regs.io.readDataB)
  val thumbHighAdd = ArmAlu.compute(ArmAluOp.add, thumbHighReadA, thumbHighReadB, carryReg, false.B)
  val thumbHighCmp = ArmAlu.compute(ArmAluOp.sub, thumbHighReadA, thumbHighReadB, carryReg, false.B)
  val thumbPcPlusFour = activePc + 4.U
  val thumbPcRelativeAddress =
    Cat(thumbPcPlusFour(31, 2), 0.U(2.W)) + Cat(0.U(22.W), fetchedThumbInstruction(7, 0), 0.U(2.W))
  val dataProcessingResult = ArmDataProcessingExecute.execute(
    executeInstruction,
    rnValue,
    rmValue,
    rsValue,
    carryReg
  )
  val multiplyProduct = (regs.io.readDataB * regs.io.readDataC)(31, 0)
  val multiplySum = multiplyProduct + regs.io.readDataA
  val multiplyResult = Mux(executeInstruction(21), multiplySum, multiplyProduct)(31, 0)
  val unsignedLongMultiplyProduct = regs.io.readDataB * regs.io.readDataC
  val signedLongMultiplyProduct = (regs.io.readDataB.asSInt * regs.io.readDataC.asSInt).asUInt
  val longMultiplyProduct = Mux(executeInstruction(22), signedLongMultiplyProduct, unsignedLongMultiplyProduct)
  val longMultiplyAccumulator = Cat(regs.io.readDataA, regs.io.readDataD)
  val longMultiplyResult = Mux(executeInstruction(21), longMultiplyProduct + longMultiplyAccumulator, longMultiplyProduct)
  val msrImmediate = ArmImmediate.expand(executeInstruction(11, 0)).value
  val msrSource = Mux(armMsrImmediate, msrImmediate, rmValue)
  val msrPrivileged = modeReg =/= CpuMode.user
  val msrFieldMask = executeInstruction(19, 16)
  val msrEffectiveCpsrMask = Cat(
    msrFieldMask(3),
    msrPrivileged && msrFieldMask(2),
    msrPrivileged && msrFieldMask(1),
    msrPrivileged && msrFieldMask(0)
  )
  val msrEffectiveSpsrMask = Mux(msrPrivileged, msrFieldMask, 0.U(4.W))

  def maskedPsrValue(oldValue: UInt, newValue: UInt, fieldMask: UInt): UInt = {
    Cat(
      Mux(fieldMask(3), newValue(31, 24), oldValue(31, 24)),
      Mux(fieldMask(2), newValue(23, 16), oldValue(23, 16)),
      Mux(fieldMask(1), newValue(15, 8), oldValue(15, 8)),
      Mux(fieldMask(0), newValue(7, 0), oldValue(7, 0))
    )
  }
  val msrCpsrNext = maskedPsrValue(status.asCpsr, msrSource, msrEffectiveCpsrMask)
  val msrSpsrNext = maskedPsrValue(regs.io.readDataC, msrSource, msrEffectiveSpsrMask)
  val armDataProcessingRestoreStatus =
    armDataProcessing && dataProcessingResult.updateFlags && dataProcessingResult.rd === 15.U

  def gamePakWaitState(select: UInt): UInt = MuxLookup(select, 4.U(8.W))(
    Seq(0.U -> 4.U, 1.U -> 3.U, 2.U -> 2.U, 3.U -> 8.U)
  )

  def memoryWait16(region: UInt): UInt = memoryWait16Regs(region)
  def memoryWaitSeq16(region: UInt): UInt = memoryWaitSeq16Regs(region)
  def memoryWait32(region: UInt): UInt = memoryWait32Regs(region)
  def memoryWaitSeq32(region: UInt): UInt = memoryWaitSeq32Regs(region)

  def prefetchReduced(waitCycles: UInt): UInt = {
    Mux(busPrefetchEnableReg, Mux(busPrefetchCntReg > waitCycles, 0.U(8.W), waitCycles - busPrefetchCntReg), waitCycles)
  }

  val codeCycleRegion = activePc(27, 24)
  val codeTicksAccess16 = prefetchReduced(memoryWait16(codeCycleRegion))
  val codeTicksAccess32 = prefetchReduced(memoryWait32(codeCycleRegion))
  val codeTicksAccessSeq16 = prefetchReduced(memoryWaitSeq16(codeCycleRegion))
  val codeTicksAccessSeq32 = prefetchReduced(memoryWaitSeq32(codeCycleRegion))
  val codeTicksAccess1632 = Mux(activeThumb, codeTicksAccess16, codeTicksAccess32)
  val codeTicksAccessSeq1632 = Mux(activeThumb, codeTicksAccessSeq16, codeTicksAccessSeq32)
  val codeBaseAccess16 = memoryWait16(codeCycleRegion)
  val codeBaseAccess32 = memoryWait32(codeCycleRegion)
  val codeBaseAccessSeq16 = memoryWaitSeq16(codeCycleRegion)
  val codeBaseAccessSeq32 = memoryWaitSeq32(codeCycleRegion)
  val codeBaseAccess1632 = Mux(activeThumb, codeBaseAccess16, codeBaseAccess32)
  val codeBaseAccessSeq1632 = Mux(activeThumb, codeBaseAccessSeq16, codeBaseAccessSeq32)
  val codePrefetchBusAdjust16 = Mux(
    codeBaseAccess16 > codeBaseAccessSeq16,
    codeBaseAccess16 - codeBaseAccessSeq16 - 1.U,
    0.U
  )

  val manualPrefetchAdd = WireDefault(false.B)
  val manualPrefetchSub = WireDefault(false.B)
  val manualPrefetchClear = WireDefault(false.B)
  val manualPrefetchAddCycles = WireDefault(0.U(8.W))
  val manualPrefetchSubCycles = WireDefault(0.U(8.W))
  val busRequestPrefetchAdd = WireDefault(false.B)
  val busRequestPrefetchClear = WireDefault(false.B)
  val busRequestPrefetchAddCycles = WireDefault(0.U(8.W))
  val busCompletePrefetchSub = WireDefault(false.B)
  val busCompletePrefetchSubCycles = WireDefault(0.U(8.W))
  def markPrefetchAdd(cycles: UInt): Unit = {
    manualPrefetchAdd := true.B
    manualPrefetchAddCycles := cycles
  }
  def markPrefetchSub(cycles: UInt): Unit = {
    manualPrefetchSub := true.B
    manualPrefetchSubCycles := cycles
  }

  val instructionCycleExtra = WireDefault(0.U(8.W))
  def markInstructionCycles(cycles: UInt): Unit = {
    instructionCycleExtra := cycles
    markPrefetchAdd(cycles)
  }
  val multiplyTimingOperand = regs.io.readDataC
  val multiplyOperandCycles = Mux(
    multiplyTimingOperand(31, 8) === 0.U || multiplyTimingOperand(31, 8) === "hffffff".U,
    1.U(8.W),
    Mux(
      multiplyTimingOperand(31, 16) === 0.U || multiplyTimingOperand(31, 16) === "hffff".U,
      2.U(8.W),
      Mux(
        multiplyTimingOperand(31, 24) === 0.U || multiplyTimingOperand(31, 24) === "hff".U,
        3.U(8.W),
        4.U(8.W)
      )
    )
  )
  val multiplyInternalCycles =
    multiplyOperandCycles + Mux(executeInstruction(21), 1.U(8.W), 0.U(8.W)) +
      Mux(armLongMultiply, 1.U(8.W), 0.U(8.W))

  val jumpRefillValid = WireDefault(false.B)
  val jumpRefillTarget = WireDefault(0.U(32.W))
  val jumpRefillThumb = WireDefault(false.B)
  val fetchFlushValid = WireDefault(false.B)
  def markJumpRefill(target: UInt, nextThumb: Bool): Unit = {
    jumpRefillValid := true.B
    jumpRefillTarget := target
    jumpRefillThumb := nextThumb
    manualPrefetchClear := true.B
  }
  def markFetchFlush(): Unit = {
    fetchFlushValid := true.B
    manualPrefetchClear := true.B
  }
  def beginExecuteBus(blockTransfer: Bool): Unit = {
    when(fetchAheadValidReg) {
      state := Mux(blockTransfer, sBlock, sMem)
    }.otherwise {
      state := sPrefetchBus
      prefetchBusTargetBlockReg := blockTransfer
    }
  }
  val jumpRefillRegion = jumpRefillTarget(27, 24)
  val jumpRefillCycles = Mux(
    jumpRefillThumb,
    3.U(8.W) + (memoryWaitSeq16(jumpRefillRegion) << 1) + memoryWait16(jumpRefillRegion),
    3.U(8.W) + (memoryWaitSeq32(jumpRefillRegion) << 1) + memoryWait32(jumpRefillRegion)
  )

  val prefetchBusState = state === sPrefetchBus
  val fetchAheadRequestState =
    state === sFetch && fetchHoldValidReg && !fetchAheadValidReg &&
      ((!haltReg && (!io.doStep || io.dmaOn || settleReg)) || (haltReg && io.dmaOn))
  val fetchRequestState = state === sFetch && (!fetchHoldValidReg || fetchAheadRequestState)
  val fetchBusRequestState = fetchRequestState || prefetchBusState
  val requestStateForCycles = fetchBusRequestState || state === sMem || state === sSwapStore || state === sBlock
  val haltDmaFetch = haltReg && io.dmaOn && fetchRequestState
  val busReqEnableForCycles =
    requestStateForCycles && !requestIssuedReg && (!haltReg || haltDmaFetch) && io.gbaOn && !io.coreReset
  val completedCpuBeat = requestStateForCycles && (busReqEnableForCycles || requestIssuedReg) && io.busResp.done && io.gbaOn && !io.coreReset
  val memoryStateForCycles = state === sMem || state === sSwapStore
  val cpuCycleAddress = Mux(state === sBlock, blockAddrReg, Mux(memoryStateForCycles, memAddrReg, pc(27, 0)))
  val cpuCycleAccess = Mux(
    state === sBlock,
    AccessSize.word,
    Mux(memoryStateForCycles, memAccessReg, Mux(thumbReg, AccessSize.halfword, AccessSize.word))
  )
  val cpuCycleUseSeq = fetchBusRequestState || (state === sBlock && !blockFirstAccessReg)
  val cpuCycleRegion = cpuCycleAddress(27, 24)
  val cpuCycleWait = Mux(
    cpuCycleAccess === AccessSize.word,
    Mux(
      fetchBusRequestState,
      codeTicksAccessSeq32,
      Mux(cpuCycleUseSeq, memoryWaitSeq32(cpuCycleRegion), memoryWait32(cpuCycleRegion))
    ),
    Mux(
      fetchBusRequestState,
      codeTicksAccessSeq16,
      Mux(cpuCycleUseSeq, memoryWaitSeq16(cpuCycleRegion), memoryWait16(cpuCycleRegion))
    )
  )
  val cpuCycleBase = Mux(
    memoryStateForCycles,
    Mux(memWriteReg, 2.U(8.W), 3.U(8.W)),
    Mux(state === sBlock && blockFirstAccessReg && blockLoadReg, 2.U(8.W), 1.U(8.W))
  )
  val cpuCycleBaseCount = (cpuCycleBase + cpuCycleWait)(7, 0)
  val cpuFetchBaseCount = Mux(bufferedFetchActive, fetchHoldCyclesReg, cpuCycleBaseCount)
  val completedCpuCycleCount =
    (Mux(state === sFetch, cpuFetchBaseCount, cpuCycleBaseCount) +
      instructionCycleExtra + Mux(jumpRefillValid, jumpRefillCycles, 0.U))(7, 0)
  val deferCompletedCycleBeatToInternal = state === sFetch && armLongMultiply && conditionPass
  val canStartFetchInstruction = state === sFetch && io.doStep && !io.dmaOn && !settleReg && !haltReg
  val freshFetchBeatForExport = state =/= sFetch || canStartFetchInstruction
  val completedCpuBeatForExport = completedCpuBeat && freshFetchBeatForExport && !deferCompletedCycleBeatToInternal
  val heldFetchBeatForExport = heldFetchCycleValidReg
  val dmaCycleRegion = io.dmaCycles.addrUp
  val dmaFirstCycles = Mux(
    io.dmaCycles.dwordCycles,
    Mux(io.dmaCycles.toRom, 3.U + memoryWait32(dmaCycleRegion), 1.U + memoryWait32(dmaCycleRegion)),
    Mux(io.dmaCycles.toRom, 3.U + memoryWait16(dmaCycleRegion), 1.U + memoryWait16(dmaCycleRegion))
  )
  val dmaSeqCycles = Mux(
    io.dmaCycles.dwordCycles,
    1.U + memoryWaitSeq32(dmaCycleRegion),
    1.U + memoryWaitSeq16(dmaCycleRegion)
  )
  val dmaCycleCount = Mux(io.dmaCycles.initCycles, 2.U, Mux(io.dmaCycles.firstCycles, dmaFirstCycles, dmaSeqCycles))
  val dmaCycleValid = io.dmaCycles.initCycles || io.dmaCycles.newCycles
  val exportedCycleCount = Mux(
    dmaCycleValid,
    dmaCycleCount,
    Mux(
      haltCycleReg,
      6.U,
      Mux(
        internalCycleValidReg,
        internalCycleReg,
        Mux(heldFetchBeatForExport, heldFetchCycleCountReg, Mux(completedCpuBeatForExport, completedCpuCycleCount, 0.U))
      )
    )
  )
  val exportedCycleValid =
    dmaCycleValid || haltCycleReg || internalCycleValidReg || heldFetchBeatForExport || completedCpuBeatForExport

  val memoryDataWait16 = memoryWait16(memAddrReg(27, 24))
  val memoryDataWait32 = memoryWait32(memAddrReg(27, 24))
  val memoryDataWait = Mux(memAccessReg === AccessSize.word, memoryDataWait32, memoryDataWait16)
  val memoryPrefetchAddRaw = Mux(
    swapPendingReg,
    3.U + memoryDataWait32 + memoryDataWait32 + codePrefetchBusAdjust16,
    Mux(memWriteReg, 2.U + memoryDataWait, 3.U + memoryDataWait) + codePrefetchBusAdjust16
  )
  val blockDataWait = Mux(blockFirstAccessReg, memoryWait32(blockAddrReg(27, 24)), memoryWaitSeq32(blockAddrReg(27, 24)))
  val blockPrefetchBase = Mux(
    blockLoadReg,
    Mux(blockFirstAccessReg, 3.U, 1.U),
    Mux(blockFirstAccessReg, 2.U, 1.U)
  )
  val blockPrefetchAddRaw = blockPrefetchBase + blockDataWait + codePrefetchBusAdjust16
  when(busReqEnableForCycles && state === sMem) {
    busRequestPrefetchAdd := true.B
    busRequestPrefetchClear := memAddrReg(27)
    busRequestPrefetchAddCycles := memoryPrefetchAddRaw(7, 0)
  }
  when(busReqEnableForCycles && state === sBlock) {
    busRequestPrefetchAdd := true.B
    busRequestPrefetchClear := blockAddrReg(27)
    busRequestPrefetchAddCycles := blockPrefetchAddRaw(7, 0)
  }
  when(state === sMem && io.busResp.done) {
    when(swapPendingReg || !memLoadReg || memLoadRdReg =/= 15.U) {
      busCompletePrefetchSub := true.B
      busCompletePrefetchSubCycles := codeBaseAccess1632
    }
  }
  when(state === sBlock && io.busResp.done) {
    val currentMask = (1.U(16.W) << blockRegIndexReg)(15, 0)
    val nextList = blockRegListReg & ~currentMask
    when(nextList === 0.U && (!blockLoadReg || blockRegIndexReg =/= 15.U)) {
      busCompletePrefetchSub := true.B
      busCompletePrefetchSubCycles := codeBaseAccess1632
    }
  }
  val busPrefetchAdd = manualPrefetchAdd || busRequestPrefetchAdd
  val busPrefetchSub = manualPrefetchSub || busCompletePrefetchSub
  val busPrefetchClear = manualPrefetchClear || busRequestPrefetchClear
  val prefetchAddCycles = Mux(manualPrefetchAdd, manualPrefetchAddCycles, busRequestPrefetchAddCycles)
  val prefetchSubCycles = Mux(manualPrefetchSub, manualPrefetchSubCycles, busCompletePrefetchSubCycles)

  traceValidReg := false.B
  jumpReg := false.B
  haltCycleReg := false.B
  internalCycleValidReg := false.B
  heldFetchCycleValidReg := false.B
  val instructionDone = WireDefault(false.B)
  when(io.coreReset || !io.gbaOn) {
    state := sIdle
    pc := 0.U
    memAddrReg := 0.U
    memWriteDataReg := 0.U
    memWriteReg := false.B
    memLoadReg := false.B
    memLoadSignedReg := false.B
    memLoadRdReg := 0.U
    memAccessReg := AccessSize.word
    memWritebackReg := false.B
    memWritebackIndexReg := 0.U
    memWritebackDataReg := 0.U
    swapPendingReg := false.B
    blockAddrReg := 0.U
    blockEndAddrReg := 0.U
    blockRegListReg := 0.U
    blockRegIndexReg := 0.U
    blockLoadReg := false.B
    blockWritebackReg := false.B
    blockBaseIndexReg := 0.U
    blockFirstAccessReg := false.B
    blockRestoreStatusReg := false.B
    blockRestoreStatusValueReg := 0.U
    blockUserBankReg := false.B
    longMultiplyHighIndexReg := 0.U
    longMultiplyHighDataReg := 0.U
    thumbBlBaseReg := 0.U
    lastReadReg := 0.U
    jumpReg := false.B
    internalCycleValidReg := false.B
    internalCycleReg := 0.U
    negativeReg := false.B
    zeroReg := false.B
    carryReg := false.B
    overflowReg := false.B
    thumbReg := false.B
    modeReg := CpuMode.supervisor
    irqDisableReg := true.B
    fiqDisableReg := true.B
    haltReg := false.B
    haltCycleReg := false.B
    haltCountReg := 0.U
    requestIssuedReg := false.B
    irqDelayReg := 0.U
    irqTriggerReg := false.B
    waitCntUpdateReg := false.B
    busPrefetchEnableReg := false.B
    busPrefetchCntReg := 0.U
    fetchHoldValidReg := false.B
    fetchHoldDataReg := 0.U
    fetchHoldPcReg := 0.U
    fetchHoldThumbReg := false.B
    fetchHoldCyclesReg := 0.U
    fetchHoldCyclesExportedReg := false.B
    fetchAheadValidReg := false.B
    fetchAheadDataReg := 0.U
    fetchAheadPcReg := 0.U
    fetchAheadThumbReg := false.B
    fetchAheadCyclesReg := 0.U
    fetchAheadCyclesExportedReg := false.B
    heldFetchCycleValidReg := false.B
    heldFetchCycleCountReg := 0.U
    prefetchBusTargetBlockReg := false.B
    for (i <- 0 until 16) {
      memoryWait16Regs(i) := memoryWait16Defaults(i)
      memoryWait32Regs(i) := memoryWait32Defaults(i)
      memoryWaitSeq16Regs(i) := memoryWaitSeq16Defaults(i)
      memoryWaitSeq32Regs(i) := memoryWaitSeq32Defaults(i)
    }
  }.otherwise {
    waitCntUpdateReg := io.waitCntUpdate
    when(io.waitCntUpdate) {
      busPrefetchEnableReg := io.waitCntValue(14)
      memoryWait16Regs(14) := gamePakWaitState(io.waitCntValue(1, 0))
      memoryWaitSeq16Regs(14) := gamePakWaitState(io.waitCntValue(1, 0))
      memoryWait16Regs(8) := gamePakWaitState(io.waitCntValue(3, 2))
      memoryWaitSeq16Regs(8) := Mux(io.waitCntValue(4), 1.U, 2.U)
      memoryWait16Regs(9) := gamePakWaitState(io.waitCntValue(3, 2))
      memoryWaitSeq16Regs(9) := Mux(io.waitCntValue(4), 1.U, 2.U)
      memoryWait16Regs(10) := gamePakWaitState(io.waitCntValue(6, 5))
      memoryWaitSeq16Regs(10) := Mux(io.waitCntValue(7), 1.U, 4.U)
      memoryWait16Regs(11) := gamePakWaitState(io.waitCntValue(6, 5))
      memoryWaitSeq16Regs(11) := Mux(io.waitCntValue(7), 1.U, 4.U)
      memoryWait16Regs(12) := gamePakWaitState(io.waitCntValue(9, 8))
      memoryWaitSeq16Regs(12) := Mux(io.waitCntValue(10), 1.U, 8.U)
      memoryWait16Regs(13) := gamePakWaitState(io.waitCntValue(9, 8))
      memoryWaitSeq16Regs(13) := Mux(io.waitCntValue(10), 1.U, 8.U)
    }
    when(waitCntUpdateReg) {
      for (i <- 8 to 14) {
        memoryWait32Regs(i) := memoryWait16Regs(i) + memoryWaitSeq16Regs(i) + 1.U
        memoryWaitSeq32Regs(i) := memoryWaitSeq16Regs(i) + memoryWaitSeq16Regs(i) + 1.U
      }
    }
    val busPrefetchMax = (memoryWaitSeq16(pc(27, 24)) << 3)(7, 0)
    val prefetchAddNext = Mux(
      busPrefetchCntReg +& prefetchAddCycles >= busPrefetchMax,
      busPrefetchMax,
      (busPrefetchCntReg + prefetchAddCycles)(7, 0)
    )
    val prefetchSubNext = Mux(
      busPrefetchCntReg <= prefetchSubCycles,
      0.U(8.W),
      busPrefetchCntReg - prefetchSubCycles
    )
    when(busPrefetchAdd && busPrefetchEnableReg) {
      busPrefetchCntReg := prefetchAddNext
    }
    when(busPrefetchSub) {
      busPrefetchCntReg := prefetchSubNext
    }
    when(busPrefetchClear || pc(27, 24) < 8.U) {
      busPrefetchCntReg := 0.U
    }
    when(io.newHalt) {
      haltReg := true.B
      haltCountReg := 0.U
      requestIssuedReg := false.B
    }
    when(haltReg && io.irqWake) {
      haltReg := false.B
      haltCountReg := 0.U
    }.elsewhen(haltReg && !io.dmaOn && !io.settle && io.doStep) {
      when(haltCountReg < 5.U) {
        haltCountReg := haltCountReg + 1.U
      }.otherwise {
        haltCountReg := 0.U
        haltCycleReg := true.B
      }
    }
    when(haltReg && io.dmaOn && state === sFetch && io.busResp.done && (!fetchHoldValidReg || fetchAheadRequestState)) {
      val haltFetchNextPc = pc + Mux(thumbReg, 2.U, 4.U)
      val haltThumbLastRead = Mux(
        haltFetchNextPc(27, 24) === 3.U,
        Mux(
          haltFetchNextPc(1),
          Cat(lastReadReg(31, 16), io.busResp.readData(15, 0)),
          Cat(io.busResp.readData(15, 0), lastReadReg(15, 0))
        ),
        Cat(io.busResp.readData(15, 0), io.busResp.readData(15, 0))
      )
      when(fetchHoldValidReg) {
        fetchAheadValidReg := true.B
        fetchAheadDataReg := io.busResp.readData
        fetchAheadPcReg := pc
        fetchAheadThumbReg := thumbReg
        fetchAheadCyclesReg := cpuCycleBaseCount
        fetchAheadCyclesExportedReg := false.B
      }.otherwise {
        fetchHoldValidReg := true.B
        fetchHoldDataReg := io.busResp.readData
        fetchHoldPcReg := pc
        fetchHoldThumbReg := thumbReg
        fetchHoldCyclesReg := cpuCycleBaseCount
        fetchHoldCyclesExportedReg := false.B
      }
      lastReadReg := Mux(thumbReg, haltThumbLastRead, io.busResp.readData)
      pc := haltFetchNextPc
    }
    when(requestStateForCycles && !requestIssuedReg && (!haltReg || haltDmaFetch) && !io.newHalt && io.gbaOn && !io.coreReset && !io.busResp.done) {
      requestIssuedReg := true.B
    }
    when(io.busResp.done || !requestStateForCycles) {
      requestIssuedReg := false.B
    }
    val irqUnmasked = io.irqPending && !irqDisableReg
    when(!irqUnmasked) {
      irqDelayReg := 0.U
      irqTriggerReg := false.B
    }.elsewhen(!irqTriggerReg && irqDelayReg === 0.U && state =/= sIdle) {
      irqDelayReg := 4.U
    }.elsewhen(irqDelayReg =/= 0.U && exportedCycleValid) {
      when(exportedCycleCount >= irqDelayReg) {
        irqDelayReg := 0.U
        irqTriggerReg := true.B
      }.otherwise {
        irqDelayReg := irqDelayReg - exportedCycleCount
      }
    }
    when(!haltReg && !io.newHalt) {
      switch(state) {
        is(sIdle) {
          state := sFetch
        }
        is(sFetch) {
        when(fetchHoldValidReg || io.busResp.done) {
          val canStartInstruction = io.doStep && !io.dmaOn && !io.settle
          val cpsrBeforeInstruction = status.asCpsr
          val fetchNextPc = pc + Mux(thumbReg, 2.U, 4.U)
          val thumbLastRead = Mux(
            fetchNextPc(27, 24) === 3.U,
            Mux(
              fetchNextPc(1),
              Cat(lastReadReg(31, 16), io.busResp.readData(15, 0)),
              Cat(io.busResp.readData(15, 0), lastReadReg(15, 0))
            ),
            Cat(io.busResp.readData(15, 0), io.busResp.readData(15, 0))
          )
          val fetchAheadResponse =
            fetchHoldValidReg && !fetchAheadValidReg && io.busResp.done &&
              (requestIssuedReg || fetchAheadRequestState)
          when(fetchAheadResponse) {
            fetchAheadValidReg := true.B
            fetchAheadDataReg := io.busResp.readData
            fetchAheadPcReg := pc
            fetchAheadThumbReg := thumbReg
            fetchAheadCyclesReg := cpuCycleBaseCount
            fetchAheadCyclesExportedReg := false.B
            lastReadReg := Mux(thumbReg, thumbLastRead, io.busResp.readData)
            pc := fetchNextPc
          }
          when(!canStartInstruction && io.busResp.done && !fetchHoldValidReg) {
            fetchHoldValidReg := true.B
            fetchHoldDataReg := io.busResp.readData
            fetchHoldPcReg := pc
            fetchHoldThumbReg := thumbReg
            fetchHoldCyclesReg := cpuCycleBaseCount
            fetchHoldCyclesExportedReg := false.B
            lastReadReg := Mux(thumbReg, thumbLastRead, io.busResp.readData)
            pc := fetchNextPc
          }
          when(canStartInstruction) {
          val takeIrq = irqTriggerReg && !irqDisableReg
          val thumbStartsBusInstruction =
            thumbPcRelativeLoad || thumbRegisterOffsetTransfer || thumbRegisterOffsetSpecial ||
              thumbLoadStoreImmediate || thumbHalfwordImmediateTransfer || thumbSpRelativeTransfer ||
              thumbStackTransfer || thumbMultipleTransfer
          val armStartsBusInstruction =
            conditionPass && (armLongMultiply || armSwap || armHalfwordTransfer || armBlockTransfer || armSingleDataTransfer)
          when(!Mux(activeThumb, thumbStartsBusInstruction, armStartsBusInstruction)) {
            instructionDone := true.B
          }
          when(takeIrq) {
            regs.io.writeEnable := true.B
            regs.io.writeMode := CpuMode.irq
            regs.io.writeIndex := 14.U
            regs.io.writeData := activePc + 4.U
            regs.io.spsrWriteEnable := true.B
            regs.io.spsrWriteMode := CpuMode.irq
            regs.io.spsrWriteData := cpsrBeforeInstruction
            modeReg := CpuMode.irq
            thumbReg := false.B
            irqDisableReg := true.B
            irqDelayReg := 0.U
            irqTriggerReg := false.B
            jumpReg := true.B
            markJumpRefill("h18".U, false.B)
            pc := "h18".U
          }.otherwise {
            val fetchAddsPrefetchInternally =
              (activeThumb && (thumbMultiply || (thumbDataProcessing && dataProcessingRegisterShift))) ||
                (!activeThumb && conditionPass &&
                  (armMultiply || armLongMultiply || (armDataProcessing && dataProcessingRegisterShift)))
            when(!fetchAddsPrefetchInternally) {
              markPrefetchSub(Mux(activeThumb, codeBaseAccessSeq16, codeBaseAccessSeq32))
            }
            when(!fetchHoldValidReg) {
              lastReadReg := Mux(activeThumb, thumbLastRead, fetchedInstruction)
              pc := fetchNextPc
            }.otherwise {
              when(!deferCompletedCycleBeatToInternal && !fetchHoldCyclesExportedReg) {
                heldFetchCycleValidReg := true.B
                heldFetchCycleCountReg := completedCpuCycleCount
              }
              fetchHoldValidReg := false.B
              fetchHoldCyclesExportedReg := false.B
            }
            when(fetchHoldValidReg && fetchAheadValidReg && !jumpRefillValid && !fetchFlushValid) {
              fetchHoldValidReg := true.B
              fetchHoldDataReg := fetchAheadDataReg
              fetchHoldPcReg := fetchAheadPcReg
              fetchHoldThumbReg := fetchAheadThumbReg
              fetchHoldCyclesReg := fetchAheadCyclesReg
              fetchHoldCyclesExportedReg := fetchAheadCyclesExportedReg
              fetchAheadValidReg := false.B
              fetchAheadCyclesExportedReg := false.B
            }
            traceValidReg := true.B
            tracePcReg := activePc
            traceInstrReg := Mux(activeThumb, fetchedThumbInstruction, fetchedInstruction)
            when(activeThumb) {
            when(thumbSoftwareInterrupt) {
              regs.io.writeEnable := true.B
              regs.io.writeMode := CpuMode.supervisor
              regs.io.writeIndex := 14.U
              regs.io.writeData := activePc + 2.U
              regs.io.spsrWriteEnable := true.B
              regs.io.spsrWriteMode := CpuMode.supervisor
              regs.io.spsrWriteData := cpsrBeforeInstruction
              modeReg := CpuMode.supervisor
              thumbReg := false.B
              irqDisableReg := true.B
              jumpReg := true.B
              markJumpRefill(8.U, false.B)
              pc := 8.U
            }.elsewhen(thumbBranch && thumbConditionPass) {
              jumpReg := true.B
              markJumpRefill(thumbBranchResult.target, true.B)
              pc := thumbBranchResult.target
            }.elsewhen(thumbLongBranchWithLink) {
              when(fetchedThumbInstruction(11)) {
                val target = Cat(thumbBlBaseReg(31, 1), 0.U(1.W)) +
                  Cat(0.U(20.W), fetchedThumbInstruction(10, 0), 0.U(1.W))
                val alignedTarget = Cat(target(31, 1), 0.U(1.W))
                jumpReg := true.B
                markJumpRefill(alignedTarget, true.B)
                pc := alignedTarget
                regs.io.writeEnable := true.B
                regs.io.writeIndex := 14.U
                regs.io.writeData := (activePc + 2.U) | 1.U
              }.otherwise {
                val highOffset = Cat(Fill(9, fetchedThumbInstruction(10)), fetchedThumbInstruction(10, 0), 0.U(12.W))
                thumbBlBaseReg := thumbPcPlusFour + highOffset
                regs.io.writeEnable := true.B
                regs.io.writeIndex := 14.U
                regs.io.writeData := thumbPcPlusFour + highOffset
              }
            }.elsewhen(thumbHighRegisterBxValid) {
              jumpReg := true.B
              markJumpRefill(thumbBranchExchangeResult.target, thumbBranchExchangeResult.thumb)
              pc := thumbBranchExchangeResult.target
              thumbReg := thumbBranchExchangeResult.thumb
            }.elsewhen(thumbHighRegisterData) {
              switch(fetchedThumbInstruction(9, 8)) {
                is("b00".U) {
                  when(thumbHighRegisterHasHighOperand) {
                    when(regs.io.readIndexA === 15.U) {
                      val alignedTarget = Cat(thumbHighAdd.value(31, 1), 0.U(1.W))
                      jumpReg := true.B
                      markJumpRefill(alignedTarget, true.B)
                      pc := alignedTarget
                    }.otherwise {
                      regs.io.writeEnable := true.B
                      regs.io.writeIndex := regs.io.readIndexA
                      regs.io.writeData := thumbHighAdd.value
                    }
                  }
                }
                is("b01".U) {
                  when(thumbHighRegisterHasHighOperand) {
                    zeroReg := thumbHighCmp.zero
                    carryReg := thumbHighCmp.carry
                    negativeReg := thumbHighCmp.negative
                    overflowReg := thumbHighCmp.overflow
                  }
                }
                is("b10".U) {
                  when(regs.io.readIndexA === 15.U) {
                    val alignedTarget = Cat(thumbHighReadB(31, 1), 0.U(1.W))
                    jumpReg := true.B
                    markJumpRefill(alignedTarget, true.B)
                    pc := alignedTarget
                  }.otherwise {
                    regs.io.writeEnable := true.B
                    regs.io.writeIndex := regs.io.readIndexA
                    regs.io.writeData := thumbHighReadB
                  }
                }
              }
            }.elsewhen(thumbPcRelativeLoad) {
              memAddrReg := thumbPcRelativeAddress(27, 0)
              memWriteDataReg := 0.U
              memWriteReg := false.B
              memLoadReg := true.B
              memLoadSignedReg := false.B
              memLoadRdReg := Cat(0.U(1.W), fetchedThumbInstruction(10, 8))
              memAccessReg := AccessSize.word
              beginExecuteBus(false.B)
            }.elsewhen(thumbRegisterOffsetTransfer) {
              val byteAccess = fetchedThumbInstruction(10)
              val load = fetchedThumbInstruction(11)
              val transferAddress = regs.io.readDataA + regs.io.readDataC
              memAddrReg := transferAddress(27, 0)
              memWriteDataReg := regs.io.readDataB
              memWriteReg := !load
              memLoadReg := load
              memLoadSignedReg := false.B
              memLoadRdReg := fetchedThumbInstruction(2, 0)
              memAccessReg := Mux(byteAccess, AccessSize.byte, AccessSize.word)
              beginExecuteBus(false.B)
            }.elsewhen(thumbRegisterOffsetSpecial) {
              val signedByte = !fetchedThumbInstruction(11) && fetchedThumbInstruction(10)
              val load = fetchedThumbInstruction(11) || fetchedThumbInstruction(10)
              val transferAddress = regs.io.readDataA + regs.io.readDataC
              memAddrReg := transferAddress(27, 0)
              memWriteDataReg := regs.io.readDataB
              memWriteReg := !load
              memLoadReg := load
              memLoadSignedReg := fetchedThumbInstruction(10)
              memLoadRdReg := fetchedThumbInstruction(2, 0)
              memAccessReg := Mux(signedByte, AccessSize.byte, AccessSize.halfword)
              beginExecuteBus(false.B)
            }.elsewhen(thumbSpRelativeTransfer) {
              val offset = Cat(0.U(22.W), fetchedThumbInstruction(7, 0), 0.U(2.W))
              val transferAddress = regs.io.readDataA + offset
              memAddrReg := transferAddress(27, 0)
              memWriteDataReg := regs.io.readDataB
              memWriteReg := !fetchedThumbInstruction(11)
              memLoadReg := fetchedThumbInstruction(11)
              memLoadSignedReg := false.B
              memLoadRdReg := Cat(0.U(1.W), fetchedThumbInstruction(10, 8))
              memAccessReg := AccessSize.word
              beginExecuteBus(false.B)
            }.elsewhen(thumbLoadAddress) {
              val offset = Cat(0.U(22.W), fetchedThumbInstruction(7, 0), 0.U(2.W))
              val pcBase = Cat(thumbPcPlusFour(31, 2), 0.U(2.W))
              regs.io.writeEnable := true.B
              regs.io.writeIndex := Cat(0.U(1.W), fetchedThumbInstruction(10, 8))
              regs.io.writeData := Mux(fetchedThumbInstruction(11), regs.io.readDataA, pcBase) + offset
            }.elsewhen(thumbHalfwordImmediateTransfer) {
              val load = fetchedThumbInstruction(11)
              val offset = Cat(fetchedThumbInstruction(10, 6), 0.U(1.W))
              val transferAddress = regs.io.readDataA + offset
              memAddrReg := transferAddress(27, 0)
              memWriteDataReg := regs.io.readDataB
              memWriteReg := !load
              memLoadReg := load
              memLoadSignedReg := false.B
              memLoadRdReg := fetchedThumbInstruction(2, 0)
              memAccessReg := AccessSize.halfword
              beginExecuteBus(false.B)
            }.elsewhen(thumbAdjustSp) {
              val offset = Cat(0.U(23.W), fetchedThumbInstruction(6, 0), 0.U(2.W))
              regs.io.writeEnable := true.B
              regs.io.writeIndex := 13.U
              regs.io.writeData := Mux(fetchedThumbInstruction(7), regs.io.readDataA - offset, regs.io.readDataA + offset)
            }.elsewhen(thumbStackTransfer) {
              val load = fetchedThumbInstruction(11)
              val includeHigh = fetchedThumbInstruction(8)
              val highRegister = Mux(load, 15.U(4.W), 14.U(4.W))
              val highMask = Mux(includeHigh, (1.U(16.W) << highRegister)(15, 0), 0.U(16.W))
              val rawRegList = (Cat(0.U(8.W), fetchedThumbInstruction(7, 0)) | highMask)(15, 0)
              val emptyRegList = rawRegList === 0.U
              val regList = Mux(emptyRegList, "h8000".U(16.W), rawRegList)
              val regCount = PopCount(rawRegList)
              val byteCount = Mux(emptyRegList, 64.U, Cat(regCount, 0.U(2.W)))
              val pushStart = regs.io.readDataA - byteCount
              blockAddrReg := Mux(load, regs.io.readDataA(27, 0), pushStart(27, 0))
              blockEndAddrReg := Mux(load, regs.io.readDataA + byteCount, pushStart)
              blockRegListReg := regList
              blockRegIndexReg := PriorityEncoder(regList)
              blockLoadReg := load
              blockWritebackReg := true.B
              blockBaseIndexReg := 13.U
              blockFirstAccessReg := true.B
              blockRestoreStatusReg := false.B
              blockRestoreStatusValueReg := 0.U
              blockUserBankReg := false.B
              beginExecuteBus(true.B)
            }.elsewhen(thumbMultipleTransfer) {
              val rawRegList = Cat(0.U(8.W), fetchedThumbInstruction(7, 0))(15, 0)
              val emptyRegList = rawRegList === 0.U
              val regList = Mux(emptyRegList, "h8000".U(16.W), rawRegList)
              val regCount = PopCount(rawRegList)
              val byteCount = Mux(emptyRegList, 64.U, Cat(regCount, 0.U(2.W)))
              blockAddrReg := regs.io.readDataA(27, 0)
              blockEndAddrReg := regs.io.readDataA + byteCount
              blockRegListReg := regList
              blockRegIndexReg := PriorityEncoder(regList)
              blockLoadReg := fetchedThumbInstruction(11)
              blockWritebackReg := !(fetchedThumbInstruction(11) && rawRegList(Cat(0.U(1.W), fetchedThumbInstruction(10, 8))))
              blockBaseIndexReg := fetchedThumbInstruction(10, 8)
              blockFirstAccessReg := true.B
              blockRestoreStatusReg := false.B
              blockRestoreStatusValueReg := 0.U
              blockUserBankReg := false.B
              beginExecuteBus(true.B)
            }.elsewhen(thumbMultiply) {
              markInstructionCycles(multiplyInternalCycles)
              regs.io.writeEnable := true.B
              regs.io.writeIndex := executeInstruction(19, 16)
              regs.io.writeData := multiplyResult
              zeroReg := multiplyResult === 0.U
              negativeReg := multiplyResult(31)
            }.elsewhen(thumbDataProcessing) {
              when(dataProcessingRegisterShift) {
                markInstructionCycles(1.U)
              }
              when(dataProcessingResult.writeBack) {
                regs.io.writeEnable := true.B
                regs.io.writeIndex := dataProcessingResult.rd
                regs.io.writeData := dataProcessingResult.value
              }
              when(dataProcessingResult.updateFlags) {
                zeroReg := dataProcessingResult.zero
                carryReg := dataProcessingResult.carry
                negativeReg := dataProcessingResult.negative
                overflowReg := dataProcessingResult.overflow
              }
            }.elsewhen(thumbLoadStoreImmediate) {
              val byteAccess = fetchedThumbInstruction(12)
              val load = fetchedThumbInstruction(11)
              val offset5 = fetchedThumbInstruction(10, 6)
              val offset = Mux(byteAccess, offset5, Cat(offset5, 0.U(2.W)))
              val transferAddress = regs.io.readDataA + offset
              memAddrReg := transferAddress(27, 0)
              memWriteDataReg := regs.io.readDataB
              memWriteReg := !load
              memLoadReg := load
              memLoadSignedReg := false.B
              memLoadRdReg := fetchedThumbInstruction(2, 0)
              memAccessReg := Mux(byteAccess, AccessSize.byte, AccessSize.word)
              beginExecuteBus(false.B)
            }
            }.elsewhen(conditionPass) {
            when(armSoftwareInterrupt) {
              regs.io.writeEnable := true.B
              regs.io.writeMode := CpuMode.supervisor
              regs.io.writeIndex := 14.U
              regs.io.writeData := activePc + 4.U
              regs.io.spsrWriteEnable := true.B
              regs.io.spsrWriteMode := CpuMode.supervisor
              regs.io.spsrWriteData := cpsrBeforeInstruction
              modeReg := CpuMode.supervisor
              thumbReg := false.B
              irqDisableReg := true.B
              jumpReg := true.B
              markJumpRefill(8.U, false.B)
              pc := 8.U
            }.elsewhen(armUndefined || armCoprocessorUndefined) {
              regs.io.writeEnable := true.B
              regs.io.writeMode := CpuMode.undefined
              regs.io.writeIndex := 14.U
              regs.io.writeData := activePc + 4.U
              regs.io.spsrWriteEnable := true.B
              regs.io.spsrWriteMode := CpuMode.undefined
              regs.io.spsrWriteData := cpsrBeforeInstruction
              modeReg := CpuMode.undefined
              thumbReg := false.B
              irqDisableReg := true.B
              jumpReg := true.B
              markJumpRefill(4.U, false.B)
              pc := 4.U
            }.elsewhen(armBranch) {
              when(executeInstruction(24)) {
                regs.io.writeEnable := true.B
                regs.io.writeIndex := 14.U
                regs.io.writeData := activePc + 4.U
              }
              jumpReg := true.B
              markJumpRefill(branchResult.target, false.B)
              pc := branchResult.target
            }.elsewhen(armBranchExchange) {
              jumpReg := true.B
              markJumpRefill(branchExchangeResult.target, branchExchangeResult.thumb)
              pc := branchExchangeResult.target
              thumbReg := branchExchangeResult.thumb
            }.elsewhen(armMrs) {
              regs.io.writeEnable := true.B
              regs.io.writeIndex := executeInstruction(15, 12)
              regs.io.writeData := Mux(executeInstruction(22), regs.io.readDataC, status.asCpsr)
            }.elsewhen(armMsr) {
              when(executeInstruction(22)) {
                when(msrPrivileged) {
                  regs.io.writeEnable := true.B
                  regs.io.writeIndex := 17.U
                  regs.io.writeData := msrSpsrNext
                }
              }.otherwise {
                val cpsrThumbChanges = msrEffectiveCpsrMask(0) && thumbReg =/= msrCpsrNext(5)
                when(msrEffectiveCpsrMask(3)) {
                  negativeReg := msrCpsrNext(31)
                  zeroReg := msrCpsrNext(30)
                  carryReg := msrCpsrNext(29)
                  overflowReg := msrCpsrNext(28)
                }
                when(msrEffectiveCpsrMask(0)) {
                  modeReg := msrCpsrNext(3, 0)
                  thumbReg := msrCpsrNext(5)
                  fiqDisableReg := msrCpsrNext(6)
                  irqDisableReg := msrCpsrNext(7)
                }
                when(cpsrThumbChanges) {
                  val target = activePc + 4.U
                  jumpReg := true.B
                  markFetchFlush()
                  pc := target
                }
              }
            }.elsewhen(armLongMultiply) {
              markInstructionCycles(multiplyInternalCycles)
              internalCycleValidReg := true.B
              internalCycleReg := completedCpuCycleCount
              regs.io.writeEnable := true.B
              regs.io.writeIndex := executeInstruction(15, 12)
              regs.io.writeData := longMultiplyResult(31, 0)
              longMultiplyHighIndexReg := executeInstruction(19, 16)
              longMultiplyHighDataReg := longMultiplyResult(63, 32)
              state := sLongMultiplyWriteback
              when(executeInstruction(20)) {
                zeroReg := longMultiplyResult === 0.U
                negativeReg := longMultiplyResult(63)
              }
            }.elsewhen(armSwap) {
              memAddrReg := rnValue(27, 0)
              memWriteDataReg := regs.io.readDataB
              memWriteReg := false.B
              memLoadReg := true.B
              memLoadSignedReg := false.B
              memLoadRdReg := executeInstruction(15, 12)
              memAccessReg := Mux(executeInstruction(22), AccessSize.byte, AccessSize.word)
              memWritebackReg := false.B
              swapPendingReg := true.B
              beginExecuteBus(false.B)
            }.elsewhen(armMultiply) {
              markInstructionCycles(multiplyInternalCycles)
              regs.io.writeEnable := true.B
              regs.io.writeIndex := executeInstruction(19, 16)
              regs.io.writeData := multiplyResult
              when(executeInstruction(20)) {
                zeroReg := multiplyResult === 0.U
                negativeReg := multiplyResult(31)
              }
            }.elsewhen(armHalfwordTransfer) {
              val immediateOffset = Cat(0.U(24.W), fetchedInstruction(11, 8), fetchedInstruction(3, 0))
              val registerOffsetSource = Mux(fetchedInstruction(3, 0) === 15.U, activePc + 8.U, regs.io.readDataC)
              val offset = Mux(fetchedInstruction(22), immediateOffset, registerOffsetSource)
              val offsetAddress = Mux(fetchedInstruction(23), rnValue + offset, rnValue - offset)
              val preIndexed = fetchedInstruction(24)
              val transferAddress = Mux(preIndexed, offsetAddress, rnValue)
              val signedByte = fetchedInstruction(6) && !fetchedInstruction(5)
              val load = fetchedInstruction(20)
              val suppressWriteback = load && fetchedInstruction(19, 16) === fetchedInstruction(15, 12)
              memAddrReg := transferAddress(27, 0)
              memWriteDataReg := rdStoreValue
              memWriteReg := !load
              memLoadReg := load
              memLoadSignedReg := fetchedInstruction(6)
              memLoadRdReg := fetchedInstruction(15, 12)
              memAccessReg := Mux(signedByte, AccessSize.byte, AccessSize.halfword)
              memWritebackReg := (!preIndexed || fetchedInstruction(21)) && !suppressWriteback
              memWritebackIndexReg := fetchedInstruction(19, 16)
              memWritebackDataReg := offsetAddress
              beginExecuteBus(false.B)
            }.elsewhen(armBlockTransfer) {
              val emptyRegList = fetchedInstruction(15, 0) === 0.U
              val actualRegList = Mux(emptyRegList, "h8000".U(16.W), fetchedInstruction(15, 0))
              val regCount = PopCount(fetchedInstruction(15, 0))
              val byteCount = Mux(emptyRegList, 64.U, Cat(regCount, 0.U(2.W)))
              val decrementStart = rnValue - byteCount
              val decrementAfterStart = rnValue - byteCount + 4.U
              val incrementBeforeStart = rnValue + 4.U
              val startAddress = Mux(
                fetchedInstruction(23),
                Mux(fetchedInstruction(24), incrementBeforeStart, rnValue),
                Mux(fetchedInstruction(24), decrementStart, decrementAfterStart)
              )
              val endAddress = Mux(fetchedInstruction(23), rnValue + byteCount, rnValue - byteCount)
              blockAddrReg := startAddress(27, 0)
              blockEndAddrReg := endAddress
              blockRegListReg := actualRegList
              blockRegIndexReg := PriorityEncoder(actualRegList)
              blockLoadReg := fetchedInstruction(20)
              blockWritebackReg := fetchedInstruction(21) && !(fetchedInstruction(20) && fetchedInstruction(15, 0)(fetchedInstruction(19, 16)))
              blockBaseIndexReg := fetchedInstruction(19, 16)
              blockFirstAccessReg := true.B
              blockRestoreStatusReg := fetchedInstruction(22) && fetchedInstruction(20) && fetchedInstruction(15)
              blockRestoreStatusValueReg := regs.io.readDataC
              blockUserBankReg := fetchedInstruction(22) && (!fetchedInstruction(20) || !fetchedInstruction(15))
              beginExecuteBus(true.B)
            }.elsewhen(armDataProcessing) {
              when(dataProcessingRegisterShift) {
                markInstructionCycles(1.U)
              }
              when(dataProcessingResult.writeBack) {
                when(dataProcessingResult.rd === 15.U) {
                  jumpReg := true.B
                  when(armDataProcessingRestoreStatus) {
                    val restoredStatus = regs.io.readDataC
                    val alignedTarget = Mux(
                      restoredStatus(5),
                      Cat(dataProcessingResult.value(31, 1), 0.U(1.W)),
                      Cat(dataProcessingResult.value(31, 2), 0.U(2.W))
                    )
                    markJumpRefill(alignedTarget, restoredStatus(5))
                    pc := alignedTarget
                    negativeReg := restoredStatus(31)
                    zeroReg := restoredStatus(30)
                    carryReg := restoredStatus(29)
                    overflowReg := restoredStatus(28)
                    thumbReg := restoredStatus(5)
                    fiqDisableReg := restoredStatus(6)
                    irqDisableReg := restoredStatus(7)
                    modeReg := restoredStatus(3, 0)
                  }.otherwise {
                    val alignedTarget = Cat(dataProcessingResult.value(31, 2), 0.U(2.W))
                    markJumpRefill(alignedTarget, false.B)
                    pc := alignedTarget
                  }
                }.otherwise {
                  regs.io.writeEnable := true.B
                  regs.io.writeIndex := dataProcessingResult.rd
                  regs.io.writeData := dataProcessingResult.value
                }
              }
              when(dataProcessingResult.updateFlags && !armDataProcessingRestoreStatus) {
                zeroReg := dataProcessingResult.zero
                carryReg := dataProcessingResult.carry
                negativeReg := dataProcessingResult.negative
                overflowReg := dataProcessingResult.overflow
              }
            }.elsewhen(armSingleDataTransfer) {
              val immediateOffset = fetchedInstruction(11, 0)
              val registerOffsetSource = Mux(fetchedInstruction(3, 0) === 15.U, activePc + 8.U, regs.io.readDataC)
              val shiftedRegisterOffset = ArmShifter.compute(
                registerOffsetSource,
                fetchedInstruction(6, 5),
                Cat(0.U(3.W), fetchedInstruction(11, 7)),
                false.B,
                carryReg
              )
              val offset = Mux(fetchedInstruction(25), shiftedRegisterOffset.value, immediateOffset)
              val offsetAddress = Mux(fetchedInstruction(23), rnValue + offset, rnValue - offset)
              val preIndexed = fetchedInstruction(24)
              val transferAddress = Mux(preIndexed, offsetAddress, rnValue)
              val writeback = !preIndexed || fetchedInstruction(21)
              val suppressWriteback =
                fetchedInstruction(20) && fetchedInstruction(19, 16) === fetchedInstruction(15, 12)
              memAddrReg := transferAddress(27, 0)
              memWriteDataReg := rdStoreValue
              memWriteReg := !fetchedInstruction(20)
              memLoadReg := fetchedInstruction(20)
              memLoadSignedReg := false.B
              memLoadRdReg := fetchedInstruction(15, 12)
              memAccessReg := Mux(fetchedInstruction(22), AccessSize.byte, AccessSize.word)
              memWritebackReg := writeback && !suppressWriteback
              memWritebackIndexReg := fetchedInstruction(19, 16)
              memWritebackDataReg := offsetAddress
              beginExecuteBus(false.B)
            }
          }
        }
      }
      }
      }
      is(sPrefetchBus) {
        when(io.busResp.done) {
          val prefetchNextPc = pc + Mux(thumbReg, 2.U, 4.U)
          val prefetchThumbLastRead = Mux(
            prefetchNextPc(27, 24) === 3.U,
            Mux(
              prefetchNextPc(1),
              Cat(lastReadReg(31, 16), io.busResp.readData(15, 0)),
              Cat(io.busResp.readData(15, 0), lastReadReg(15, 0))
            ),
            Cat(io.busResp.readData(15, 0), io.busResp.readData(15, 0))
          )
          fetchHoldValidReg := true.B
          fetchHoldDataReg := io.busResp.readData
          fetchHoldPcReg := pc
          fetchHoldThumbReg := thumbReg
          fetchHoldCyclesReg := cpuCycleBaseCount
          fetchHoldCyclesExportedReg := true.B
          lastReadReg := Mux(thumbReg, prefetchThumbLastRead, io.busResp.readData)
          pc := prefetchNextPc
          state := Mux(prefetchBusTargetBlockReg, sBlock, sMem)
        }
      }
      is(sMem) {
        when(io.busResp.done) {
          when(!swapPendingReg && !(memLoadReg && memWritebackReg && memWritebackIndexReg =/= 15.U)) {
            instructionDone := true.B
          }
          lastReadReg := io.busResp.readData
          when(memLoadReg) {
            val loadedData = Mux(
              memLoadSignedReg && memAccessReg === AccessSize.byte,
              Cat(Fill(24, io.busResp.readData(7)), io.busResp.readData(7, 0)),
              Mux(
                memLoadSignedReg && memAccessReg === AccessSize.halfword,
                Mux(
                  memAddrReg(0),
                  Cat(Fill(24, io.busResp.readData(7)), io.busResp.readData(7, 0)),
                  Cat(Fill(16, io.busResp.readData(15)), io.busResp.readData(15, 0))
                ),
                io.busResp.readData
              )
            )
            when(memLoadRdReg === 15.U) {
              val alignedTarget = Cat(loadedData(31, 2), 0.U(2.W))
              jumpReg := true.B
              markJumpRefill(alignedTarget, false.B)
              pc := alignedTarget
            }.otherwise {
              regs.io.writeEnable := true.B
              regs.io.writeIndex := memLoadRdReg
              regs.io.writeData := loadedData
            }
          }.elsewhen(memWritebackReg && memWritebackIndexReg =/= 15.U) {
            regs.io.writeEnable := true.B
            regs.io.writeIndex := memWritebackIndexReg
            regs.io.writeData := memWritebackDataReg
          }
          when(swapPendingReg) {
            memWriteReg := true.B
            memLoadReg := false.B
            state := sSwapStore
          }.elsewhen(memLoadReg && memWritebackReg && memWritebackIndexReg =/= 15.U) {
            state := sWriteback
          }.otherwise {
            memWritebackReg := false.B
            state := sFetch
          }
        }
      }
      is(sWriteback) {
        instructionDone := true.B
        when(memWritebackIndexReg =/= 15.U) {
          regs.io.writeEnable := true.B
          regs.io.writeIndex := memWritebackIndexReg
          regs.io.writeData := memWritebackDataReg
        }
        memWritebackReg := false.B
        state := sFetch
      }
      is(sBlock) {
        when(io.busResp.done) {
          val doneCurrentMask = (1.U(16.W) << blockRegIndexReg)(15, 0)
          val doneNextList = blockRegListReg & ~doneCurrentMask
          when(doneNextList === 0.U && !(blockLoadReg && blockWritebackReg && blockBaseIndexReg =/= 15.U)) {
            instructionDone := true.B
          }
          lastReadReg := io.busResp.readData
          when(blockLoadReg) {
            when(blockRegIndexReg === 15.U) {
              val restoredStatus = blockRestoreStatusValueReg
              val nextThumb = Mux(blockRestoreStatusReg, restoredStatus(5), thumbReg)
              val alignedTarget = Mux(nextThumb, Cat(io.busResp.readData(31, 1), 0.U(1.W)), Cat(io.busResp.readData(31, 2), 0.U(2.W)))
              jumpReg := true.B
              markJumpRefill(alignedTarget, nextThumb)
              pc := alignedTarget
              when(blockRestoreStatusReg) {
                negativeReg := restoredStatus(31)
                zeroReg := restoredStatus(30)
                carryReg := restoredStatus(29)
                overflowReg := restoredStatus(28)
                thumbReg := restoredStatus(5)
                fiqDisableReg := restoredStatus(6)
                irqDisableReg := restoredStatus(7)
                modeReg := restoredStatus(3, 0)
              }
            }.otherwise {
              val privilegedUserBankLoad =
                blockUserBankReg && modeReg =/= CpuMode.user && modeReg =/= CpuMode.system
              when(!privilegedUserBankLoad || (blockRegIndexReg >= 8.U && blockRegIndexReg <= 14.U)) {
                regs.io.writeEnable := true.B
                regs.io.writeIndex := blockRegIndexReg
                regs.io.writeData := io.busResp.readData
                regs.io.writeUserBank := blockUserBankReg
              }
            }
          }

          val currentMask = (1.U(16.W) << blockRegIndexReg)(15, 0)
          val nextList = blockRegListReg & ~currentMask
          when(nextList === 0.U) {
            when(blockWritebackReg && blockBaseIndexReg =/= 15.U) {
              when(blockLoadReg) {
                memWritebackIndexReg := blockBaseIndexReg
                memWritebackDataReg := blockEndAddrReg
                memWritebackReg := true.B
              }.otherwise {
                regs.io.writeEnable := true.B
                regs.io.writeIndex := blockBaseIndexReg
                regs.io.writeData := blockEndAddrReg
              }
            }
            blockRegListReg := 0.U
            blockFirstAccessReg := false.B
            blockRestoreStatusReg := false.B
            blockUserBankReg := false.B
            state := Mux(blockLoadReg && blockWritebackReg && blockBaseIndexReg =/= 15.U, sWriteback, sFetch)
          }.otherwise {
            blockRegListReg := nextList
            blockRegIndexReg := PriorityEncoder(nextList)
            blockAddrReg := blockAddrReg + 4.U
            blockFirstAccessReg := false.B
            state := sBlockGap
          }
        }
      }
      is(sBlockGap) {
        state := sBlock
      }
        is(sLongMultiplyWriteback) {
          instructionDone := true.B
          regs.io.writeEnable := true.B
          regs.io.writeIndex := longMultiplyHighIndexReg
          regs.io.writeData := longMultiplyHighDataReg
          state := sFetch
        }
        is(sSwapStore) {
          when(io.busResp.done) {
            instructionDone := true.B
            swapPendingReg := false.B
            memWriteReg := false.B
            state := sFetch
          }
        }
      }
    }
    when(jumpRefillValid || fetchFlushValid) {
      fetchHoldValidReg := false.B
      fetchHoldCyclesExportedReg := false.B
      fetchAheadValidReg := false.B
      fetchAheadCyclesExportedReg := false.B
    }
  }

  val blockBaseStoreValue =
    !blockLoadReg && !blockFirstAccessReg && blockRegIndexReg === blockBaseIndexReg
  val blockPrivilegedUserStore =
    !blockLoadReg && blockUserBankReg && modeReg =/= CpuMode.user && modeReg =/= CpuMode.system
  val blockWriteData = Mux(
    blockPrivilegedUserStore && (blockRegIndexReg < 8.U || blockRegIndexReg === 15.U),
    0.U,
    Mux(
      blockRegIndexReg === 15.U,
      pc + Mux(thumbReg, 4.U, 8.U),
      Mux(blockBaseStoreValue, blockEndAddrReg, regs.io.readDataB)
    )
  )
  val memoryState = state === sMem || state === sSwapStore
  io.busReq.addr := Mux(state === sBlock, blockAddrReg, Mux(memoryState, memAddrReg, pc(27, 0)))
  io.busReq.writeData := Mux(state === sBlock, blockWriteData, Mux(memoryState, memWriteDataReg, 0.U))
  io.busReq.readNotWrite := Mux(state === sBlock, blockLoadReg, Mux(memoryState, !memWriteReg, true.B))
  val requestState = fetchBusRequestState || memoryState || state === sBlock
  io.busReq.enable := requestState && !requestIssuedReg && (!haltReg || haltDmaFetch) && io.gbaOn && !io.coreReset
  val fetchAccess = Mux(thumbReg, AccessSize.halfword, AccessSize.word)
  io.busReq.access := Mux(state === sBlock, AccessSize.word, Mux(memoryState, memAccessReg, fetchAccess))
  io.busReq.byteEnable := Mux(
    state === sBlock,
    AccessSize.byteEnable(blockAddrReg(1, 0), AccessSize.word),
    Mux(
    memoryState,
    AccessSize.byteEnable(memAddrReg(1, 0), memAccessReg),
    AccessSize.byteEnable(pc(1, 0), fetchAccess)
    )
  )
  io.busReq.reset := io.coreReset

  io.busLowBits := Mux(state === sBlock, blockAddrReg(1, 0), Mux(memoryState, memAddrReg(1, 0), pc(1, 0)))
  io.done := instructionDone
  io.busIdle := io.dmaOn && fetchHoldValidReg && fetchAheadValidReg && state === sFetch && !requestIssuedReg && io.gbaOn && !io.coreReset && !jumpReg
  io.busBusy := requestState && !haltReg && io.gbaOn && !io.coreReset
  io.pcInBios := pc(27, 24) === 0.U
  io.lastRead := lastReadReg
  io.debugPc := pc
  io.debugRegs := regs.io.debugRegs
  io.jump := jumpReg

  io.newCycles := exportedCycleCount
  io.newCyclesValid := exportedCycleValid

  io.trace.valid := traceValidReg
  io.trace.pc := tracePcReg
  io.trace.instr := traceInstrReg
  io.trace.mixed := status.asDebugMixed
}
