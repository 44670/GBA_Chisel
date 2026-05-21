package gba.gpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup
import gba.reg.DisplayState

final class PixelOut extends Bundle {
  val x = UInt(8.W)
  val y = UInt(8.W)
  val addr = UInt(16.W)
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
  val pixel = Output(new PixelOut)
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
  val visible = io.display.dot < 240.U && io.display.vcount < 160.U
  val mode3 = mode === 3.U
  val mode4 = mode === 4.U
  val mode5 = mode === 5.U
  val bitmapMode = mode3 || mode4 || mode5
  val mode5InBounds = io.display.dot < 160.U && io.display.vcount < 128.U
  val active = bg2Enable && !forcedBlank && visible && bitmapMode && (!mode5 || mode5InBounds)

  val pixelIndex = io.display.vcount * 240.U(16.W) + io.display.dot
  val mode3WordAddr = pixelIndex(15, 1)
  val mode4PageWord = Mux(secondFrame, "h2800".U(15.W), 0.U(15.W))
  val mode4WordAddr = mode4PageWord + pixelIndex(15, 2)
  val mode5PixelIndex = io.display.vcount * 160.U(16.W) + io.display.dot
  val mode5PageWord = Mux(secondFrame, "h2800".U(15.W), 0.U(15.W))
  val mode5WordAddr = mode5PageWord + mode5PixelIndex(15, 1)

  io.vramScanAddr := MuxLookup(mode, 0.U(15.W))(
    Seq(
      3.U -> mode3WordAddr,
      4.U -> mode4WordAddr,
      5.U -> mode5WordAddr
    )
  )

  val xReg = RegNext(x, 0.U)
  val yReg = RegNext(y, 0.U)
  val modeReg = RegNext(mode, 0.U)
  val activeReg = RegNext(active, false.B)
  val pixelIndexReg = RegNext(pixelIndex, 0.U)
  val halfSelectReg = RegNext(Mux(mode5, io.display.dot(0), io.display.dot(0)), false.B)
  val byteSelectReg = RegNext(io.display.dot(1, 0), 0.U)
  val vramWordReg = RegNext(io.vramScanReadData, 0.U)
  val vramValidReg = RegNext(io.vramScanReadValid, false.B)

  val directColor = Mux(halfSelectReg, vramWordReg(31, 16), vramWordReg(15, 0))
  val paletteIndex = MuxLookup(byteSelectReg, vramWordReg(7, 0))(
    Seq(
      0.U -> vramWordReg(7, 0),
      1.U -> vramWordReg(15, 8),
      2.U -> vramWordReg(23, 16),
      3.U -> vramWordReg(31, 24)
    )
  )
  io.paletteScanAddr := paletteIndex(7, 1)

  val xReg2 = RegNext(xReg, 0.U)
  val yReg2 = RegNext(yReg, 0.U)
  val modeReg2 = RegNext(modeReg, 0.U)
  val activeReg2 = RegNext(activeReg, false.B)
  val pixelIndexReg2 = RegNext(pixelIndexReg, 0.U)
  val directColorReg = RegNext(directColor, 0.U)
  val vramValidReg2 = RegNext(vramValidReg, false.B)
  val paletteHalfSelectReg = RegNext(paletteIndex(0), false.B)
  val paletteWordReg = RegNext(io.paletteScanReadData, 0.U)
  val paletteValidReg = RegNext(io.paletteScanReadValid, false.B)
  val palettedColor = Mux(paletteHalfSelectReg, paletteWordReg(30, 16), paletteWordReg(14, 0))
  val color15 = Mux(modeReg2 === 4.U, palettedColor, directColorReg(14, 0))

  io.pixel.x := xReg2
  io.pixel.y := yReg2
  io.pixel.addr := pixelIndexReg2
  io.pixel.data := rgb15ToRgb18(color15)
  io.pixel.we := activeReg2 && vramValidReg2 && Mux(modeReg2 === 4.U, paletteValidReg, true.B)
}

final class BitmapRendererCheck extends Module {
  val io = IO(new BitmapRendererIo)
  val renderer = Module(new BitmapRenderer)
  renderer.io <> io
}
