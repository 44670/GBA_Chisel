package gba.gpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.Enum
import chisel3.util.MuxLookup
import chisel3.util.is
import chisel3.util.switch
import gba.reg.DisplayState

final class PixelOut extends Bundle {
  val x = UInt(8.W)
  val y = UInt(8.W)
  val addr = UInt(16.W)
  val color15 = UInt(15.W)
  val layer = UInt(3.W)
  val priority = UInt(2.W)
  val semiTransparent = Bool()
  val objWindow = Bool()
  val data = UInt(18.W)
  val we = Bool()
}

final class BitmapRendererIo extends Bundle {
  val display = Input(new DisplayState)
  val vramScanAddr = Output(UInt(15.W))
  val vramScanReadData = Input(UInt(32.W))
  val vramScanReadValid = Input(Bool())
  val paletteScanAddr = Output(UInt(8.W))
  val paletteScanReadData = Input(UInt(32.W))
  val paletteScanReadValid = Input(Bool())
  val bgPixels = Output(Vec(4, new PixelOut))
  val pixel = Output(new PixelOut)
  val debug = Output(UInt(32.W))
}

final class BitmapRenderer extends Module {
  val io = IO(new BitmapRendererIo)

  private def expand5(value: UInt): UInt = Cat(value, value(4))
  private def rgb15ToRgb18(value: UInt): UInt = Cat(expand5(value(14, 10)), expand5(value(9, 5)), expand5(value(4, 0)))

  val mode = io.display.dispcnt(2, 0)
  val bg2Enable = io.display.dispcnt(10)
  val forcedBlank = io.display.dispcnt(7)
  val secondFrame = io.display.dispcnt(4)
  val x = io.display.dot(7, 0)
  val y = io.display.vcount
  val bg2Mosaic = io.display.bg2cnt(6)
  val mosaicHPeriod = Cat(0.U(4.W), io.display.mosaic(3, 0)) + 1.U
  val mosaicVPeriod = Cat(0.U(4.W), io.display.mosaic(7, 4)) + 1.U
  val mosaicX = x - (x % mosaicHPeriod)
  val mosaicY = y - (y % mosaicVPeriod)
  val bitmapSourceDot = Mux(bg2Mosaic && io.display.mosaic(3, 0) =/= 0.U, mosaicX, x)
  val visible = io.display.dot < 240.U && io.display.vcount < 160.U
  val mode3 = mode === 3.U
  val mode4 = mode === 4.U
  val mode5 = mode === 5.U
  val bitmapMode = mode3 || mode4 || mode5
  val bitmapMosaicRef = bg2Mosaic
  val bitmapBaseX = Mux(bitmapMosaicRef, io.display.bg2MosaicX, io.display.bg2x)
  val bitmapBaseY = Mux(bitmapMosaicRef, io.display.bg2MosaicY, io.display.bg2y)
  val affineX = bitmapBaseX.asSInt + (io.display.bg2pa.asSInt * bitmapSourceDot.zext)
  val affineY = bitmapBaseY.asSInt + (io.display.bg2pc.asSInt * bitmapSourceDot.zext)
  val sourceXInt = affineX >> 8
  val sourceYInt = affineY >> 8
  val bitmapInBounds =
    sourceXInt >= 0.S && sourceYInt >= 0.S &&
      Mux(mode5, sourceXInt < 160.S && sourceYInt < 128.S, sourceXInt < 240.S && sourceYInt < 160.S)
  val active = bg2Enable && !forcedBlank && visible && bitmapMode && bitmapInBounds

  val screenPixelIndex = io.display.vcount * 240.U(16.W) + io.display.dot
  val sourceX = sourceXInt.asUInt
  val sourceY = sourceYInt.asUInt
  val mode3ByteAddr = sourceY * 480.U(18.W) + sourceX * 2.U(18.W)
  val mode4ByteAddr = sourceY * 240.U(17.W) + sourceX
  val mode5ByteAddr = sourceY * 320.U(17.W) + sourceX * 2.U(17.W)
  val mode3WordAddr = mode3ByteAddr(16, 2)
  val mode4PageWord = Mux(secondFrame, "h2800".U(15.W), 0.U(15.W))
  val mode4WordAddr = mode4PageWord + mode4ByteAddr(16, 2)
  val mode5PageWord = Mux(secondFrame, "h2800".U(15.W), 0.U(15.W))
  val mode5WordAddr = mode5PageWord + mode5ByteAddr(16, 2)

  val bitmapVramScanAddr = MuxLookup(mode, 0.U(15.W))(
    Seq(
      3.U -> mode3WordAddr,
      4.U -> mode4WordAddr,
      5.U -> mode5WordAddr
    )
  )
  val bitmapLastVramAddr = RegInit(0.U(15.W))
  val bitmapLastVramData = RegInit(0.U(32.W))
  val bitmapLastVramValid = RegInit(false.B)
  val bitmapLineStart = visible && io.display.dot === 0.U
  val bitmapCacheHit = active && !bitmapLineStart && bitmapLastVramValid && bitmapLastVramAddr === bitmapVramScanAddr
  val bitmapReadData = Mux(bitmapCacheHit, bitmapLastVramData, io.vramScanReadData)
  val bitmapReadValid = bitmapCacheHit || io.vramScanReadValid

  when(bitmapLineStart || !bitmapMode || forcedBlank) {
    bitmapLastVramValid := false.B
  }
  when(active && io.vramScanReadValid) {
    bitmapLastVramAddr := bitmapVramScanAddr
    bitmapLastVramData := io.vramScanReadData
    bitmapLastVramValid := true.B
  }

  val xReg = RegNext(x, 0.U)
  val yReg = RegNext(y, 0.U)
  val modeReg = RegNext(mode, 0.U)
  val activeReg = RegNext(active, false.B)
  val bitmapMosaicReg = RegNext(bg2Mosaic && io.display.mosaic(3, 0) =/= 0.U && bitmapMode && bg2Enable && !forcedBlank && visible, false.B)
  val bitmapMosaicHSizeReg = RegNext(io.display.mosaic(3, 0), 0.U)
  val pixelIndexReg = RegNext(screenPixelIndex, 0.U)
  val halfSelectReg = RegNext(Mux(mode3, mode3ByteAddr(1), Mux(mode5, mode5ByteAddr(1), false.B)), false.B)
  val byteSelectReg = RegNext(mode4ByteAddr(1, 0), 0.U)
  val vramWordReg = RegNext(bitmapReadData, 0.U)
  val vramValidReg = RegNext(bitmapReadValid, false.B)

  val directColor = Mux(halfSelectReg, vramWordReg(31, 16), vramWordReg(15, 0))
  val paletteIndex = MuxLookup(byteSelectReg, vramWordReg(7, 0))(
    Seq(
      0.U -> vramWordReg(7, 0),
      1.U -> vramWordReg(15, 8),
      2.U -> vramWordReg(23, 16),
      3.U -> vramWordReg(31, 24)
    )
  )
  val bitmapPaletteScanAddr = paletteIndex(7, 1)

  val xReg2 = RegNext(xReg, 0.U)
  val yReg2 = RegNext(yReg, 0.U)
  val modeReg2 = RegNext(modeReg, 0.U)
  val activeReg2 = RegNext(activeReg, false.B)
  val bitmapMosaicReg2 = RegNext(bitmapMosaicReg, false.B)
  val bitmapMosaicHSizeReg2 = RegNext(bitmapMosaicHSizeReg, 0.U)
  val forcedBlankReg2 = RegNext(RegNext(forcedBlank && visible, false.B), false.B)
  val pixelIndexReg2 = RegNext(pixelIndexReg, 0.U)
  val directColorReg = RegNext(directColor, 0.U)
  val vramValidReg2 = RegNext(vramValidReg, false.B)
  val paletteHalfSelectReg = RegNext(paletteIndex(0), false.B)
  val paletteWordReg = RegNext(io.paletteScanReadData, 0.U)
  val paletteValidReg = RegNext(io.paletteScanReadValid, false.B)
  val palettedColor = Mux(paletteHalfSelectReg, paletteWordReg(30, 16), paletteWordReg(14, 0))
  val color15 = Mux(modeReg2 === 4.U, palettedColor, directColorReg(14, 0))
  val bitmapSourceReady = activeReg2 && vramValidReg2
  val bitmapMosaicCount = RegInit(15.U(4.W))
  val bitmapMosaicRepeatVisible = RegInit(false.B)
  val bitmapMosaicRepeatColor = RegInit(0.U(15.W))
  val bitmapMosaicRepeat = bitmapMosaicReg2 && bitmapMosaicCount < bitmapMosaicHSizeReg2
  val bitmapNormalReady = bitmapSourceReady && Mux(modeReg2 === 4.U, paletteValidReg, true.B)
  val bitmapOutputColor = Mux(bitmapMosaicRepeat, bitmapMosaicRepeatColor, color15)
  val bitmapOutputValid = Mux(bitmapMosaicRepeat, bitmapSourceReady && bitmapMosaicRepeatVisible, bitmapNormalReady)

  when(!bitmapMosaicReg2) {
    bitmapMosaicCount := 15.U
    bitmapMosaicRepeatVisible := false.B
  }.elsewhen(bitmapSourceReady) {
    when(bitmapMosaicRepeat) {
      bitmapMosaicCount := bitmapMosaicCount + 1.U
    }.elsewhen(bitmapNormalReady) {
      bitmapMosaicCount := 0.U
      bitmapMosaicRepeatVisible := true.B
      bitmapMosaicRepeatColor := color15
    }
  }

  val tileIdle :: tileRetry :: tileMapReq :: tileMapWait0 :: tileMapWait1 :: tileTileReq :: tileTileWait0 :: tileTileWait1 :: tilePaletteReq :: tilePaletteWait0 :: tilePaletteWait1 :: Nil =
    Enum(11)
  val tileState = RegInit(tileIdle)
  val tileBg = RegInit(0.U(2.W))
  val tileX = RegInit(0.U(8.W))
  val tileY = RegInit(0.U(8.W))
  val tilePixelX = RegInit(0.U(8.W))
  val tilePixelY = RegInit(0.U(8.W))
  val tileVramAddr = RegInit(0.U(15.W))
  val tilePaletteAddr = RegInit(0.U(8.W))
  val tileColorIndex = RegInit(0.U(8.W))
  val tilePaletteBank = RegInit(0.U(4.W))
  val tilePaletteHalf = RegInit(false.B)
  val tileByteLane = RegInit(0.U(2.W))
  val tileNibbleHigh = RegInit(false.B)
  val tileUseCachedMap = RegInit(false.B)
  val tileLastMapAddr = RegInit(0.U(15.W))
  val tileLastMapData = RegInit(0.U(32.W))
  val tileLastMapValid = RegInit(false.B)
  val tileUseCachedColor = RegInit(false.B)
  val tileLastColorAddr = RegInit(0.U(15.W))
  val tileLastColorData = RegInit(0.U(32.W))
  val tileLastColorValid = RegInit(false.B)
  val tileMosaicCount = RegInit(15.U(4.W))
  val tileMosaicRepeatVisible = RegInit(false.B)
  val tileMosaicRepeatColor = RegInit(0.U(15.W))
  val tileMosaicRepeatPriority = RegInit(0.U(2.W))
  val tileMosaicRepeatLayer = RegInit(0.U(3.W))
  val tilePixelValid = RegInit(false.B)
  val tileBgAffine = RegInit(false.B)
  val tileFoundValid = RegInit(VecInit(Seq.fill(4)(false.B)))
  val tileFoundColor = RegInit(VecInit(Seq.fill(4)(0.U(15.W))))
  val tileFoundPriority = RegInit(VecInit(Seq.fill(4)(0.U(2.W))))
  val tileBgOutValid = RegInit(VecInit(Seq.fill(4)(false.B)))
  val tileBgOutColor = RegInit(VecInit(Seq.fill(4)(0.U(15.W))))
  val tileBgOutPriority = RegInit(VecInit(Seq.fill(4)(0.U(2.W))))
  val tileTransparentOut = RegInit(false.B)

  val regularBgMode = mode === 0.U || mode === 1.U
  val bg0Enabled = io.display.dispcnt(8)
  val bg1Enabled = io.display.dispcnt(9)
  val bg2RegularEnabled = mode === 0.U && io.display.dispcnt(10)
  val bg3RegularEnabled = mode === 0.U && io.display.dispcnt(11)
  val bg0Priority = io.display.bg0cnt(1, 0)
  val bg1Priority = io.display.bg1cnt(1, 0)
  val bg2Priority = io.display.bg2cnt(1, 0)
  val bg3Priority = io.display.bg3cnt(1, 0)
  val useBg1 = bg1Enabled && (!bg0Enabled || bg1Priority < bg0Priority)
  val useBg2 =
    bg2RegularEnabled &&
      (!bg0Enabled || bg2Priority < bg0Priority) &&
      (!bg1Enabled || bg2Priority < bg1Priority)
  val useBg3 =
    bg3RegularEnabled &&
      (!bg0Enabled || bg3Priority < bg0Priority) &&
      (!bg1Enabled || bg3Priority < bg1Priority) &&
      (!bg2RegularEnabled || bg3Priority < bg2Priority)
  val topRegularBg = Mux(useBg3, 3.U, Mux(useBg2, 2.U, Mux(useBg1, 1.U, 0.U)))
  def regularBgCnt(index: UInt): UInt =
    MuxLookup(index, io.display.bg0cnt)(Seq(1.U -> io.display.bg1cnt, 2.U -> io.display.bg2cnt, 3.U -> io.display.bg3cnt))
  def regularBgHofs(index: UInt): UInt =
    MuxLookup(index, io.display.bg0hofs)(Seq(1.U -> io.display.bg1hofs, 2.U -> io.display.bg2hofs, 3.U -> io.display.bg3hofs))
  def regularBgVofs(index: UInt): UInt =
    MuxLookup(index, io.display.bg0vofs)(Seq(1.U -> io.display.bg1vofs, 2.U -> io.display.bg2vofs, 3.U -> io.display.bg3vofs))
  def regularBgPriority(index: UInt): UInt = regularBgCnt(index)(1, 0)
  val bg2AffineCandidate = (mode === 2.U || mode === 1.U) && io.display.dispcnt(10)
  val bg3AffineCandidate = mode === 2.U && io.display.dispcnt(11)
  val bg2AffineBeatsRegular =
    (!bg0Enabled || bg2Priority < bg0Priority) &&
      (!bg1Enabled || bg2Priority < bg1Priority)
  val bg2AffineEnabled =
    (mode === 2.U && bg2AffineCandidate && (!bg3AffineCandidate || bg2Priority <= bg3Priority)) ||
      (mode === 1.U && bg2AffineCandidate && bg2AffineBeatsRegular)
  val bg3AffineEnabled =
    mode === 2.U && bg3AffineCandidate && (!bg2AffineCandidate || bg3Priority < bg2Priority)
  val topBg = Mux(bg3AffineEnabled, 3.U, Mux(bg2AffineEnabled, 2.U, topRegularBg))
  val topBgAffine = bg2AffineEnabled || bg3AffineEnabled
  val currentBg = Mux(tileState === tileIdle, topBg, tileBg)
  val currentBgAffine = Mux(tileState === tileIdle, topBgAffine, tileBgAffine)
  val selectedBgCnt = regularBgCnt(currentBg)
  val tileMosaic = selectedBgCnt(6)
  val selectedBgHofs =
    regularBgHofs(currentBg)
  val selectedBgVofs =
    regularBgVofs(currentBg)
  val tileMode0Active =
    regularBgMode && (bg0Enabled || bg1Enabled || bg2RegularEnabled || bg3RegularEnabled) && !forcedBlank
  val tileAffineActive = currentBgAffine && !forcedBlank
  val selectedBgFourBpp = !selectedBgCnt(7) && !tileAffineActive
  val selectedBgSize = selectedBgCnt(15, 14)
  val tileCanRun = tileMode0Active || tileAffineActive
  val tileMosaicOutputRepeat =
    tileMosaic && io.display.mosaic(3, 0) =/= 0.U && tileMosaicCount < io.display.mosaic(3, 0)
  val regularSourceX = Mux(!tileAffineActive && tileMosaic && io.display.mosaic(3, 0) =/= 0.U, tileX - (tileX % mosaicHPeriod), tileX)
  val regularSourceY = Mux(!tileAffineActive && tileMosaic && io.display.mosaic(7, 4) =/= 0.U, tileY - (tileY % mosaicVPeriod), tileY)
  val screenX = regularSourceX + selectedBgHofs
  val screenY = regularSourceY + selectedBgVofs
  val screenTileIndex = screenY(7, 3) * 32.U(10.W) + screenX(7, 3)
  val screenBlockOffset = MuxLookup(selectedBgSize, 0.U(11.W))(
    Seq(
      1.U -> Cat(0.U(1.W), screenX(8), 0.U(9.W)),
      2.U -> Cat(0.U(1.W), screenY(8), 0.U(9.W)),
      3.U -> Cat(screenY(8), screenX(8), 0.U(9.W))
    )
  )
  val screenBlockWordBase = Cat(selectedBgCnt(12, 8), 0.U(9.W))
  val regularMapWordAddr = screenBlockWordBase + screenBlockOffset + screenTileIndex(9, 1)
  val charBlockWordBase = Cat(selectedBgCnt(3, 2), 0.U(12.W))
  val selectedAffineX = Mux(currentBg === 3.U, io.display.bg3x, io.display.bg2x)
  val selectedAffineY = Mux(currentBg === 3.U, io.display.bg3y, io.display.bg2y)
  val selectedAffinePa = Mux(currentBg === 3.U, io.display.bg3pa, io.display.bg2pa)
  val selectedAffinePb = Mux(currentBg === 3.U, io.display.bg3pb, io.display.bg2pb)
  val selectedAffinePc = Mux(currentBg === 3.U, io.display.bg3pc, io.display.bg2pc)
  val selectedAffinePd = Mux(currentBg === 3.U, io.display.bg3pd, io.display.bg2pd)
  val selectedAffineMosaicX = Mux(currentBg === 3.U, io.display.bg3MosaicX, io.display.bg2MosaicX)
  val selectedAffineMosaicY = Mux(currentBg === 3.U, io.display.bg3MosaicY, io.display.bg2MosaicY)
  val tileMosaicRef = tileMosaic && io.display.mosaic(3, 0) =/= 0.U
  val affineBaseX = Mux(tileMosaicRef, selectedAffineMosaicX, selectedAffineX)
  val affineBaseY = Mux(tileMosaicRef, selectedAffineMosaicY, selectedAffineY)
  val affineSourceX = Mux(tileMosaic && io.display.mosaic(3, 0) =/= 0.U, tileX - (tileX % mosaicHPeriod), tileX)
  val affineTileXRaw = (affineBaseX.asSInt + (selectedAffinePa.asSInt * affineSourceX.zext)) >> 8
  val affineTileYRaw = (affineBaseY.asSInt + (selectedAffinePc.asSInt * affineSourceX.zext)) >> 8
  val affineSize = MuxLookup(selectedBgSize, 128.U(11.W))(Seq(1.U -> 256.U, 2.U -> 512.U, 3.U -> 1024.U))
  val affineWrapMask = affineSize - 1.U
  val affineInBounds =
    selectedBgCnt(13) ||
      (affineTileXRaw >= 0.S && affineTileYRaw >= 0.S && affineTileXRaw < affineSize.zext && affineTileYRaw < affineSize.zext)
  val affineTileX = affineTileXRaw.asUInt & affineWrapMask
  val affineTileY = affineTileYRaw.asUInt & affineWrapMask
  val affineTilesPerRow = affineSize(10, 3)
  val affineMapByteAddr = Cat(selectedBgCnt(12, 8), 0.U(11.W)) + affineTileY(10, 3) * affineTilesPerRow + affineTileX(10, 3)
  val affineMapWordAddr = affineMapByteAddr(15, 2)
  val mapWordAddr = Mux(tileAffineActive, affineMapWordAddr, regularMapWordAddr)
  val tileMapWord = Mux(tileUseCachedMap, tileLastMapData, io.vramScanReadData)
  val regularMapEntry = Mux(screenTileIndex(0), tileMapWord(31, 16), tileMapWord(15, 0))
  val affineMapByteLane = affineMapByteAddr(1, 0)
  val affineMapEntry = MuxLookup(affineMapByteLane, tileMapWord(7, 0))(
    Seq(
      0.U -> tileMapWord(7, 0),
      1.U -> tileMapWord(15, 8),
      2.U -> tileMapWord(23, 16),
      3.U -> tileMapWord(31, 24)
    )
  )
  val tileNumber = Mux(tileAffineActive, Cat(0.U(2.W), affineMapEntry), regularMapEntry(9, 0))
  val mapEntry = regularMapEntry
  val hFlip = mapEntry(10)
  val vFlip = mapEntry(11)
  val tileLocalX = Mux(tileAffineActive, affineTileX(2, 0), Mux(hFlip, 7.U - screenX(2, 0), screenX(2, 0)))
  val tileLocalY = Mux(tileAffineActive, affineTileY(2, 0), Mux(vFlip, 7.U - screenY(2, 0), screenY(2, 0)))
  val tileByteOffset4bpp =
    Cat(tileNumber, 0.U(5.W)) + Cat(0.U(2.W), tileLocalY, 0.U(2.W)) + Cat(0.U(4.W), tileLocalX(2, 1))
  val tileByteOffset8bpp =
    Cat(tileNumber, 0.U(6.W)) + Cat(0.U(1.W), tileLocalY, 0.U(3.W)) + Cat(0.U(4.W), tileLocalX)
  val tileByteOffset = Mux(selectedBgFourBpp, tileByteOffset4bpp, tileByteOffset8bpp)
  val tileWordAddr = charBlockWordBase + tileByteOffset(14, 2)
  val tileColorWord = Mux(tileUseCachedColor, tileLastColorData, io.vramScanReadData)
  val tileByte = MuxLookup(tileByteLane, tileColorWord(7, 0))(
    Seq(
      0.U -> tileColorWord(7, 0),
      1.U -> tileColorWord(15, 8),
      2.U -> tileColorWord(23, 16),
      3.U -> tileColorWord(31, 24)
    )
  )
  val tileNibble = Mux(tileNibbleHigh, tileByte(7, 4), tileByte(3, 0))
  val tilePaletteIndex = Cat(tilePaletteBank, tileColorIndex)
  val tilePaletteColor = Mux(tilePaletteHalf, io.paletteScanReadData(30, 16), io.paletteScanReadData(14, 0))
  val currentPriority = regularBgPriority(currentBg)
  val fallbackBg0 =
    regularBgMode && bg0Enabled && currentBg =/= 0.U &&
      (bg0Priority > currentPriority || (bg0Priority === currentPriority && 0.U > currentBg))
  val fallbackBg1 =
    regularBgMode && bg1Enabled && currentBg =/= 1.U &&
      (bg1Priority > currentPriority || (bg1Priority === currentPriority && 1.U > currentBg))
  val fallbackBg2 =
    (bg2RegularEnabled || bg2AffineCandidate) && currentBg =/= 2.U &&
      (bg2Priority > currentPriority || (bg2Priority === currentPriority && 2.U > currentBg))
  val fallbackBg3 =
    (bg3RegularEnabled || bg3AffineCandidate) && currentBg =/= 3.U &&
      (bg3Priority > currentPriority || (bg3Priority === currentPriority && 3.U > currentBg))
  val fallbackUseBg1 = fallbackBg1 && (!fallbackBg0 || bg1Priority < bg0Priority)
  val fallbackUseBg2 =
    fallbackBg2 &&
      (!fallbackBg0 || bg2Priority < bg0Priority) &&
      (!fallbackBg1 || bg2Priority < bg1Priority)
  val fallbackUseBg3 =
    fallbackBg3 &&
      (!fallbackBg0 || bg3Priority < bg0Priority) &&
      (!fallbackBg1 || bg3Priority < bg1Priority) &&
      (!fallbackBg2 || bg3Priority < bg2Priority)
  val fallbackRegularBgValid = fallbackBg0 || fallbackBg1 || fallbackBg2 || fallbackBg3
  val fallbackRegularBg = Mux(fallbackUseBg3, 3.U, Mux(fallbackUseBg2, 2.U, Mux(fallbackUseBg1, 1.U, 0.U)))
  val fallbackBgAffine =
    Mux(fallbackRegularBg === 2.U, bg2AffineCandidate && !bg2RegularEnabled, bg3AffineCandidate && !bg3RegularEnabled)

  def advanceTilePixel(): Unit = {
    when(tileX === 239.U) {
      tileX := 0.U
      tileY := Mux(tileY === 159.U, 0.U, tileY + 1.U)
      tileLastMapValid := false.B
      tileLastColorValid := false.B
      tileMosaicCount := 15.U
      tileMosaicRepeatVisible := false.B
    }.otherwise {
      tileX := tileX + 1.U
    }
  }

  def clearFoundLayers(): Unit = {
    for (i <- 0 until 4) {
      tileFoundValid(i) := false.B
      tileFoundColor(i) := 0.U
      tileFoundPriority(i) := 0.U
    }
  }

  def emitFoundLayers(includeCurrent: Bool, currentColor: UInt, currentPriority: UInt, currentLayer: UInt): Unit = {
    for (i <- 0 until 4) {
      val isCurrent = includeCurrent && currentLayer === i.U
      tileBgOutValid(i) := tileFoundValid(i) || isCurrent
      tileBgOutColor(i) := Mux(isCurrent, currentColor, tileFoundColor(i))
      tileBgOutPriority(i) := Mux(isCurrent, currentPriority, tileFoundPriority(i))
    }
    tileTransparentOut := false.B
    tilePixelValid := true.B
    clearFoundLayers()
  }

  def emitTransparentTilePixel(): Unit = {
    for (i <- 0 until 4) {
      tileBgOutValid(i) := false.B
      tileBgOutColor(i) := 0.U
      tileBgOutPriority(i) := 0.U
    }
    tileTransparentOut := true.B
    tilePixelValid := true.B
    clearFoundLayers()
  }

  def continueFallbackOrEmit(includeCurrent: Bool, currentColor: UInt, currentPriority: UInt, currentLayer: UInt): Unit = {
    when(includeCurrent) {
      tileFoundValid(currentLayer(1, 0)) := true.B
      tileFoundColor(currentLayer(1, 0)) := currentColor
      tileFoundPriority(currentLayer(1, 0)) := currentPriority
    }
    when(fallbackRegularBgValid) {
      tileBg := fallbackRegularBg
      tileBgAffine := fallbackBgAffine
      tileState := tileRetry
    }.otherwise {
      val anyFound = tileFoundValid.asUInt.orR || includeCurrent
      when(anyFound) {
        emitFoundLayers(includeCurrent, currentColor, currentPriority, currentLayer)
      }.otherwise {
        emitTransparentTilePixel()
      }
      advanceTilePixel()
      tileState := tileIdle
    }
  }

  tilePixelValid := false.B
  tileTransparentOut := false.B
  for (i <- 0 until 4) {
    tileBgOutValid(i) := false.B
  }
  when(!tileCanRun) {
    tileState := tileIdle
    tileX := 0.U
    tileY := 0.U
    tileLastMapValid := false.B
    tileLastColorValid := false.B
    tileMosaicCount := 15.U
    tileMosaicRepeatVisible := false.B
    clearFoundLayers()
  }.otherwise {
    switch(tileState) {
      is(tileIdle) {
        tileBg := topBg
        tileBgAffine := topBgAffine
        tilePixelX := tileX
        tilePixelY := tileY
        clearFoundLayers()
        when(tileAffineActive && !affineInBounds) {
          when(fallbackRegularBgValid) {
            tileBg := fallbackRegularBg
            tileBgAffine := fallbackBgAffine
            tileState := tileRetry
          }.otherwise {
            emitTransparentTilePixel()
            advanceTilePixel()
          }
        }.otherwise {
          tileVramAddr := mapWordAddr
          tileUseCachedMap := tileAffineActive && tileLastMapValid && tileLastMapAddr === mapWordAddr
          tileUseCachedColor := false.B
          tileState := Mux(tileAffineActive && tileLastMapValid && tileLastMapAddr === mapWordAddr, tileMapWait1, tileMapReq)
        }
      }
      is(tileRetry) {
        when(tileAffineActive && !affineInBounds) {
          continueFallbackOrEmit(false.B, 0.U, 0.U, currentBg)
        }.otherwise {
          tileVramAddr := mapWordAddr
          tileUseCachedMap := tileAffineActive && tileLastMapValid && tileLastMapAddr === mapWordAddr
          tileUseCachedColor := false.B
          tileState := Mux(tileAffineActive && tileLastMapValid && tileLastMapAddr === mapWordAddr, tileMapWait1, tileMapReq)
        }
      }
      is(tileMapReq) {
        tileState := tileMapWait0
      }
      is(tileMapWait0) {
        tileState := tileMapWait1
      }
      is(tileMapWait1) {
        when(tileUseCachedMap || io.vramScanReadValid) {
          when(!tileUseCachedMap && tileAffineActive) {
            tileLastMapAddr := tileVramAddr
            tileLastMapData := io.vramScanReadData
            tileLastMapValid := true.B
          }
          tileUseCachedMap := false.B
          tilePaletteBank := mapEntry(15, 12)
          tileByteLane := tileByteOffset(1, 0)
          tileNibbleHigh := tileLocalX(0)
          tileVramAddr := tileWordAddr
          tileUseCachedColor := tileLastColorValid && tileLastColorAddr === tileWordAddr
          tileState := Mux(tileLastColorValid && tileLastColorAddr === tileWordAddr, tileTileWait1, tileTileReq)
        }
      }
      is(tileTileReq) {
        tileState := tileTileWait0
      }
      is(tileTileWait0) {
        tileState := tileTileWait1
      }
      is(tileTileWait1) {
        when(tileUseCachedColor || io.vramScanReadValid) {
          when(!tileUseCachedColor) {
            tileLastColorAddr := tileVramAddr
            tileLastColorData := io.vramScanReadData
            tileLastColorValid := true.B
          }
          tileUseCachedColor := false.B
          val nextColorIndex = Mux(selectedBgFourBpp, Cat(0.U(4.W), tileNibble), tileByte)
          val nextPaletteIndex =
            Mux(nextColorIndex === 0.U, 0.U(8.W), Mux(selectedBgFourBpp, Cat(tilePaletteBank, tileNibble), nextColorIndex))
          tileColorIndex := nextColorIndex
          tilePaletteHalf := nextPaletteIndex(0)
          tilePaletteAddr := nextPaletteIndex(7, 1)
          when(tileMosaicOutputRepeat) {
            tileMosaicCount := tileMosaicCount + 1.U
            when(tileMosaicRepeatVisible) {
              continueFallbackOrEmit(true.B, tileMosaicRepeatColor, tileMosaicRepeatPriority, tileMosaicRepeatLayer)
            }.otherwise {
              continueFallbackOrEmit(false.B, 0.U, 0.U, currentBg)
            }
          }.elsewhen(nextColorIndex === 0.U) {
            tileMosaicCount := 0.U
            tileMosaicRepeatVisible := false.B
            continueFallbackOrEmit(false.B, 0.U, 0.U, currentBg)
          }.otherwise {
            tileState := tilePaletteReq
          }
        }
      }
      is(tilePaletteReq) {
        tileState := tilePaletteWait0
      }
      is(tilePaletteWait0) {
        tileState := tilePaletteWait1
      }
      is(tilePaletteWait1) {
        when(io.paletteScanReadValid) {
          tileMosaicCount := 0.U
          tileMosaicRepeatVisible := true.B
          tileMosaicRepeatColor := tilePaletteColor
          tileMosaicRepeatPriority := selectedBgCnt(1, 0)
          tileMosaicRepeatLayer := tileBg
          continueFallbackOrEmit(true.B, tilePaletteColor, selectedBgCnt(1, 0), tileBg)
        }
      }
    }
  }

  val anyTileBgOut = tileBgOutValid.asUInt.orR
  var tileTopLayer = 0.U(3.W)
  var tileTopColor = 0.U(15.W)
  var tileTopPriority = 0.U(2.W)
  var tileTopValid = false.B
  for (i <- 0 until 4) {
    val take = tileBgOutValid(i) && (!tileTopValid || tileBgOutPriority(i) < tileTopPriority)
    tileTopLayer = Mux(take, i.U, tileTopLayer)
    tileTopColor = Mux(take, tileBgOutColor(i), tileTopColor)
    tileTopPriority = Mux(take, tileBgOutPriority(i), tileTopPriority)
    tileTopValid = tileTopValid || tileBgOutValid(i)
  }

  val tilePixelAddr = tilePixelY * 240.U(16.W) + tilePixelX
  val tilePixel = Wire(new PixelOut)
  tilePixel.x := tilePixelX
  tilePixel.y := tilePixelY
  tilePixel.addr := tilePixelAddr
  tilePixel.color15 := Mux(anyTileBgOut, tileTopColor, 0.U)
  tilePixel.layer := Mux(anyTileBgOut, tileTopLayer, 7.U)
  tilePixel.priority := Mux(anyTileBgOut, tileTopPriority, 0.U)
  tilePixel.semiTransparent := false.B
  tilePixel.objWindow := false.B
  tilePixel.data := rgb15ToRgb18(Mux(anyTileBgOut, tileTopColor, 0.U))
  tilePixel.we := tilePixelValid

  val bitmapPixel = Wire(new PixelOut)
  bitmapPixel.x := xReg2
  bitmapPixel.y := yReg2
  bitmapPixel.addr := pixelIndexReg2
  bitmapPixel.color15 := bitmapOutputColor
  bitmapPixel.layer := 2.U
  bitmapPixel.priority := io.display.bg2cnt(1, 0)
  bitmapPixel.semiTransparent := false.B
  bitmapPixel.objWindow := false.B
  bitmapPixel.data := rgb15ToRgb18(bitmapOutputColor)
  bitmapPixel.we := bitmapOutputValid

  val forcedBlankPixel = Wire(new PixelOut)
  forcedBlankPixel.x := xReg2
  forcedBlankPixel.y := yReg2
  forcedBlankPixel.addr := pixelIndexReg2
  forcedBlankPixel.color15 := "h7fff".U
  forcedBlankPixel.layer := 2.U
  forcedBlankPixel.priority := 0.U
  forcedBlankPixel.semiTransparent := false.B
  forcedBlankPixel.objWindow := false.B
  forcedBlankPixel.data := rgb15ToRgb18("h7fff".U)
  forcedBlankPixel.we := forcedBlankReg2

  val transparentScanReg2 = RegNext(RegNext(visible && !forcedBlank && !tileCanRun && !active, false.B), false.B)
  val transparentScanPixel = Wire(new PixelOut)
  transparentScanPixel.x := xReg2
  transparentScanPixel.y := yReg2
  transparentScanPixel.addr := pixelIndexReg2
  transparentScanPixel.color15 := 0.U
  transparentScanPixel.layer := 7.U
  transparentScanPixel.priority := 0.U
  transparentScanPixel.semiTransparent := false.B
  transparentScanPixel.objWindow := false.B
  transparentScanPixel.data := 0.U
  transparentScanPixel.we := transparentScanReg2 && !bitmapPixel.we && !tilePixel.we

  io.vramScanAddr := Mux(tileCanRun, tileVramAddr, bitmapVramScanAddr)
  io.paletteScanAddr := Mux(tileCanRun, tilePaletteAddr, bitmapPaletteScanAddr)
  for (i <- 0 until 4) {
    io.bgPixels(i).x := tilePixelX
    io.bgPixels(i).y := tilePixelY
    io.bgPixels(i).addr := tilePixelAddr
    io.bgPixels(i).color15 := tileBgOutColor(i)
    io.bgPixels(i).layer := i.U
    io.bgPixels(i).priority := tileBgOutPriority(i)
    io.bgPixels(i).semiTransparent := false.B
    io.bgPixels(i).objWindow := false.B
    io.bgPixels(i).data := rgb15ToRgb18(tileBgOutColor(i))
    io.bgPixels(i).we := tileBgOutValid(i)
  }
  when(bitmapPixel.we) {
    io.bgPixels(2).x := bitmapPixel.x
    io.bgPixels(2).y := bitmapPixel.y
    io.bgPixels(2).addr := bitmapPixel.addr
    io.bgPixels(2).color15 := bitmapPixel.color15
    io.bgPixels(2).layer := 2.U
    io.bgPixels(2).priority := bitmapPixel.priority
    io.bgPixels(2).semiTransparent := false.B
    io.bgPixels(2).objWindow := false.B
    io.bgPixels(2).data := bitmapPixel.data
    io.bgPixels(2).we := true.B
  }
  io.pixel := Mux(
    forcedBlankPixel.we,
    forcedBlankPixel,
    Mux(tilePixel.we, tilePixel, Mux(bitmapPixel.we, bitmapPixel, transparentScanPixel))
  )
  io.debug := Cat(
    tileY,
    tileX,
    tileState,
    tileCanRun,
    forcedBlank,
    mode,
    topBg,
    topBgAffine,
    tilePixel.we,
    tileBgOutValid.asUInt
  )
}

final class BitmapRendererCheck extends Module {
  val io = IO(new BitmapRendererIo)
  val renderer = Module(new BitmapRenderer)
  renderer.io <> io
}
