package gba.mem

import chisel3._
import chisel3.util.Cat
import chisel3.util.Enum
import chisel3.util.Fill
import chisel3.util.MuxLookup
import chisel3.util.is
import chisel3.util.switch
import gba.apu.SoundDma
import gba.apu.SoundNoiseChannel
import gba.apu.PsgCycleDivider
import gba.apu.SoundSquareChannel
import gba.apu.SoundWaveChannel
import gba.cart.GpioPeripheralBus
import gba.common._
import gba.reg.DisplayRegs
import gba.reg.DisplayState
import gba.reg.KeypadRegs
import gba.reg.ReservedRegs
import gba.reg.SoundRegs
import gba.reg.SystemRegs
import gba.serial.SerialBlock
import gba.timer.TimerBlock

final class RomReadBus extends Bundle {
  val enable = Output(Bool())
  val addr = Output(UInt(25.W))
  val data = Input(UInt(32.W))
  val secondDword = Input(UInt(32.W))
  val done = Input(Bool())
}

final class SaveMemoryBus extends Bundle {
  val readData = Output(UInt(32.W))
  val writeData = Input(UInt(32.W))
  val addr = Output(UInt(26.W))
  val readNotWrite = Output(Bool())
  val enable = Output(Bool())
  val done = Input(Bool())
}

final class MemoryMuxIo extends Bundle {
  val req = Input(new ProcBusRequest)
  val coreReset = Input(Bool())
  val pcInBios = Input(Bool())
  val busLowBits = Input(UInt(2.W))
  val lastRead = Input(UInt(32.W))
  val lastReadDma = Input(UInt(32.W))
  val lastAccessDma = Input(Bool())
  val resp = Output(new ProcBusResponse)
  val rom = new RomReadBus
  val saveMemory = new SaveMemoryBus
  val cartFlash1m = Input(Bool())
  val cartSaveEnable = Input(Bool())
  val cartMaxAddr = Input(UInt(25.W))
  val memoryRemap = Input(Bool())
  val dmaEepromCount = Input(UInt(17.W))
  val cartGpioEnable = Input(Bool())
  val tiltEnable = Input(Bool())
  val analogTiltX = Input(SInt(8.W))
  val analogTiltY = Input(SInt(8.W))
  val gpio = Flipped(new GpioPeripheralBus)
  val biosLoad = new BiosLoadPort
  val irqLineFlags = Input(UInt(16.W))
  val irqFlags = Output(UInt(16.W))
  val irqWake = Output(Bool())
  val irqPending = Output(Bool())
  val irqEnable = Output(UInt(16.W))
  val irqMasterEnable = Output(Bool())
  val waitCnt = Output(UInt(15.W))
  val waitCntUpdate = Output(Bool())
  val settle = Output(Bool())
  val halt = Output(Bool())
  val keypad = Input(UInt(10.W))
  val timerNewCycles = Input(UInt(8.W))
  val timerNewCyclesValid = Input(Bool())
  val vramCycle = Output(Bool())
  val displayDebug = Output(UInt(32.W))
  val timerDebug0 = Output(UInt(32.W))
  val timerDebug1 = Output(UInt(32.W))
  val timerDebug2 = Output(UInt(32.W))
  val timerDebug3 = Output(UInt(32.W))
  val timer0Tick = Output(Bool())
  val timer1Tick = Output(Bool())
  val soundDmaReq = Output(UInt(2.W))
  val soundFifoCount = Output(UInt(8.W))
  val audioLeft = Output(UInt(16.W))
  val audioRight = Output(UInt(16.W))
  val displayState = Output(new DisplayState)
  val vramScanAddr = Input(UInt(15.W))
  val vramScanReadData = Output(UInt(32.W))
  val vramScanReadValid = Output(Bool())
  val vramObjScanAddr = Input(UInt(15.W))
  val vramObjScanReadData = Output(UInt(32.W))
  val vramObjScanReadValid = Output(Bool())
  val paletteScanAddr = Input(UInt(8.W))
  val paletteScanReadData = Output(UInt(32.W))
  val paletteScanReadValid = Output(Bool())
  val paletteObjScanAddr = Input(UInt(8.W))
  val paletteObjScanReadData = Output(UInt(32.W))
  val paletteObjScanReadValid = Output(Bool())
  val paletteBackdropColor = Output(UInt(15.W))
  val oamScanAddr = Input(UInt(8.W))
  val oamScanReadData = Output(UInt(32.W))
  val oamScanReadValid = Output(Bool())
  val saveEeprom = Output(Bool())
  val saveSram = Output(Bool())
  val saveFlash = Output(Bool())
  val debugState = Output(UInt(32.W))
}

final class MemoryMux extends Module {
  val io = IO(new MemoryMuxIo)

  val region = io.req.addr(27, 24)
  val isGamePakRom =
    region === "h8".U || region === "h9".U ||
      region === "hA".U || region === "hB".U ||
      region === "hC".U
  val isWorkRam = region === "h2".U || region === "h3".U
  val isBios = region === "h0".U && io.req.addr(27, 14) === 0.U
  val isIo = region === "h4".U
  val isLowIo = isIo && io.req.addr(27, 0) < "h4000400".U(28.W)
  val isReservedIo = isLowIo && ReservedRegs.isReservedOffset(io.req.addr(11, 0))
  val isDisplayIo = isLowIo && !isReservedIo && io.req.addr(11, 8) === 0.U && io.req.addr(7, 0) < "h60".U
  val isSoundIo = isLowIo && !isReservedIo && io.req.addr(11, 0) >= "h060".U && io.req.addr(11, 0) < "h0a8".U
  val isTimerIo = isLowIo && io.req.addr(11, 4) === "h10".U
  val isDelayedTimerIo = isTimerIo && io.req.addr(11, 0) >= "h100".U && io.req.addr(11, 0) <= "h10c".U
  val isKeypadIo = isLowIo && io.req.addr(11, 2) === "h04C".U
  val isSerialIo = isLowIo && !isKeypadIo && io.req.addr(11, 0) >= "h120".U && io.req.addr(11, 0) < "h15c".U
  val isPalette = region === "h5".U
  val isVram = region === "h6".U
  val isOam = region === "h7".U
  val isEeprom = region === "hD".U
  val isSram = region === "hE".U || region === "hF".U
  val isGpio = io.cartGpioEnable && region === "h8".U &&
    io.req.addr(27, 0) >= "h80000c4".U(28.W) && io.req.addr(27, 0) <= "h80000c8".U(28.W)
  val isRead = io.req.enable && io.req.readNotWrite
  val saveAddrLow = io.req.addr(1, 0) | io.busLowBits
  val saveAddr = Cat(io.req.addr(27, 2), saveAddrLow)
  val saveAddr16 = saveAddr(15, 0)
  val saveReadEnabled = isRead && isSram && io.cartSaveEnable
  val saveReadDisabled = isRead && isSram && !io.cartSaveEnable
  val isTiltRegionRead = saveReadEnabled && io.tiltEnable
  val isTiltRead = isTiltRegionRead && (
    saveAddr === "he008200".U(28.W) || saveAddr === "he008300".U(28.W) ||
      saveAddr === "he008400".U(28.W) || saveAddr === "he008500".U(28.W)
  )
  val romAfterPak = isRead && isGamePakRom && !isGpio && !io.memoryRemap && io.cartMaxAddr =/= 0.U &&
    Cat(0.U(2.W), io.req.addr(24, 2)) >= io.cartMaxAddr
  val isUnmapped =
    io.req.enable && !isBios && !isGamePakRom && !isIo && !isPalette && !isVram && !isOam && !isWorkRam && !isEeprom && !isSram
  val romRead = isRead && isGamePakRom && !isGpio && !romAfterPak
  val eepromIdle :: eepromAddressMode :: eepromReadDummy :: eepromReadDataMode :: eepromWriteDataMode :: Nil = Enum(5)
  val eepromMode = RegInit(eepromIdle)
  val eepromRnw = RegInit(false.B)
  val eepromAddress = RegInit(0.U(10.W))
  val eepromBits = RegInit(0.U(7.W))
  val eepromByte = RegInit(0.U(3.W))
  val eepromBuffer = RegInit(0.U(8.W))
  val eepromWriteCountValid = io.dmaEepromCount =/= 0.U
  val eepromWrite = io.req.enable && isEeprom && !io.req.readNotWrite && eepromWriteCountValid
  val eepromWriteBit = io.req.writeData(0)
  val eepromLongAddress = io.dmaEepromCount === "h11".U || io.dmaEepromCount === "h51".U
  val eepromAddressDone = Mux(eepromLongAddress, eepromBits === 16.U, eepromBits === 8.U)
  val eepromCaptureAddress = Mux(
    eepromLongAddress,
    eepromBits >= 2.U && eepromBits <= 15.U,
    eepromBits >= 2.U && eepromBits <= 7.U
  )
  val eepromNextBuffer = Cat(eepromBuffer(6, 0), eepromWriteBit)
  val eepromWriteData = eepromWrite && eepromMode === eepromWriteDataMode
  val eepromWriteByteReady = eepromWriteData && eepromBits(2, 0) === 7.U
  val eepromReadData = isRead && isEeprom && eepromMode === eepromReadDataMode
  val eepromSaveAccess = eepromWriteByteReady || eepromReadData
  val eepromSaveAddr = Cat(0.U(13.W), eepromAddress, eepromByte)
  val eepromReadByte = io.saveMemory.writeData(7, 0)
  val eepromReadBit = eepromReadByte(7.U - eepromBits(2, 0))
  val eepromReadBitData = Mux(io.req.addr(1), Cat(0.U(15.W), eepromReadBit, 0.U(16.W)), Cat(0.U(31.W), eepromReadBit))
  val eepromReadResponse = MuxLookup(eepromMode, 1.U(32.W))(
    Seq(
      eepromReadDummy -> 0.U(32.W),
      eepromReadDataMode -> eepromReadBitData
    )
  )
  val eepromDone = Mux(eepromSaveAccess, io.saveMemory.done, io.req.enable)
  val saveWrite = io.req.enable && isSram && !io.req.readNotWrite
  val (
    flashReadArray :: flashCmd1 :: flashCmd2 :: flashAutoselect :: flashCmd3 :: flashCmd4 :: flashCmd5 :: flashEraseComplete ::
      flashProgram :: flashSetBank :: Nil
  ) = Enum(10)
  val flashState = RegInit(flashReadArray)
  val flashReadState = RegInit(flashReadArray)
  val flashNotSram = RegInit(false.B)
  val flashSramDecided = RegInit(false.B)
  val flashBank = RegInit(false.B)
  val flashEraseActive = RegInit(false.B)
  val flashEraseAddr = RegInit(0.U(17.W))
  val flashEraseRemaining = RegInit(0.U(18.W))
  val saveAddr5555 = dontTouch(WireDefault(saveAddr16 === "h5555".U))
  val saveAddr2aaa = dontTouch(WireDefault(saveAddr16 === "h2aaa".U))
  val saveAddr0000 = dontTouch(WireDefault(saveAddr16 === 0.U))
  val saveWriteByte = io.req.writeData(7, 0)
  val saveWriteAa = dontTouch(WireDefault(saveWriteByte === "haa".U))
  val saveWrite55 = dontTouch(WireDefault(saveWriteByte === "h55".U))
  val saveWrite90 = dontTouch(WireDefault(saveWriteByte === "h90".U))
  val saveWrite80 = dontTouch(WireDefault(saveWriteByte === "h80".U))
  val saveWriteA0 = dontTouch(WireDefault(saveWriteByte === "ha0".U))
  val saveWriteB0 = dontTouch(WireDefault(saveWriteByte === "hb0".U))
  val saveWrite30 = dontTouch(WireDefault(saveWriteByte === "h30".U))
  val saveWrite10 = dontTouch(WireDefault(saveWriteByte === "h10".U))
  val saveWriteF0 = dontTouch(WireDefault(saveWriteByte === "hf0".U))
  val firstFlashDetect = saveWrite && !flashSramDecided && region === "hE".U && saveAddr5555
  val flashMode = flashNotSram || firstFlashDetect
  val flashAutoselectRead = saveReadEnabled && flashMode && flashReadState === flashAutoselect
  val flashEraseCompleteRead = saveReadEnabled && flashMode && flashReadState === flashEraseComplete
  val flashProgramWrite = saveWrite && flashMode && flashState === flashProgram
  val flashEraseStart = saveWrite && flashMode && flashState === flashCmd5 && (saveWrite30 || saveWrite10)
  val flashEraseDone = flashEraseActive && io.saveMemory.done && flashEraseRemaining === 1.U
  val flashImmediateWrite = saveWrite && flashMode && !flashProgramWrite && !flashEraseStart && !flashEraseActive
  val saveMemAccess = flashEraseActive || (io.req.enable && isSram && !saveReadDisabled && !isTiltRegionRead &&
    !flashAutoselectRead && !flashEraseCompleteRead && !flashImmediateWrite && !flashEraseStart)

  val timerWaitActive = RegInit(false.B)
  val timerWaitCounter = RegInit(0.U(3.W))
  when(!io.req.enable || !isDelayedTimerIo) {
    timerWaitActive := false.B
    timerWaitCounter := 0.U
  }.elsewhen(!timerWaitActive) {
    timerWaitActive := true.B
    timerWaitCounter := 7.U
  }.elsewhen(timerWaitCounter =/= 0.U) {
    timerWaitCounter := timerWaitCounter - 1.U
  }
  val timerWaitDone = !isDelayedTimerIo || (timerWaitActive && timerWaitCounter === 0.U)

  val registerSettle = RegInit(false.B)
  val registerSettleCounter = RegInit(0.U(3.W))
  val ioWriteSettleActive = RegInit(false.B)
  val ioWriteSettleStart = io.req.enable && !io.req.readNotWrite && isIo && !ioWriteSettleActive
  when(!io.req.enable) {
    ioWriteSettleActive := false.B
  }.elsewhen(ioWriteSettleStart) {
    ioWriteSettleActive := true.B
  }
  registerSettle := false.B
  when(registerSettleCounter =/= 0.U) {
    registerSettle := true.B
    registerSettleCounter := registerSettleCounter - 1.U
  }
  when(ioWriteSettleStart) {
    registerSettle := true.B
    registerSettleCounter := 7.U
  }

  val bios = Module(new Bios)
  bios.io.req := io.req
  bios.io.pcInBios := io.pcInBios
  bios.io.load.addr := io.biosLoad.addr
  bios.io.load.data := io.biosLoad.data
  bios.io.load.write := io.biosLoad.write

  val workRam = Module(new WorkRam)
  workRam.io.req := io.req

  val paletteRam = Module(new PaletteRam)
  paletteRam.io.req := io.req
  paletteRam.io.scanAddr := io.paletteScanAddr
  paletteRam.io.scanAddr2 := io.paletteObjScanAddr
  val vram = Module(new Vram)
  vram.io.req := io.req
  vram.io.scanAddr := io.vramScanAddr
  vram.io.scanAddr2 := io.vramObjScanAddr
  val oam = Module(new OamRam)
  oam.io.req := io.req
  oam.io.scanAddr := io.oamScanAddr
  oam.io.scanAddr2 := 0.U
  val displayRegs = Module(new DisplayRegs)
  displayRegs.io.req := io.req
  displayRegs.io.gbOn := !io.coreReset
  displayRegs.io.lockspeed := false.B
  displayRegs.io.newCycles := io.timerNewCycles
  displayRegs.io.newCyclesValid := io.timerNewCyclesValid
  val displayMode = displayRegs.io.state.dispcnt(2, 0)
  val bg2EnableDelayReg = RegInit(0.U(3.W))
  val bg3EnableDelayReg = RegInit(0.U(3.W))
  when(displayRegs.io.state.dispcnt(10)) {
    bg2EnableDelayReg := Cat(bg2EnableDelayReg(1, 0), 1.U(1.W))
  }.otherwise {
    bg2EnableDelayReg := 0.U
  }
  when(displayRegs.io.state.dispcnt(11)) {
    bg3EnableDelayReg := Cat(bg3EnableDelayReg(1, 0), 1.U(1.W))
  }.otherwise {
    bg3EnableDelayReg := 0.U
  }
  val vramBlockMode = displayMode === 2.U && bg2EnableDelayReg(2) && bg3EnableDelayReg(2)
  displayRegs.io.vramBlockMode := vramBlockMode
  val vramBlocked = displayRegs.io.state.vramBlocked
  val vramLowWriteBlocked = isVram && !io.req.readNotWrite && !io.req.addr(16) && vramBlocked
  val vramWaitWriteActive = RegInit(false.B)
  val vramWaitWriteRequest = io.req.enable && isVram && !io.req.readNotWrite && !io.req.addr(16)
  io.vramCycle := vramWaitWriteActive && vramWaitWriteRequest && vramBlocked
  when(io.req.reset || !vramWaitWriteRequest || !vramBlocked) {
    vramWaitWriteActive := false.B
  }.otherwise {
    vramWaitWriteActive := true.B
  }
  vram.io.bitmapMode := displayMode >= 3.U && displayMode <= 5.U
  val soundRegs = Module(new SoundRegs)
  soundRegs.io.req := io.req
  val timerBlock = Module(new TimerBlock)
  timerBlock.io.gbOn := !io.coreReset
  timerBlock.io.req := io.req
  timerBlock.io.newCycles := io.timerNewCycles
  timerBlock.io.newCyclesValid := io.timerNewCyclesValid
  val soundDmaA = Module(new SoundDma)
  val soundDmaB = Module(new SoundDma)
  val soundCh1 = Module(new SoundSquareChannel(hasSweep = true))
  val soundCh2 = Module(new SoundSquareChannel(hasSweep = false))
  val soundCh3 = Module(new SoundWaveChannel)
  val soundCh4 = Module(new SoundNoiseChannel)
  soundRegs.io.ch1SoundOn := soundCh1.io.soundOn
  soundRegs.io.ch2SoundOn := soundCh2.io.soundOn
  soundRegs.io.ch3SoundOn := soundCh3.io.soundOn
  soundRegs.io.ch4SoundOn := soundCh4.io.soundOn
  soundDmaA.io.fifoWriteData := soundRegs.io.fifoAWriteData
  soundDmaA.io.fifoWriteEnable := soundRegs.io.fifoAWriteEnable
  soundDmaA.io.fifoByteEnable := soundRegs.io.fifoAByteEnable
  soundDmaA.io.coreReset := io.coreReset
  soundDmaA.io.settingsNew := soundRegs.io.soundCntHWritten
  soundDmaA.io.masterEnable := soundRegs.io.masterEnable
  soundDmaA.io.enableRight := soundRegs.io.dmaAEnableRight
  soundDmaA.io.enableLeft := soundRegs.io.dmaAEnableLeft
  soundDmaA.io.timerSelect := soundRegs.io.dmaATimerSelect
  soundDmaA.io.resetFifo := soundRegs.io.dmaAResetFifo
  soundDmaA.io.volumeHigh := soundRegs.io.dmaAVolumeHigh
  soundDmaA.io.timer0Tick := timerBlock.io.timer0Tick
  soundDmaA.io.timer1Tick := timerBlock.io.timer1Tick
  soundDmaB.io.fifoWriteData := soundRegs.io.fifoBWriteData
  soundDmaB.io.fifoWriteEnable := soundRegs.io.fifoBWriteEnable
  soundDmaB.io.fifoByteEnable := soundRegs.io.fifoBByteEnable
  soundDmaB.io.coreReset := io.coreReset
  soundDmaB.io.settingsNew := soundRegs.io.soundCntHWritten
  soundDmaB.io.masterEnable := soundRegs.io.masterEnable
  soundDmaB.io.enableRight := soundRegs.io.dmaBEnableRight
  soundDmaB.io.enableLeft := soundRegs.io.dmaBEnableLeft
  soundDmaB.io.timerSelect := soundRegs.io.dmaBTimerSelect
  soundDmaB.io.resetFifo := soundRegs.io.dmaBResetFifo
  soundDmaB.io.volumeHigh := soundRegs.io.dmaBVolumeHigh
  soundDmaB.io.timer0Tick := timerBlock.io.timer0Tick
  soundDmaB.io.timer1Tick := timerBlock.io.timer1Tick
  val psgCycleDivider = Module(new PsgCycleDivider)
  psgCycleDivider.io.newCycles := io.timerNewCycles
  psgCycleDivider.io.newCyclesValid := io.timerNewCyclesValid
  val psgNewCyclesValid = psgCycleDivider.io.tick
  val soundGbOn = RegNext(soundRegs.io.masterEnable && !io.coreReset, false.B)
  soundCh1.io.gbOn := soundGbOn
  soundCh1.io.coreReset := io.coreReset
  soundCh1.io.newCyclesValid := psgNewCyclesValid
  soundCh1.io.sweepShift := soundRegs.io.ch1SweepShift
  soundCh1.io.sweepDecrease := soundRegs.io.ch1SweepDecrease
  soundCh1.io.sweepTime := soundRegs.io.ch1SweepTime
  soundCh1.io.soundLength := soundRegs.io.ch1SoundLength
  soundCh1.io.waveDuty := soundRegs.io.ch1WaveDuty
  soundCh1.io.envelopeStepTime := soundRegs.io.ch1EnvelopeStepTime
  soundCh1.io.envelopeIncrease := soundRegs.io.ch1EnvelopeIncrease
  soundCh1.io.initialVolume := soundRegs.io.ch1InitialVolume
  soundCh1.io.frequency := soundRegs.io.ch1Frequency
  soundCh1.io.lengthEnable := soundRegs.io.ch1LengthEnable
  soundCh1.io.initial := soundRegs.io.ch1Initial
  soundCh1.io.soundLengthWritten := soundRegs.io.ch1SoundLengthWritten
  soundCh1.io.waveDutyWritten := soundRegs.io.ch1WaveDutyWritten
  soundCh1.io.initialVolumeWritten := soundRegs.io.ch1InitialVolumeWritten
  soundCh1.io.frequencyLowWritten := soundRegs.io.ch1FrequencyLowWritten
  soundCh1.io.frequencyHighWritten := soundRegs.io.ch1FrequencyHighWritten
  soundCh1.io.initialWritten := soundRegs.io.ch1InitialWritten
  soundCh2.io.gbOn := soundGbOn
  soundCh2.io.coreReset := io.coreReset
  soundCh2.io.newCyclesValid := psgNewCyclesValid
  soundCh2.io.sweepShift := 0.U
  soundCh2.io.sweepDecrease := false.B
  soundCh2.io.sweepTime := 0.U
  soundCh2.io.soundLength := soundRegs.io.ch2SoundLength
  soundCh2.io.waveDuty := soundRegs.io.ch2WaveDuty
  soundCh2.io.envelopeStepTime := soundRegs.io.ch2EnvelopeStepTime
  soundCh2.io.envelopeIncrease := soundRegs.io.ch2EnvelopeIncrease
  soundCh2.io.initialVolume := soundRegs.io.ch2InitialVolume
  soundCh2.io.frequency := soundRegs.io.ch2Frequency
  soundCh2.io.lengthEnable := soundRegs.io.ch2LengthEnable
  soundCh2.io.initial := soundRegs.io.ch2Initial
  soundCh2.io.soundLengthWritten := soundRegs.io.ch2SoundLengthWritten
  soundCh2.io.waveDutyWritten := soundRegs.io.ch2WaveDutyWritten
  soundCh2.io.initialVolumeWritten := soundRegs.io.ch2InitialVolumeWritten
  soundCh2.io.frequencyLowWritten := soundRegs.io.ch2FrequencyLowWritten
  soundCh2.io.frequencyHighWritten := soundRegs.io.ch2FrequencyHighWritten
  soundCh2.io.initialWritten := soundRegs.io.ch2InitialWritten
  soundCh3.io.gbOn := soundGbOn
  soundCh3.io.coreReset := io.coreReset
  soundCh3.io.newCyclesValid := psgNewCyclesValid
  soundCh3.io.waveRamDimension := soundRegs.io.ch3WaveRamDimension
  soundCh3.io.waveRamBank := soundRegs.io.ch3WaveRamBank
  soundCh3.io.channelEnable := soundRegs.io.ch3Enable
  soundCh3.io.soundLength := soundRegs.io.ch3SoundLength
  soundCh3.io.soundVolume := soundRegs.io.ch3SoundVolume
  soundCh3.io.forceVolume := soundRegs.io.ch3ForceVolume
  soundCh3.io.sampleRate := soundRegs.io.ch3SampleRate
  soundCh3.io.lengthEnable := soundRegs.io.ch3LengthEnable
  soundCh3.io.initial := soundRegs.io.ch3Initial
  soundCh3.io.waveRamBankWritten := soundRegs.io.ch3WaveRamBankWritten
  soundCh3.io.channelEnableWritten := soundRegs.io.ch3EnableWritten
  soundCh3.io.soundLengthWritten := soundRegs.io.ch3SoundLengthWritten
  soundCh3.io.soundVolumeWritten := soundRegs.io.ch3SoundVolumeWritten
  soundCh3.io.sampleRateWritten := soundRegs.io.ch3SampleRateWritten
  soundCh3.io.waveRam0 := soundRegs.io.waveRam0
  soundCh3.io.waveRam1 := soundRegs.io.waveRam1
  soundCh3.io.waveRam2 := soundRegs.io.waveRam2
  soundCh3.io.waveRam3 := soundRegs.io.waveRam3
  soundCh3.io.waveRam0Written := soundRegs.io.waveRam0Written
  soundCh3.io.waveRam1Written := soundRegs.io.waveRam1Written
  soundCh3.io.waveRam2Written := soundRegs.io.waveRam2Written
  soundCh3.io.waveRam3Written := soundRegs.io.waveRam3Written
  soundCh4.io.gbOn := soundGbOn
  soundCh4.io.coreReset := io.coreReset
  soundCh4.io.newCyclesValid := psgNewCyclesValid
  soundCh4.io.soundLength := soundRegs.io.ch4SoundLength
  soundCh4.io.envelopeStepTime := soundRegs.io.ch4EnvelopeStepTime
  soundCh4.io.envelopeIncrease := soundRegs.io.ch4EnvelopeIncrease
  soundCh4.io.initialVolume := soundRegs.io.ch4InitialVolume
  soundCh4.io.dividingRatio := soundRegs.io.ch4DividingRatio
  soundCh4.io.counterStepWidth := soundRegs.io.ch4CounterStepWidth
  soundCh4.io.shiftClockFrequency := soundRegs.io.ch4ShiftClockFrequency
  soundCh4.io.lengthEnable := soundRegs.io.ch4LengthEnable
  soundCh4.io.initial := soundRegs.io.ch4Initial
  soundCh4.io.soundLengthWritten := soundRegs.io.ch4SoundLengthWritten
  soundCh4.io.initialVolumeWritten := soundRegs.io.ch4InitialVolumeWritten
  soundCh4.io.dividingRatioWritten := soundRegs.io.ch4DividingRatioWritten
  soundCh4.io.initialWritten := soundRegs.io.ch4InitialWritten
  val keypadRegs = Module(new KeypadRegs)
  keypadRegs.io.req := io.req
  keypadRegs.io.keypad := io.keypad
  val serialBlock = Module(new SerialBlock)
  serialBlock.io.req := io.req
  serialBlock.io.newCycles := io.timerNewCycles
  serialBlock.io.newCyclesValid := io.timerNewCyclesValid
  val systemRegs = Module(new SystemRegs)
  systemRegs.io.req := io.req
  systemRegs.io.irqLineFlags := io.irqLineFlags | displayRegs.io.irqFlags | keypadRegs.io.irqFlags |
    timerBlock.io.irqFlags | serialBlock.io.irqFlags

  val romLineAddr = io.req.addr(24, 3)
  val romLineBufferAddr = RegInit(Fill(22, 1.U(1.W)))
  val romLineBufferData = RegInit(0.U(64.W))
  val romLineBufferHit = romLineBufferAddr === romLineAddr
  val romLineBufferHalfHit = romLineBufferHit && io.req.access === AccessSize.halfword && !io.req.addr(0)
  val romLineBufferWordHit = romLineBufferHit && io.req.access === AccessSize.word && io.req.addr(1, 0) === 0.U
  val romLineBufferRead = romRead && (romLineBufferHalfHit || romLineBufferWordHit)
  val romBufferedWord = Mux(io.req.addr(2), romLineBufferData(63, 32), romLineBufferData(31, 0))

  when(io.req.reset) {
    romLineBufferAddr := Fill(22, 1.U(1.W))
  }.elsewhen(romRead && io.rom.done && !romLineBufferRead) {
    romLineBufferAddr := romLineAddr
    romLineBufferData := Mux(
      io.req.addr(2),
      Cat(io.rom.data, io.rom.secondDword),
      Cat(io.rom.secondDword, io.rom.data)
    )
  }

  io.rom.enable := romRead && !romLineBufferRead
  io.rom.addr := Mux(
    io.memoryRemap,
    Cat(0.U(5.W), io.req.addr(19, 2), 0.U(2.W)),
    Cat(io.req.addr(24, 2), 0.U(2.W))
  )
  io.gpio.readEna := isRead && isGpio
  io.gpio.writeEna := io.req.enable && !io.req.readNotWrite && isGpio
  io.gpio.addr := io.req.addr(3, 1) - 2.U
  io.gpio.dout := io.req.writeData(3, 0)
  val flashSaveReadData = Mux(flashEraseActive, "hff".U(32.W), Cat(0.U(24.W), io.req.writeData(7, 0)))
  val flashSaveAddr = Mux(
    flashEraseActive,
    Cat(0.U(9.W), flashEraseAddr),
    Mux(flashMode, Cat(0.U(9.W), flashBank, saveAddr16), Cat(0.U(10.W), saveAddr16))
  )
  io.saveMemory.readData := Mux(eepromWriteByteReady, Cat(0.U(24.W), eepromNextBuffer), flashSaveReadData)
  io.saveMemory.addr := Mux(eepromSaveAccess, eepromSaveAddr, flashSaveAddr)
  io.saveMemory.readNotWrite := Mux(eepromSaveAccess, eepromReadData, io.req.readNotWrite && !flashEraseActive)
  io.saveMemory.enable := saveMemAccess || eepromSaveAccess
  io.saveEeprom := eepromSaveAccess
  io.saveSram := saveMemAccess && !flashMode
  io.saveFlash := flashProgramWrite || flashEraseActive

  val byteLane = io.req.addr(1, 0)
  val afterPakData = Cat(io.req.addr(16, 2), 1.U(1.W), io.req.addr(16, 2), 0.U(1.W))
  val romReadWord = Mux(romAfterPak, afterPakData, Mux(romLineBufferRead, romBufferedWord, io.rom.data))
  val readData = WorkRamReadData.rotate(romReadWord, byteLane, io.req.access)
  val saveReadByte = io.saveMemory.writeData(7, 0)
  val flashManufacturerId = Mux(io.cartFlash1m, "h62".U(8.W), "h32".U(8.W))
  val flashDeviceId = Mux(io.cartFlash1m, "h13".U(8.W), "h1b".U(8.W))
  val flashAutoselectByte = MuxLookup(saveAddr(7, 0), 0.U(8.W))(
    Seq(
      0.U -> flashManufacturerId,
      1.U -> flashDeviceId
    )
  )
  val selectedSaveReadByte = Mux(flashEraseCompleteRead, "hff".U, Mux(flashAutoselectRead, flashAutoselectByte, saveReadByte))
  val saveReadData = MuxLookup(io.req.access, Fill(4, saveReadByte))(
    Seq(
      AccessSize.byte -> Cat(0.U(24.W), selectedSaveReadByte),
      AccessSize.halfword -> Cat(0.U(16.W), selectedSaveReadByte, selectedSaveReadByte),
      AccessSize.word -> Fill(4, selectedSaveReadByte)
    )
  )
  val tiltX = ((0x3a0.S(13.W) + io.analogTiltX.pad(13)).asUInt)(11, 0)
  val tiltY = ((0x3a0.S(13.W) + io.analogTiltY.pad(13)).asUInt)(11, 0)
  val tiltReadData = MuxLookup(saveAddr, 0.U(32.W))(
    Seq(
      "he008200".U(28.W) -> Cat(0.U(24.W), tiltX(7, 0)),
      "he008300".U(28.W) -> Cat(0.U(24.W), 1.U(1.W), 0.U(3.W), tiltX(11, 8)),
      "he008400".U(28.W) -> Cat(0.U(24.W), tiltY(7, 0)),
      "he008500".U(28.W) -> Cat(0.U(28.W), tiltY(11, 8))
    )
  )

  val mappedReadData =
    Mux(
      isBios,
      bios.io.resp.readData,
      Mux(
        isGpio,
        Cat(0.U(28.W), io.gpio.din),
        Mux(
        isGamePakRom,
        readData,
        Mux(
          isEeprom,
          eepromReadResponse,
          Mux(
          isSram,
          Mux(isTiltRegionRead, tiltReadData, saveReadData),
          Mux(
            isIo,
            Mux(
              isDisplayIo,
              displayRegs.io.resp.readData,
              Mux(
                isSoundIo,
                soundRegs.io.resp.readData,
                Mux(
                  isTimerIo,
                  timerBlock.io.resp.readData,
                  Mux(
                    isKeypadIo,
                    keypadRegs.io.resp.readData,
                    Mux(isSerialIo, serialBlock.io.resp.readData, systemRegs.io.resp.readData)
                  )
                )
              )
            ),
            Mux(
              isPalette,
              paletteRam.io.resp.readData,
              Mux(isVram, vram.io.resp.readData, Mux(isOam, oam.io.resp.readData, workRam.io.resp.readData))
            )
          )
          )
        )
        )
      )
    )
  val displayOpenBus = isDisplayIo && displayRegs.io.resp.unread
  val soundOpenBus = isSoundIo && soundRegs.io.resp.unread
  val systemOpenBus = isIo && !isDisplayIo && !isSoundIo && !isTimerIo && !isKeypadIo && !isSerialIo && systemRegs.io.resp.unread
  val openBusResponse = (isUnmapped && isRead) || saveReadDisabled || isReservedIo || displayOpenBus || soundOpenBus || (isSerialIo && serialBlock.io.resp.unread) || systemOpenBus
  val openBusSource = Mux(io.lastAccessDma, io.lastReadDma, io.lastRead)
  val openBusReadData = WorkRamReadData.rotate(openBusSource, io.req.addr(1, 0), io.req.access)
  val stateIdle = 0.U(32.W)
  val stateReadBios = 1.U(32.W)
  val stateReadSmallRam = 2.U(32.W)
  val stateReadPaletteRam = 3.U(32.W)
  val stateReadVram = 5.U(32.W)
  val stateReadOamRam = 7.U(32.W)
  val stateWaitGbBus = 9.U(32.W)
  val stateWaitProcBus = 10.U(32.W)
  val stateWaitSdram = 11.U(32.W)
  val stateReadAfterPak = 12.U(32.W)
  val stateReadUnreadable = 13.U(32.W)
  val stateReadGpio = 15.U(32.W)
  val stateWaitWramReadModifyWrite = 16.U(32.W)
  val stateWriteWramLarge = 17.U(32.W)
  val stateWriteWramSmall = 18.U(32.W)
  val stateWriteReg = 19.U(32.W)
  val stateWritePalette = 20.U(32.W)
  val stateWriteVram = 21.U(32.W)
  val stateVramWaitWrite = 22.U(32.W)
  val stateWriteOam = 23.U(32.W)
  val stateEepromRead = 24.U(32.W)
  val stateEepromWaitRead = 25.U(32.W)
  val stateEepromWrite = 26.U(32.W)
  val stateFlashRead = 27.U(32.W)
  val stateFlashWaitRead = 28.U(32.W)
  val stateFlashSramWriteDecide1 = 29.U(32.W)
  val stateSramWrite = 31.U(32.W)
  val stateFlashWrite = 32.U(32.W)
  val stateFlashBlockWait = 34.U(32.W)

  val debugState = WireDefault(stateIdle)
  when(flashEraseActive) {
    debugState := stateFlashBlockWait
  }.elsewhen(io.req.enable) {
    when(io.req.readNotWrite) {
      when(openBusResponse) {
        debugState := stateReadUnreadable
      }.elsewhen(isBios) {
        debugState := stateReadBios
      }.elsewhen(region === "h2".U) {
        debugState := stateWaitProcBus
      }.elsewhen(region === "h3".U) {
        debugState := stateReadSmallRam
      }.elsewhen(isIo) {
        debugState := stateWaitGbBus
      }.elsewhen(isPalette) {
        debugState := stateReadPaletteRam
      }.elsewhen(isVram) {
        debugState := stateReadVram
      }.elsewhen(isOam) {
        debugState := stateReadOamRam
      }.elsewhen(isGpio) {
        debugState := stateReadGpio
      }.elsewhen(romAfterPak) {
        debugState := stateReadAfterPak
      }.elsewhen(romRead && !romLineBufferRead) {
        debugState := stateWaitSdram
      }.elsewhen(isEeprom) {
        debugState := Mux(eepromSaveAccess && !io.saveMemory.done, stateEepromWaitRead, stateEepromRead)
      }.elsewhen(isSram) {
        debugState := Mux(
          isTiltRegionRead || flashAutoselectRead || flashEraseCompleteRead,
          stateFlashRead,
          Mux(saveMemAccess && !io.saveMemory.done, stateFlashWaitRead, stateFlashRead)
        )
      }
    }.otherwise {
      when(region === "h2".U) {
        debugState := Mux(io.req.access === AccessSize.word, stateWriteWramLarge, stateWaitWramReadModifyWrite)
      }.elsewhen(region === "h3".U) {
        debugState := stateWriteWramSmall
      }.elsewhen(isIo) {
        debugState := stateWriteReg
      }.elsewhen(isPalette) {
        debugState := stateWritePalette
      }.elsewhen(isVram) {
        debugState := Mux(vramLowWriteBlocked, stateVramWaitWrite, stateWriteVram)
      }.elsewhen(isOam) {
        debugState := stateWriteOam
      }.elsewhen(isEeprom) {
        debugState := Mux(eepromSaveAccess && !io.saveMemory.done, stateWaitProcBus, stateEepromWrite)
      }.elsewhen(isSram) {
        debugState := Mux(
          flashEraseActive,
          stateFlashBlockWait,
          Mux(
            flashProgramWrite || flashImmediateWrite || flashEraseStart,
            stateFlashWrite,
            Mux(flashMode, stateFlashSramWriteDecide1, stateSramWrite)
          )
        )
      }
    }
  }
  io.debugState := debugState
  io.resp.readData := Mux(openBusResponse, openBusReadData, mappedReadData)
  io.resp.done := Mux(
    isBios,
    bios.io.resp.done,
    Mux(
      isGpio,
      Mux(isRead, io.gpio.done, io.req.enable),
      Mux(
      isGamePakRom,
        Mux(isRead, Mux(romAfterPak || romLineBufferRead, true.B, romRead && io.rom.done), io.req.enable),
      Mux(
        isEeprom,
        eepromDone,
        Mux(
        isSram,
        Mux(
          saveReadDisabled,
          io.req.enable,
          Mux(
          isTiltRegionRead || flashAutoselectRead || flashEraseCompleteRead || flashImmediateWrite || flashEraseDone,
          true.B,
          saveMemAccess && io.saveMemory.done && !flashEraseActive
          )
        ),
        Mux(
          isReservedIo,
          io.req.enable,
          Mux(
            isIo,
            Mux(
              isDisplayIo,
              Mux(displayRegs.io.resp.unread, io.req.enable, displayRegs.io.resp.done),
              Mux(
                isSoundIo,
                Mux(soundRegs.io.resp.unread, io.req.enable, soundRegs.io.resp.done),
                Mux(
                  isTimerIo,
                  timerBlock.io.resp.done && timerWaitDone,
                  Mux(
                    isKeypadIo,
                    keypadRegs.io.resp.done,
                    Mux(
                      isSerialIo,
                      Mux(serialBlock.io.resp.unread, io.req.enable, serialBlock.io.resp.done),
                      Mux(systemRegs.io.resp.unread, io.req.enable, systemRegs.io.resp.done)
                    )
                  )
                )
              )
            ),
            Mux(
              isPalette,
              paletteRam.io.resp.done,
              Mux(isVram, vram.io.resp.done && !vramLowWriteBlocked, Mux(isOam, oam.io.resp.done, Mux(isWorkRam, workRam.io.resp.done, io.req.enable)))
            )
          )
        )
        )
      )
      )
    )
  )
  io.resp.unread := openBusResponse
  when(eepromWrite && eepromDone) {
    switch(eepromMode) {
      is(eepromIdle) {
        eepromMode := eepromAddressMode
        eepromBits := 1.U
        eepromAddress := 0.U
        eepromByte := 0.U
        eepromBuffer := 0.U
      }
      is(eepromAddressMode) {
        when(eepromBits === 1.U) {
          eepromRnw := eepromWriteBit
        }.elsewhen(eepromCaptureAddress) {
          eepromAddress := Cat(eepromAddress(8, 0), eepromWriteBit)
        }
        when(eepromAddressDone) {
          eepromBits := 0.U
          eepromByte := 0.U
          eepromBuffer := 0.U
          when(eepromRnw) {
            eepromMode := eepromReadDummy
          }.otherwise {
            eepromMode := eepromWriteDataMode
          }
        }.otherwise {
          eepromBits := eepromBits + 1.U
        }
      }
      is(eepromWriteDataMode) {
        eepromBuffer := eepromNextBuffer
        when(eepromWriteByteReady) {
          eepromByte := eepromByte + 1.U
        }
        when(eepromBits === 63.U) {
          eepromMode := eepromIdle
          eepromBits := 0.U
          eepromByte := 0.U
        }.otherwise {
          eepromBits := eepromBits + 1.U
        }
      }
      is(eepromReadDummy) {
        eepromMode := eepromIdle
      }
      is(eepromReadDataMode) {
        eepromMode := eepromIdle
      }
    }
  }
  when(isRead && isEeprom && eepromDone) {
    switch(eepromMode) {
      is(eepromReadDummy) {
        when(eepromBits === 3.U) {
          eepromMode := eepromReadDataMode
          eepromBits := 0.U
          eepromByte := 0.U
        }.otherwise {
          eepromBits := eepromBits + 1.U
        }
      }
      is(eepromReadDataMode) {
        when(eepromBits(2, 0) === 7.U) {
          eepromByte := eepromByte + 1.U
        }
        when(eepromBits === 63.U) {
          eepromMode := eepromIdle
          eepromBits := 0.U
          eepromByte := 0.U
        }.otherwise {
          eepromBits := eepromBits + 1.U
        }
      }
    }
  }
  when(saveWrite) {
    when(!flashSramDecided) {
      flashSramDecided := true.B
      when(firstFlashDetect) {
        flashNotSram := true.B
      }
    }
    when(flashMode && !flashEraseActive) {
      switch(flashState) {
        is(flashReadArray) {
          when(saveAddr5555 && saveWriteAa) {
            flashState := flashCmd1
          }
        }
        is(flashCmd1) {
          when(saveAddr2aaa && saveWrite55) {
            flashState := flashCmd2
          }.otherwise {
            flashState := flashReadArray
          }
        }
        is(flashCmd2) {
          when(saveAddr5555) {
            when(saveWrite90) {
              flashState := flashAutoselect
              flashReadState := flashAutoselect
            }.elsewhen(saveWrite80) {
              flashState := flashCmd3
            }.elsewhen(saveWriteF0) {
              flashState := flashReadArray
              flashReadState := flashReadArray
            }.elsewhen(saveWriteA0) {
              flashState := flashProgram
            }.elsewhen(saveWriteB0 && io.cartFlash1m) {
              flashState := flashSetBank
            }.otherwise {
              flashState := flashReadArray
              flashReadState := flashReadArray
            }
          }.otherwise {
            flashState := flashReadArray
            flashReadState := flashReadArray
          }
        }
        is(flashAutoselect) {
          when(saveWriteF0) {
            flashState := flashReadArray
            flashReadState := flashReadArray
          }.elsewhen(saveAddr5555 && saveWriteAa) {
            flashState := flashCmd1
          }.otherwise {
            flashState := flashReadArray
            flashReadState := flashReadArray
          }
        }
        is(flashCmd3) {
          when(saveAddr5555 && saveWriteAa) {
            flashState := flashCmd4
          }.otherwise {
            flashState := flashReadArray
            flashReadState := flashReadArray
          }
        }
        is(flashCmd4) {
          when(saveAddr2aaa && saveWrite55) {
            flashState := flashCmd5
          }.otherwise {
            flashState := flashReadArray
            flashReadState := flashReadArray
          }
        }
        is(flashCmd5) {
          when(saveWrite30) {
            flashEraseActive := true.B
            flashEraseAddr := Cat(flashBank, io.req.addr(15, 12), 0.U(12.W))
            flashEraseRemaining := 4096.U
            flashState := flashReadArray
            flashReadState := flashEraseComplete
          }.elsewhen(saveWrite10) {
            flashEraseActive := true.B
            flashEraseAddr := 0.U
            flashEraseRemaining := 131072.U
            flashState := flashReadArray
            flashReadState := flashEraseComplete
          }.otherwise {
            flashState := flashReadArray
            flashReadState := flashReadArray
          }
        }
        is(flashProgram) {
          when(io.saveMemory.done) {
            flashState := flashReadArray
            flashReadState := flashReadArray
          }
        }
        is(flashSetBank) {
          when(saveAddr0000) {
            flashBank := saveWriteByte(0)
          }
          flashState := flashReadArray
          flashReadState := flashReadArray
        }
      }
    }
  }
  when(flashEraseActive && io.saveMemory.done) {
    when(flashEraseRemaining === 1.U) {
      flashEraseActive := false.B
      flashEraseRemaining := 0.U
      flashState := flashReadArray
    }.otherwise {
      flashEraseAddr := flashEraseAddr + 1.U
      flashEraseRemaining := flashEraseRemaining - 1.U
    }
  }
  when(flashEraseCompleteRead) {
    flashState := flashReadArray
    flashReadState := flashReadArray
  }
  io.irqFlags := systemRegs.io.irqFlags
  io.irqWake := systemRegs.io.irqWake
  io.irqPending := systemRegs.io.irqPending
  io.irqEnable := systemRegs.io.irqEnable
  io.irqMasterEnable := systemRegs.io.irqMasterEnable
  io.waitCnt := systemRegs.io.waitCnt
  io.waitCntUpdate := systemRegs.io.waitCntWritten
  io.settle := registerSettle
  io.halt := systemRegs.io.halt
  io.displayDebug := displayRegs.io.debug
  io.timerDebug0 := timerBlock.io.debug0
  io.timerDebug1 := timerBlock.io.debug1
  io.timerDebug2 := timerBlock.io.debug2
  io.timerDebug3 := timerBlock.io.debug3
  io.timer0Tick := timerBlock.io.timer0Tick
  io.timer1Tick := timerBlock.io.timer1Tick
  io.soundDmaReq := Cat(soundDmaB.io.dmaReq, soundDmaA.io.dmaReq)
  io.soundFifoCount := Cat(soundDmaB.io.fifoCount, soundDmaA.io.fifoCount)
  def trunc16(value: SInt): SInt = value.asUInt(15, 0).asSInt
  def divPow2TowardZero(value: SInt, shift: Int): SInt = {
    val divisor = 1 << shift
    val adjusted = Mux(value < 0.S, value + (divisor - 1).S(value.getWidth.W), value)
    (adjusted >> shift).asSInt
  }

  val soundMix1Left = RegInit(0.S(16.W))
  val soundMix1Right = RegInit(0.S(16.W))
  val soundMix2Left = RegInit(0.S(16.W))
  val soundMix2Right = RegInit(0.S(16.W))
  val soundMix3Left = RegInit(0.S(16.W))
  val soundMix3Right = RegInit(0.S(16.W))
  val soundMix4Left = RegInit(0.S(16.W))
  val soundMix4Right = RegInit(0.S(16.W))
  val soundMix14Left = RegInit(0.S(16.W))
  val soundMix14Right = RegInit(0.S(16.W))
  val soundMix5Left = RegInit(0.S(16.W))
  val soundMix5Right = RegInit(0.S(16.W))
  val soundMix6Left = RegInit(0.S(16.W))
  val soundMix6Right = RegInit(0.S(16.W))
  val soundMix7Left = RegInit(0.S(16.W))
  val soundMix7Right = RegInit(0.S(16.W))
  val soundMix8Left = RegInit(0.S(16.W))
  val soundMix8Right = RegInit(0.S(16.W))

  soundMix1Left := Mux(soundCh1.io.soundOn && soundRegs.io.psgCh1EnableLeft, soundCh1.io.soundOut, 0.S(16.W))
  soundMix1Right := Mux(soundCh1.io.soundOn && soundRegs.io.psgCh1EnableRight, soundCh1.io.soundOut, 0.S(16.W))
  soundMix2Left := Mux(soundCh2.io.soundOn && soundRegs.io.psgCh2EnableLeft, trunc16(soundMix1Left +& soundCh2.io.soundOut), soundMix1Left)
  soundMix2Right := Mux(soundCh2.io.soundOn && soundRegs.io.psgCh2EnableRight, trunc16(soundMix1Right +& soundCh2.io.soundOut), soundMix1Right)
  soundMix3Left := Mux(soundCh3.io.soundOn && soundRegs.io.psgCh3EnableLeft, trunc16(soundMix2Left +& soundCh3.io.soundOut), soundMix2Left)
  soundMix3Right := Mux(soundCh3.io.soundOn && soundRegs.io.psgCh3EnableRight, trunc16(soundMix2Right +& soundCh3.io.soundOut), soundMix2Right)
  soundMix4Left := Mux(soundCh4.io.soundOn && soundRegs.io.psgCh4EnableLeft, trunc16(soundMix3Left +& soundCh4.io.soundOut), soundMix3Left)
  soundMix4Right := Mux(soundCh4.io.soundOn && soundRegs.io.psgCh4EnableRight, trunc16(soundMix3Right +& soundCh4.io.soundOut), soundMix3Right)
  val psgVolumeLeft = Cat(0.U(1.W), soundRegs.io.psgVolumeLeft).asSInt
  val psgVolumeRight = Cat(0.U(1.W), soundRegs.io.psgVolumeRight).asSInt
  soundMix14Left := trunc16(soundMix4Left * psgVolumeLeft)
  soundMix14Right := trunc16(soundMix4Right * psgVolumeRight)
  soundMix5Left := MuxLookup(soundRegs.io.psgMixVolume, 0.S(16.W))(
    Seq(
      0.U -> divPow2TowardZero(soundMix14Left, 2),
      1.U -> divPow2TowardZero(soundMix14Left, 1),
      2.U -> soundMix14Left
    )
  )
  soundMix5Right := MuxLookup(soundRegs.io.psgMixVolume, 0.S(16.W))(
    Seq(
      0.U -> divPow2TowardZero(soundMix14Right, 2),
      1.U -> divPow2TowardZero(soundMix14Right, 1),
      2.U -> soundMix14Right
    )
  )
  soundMix6Left := Mux(soundDmaA.io.soundOn, trunc16(soundMix5Left -& soundDmaA.io.soundOutLeft.asSInt), soundMix5Left)
  soundMix6Right := Mux(soundDmaA.io.soundOn, trunc16(soundMix5Right -& soundDmaA.io.soundOutRight.asSInt), soundMix5Right)
  soundMix7Left := Mux(soundDmaB.io.soundOn, trunc16(soundMix6Left -& soundDmaB.io.soundOutLeft.asSInt), soundMix6Left)
  soundMix7Right := Mux(soundDmaB.io.soundOn, trunc16(soundMix6Right -& soundDmaB.io.soundOutRight.asSInt), soundMix6Right)
  soundMix8Left := soundMix7Left
  soundMix8Right := soundMix7Right
  io.audioLeft := Mux(soundRegs.io.masterEnable, (soundMix8Left << 4).asUInt(15, 0), 0.U)
  io.audioRight := Mux(soundRegs.io.masterEnable, (soundMix8Right << 4).asUInt(15, 0), 0.U)
  io.displayState := displayRegs.io.state
  io.vramScanReadData := vram.io.scanReadData
  io.vramScanReadValid := vram.io.scanReadValid
  io.vramObjScanReadData := vram.io.scanReadData2
  io.vramObjScanReadValid := vram.io.scanReadValid2
  io.paletteScanReadData := paletteRam.io.scanReadData
  io.paletteScanReadValid := paletteRam.io.scanReadValid
  io.paletteObjScanReadData := paletteRam.io.scanReadData2
  io.paletteObjScanReadValid := paletteRam.io.scanReadValid2
  io.paletteBackdropColor := paletteRam.io.backdropColor
  io.oamScanReadData := oam.io.scanReadData
  io.oamScanReadValid := oam.io.scanReadValid
}
