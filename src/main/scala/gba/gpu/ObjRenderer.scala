package gba.gpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.Enum
import chisel3.util.MuxLookup
import chisel3.util.is
import chisel3.util.switch
import gba.reg.DisplayState

final class ObjRendererIo extends Bundle {
  val display = Input(new DisplayState)
  val oamScanAddr = Output(UInt(8.W))
  val oamScanReadData = Input(UInt(32.W))
  val oamScanReadValid = Input(Bool())
  val vramScanAddr = Output(UInt(15.W))
  val vramScanReadData = Input(UInt(32.W))
  val vramScanReadValid = Input(Bool())
  val paletteScanAddr = Output(UInt(8.W))
  val paletteScanReadData = Input(UInt(32.W))
  val paletteScanReadValid = Input(Bool())
  val pixel = Output(new PixelOut)
  val debug = Output(UInt(32.W))
}

final class ObjRenderer extends Module {
  val io = IO(new ObjRendererIo)

  private def expand5(value: UInt): UInt = Cat(value, value(4))
  private def rgb15ToRgb18(value: UInt): UInt = Cat(expand5(value(4, 0)), expand5(value(9, 5)), expand5(value(14, 10)))

  private def widthFor(shape: UInt, size: UInt): UInt = {
    MuxLookup(Cat(shape, size), 8.U(7.W))(
      Seq(
        "b0000".U -> 8.U,
        "b0001".U -> 16.U,
        "b0010".U -> 32.U,
        "b0011".U -> 64.U,
        "b0100".U -> 16.U,
        "b0101".U -> 32.U,
        "b0110".U -> 32.U,
        "b0111".U -> 64.U,
        "b1000".U -> 8.U,
        "b1001".U -> 8.U,
        "b1010".U -> 16.U,
        "b1011".U -> 32.U
      )
    )
  }

  private def heightFor(shape: UInt, size: UInt): UInt = {
    MuxLookup(Cat(shape, size), 8.U(7.W))(
      Seq(
        "b0000".U -> 8.U,
        "b0001".U -> 16.U,
        "b0010".U -> 32.U,
        "b0011".U -> 64.U,
        "b0100".U -> 8.U,
        "b0101".U -> 8.U,
        "b0110".U -> 16.U,
        "b0111".U -> 32.U,
        "b1000".U -> 16.U,
        "b1001".U -> 32.U,
        "b1010".U -> 32.U,
        "b1011".U -> 64.U
      )
    )
  }

  val states = Enum(27)
  val idle = states(0)
  val oam0Req = states(1)
  val oam0Wait0 = states(2)
  val oam0Wait1 = states(3)
  val oam1Req = states(4)
  val oam1Wait0 = states(5)
  val oam1Wait1 = states(6)
  val affinePaReq = states(7)
  val affinePaWait0 = states(8)
  val affinePaWait1 = states(9)
  val affinePbReq = states(10)
  val affinePbWait0 = states(11)
  val affinePbWait1 = states(12)
  val affinePcReq = states(13)
  val affinePcWait0 = states(14)
  val affinePcWait1 = states(15)
  val affinePdReq = states(16)
  val affinePdWait0 = states(17)
  val affinePdWait1 = states(18)
  val pixelSetup = states(19)
  val tileReq = states(20)
  val tileWait0 = states(21)
  val tileWait1 = states(22)
  val paletteReq = states(23)
  val paletteWait0 = states(24)
  val paletteWait1 = states(25)
  val nextPixel = states(26)

  val state = RegInit(idle)
  val objIndex = RegInit(0.U(7.W))
  val scanDone = RegInit(false.B)
  val pixelX = RegInit(0.U(7.W))
  val pixelY = RegInit(0.U(7.W))
  val attr0 = RegInit(0.U(16.W))
  val attr1 = RegInit(0.U(16.W))
  val attr2 = RegInit(0.U(16.W))
  val affinePa = RegInit(0.U(16.W))
  val affinePb = RegInit(0.U(16.W))
  val affinePc = RegInit(0.U(16.W))
  val affinePd = RegInit(0.U(16.W))
  val objWidth = RegInit(8.U(7.W))
  val objHeight = RegInit(8.U(7.W))
  val fieldWidthReg = RegInit(8.U(8.W))
  val fieldHeightReg = RegInit(8.U(8.W))
  val objColorIndex = RegInit(0.U(8.W))
  val objPaletteHalf = RegInit(false.B)
  val objPaletteAddr = RegInit(0.U(8.W))
  val objPixelValid = RegInit(false.B)
  val objPixelColor = RegInit(0.U(15.W))
  val objPixelWindow = RegInit(false.B)
  val mosaicHCount = RegInit(15.U(4.W))
  val mosaicCachedValid = RegInit(false.B)
  val mosaicCachedWindow = RegInit(false.B)
  val mosaicCachedColor = RegInit(0.U(15.W))
  val mosaicRepeat = RegInit(false.B)
  val objPixelX = RegInit(0.U(8.W))
  val objPixelY = RegInit(0.U(8.W))
  val objVramAddr = RegInit(0.U(15.W))
  val objOamAddr = RegInit(0.U(8.W))
  val supportedCount = RegInit(0.U(8.W))
  val visibleCount = RegInit(0.U(8.W))
  val nonzeroCount = RegInit(0.U(8.W))
  val pixelOutCount = RegInit(0.U(8.W))

  val enabled = io.display.dispcnt(12) && !io.display.dispcnt(7) && !io.display.vblank && io.display.vcount < 160.U
  val oneDimMapping = io.display.dispcnt(6)
  val affine = attr0(8)
  val disabled = !affine && attr0(9)
  val objMode = attr0(11, 10)
  val color256 = attr0(13)
  val shape = attr0(15, 14)
  val size = attr1(15, 14)
  val hFlip = !affine && attr1(12)
  val vFlip = !affine && attr1(13)
  val rawY = attr0(7, 0)
  val rawX = attr1(8, 0)
  val tileNumber = attr2(9, 0)
  val paletteBank = attr2(15, 12)
  val supportedObj = enabled && shape =/= 3.U && ((!affine && !disabled) || affine)
  val affineDouble = affine && attr0(9)
  val fieldWidth = fieldWidthReg
  val fieldHeight = fieldHeightReg
  val screenXFull = rawX + pixelX
  val screenYFull = rawY + pixelY
  val screenXWrapped = screenXFull(8, 0)
  val screenYWrapped = screenYFull(7, 0)

  val objMosaic = attr0(12)
  val mosaicVPeriod = Cat(0.U(4.W), io.display.mosaic(15, 12)) + 1.U
  val sourcePixelX = pixelX
  val fieldHeightWide = Cat(0.U(1.W), fieldHeight)
  val rawYWide = Cat(0.U(1.W), rawY)
  val objTopWrapThreshold = 256.U(9.W) - fieldHeightWide
  val objTopSigned = Mux(rawYWide > objTopWrapThreshold, rawYWide.asSInt - 256.S(10.W), rawYWide.asSInt)
  val screenMosaicBaseY = screenYWrapped - (screenYWrapped % mosaicVPeriod)
  val mosaicSourceY = Cat(0.U(1.W), screenMosaicBaseY).asSInt - objTopSigned
  val verticalMosaicActive = objMosaic && io.display.mosaic(15, 12) =/= 0.U
  val verticalMosaicSourceValid =
    !verticalMosaicActive || (mosaicSourceY >= 0.S && mosaicSourceY < fieldHeightWide.asSInt)
  val sourcePixelY = Mux(verticalMosaicActive, mosaicSourceY.asUInt(6, 0), pixelY)
  val affineRelX = sourcePixelX.zext - (fieldWidth >> 1).zext
  val affineRelY = sourcePixelY.zext - (fieldHeight >> 1).zext
  val affineSourceXRaw =
    ((affinePa.asSInt * affineRelX) + (affinePb.asSInt * affineRelY) + Cat(objWidth, 0.U(7.W)).zext) >> 8
  val affineSourceYRaw =
    ((affinePc.asSInt * affineRelX) + (affinePd.asSInt * affineRelY) + Cat(objHeight, 0.U(7.W)).zext) >> 8
  val affineInBounds =
    affineSourceXRaw >= 0.S && affineSourceYRaw >= 0.S &&
      affineSourceXRaw < objWidth.zext && affineSourceYRaw < objHeight.zext
  val pixelVisible = screenXWrapped < 240.U && screenYWrapped < 160.U
  val localX = Mux(affine, affineSourceXRaw.asUInt(6, 0), Mux(hFlip, objWidth - 1.U - sourcePixelX, sourcePixelX))
  val localY = Mux(affine, affineSourceYRaw.asUInt(6, 0), Mux(vFlip, objHeight - 1.U - sourcePixelY, sourcePixelY))
  val tilesPerRow = objWidth(6, 3)
  val tileX = localX(6, 3)
  val tileY = localY(6, 3)
  val tileStep = Mux(color256, 2.U(11.W), 1.U(11.W))
  val baseTileNumber = Mux(color256 && !oneDimMapping, Cat(tileNumber(9, 1), 0.U(1.W)), tileNumber)
  val linearTileOffset = (tileY * tilesPerRow + tileX) * tileStep
  val tileIndex = baseTileNumber + Mux(oneDimMapping, linearTileOffset, tileY * 32.U(11.W) + tileX * tileStep)
  val tileByteOffset4bpp = Cat(tileIndex, 0.U(5.W)) + Cat(0.U(6.W), localY(2, 0), 0.U(2.W)) + Cat(0.U(8.W), localX(2, 1))
  val tileByteOffset8bpp = Cat(tileIndex, 0.U(5.W)) + Cat(0.U(5.W), localY(2, 0), 0.U(3.W)) + Cat(0.U(8.W), localX(2, 0))
  val tileByteOffset = Mux(color256, tileByteOffset8bpp, tileByteOffset4bpp)
  val tileWordAddr = "h4000".U(15.W) + tileByteOffset(14, 2)
  val bitmapModeObjGap = io.display.dispcnt(2, 0) >= 3.U && tileByteOffset < "h4000".U
  val tileByteLane = tileByteOffset(1, 0)
  val tileByte = MuxLookup(tileByteLane, io.vramScanReadData(7, 0))(
    Seq(
      0.U -> io.vramScanReadData(7, 0),
      1.U -> io.vramScanReadData(15, 8),
      2.U -> io.vramScanReadData(23, 16),
      3.U -> io.vramScanReadData(31, 24)
    )
  )
  val tileNibble = Mux(localX(0), tileByte(7, 4), tileByte(3, 0))
  val nextColorIndex = Mux(color256, tileByte, Cat(0.U(4.W), tileNibble))
  val nextPaletteIndex = Mux(color256, nextColorIndex, Cat(paletteBank, tileNibble))
  val paletteColor = Mux(objPaletteHalf, io.paletteScanReadData(30, 16), io.paletteScanReadData(14, 0))
  val affineMatrixBase = Cat(attr1(13, 9), 0.U(3.W))
  val nextObjWidth = widthFor(attr0(15, 14), attr1(15, 14))
  val nextObjHeight = heightFor(attr0(15, 14), attr1(15, 14))
  val nextAffineDouble = attr0(8) && attr0(9)
  val nextFieldWidth = Mux(nextAffineDouble, Cat(nextObjWidth, 0.U(1.W)), Cat(0.U(1.W), nextObjWidth))
  val nextFieldHeight = Mux(nextAffineDouble, Cat(nextObjHeight, 0.U(1.W)), Cat(0.U(1.W), nextObjHeight))
  val nextRawYWide = Cat(0.U(1.W), attr0(7, 0))
  val nextObjTopWrapThreshold = 256.U(9.W) - Cat(0.U(1.W), nextFieldHeight)
  val nextObjTopSigned =
    Mux(nextRawYWide > nextObjTopWrapThreshold, nextRawYWide.asSInt - 256.S(10.W), nextRawYWide.asSInt)
  val targetLineSigned = Cat(0.U(1.W), io.display.vcount).asSInt
  val nextLineObjY = targetLineSigned - nextObjTopSigned
  val nextLineInField = nextLineObjY >= 0.S && nextLineObjY < Cat(0.U(1.W), nextFieldHeight).asSInt

  def advancePixel(): Unit = {
    when(pixelX === fieldWidth - 1.U) {
      pixelX := 0.U
      finishObject()
    }.otherwise {
      pixelX := pixelX + 1.U
      state := pixelSetup
    }
  }

  def finishObject(): Unit = {
    when(objIndex === 127.U) {
      scanDone := true.B
    }.otherwise {
      objIndex := objIndex + 1.U
    }
    state := idle
  }

  objPixelValid := false.B
  objPixelWindow := false.B
  when(!enabled || io.display.hblank || io.display.hblankTrigger) {
    state := idle
    objIndex := 0.U
    scanDone := false.B
    pixelX := 0.U
    pixelY := 0.U
    mosaicHCount := 15.U
    mosaicCachedValid := false.B
    mosaicCachedWindow := false.B
    mosaicCachedColor := 0.U
    mosaicRepeat := false.B
  }.otherwise {
    switch(state) {
      is(idle) {
        when(!scanDone) {
          objOamAddr := Cat(objIndex, 0.U(1.W))
          state := oam0Req
        }
      }
      is(oam0Req) {
        state := oam0Wait0
      }
      is(oam0Wait0) {
        state := oam0Wait1
      }
      is(oam0Wait1) {
        when(io.oamScanReadValid) {
          attr0 := io.oamScanReadData(15, 0)
          attr1 := io.oamScanReadData(31, 16)
          objOamAddr := Cat(objIndex, 0.U(1.W)) + 1.U
          state := oam1Req
        }
      }
      is(oam1Req) {
        state := oam1Wait0
      }
      is(oam1Wait0) {
        state := oam1Wait1
      }
      is(oam1Wait1) {
        when(io.oamScanReadValid) {
          attr2 := io.oamScanReadData(15, 0)
          objWidth := nextObjWidth
          objHeight := nextObjHeight
          fieldWidthReg := nextFieldWidth
          fieldHeightReg := nextFieldHeight
          pixelX := 0.U
          pixelY := nextLineObjY.asUInt(6, 0)
          when(supportedObj && nextLineInField) {
            supportedCount := supportedCount + 1.U
            when(affine) {
              objOamAddr := affineMatrixBase + 1.U
              state := affinePaReq
            }.otherwise {
              state := pixelSetup
            }
          }.otherwise {
            finishObject()
          }
        }
      }
      is(affinePaReq) {
        state := affinePaWait0
      }
      is(affinePaWait0) {
        state := affinePaWait1
      }
      is(affinePaWait1) {
        when(io.oamScanReadValid) {
          attr2 := io.oamScanReadData(15, 0)
          affinePa := io.oamScanReadData(31, 16)
          objOamAddr := affineMatrixBase + 3.U
          state := affinePbReq
        }
      }
      is(affinePbReq) {
        state := affinePbWait0
      }
      is(affinePbWait0) {
        state := affinePbWait1
      }
      is(affinePbWait1) {
        when(io.oamScanReadValid) {
          affinePb := io.oamScanReadData(31, 16)
          objOamAddr := affineMatrixBase + 5.U
          state := affinePcReq
        }
      }
      is(affinePcReq) {
        state := affinePcWait0
      }
      is(affinePcWait0) {
        state := affinePcWait1
      }
      is(affinePcWait1) {
        when(io.oamScanReadValid) {
          affinePc := io.oamScanReadData(31, 16)
          objOamAddr := affineMatrixBase + 7.U
          state := affinePdReq
        }
      }
      is(affinePdReq) {
        state := affinePdWait0
      }
      is(affinePdWait0) {
        state := affinePdWait1
      }
      is(affinePdWait1) {
        when(io.oamScanReadValid) {
          affinePd := io.oamScanReadData(31, 16)
          state := pixelSetup
        }
      }
      is(pixelSetup) {
        when(pixelVisible && verticalMosaicSourceValid && (!affine || affineInBounds)) {
          visibleCount := visibleCount + 1.U
          objPixelX := screenXWrapped(7, 0)
          objPixelY := screenYWrapped
          when(objMosaic && mosaicHCount < io.display.mosaic(11, 8)) {
            mosaicHCount := mosaicHCount + 1.U
            mosaicRepeat := true.B
            objVramAddr := tileWordAddr
            state := tileReq
          }.otherwise {
            mosaicHCount := 0.U
            when(!objMosaic) {
              mosaicHCount := 15.U
            }
            mosaicRepeat := false.B
            objVramAddr := tileWordAddr
            state := tileReq
          }
        }.otherwise {
          advancePixel()
        }
      }
      is(tileReq) {
        state := tileWait0
      }
      is(tileWait0) {
        state := tileWait1
      }
      is(tileWait1) {
        when(io.vramScanReadValid) {
          objColorIndex := Mux(bitmapModeObjGap, 0.U, nextColorIndex)
          objPaletteHalf := nextPaletteIndex(0)
          objPaletteAddr := "h80".U(8.W) + nextPaletteIndex(7, 1)
          when(!bitmapModeObjGap && nextColorIndex =/= 0.U) {
            nonzeroCount := nonzeroCount + 1.U
          }
          when(mosaicRepeat && objMode =/= 2.U) {
            state := paletteReq
          }.elsewhen(mosaicRepeat) {
            objPixelColor := mosaicCachedColor
            objPixelWindow := mosaicCachedWindow
            objPixelValid := mosaicCachedValid
            when(mosaicCachedValid) {
              pixelOutCount := pixelOutCount + 1.U
            }
            state := nextPixel
          }.elsewhen(bitmapModeObjGap || nextColorIndex === 0.U) {
            mosaicCachedValid := false.B
            mosaicCachedWindow := false.B
            mosaicCachedColor := 0.U
            state := nextPixel
          }.elsewhen(objMode === 2.U) {
            objPixelWindow := true.B
            objPixelValid := true.B
            mosaicCachedValid := true.B
            mosaicCachedWindow := true.B
            mosaicCachedColor := objPixelColor
            pixelOutCount := pixelOutCount + 1.U
            state := nextPixel
          }.otherwise {
            state := paletteReq
          }
        }
      }
      is(paletteReq) {
        state := paletteWait0
      }
      is(paletteWait0) {
        state := paletteWait1
      }
      is(paletteWait1) {
        when(io.paletteScanReadValid) {
          when(mosaicRepeat) {
            objPixelColor := mosaicCachedColor
            objPixelWindow := mosaicCachedWindow
            objPixelValid := mosaicCachedValid
            when(mosaicCachedValid) {
              pixelOutCount := pixelOutCount + 1.U
            }
          }.otherwise {
            objPixelColor := paletteColor
            objPixelValid := true.B
            mosaicCachedColor := paletteColor
            mosaicCachedValid := true.B
            mosaicCachedWindow := false.B
            pixelOutCount := pixelOutCount + 1.U
          }
          state := nextPixel
        }
      }
      is(nextPixel) {
        advancePixel()
      }
    }
  }

  val objPixelAddr = objPixelY * 240.U(16.W) + objPixelX
  io.oamScanAddr := objOamAddr
  io.vramScanAddr := objVramAddr
  io.paletteScanAddr := objPaletteAddr
  io.pixel.x := objPixelX
  io.pixel.y := objPixelY
  io.pixel.addr := objPixelAddr
  io.pixel.color15 := objPixelColor
  io.pixel.layer := 4.U
  io.pixel.priority := attr2(11, 10)
  io.pixel.semiTransparent := attr0(11, 10) === 1.U
  io.pixel.objWindow := objPixelWindow
  io.pixel.data := rgb15ToRgb18(objPixelColor)
  io.pixel.we := objPixelValid
  io.debug := Cat(nonzeroCount, pixelOutCount, objPixelX, objPixelY)
}

final class ObjRendererCheck extends Module {
  val io = IO(new ObjRendererIo)
  val renderer = Module(new ObjRenderer)
  renderer.io <> io
}
