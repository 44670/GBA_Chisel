package gba

import _root_.circt.stage.ChiselStage
import java.nio.charset.StandardCharsets
import java.nio.file.Files
import java.nio.file.Path
import gba.apu.SoundDmaCheck
import gba.apu.SoundNoiseChannelCheck
import gba.apu.PsgCycleDividerCheck
import gba.apu.SoundSquareChannelCheck
import gba.apu.SoundWaveChannelCheck
import gba.cart.GpioPeripheralCheck
import gba.common.ProcBusHoldCheck
import gba.cpu.ArmAluCheck
import gba.cpu.ArmBranchCheck
import gba.cpu.ArmConditionCheck
import gba.cpu.ArmDataProcessingDecodeCheck
import gba.cpu.ArmDataProcessingExecuteCheck
import gba.cpu.ArmImmediateCheck
import gba.cpu.ArmShifterCheck
import gba.cpu.GbaCpu
import gba.cpu.CpuRegisterFileCheck
import gba.dma.DmaControllerCheck
import gba.mem.CacheCheck
import gba.mem.CacheSoftmapCheck
import gba.mem.MemoryMux
import gba.mem.MaskedRamCheck
import gba.mem.PaletteRamCheck
import gba.mem.OamRamCheck
import gba.mem.VramCheck
import gba.mem.WorkRamCheck
import gba.mem.SyncFifoCheck
import gba.mem.SyncFifoNearZeroCheck
import gba.mem.SyncRamCheck
import gba.mem.SyncRamDualByteEnableCheck
import gba.mem.SyncRamDualCheck
import gba.mem.SyncRamDualNotPow2Check
import gba.cpu.ThumbAluDecodeCheck
import gba.cpu.ThumbBranchDecodeCheck
import gba.cpu.ThumbFormat0DecodeCheck
import gba.cpu.ThumbImmediateDecodeCheck
import gba.gpu.BitmapRendererCheck
import gba.gpu.ColorEffectsCheck
import gba.gpu.DrawerMergeCheck
import gba.gpu.ObjOverlayBufferCheck
import gba.gpu.ObjRendererCheck
import gba.mem.BiosCheck
import gba.reg.DisplayRegsCheck
import gba.reg.KeypadRegsCheck
import gba.reg.ProcRegCheck
import gba.reg.SoundRegsCheck
import gba.reg.SystemRegsCheck
import gba.serial.SerialBlockCheck
import gba.timer.TimerBlockCheck
import scala.sys.process.Process

object Elaborate extends App {
  val generatedDir = Path.of("generated")
  val intermediateDir = Path.of("target", "elaborate")
  Files.createDirectories(generatedDir)
  Files.createDirectories(intermediateDir)

  val firrtlPath = intermediateDir.resolve("GbaTop.fir")
  val verilogPath = generatedDir.resolve("GbaTop.v")
  val memoryFirrtlPath = intermediateDir.resolve("MemoryMux.fir")
  val memoryVerilogPath = generatedDir.resolve("MemoryMux.v")
  val cacheFirrtlPath = intermediateDir.resolve("CacheCheck.fir")
  val cacheVerilogPath = generatedDir.resolve("CacheCheck.v")
  val cacheSoftmapFirrtlPath = intermediateDir.resolve("CacheSoftmapCheck.fir")
  val cacheSoftmapVerilogPath = generatedDir.resolve("CacheSoftmapCheck.v")
  val procBusHoldFirrtlPath = intermediateDir.resolve("ProcBusHoldCheck.fir")
  val procBusHoldVerilogPath = generatedDir.resolve("ProcBusHoldCheck.v")
  val procRegFirrtlPath = intermediateDir.resolve("ProcRegCheck.fir")
  val procRegVerilogPath = generatedDir.resolve("ProcRegCheck.v")
  val maskedRamFirrtlPath = intermediateDir.resolve("MaskedRamCheck.fir")
  val maskedRamVerilogPath = generatedDir.resolve("MaskedRamCheck.v")
  val workRamFirrtlPath = intermediateDir.resolve("WorkRamCheck.fir")
  val workRamVerilogPath = generatedDir.resolve("WorkRamCheck.v")
  val paletteRamFirrtlPath = intermediateDir.resolve("PaletteRamCheck.fir")
  val paletteRamVerilogPath = generatedDir.resolve("PaletteRamCheck.v")
  val vramFirrtlPath = intermediateDir.resolve("VramCheck.fir")
  val vramVerilogPath = generatedDir.resolve("VramCheck.v")
  val oamRamFirrtlPath = intermediateDir.resolve("OamRamCheck.fir")
  val oamRamVerilogPath = generatedDir.resolve("OamRamCheck.v")
  val biosFirrtlPath = intermediateDir.resolve("BiosCheck.fir")
  val biosVerilogPath = generatedDir.resolve("BiosCheck.v")
  val syncFifoFirrtlPath = intermediateDir.resolve("SyncFifoCheck.fir")
  val syncFifoVerilogPath = generatedDir.resolve("SyncFifoCheck.v")
  val syncFifoNearZeroFirrtlPath = intermediateDir.resolve("SyncFifoNearZeroCheck.fir")
  val syncFifoNearZeroVerilogPath = generatedDir.resolve("SyncFifoNearZeroCheck.v")
  val syncRamFirrtlPath = intermediateDir.resolve("SyncRamCheck.fir")
  val syncRamVerilogPath = generatedDir.resolve("SyncRamCheck.v")
  val syncRamDualFirrtlPath = intermediateDir.resolve("SyncRamDualCheck.fir")
  val syncRamDualVerilogPath = generatedDir.resolve("SyncRamDualCheck.v")
  val syncRamDualNotPow2FirrtlPath = intermediateDir.resolve("SyncRamDualNotPow2Check.fir")
  val syncRamDualNotPow2VerilogPath = generatedDir.resolve("SyncRamDualNotPow2Check.v")
  val syncRamDualByteEnableFirrtlPath = intermediateDir.resolve("SyncRamDualByteEnableCheck.fir")
  val syncRamDualByteEnableVerilogPath = generatedDir.resolve("SyncRamDualByteEnableCheck.v")
  val dmaControllerFirrtlPath = intermediateDir.resolve("DmaControllerCheck.fir")
  val dmaControllerVerilogPath = generatedDir.resolve("DmaControllerCheck.v")
  val cpuFirrtlPath = intermediateDir.resolve("GbaCpu.fir")
  val cpuVerilogPath = generatedDir.resolve("GbaCpu.v")
  val cpuRegisterFileFirrtlPath = intermediateDir.resolve("CpuRegisterFileCheck.fir")
  val cpuRegisterFileVerilogPath = generatedDir.resolve("CpuRegisterFileCheck.v")
  val thumbAluDecodeFirrtlPath = intermediateDir.resolve("ThumbAluDecodeCheck.fir")
  val thumbAluDecodeVerilogPath = generatedDir.resolve("ThumbAluDecodeCheck.v")
  val thumbBranchDecodeFirrtlPath = intermediateDir.resolve("ThumbBranchDecodeCheck.fir")
  val thumbBranchDecodeVerilogPath = generatedDir.resolve("ThumbBranchDecodeCheck.v")
  val thumbFormat0DecodeFirrtlPath = intermediateDir.resolve("ThumbFormat0DecodeCheck.fir")
  val thumbFormat0DecodeVerilogPath = generatedDir.resolve("ThumbFormat0DecodeCheck.v")
  val thumbImmediateDecodeFirrtlPath = intermediateDir.resolve("ThumbImmediateDecodeCheck.fir")
  val thumbImmediateDecodeVerilogPath = generatedDir.resolve("ThumbImmediateDecodeCheck.v")
  val armConditionFirrtlPath = intermediateDir.resolve("ArmConditionCheck.fir")
  val armConditionVerilogPath = generatedDir.resolve("ArmConditionCheck.v")
  val armBranchFirrtlPath = intermediateDir.resolve("ArmBranchCheck.fir")
  val armBranchVerilogPath = generatedDir.resolve("ArmBranchCheck.v")
  val armDataProcessingFirrtlPath = intermediateDir.resolve("ArmDataProcessingDecodeCheck.fir")
  val armDataProcessingVerilogPath = generatedDir.resolve("ArmDataProcessingDecodeCheck.v")
  val armDataProcessingExecuteFirrtlPath = intermediateDir.resolve("ArmDataProcessingExecuteCheck.fir")
  val armDataProcessingExecuteVerilogPath = generatedDir.resolve("ArmDataProcessingExecuteCheck.v")
  val armImmediateFirrtlPath = intermediateDir.resolve("ArmImmediateCheck.fir")
  val armImmediateVerilogPath = generatedDir.resolve("ArmImmediateCheck.v")
  val armAluFirrtlPath = intermediateDir.resolve("ArmAluCheck.fir")
  val armAluVerilogPath = generatedDir.resolve("ArmAluCheck.v")
  val armShifterFirrtlPath = intermediateDir.resolve("ArmShifterCheck.fir")
  val armShifterVerilogPath = generatedDir.resolve("ArmShifterCheck.v")
  val systemRegsFirrtlPath = intermediateDir.resolve("SystemRegsCheck.fir")
  val systemRegsVerilogPath = generatedDir.resolve("SystemRegsCheck.v")
  val displayRegsFirrtlPath = intermediateDir.resolve("DisplayRegsCheck.fir")
  val displayRegsVerilogPath = generatedDir.resolve("DisplayRegsCheck.v")
  val keypadRegsFirrtlPath = intermediateDir.resolve("KeypadRegsCheck.fir")
  val keypadRegsVerilogPath = generatedDir.resolve("KeypadRegsCheck.v")
  val timerBlockFirrtlPath = intermediateDir.resolve("TimerBlockCheck.fir")
  val timerBlockVerilogPath = generatedDir.resolve("TimerBlockCheck.v")
  val serialBlockFirrtlPath = intermediateDir.resolve("SerialBlockCheck.fir")
  val serialBlockVerilogPath = generatedDir.resolve("SerialBlockCheck.v")
  val soundRegsFirrtlPath = intermediateDir.resolve("SoundRegsCheck.fir")
  val soundRegsVerilogPath = generatedDir.resolve("SoundRegsCheck.v")
  val soundDmaFirrtlPath = intermediateDir.resolve("SoundDmaCheck.fir")
  val soundDmaVerilogPath = generatedDir.resolve("SoundDmaCheck.v")
  val psgCycleDividerFirrtlPath = intermediateDir.resolve("PsgCycleDividerCheck.fir")
  val psgCycleDividerVerilogPath = generatedDir.resolve("PsgCycleDividerCheck.v")
  val soundSquareFirrtlPath = intermediateDir.resolve("SoundSquareChannelCheck.fir")
  val soundSquareVerilogPath = generatedDir.resolve("SoundSquareChannelCheck.v")
  val soundNoiseFirrtlPath = intermediateDir.resolve("SoundNoiseChannelCheck.fir")
  val soundNoiseVerilogPath = generatedDir.resolve("SoundNoiseChannelCheck.v")
  val soundWaveFirrtlPath = intermediateDir.resolve("SoundWaveChannelCheck.fir")
  val soundWaveVerilogPath = generatedDir.resolve("SoundWaveChannelCheck.v")
  val colorEffectsFirrtlPath = intermediateDir.resolve("ColorEffectsCheck.fir")
  val colorEffectsVerilogPath = generatedDir.resolve("ColorEffectsCheck.v")
  val drawerMergeFirrtlPath = intermediateDir.resolve("DrawerMergeCheck.fir")
  val drawerMergeVerilogPath = generatedDir.resolve("DrawerMergeCheck.v")
  val bitmapRendererFirrtlPath = intermediateDir.resolve("BitmapRendererCheck.fir")
  val bitmapRendererVerilogPath = generatedDir.resolve("BitmapRendererCheck.v")
  val objRendererFirrtlPath = intermediateDir.resolve("ObjRendererCheck.fir")
  val objRendererVerilogPath = generatedDir.resolve("ObjRendererCheck.v")
  val objOverlayBufferFirrtlPath = intermediateDir.resolve("ObjOverlayBufferCheck.fir")
  val objOverlayBufferVerilogPath = generatedDir.resolve("ObjOverlayBufferCheck.v")
  val gpioPeripheralFirrtlPath = intermediateDir.resolve("GpioPeripheralCheck.fir")
  val gpioPeripheralVerilogPath = generatedDir.resolve("GpioPeripheralCheck.v")

  val firrtl = ChiselStage.emitCHIRRTL(new GbaTop)
  Files.writeString(firrtlPath, firrtl, StandardCharsets.UTF_8)
  Files.writeString(memoryFirrtlPath, ChiselStage.emitCHIRRTL(new MemoryMux), StandardCharsets.UTF_8)
  Files.writeString(cacheFirrtlPath, ChiselStage.emitCHIRRTL(new CacheCheck), StandardCharsets.UTF_8)
  Files.writeString(cacheSoftmapFirrtlPath, ChiselStage.emitCHIRRTL(new CacheSoftmapCheck), StandardCharsets.UTF_8)
  Files.writeString(procBusHoldFirrtlPath, ChiselStage.emitCHIRRTL(new ProcBusHoldCheck), StandardCharsets.UTF_8)
  Files.writeString(procRegFirrtlPath, ChiselStage.emitCHIRRTL(new ProcRegCheck), StandardCharsets.UTF_8)
  Files.writeString(maskedRamFirrtlPath, ChiselStage.emitCHIRRTL(new MaskedRamCheck), StandardCharsets.UTF_8)
  Files.writeString(workRamFirrtlPath, ChiselStage.emitCHIRRTL(new WorkRamCheck), StandardCharsets.UTF_8)
  Files.writeString(paletteRamFirrtlPath, ChiselStage.emitCHIRRTL(new PaletteRamCheck), StandardCharsets.UTF_8)
  Files.writeString(vramFirrtlPath, ChiselStage.emitCHIRRTL(new VramCheck), StandardCharsets.UTF_8)
  Files.writeString(oamRamFirrtlPath, ChiselStage.emitCHIRRTL(new OamRamCheck), StandardCharsets.UTF_8)
  Files.writeString(biosFirrtlPath, ChiselStage.emitCHIRRTL(new BiosCheck), StandardCharsets.UTF_8)
  Files.writeString(syncFifoFirrtlPath, ChiselStage.emitCHIRRTL(new SyncFifoCheck), StandardCharsets.UTF_8)
  Files.writeString(
    syncFifoNearZeroFirrtlPath,
    ChiselStage.emitCHIRRTL(new SyncFifoNearZeroCheck),
    StandardCharsets.UTF_8
  )
  Files.writeString(syncRamFirrtlPath, ChiselStage.emitCHIRRTL(new SyncRamCheck), StandardCharsets.UTF_8)
  Files.writeString(syncRamDualFirrtlPath, ChiselStage.emitCHIRRTL(new SyncRamDualCheck), StandardCharsets.UTF_8)
  Files.writeString(
    syncRamDualNotPow2FirrtlPath,
    ChiselStage.emitCHIRRTL(new SyncRamDualNotPow2Check),
    StandardCharsets.UTF_8
  )
  Files.writeString(
    syncRamDualByteEnableFirrtlPath,
    ChiselStage.emitCHIRRTL(new SyncRamDualByteEnableCheck),
    StandardCharsets.UTF_8
  )
  Files.writeString(dmaControllerFirrtlPath, ChiselStage.emitCHIRRTL(new DmaControllerCheck), StandardCharsets.UTF_8)
  Files.writeString(cpuFirrtlPath, ChiselStage.emitCHIRRTL(new GbaCpu), StandardCharsets.UTF_8)
  Files.writeString(cpuRegisterFileFirrtlPath, ChiselStage.emitCHIRRTL(new CpuRegisterFileCheck), StandardCharsets.UTF_8)
  Files.writeString(thumbAluDecodeFirrtlPath, ChiselStage.emitCHIRRTL(new ThumbAluDecodeCheck), StandardCharsets.UTF_8)
  Files.writeString(thumbBranchDecodeFirrtlPath, ChiselStage.emitCHIRRTL(new ThumbBranchDecodeCheck), StandardCharsets.UTF_8)
  Files.writeString(thumbFormat0DecodeFirrtlPath, ChiselStage.emitCHIRRTL(new ThumbFormat0DecodeCheck), StandardCharsets.UTF_8)
  Files.writeString(
    thumbImmediateDecodeFirrtlPath,
    ChiselStage.emitCHIRRTL(new ThumbImmediateDecodeCheck),
    StandardCharsets.UTF_8
  )
  Files.writeString(
    armConditionFirrtlPath,
    ChiselStage.emitCHIRRTL(new ArmConditionCheck),
    StandardCharsets.UTF_8
  )
  Files.writeString(armBranchFirrtlPath, ChiselStage.emitCHIRRTL(new ArmBranchCheck), StandardCharsets.UTF_8)
  Files.writeString(
    armDataProcessingFirrtlPath,
    ChiselStage.emitCHIRRTL(new ArmDataProcessingDecodeCheck),
    StandardCharsets.UTF_8
  )
  Files.writeString(
    armDataProcessingExecuteFirrtlPath,
    ChiselStage.emitCHIRRTL(new ArmDataProcessingExecuteCheck),
    StandardCharsets.UTF_8
  )
  Files.writeString(armImmediateFirrtlPath, ChiselStage.emitCHIRRTL(new ArmImmediateCheck), StandardCharsets.UTF_8)
  Files.writeString(armAluFirrtlPath, ChiselStage.emitCHIRRTL(new ArmAluCheck), StandardCharsets.UTF_8)
  Files.writeString(armShifterFirrtlPath, ChiselStage.emitCHIRRTL(new ArmShifterCheck), StandardCharsets.UTF_8)
  Files.writeString(systemRegsFirrtlPath, ChiselStage.emitCHIRRTL(new SystemRegsCheck), StandardCharsets.UTF_8)
  Files.writeString(displayRegsFirrtlPath, ChiselStage.emitCHIRRTL(new DisplayRegsCheck), StandardCharsets.UTF_8)
  Files.writeString(keypadRegsFirrtlPath, ChiselStage.emitCHIRRTL(new KeypadRegsCheck), StandardCharsets.UTF_8)
  Files.writeString(timerBlockFirrtlPath, ChiselStage.emitCHIRRTL(new TimerBlockCheck), StandardCharsets.UTF_8)
  Files.writeString(serialBlockFirrtlPath, ChiselStage.emitCHIRRTL(new SerialBlockCheck), StandardCharsets.UTF_8)
  Files.writeString(soundRegsFirrtlPath, ChiselStage.emitCHIRRTL(new SoundRegsCheck), StandardCharsets.UTF_8)
  Files.writeString(soundDmaFirrtlPath, ChiselStage.emitCHIRRTL(new SoundDmaCheck), StandardCharsets.UTF_8)
  Files.writeString(psgCycleDividerFirrtlPath, ChiselStage.emitCHIRRTL(new PsgCycleDividerCheck), StandardCharsets.UTF_8)
  Files.writeString(soundSquareFirrtlPath, ChiselStage.emitCHIRRTL(new SoundSquareChannelCheck), StandardCharsets.UTF_8)
  Files.writeString(soundNoiseFirrtlPath, ChiselStage.emitCHIRRTL(new SoundNoiseChannelCheck), StandardCharsets.UTF_8)
  Files.writeString(soundWaveFirrtlPath, ChiselStage.emitCHIRRTL(new SoundWaveChannelCheck), StandardCharsets.UTF_8)
  Files.writeString(colorEffectsFirrtlPath, ChiselStage.emitCHIRRTL(new ColorEffectsCheck), StandardCharsets.UTF_8)
  Files.writeString(drawerMergeFirrtlPath, ChiselStage.emitCHIRRTL(new DrawerMergeCheck), StandardCharsets.UTF_8)
  Files.writeString(bitmapRendererFirrtlPath, ChiselStage.emitCHIRRTL(new BitmapRendererCheck), StandardCharsets.UTF_8)
  Files.writeString(objRendererFirrtlPath, ChiselStage.emitCHIRRTL(new ObjRendererCheck), StandardCharsets.UTF_8)
  Files.writeString(objOverlayBufferFirrtlPath, ChiselStage.emitCHIRRTL(new ObjOverlayBufferCheck), StandardCharsets.UTF_8)
  Files.writeString(gpioPeripheralFirrtlPath, ChiselStage.emitCHIRRTL(new GpioPeripheralCheck), StandardCharsets.UTF_8)

  def runFirtool(input: Path, output: Path): Unit = {
    val firtoolCommand = Seq(
      "firtool",
      "--verilog",
      "--lowering-options=disallowPackedArrays,disallowLocalVariables,disallowPortDeclSharing",
      "-disable-all-randomization",
      "-strip-debug-info",
      "-default-layer-specialization=enable",
      input.toString,
      "-o",
      output.toString
    )

    val exitCode = Process(firtoolCommand).!
    if (exitCode != 0) {
      sys.error(s"firtool failed for $input with exit code $exitCode")
    }
    trimTrailingBlankLines(output)
  }

  def trimTrailingBlankLines(path: Path): Unit = {
    val text = Files.readString(path, StandardCharsets.UTF_8)
    val normalized = text.replaceAll("[\\t ]*(?:\\r?\\n[\\t ]*)+\\z", "\n")
    if (normalized != text) {
      Files.writeString(path, normalized, StandardCharsets.UTF_8)
    }
  }

  runFirtool(firrtlPath, verilogPath)
  runFirtool(memoryFirrtlPath, memoryVerilogPath)
  runFirtool(cacheFirrtlPath, cacheVerilogPath)
  runFirtool(cacheSoftmapFirrtlPath, cacheSoftmapVerilogPath)
  runFirtool(procBusHoldFirrtlPath, procBusHoldVerilogPath)
  runFirtool(procRegFirrtlPath, procRegVerilogPath)
  runFirtool(maskedRamFirrtlPath, maskedRamVerilogPath)
  runFirtool(workRamFirrtlPath, workRamVerilogPath)
  runFirtool(paletteRamFirrtlPath, paletteRamVerilogPath)
  runFirtool(vramFirrtlPath, vramVerilogPath)
  runFirtool(oamRamFirrtlPath, oamRamVerilogPath)
  runFirtool(biosFirrtlPath, biosVerilogPath)
  runFirtool(syncFifoFirrtlPath, syncFifoVerilogPath)
  runFirtool(syncFifoNearZeroFirrtlPath, syncFifoNearZeroVerilogPath)
  runFirtool(syncRamFirrtlPath, syncRamVerilogPath)
  runFirtool(syncRamDualFirrtlPath, syncRamDualVerilogPath)
  runFirtool(syncRamDualNotPow2FirrtlPath, syncRamDualNotPow2VerilogPath)
  runFirtool(syncRamDualByteEnableFirrtlPath, syncRamDualByteEnableVerilogPath)
  runFirtool(dmaControllerFirrtlPath, dmaControllerVerilogPath)
  runFirtool(cpuFirrtlPath, cpuVerilogPath)
  runFirtool(cpuRegisterFileFirrtlPath, cpuRegisterFileVerilogPath)
  runFirtool(thumbAluDecodeFirrtlPath, thumbAluDecodeVerilogPath)
  runFirtool(thumbBranchDecodeFirrtlPath, thumbBranchDecodeVerilogPath)
  runFirtool(thumbFormat0DecodeFirrtlPath, thumbFormat0DecodeVerilogPath)
  runFirtool(thumbImmediateDecodeFirrtlPath, thumbImmediateDecodeVerilogPath)
  runFirtool(armConditionFirrtlPath, armConditionVerilogPath)
  runFirtool(armBranchFirrtlPath, armBranchVerilogPath)
  runFirtool(armDataProcessingFirrtlPath, armDataProcessingVerilogPath)
  runFirtool(armDataProcessingExecuteFirrtlPath, armDataProcessingExecuteVerilogPath)
  runFirtool(armImmediateFirrtlPath, armImmediateVerilogPath)
  runFirtool(armAluFirrtlPath, armAluVerilogPath)
  runFirtool(armShifterFirrtlPath, armShifterVerilogPath)
  runFirtool(systemRegsFirrtlPath, systemRegsVerilogPath)
  runFirtool(displayRegsFirrtlPath, displayRegsVerilogPath)
  runFirtool(keypadRegsFirrtlPath, keypadRegsVerilogPath)
  runFirtool(timerBlockFirrtlPath, timerBlockVerilogPath)
  runFirtool(serialBlockFirrtlPath, serialBlockVerilogPath)
  runFirtool(soundRegsFirrtlPath, soundRegsVerilogPath)
  runFirtool(soundDmaFirrtlPath, soundDmaVerilogPath)
  runFirtool(psgCycleDividerFirrtlPath, psgCycleDividerVerilogPath)
  runFirtool(soundSquareFirrtlPath, soundSquareVerilogPath)
  runFirtool(soundNoiseFirrtlPath, soundNoiseVerilogPath)
  runFirtool(soundWaveFirrtlPath, soundWaveVerilogPath)
  runFirtool(colorEffectsFirrtlPath, colorEffectsVerilogPath)
  runFirtool(drawerMergeFirrtlPath, drawerMergeVerilogPath)
  runFirtool(bitmapRendererFirrtlPath, bitmapRendererVerilogPath)
  runFirtool(objRendererFirrtlPath, objRendererVerilogPath)
  runFirtool(objOverlayBufferFirrtlPath, objOverlayBufferVerilogPath)
  runFirtool(gpioPeripheralFirrtlPath, gpioPeripheralVerilogPath)
}
