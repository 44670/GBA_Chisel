package gba.gpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

final class MergeLayerPixel extends Bundle {
  val valid = Bool()
  val color = UInt(15.W)
  val layer = UInt(3.W)
  val priority = UInt(2.W)
  val firstTarget = Bool()
  val secondTarget = Bool()
  val semiTransparent = Bool()
}

final class DrawerMergeIo extends Bundle {
  val bg = Input(new MergeLayerPixel)
  val obj = Input(new MergeLayerPixel)
  val backdrop = Input(UInt(15.W))
  val bldcnt = Input(UInt(16.W))
  val bldalpha = Input(UInt(16.W))
  val bldy = Input(UInt(5.W))
  val x = Input(UInt(8.W))
  val y = Input(UInt(8.W))
  val dispcnt = Input(UInt(16.W))
  val win0h = Input(UInt(16.W))
  val win1h = Input(UInt(16.W))
  val win0v = Input(UInt(16.W))
  val win1v = Input(UInt(16.W))
  val winin = Input(UInt(16.W))
  val winout = Input(UInt(16.W))
  val objWindow = Input(Bool())
  val outColor = Output(UInt(15.W))
  val outRgb18 = Output(UInt(18.W))
  val outLayer = Output(UInt(2.W))
}

final class DrawerMerge extends Module {
  val io = IO(new DrawerMergeIo)

  private def expand5(value: UInt): UInt = Cat(value, value(4))
  private def rgb15ToRgb18(value: UInt): UInt = Cat(expand5(value(14, 10)), expand5(value(9, 5)), expand5(value(4, 0)))
  private def inWindow(pos: UInt, start: UInt, end: UInt): Bool =
    Mux(start <= end, pos >= start && pos < end, pos >= start || pos < end)
  private def bgWindowEnable(enables: UInt, layer: UInt): Bool =
    MuxLookup(layer, false.B)(Seq(0.U -> enables(0), 1.U -> enables(1), 2.U -> enables(2), 3.U -> enables(3)))

  val win0On = io.dispcnt(13)
  val win1On = io.dispcnt(14)
  val anyWindow = win0On || win1On || io.dispcnt(15)
  val inWin0 =
    win0On &&
      inWindow(io.x, io.win0h(15, 8), io.win0h(7, 0)) &&
      inWindow(io.y, io.win0v(15, 8), io.win0v(7, 0))
  val inWin1 =
    win1On &&
      inWindow(io.x, io.win1h(15, 8), io.win1h(7, 0)) &&
      inWindow(io.y, io.win1v(15, 8), io.win1v(7, 0))
  val windowEnables = Mux(
    anyWindow,
    Mux(inWin0, io.winin(5, 0), Mux(inWin1, io.winin(13, 8), Mux(io.dispcnt(15) && io.objWindow, io.winout(13, 8), io.winout(5, 0)))),
    "h3f".U
  )
  val specialEffectsEnabled = windowEnables(5)
  val bgVisible = io.bg.valid && bgWindowEnable(windowEnables, io.bg.layer)
  val objVisible = io.obj.valid && windowEnables(4)

  val objWins = objVisible && (!bgVisible || io.obj.priority <= io.bg.priority)
  val bgWins = bgVisible && !objWins
  val backdropFirstTarget = io.bldcnt(5) && specialEffectsEnabled
  val backdropSecondTarget = io.bldcnt(13) && specialEffectsEnabled

  val topColor = Mux(objWins, io.obj.color, Mux(bgWins, io.bg.color, io.backdrop))
  val topFirstTarget = specialEffectsEnabled && Mux(objWins, io.obj.firstTarget, Mux(bgWins, io.bg.firstTarget, backdropFirstTarget))

  val bgSecondCandidate = bgVisible && io.bg.secondTarget && specialEffectsEnabled
  val objSecondCandidate = objVisible && io.obj.secondTarget && specialEffectsEnabled
  val secondColor = Mux(
    objWins,
    Mux(bgSecondCandidate, io.bg.color, io.backdrop),
    Mux(bgWins, Mux(objSecondCandidate, io.obj.color, io.backdrop), io.backdrop)
  )
  val secondTarget = Mux(
    objWins,
    bgSecondCandidate || backdropSecondTarget,
    Mux(bgWins, objSecondCandidate || backdropSecondTarget, backdropSecondTarget)
  )

  val mode = io.bldcnt(7, 6)
  val alphaColor = ColorEffects.alphaBlend(topColor, secondColor, io.bldalpha)
  val brightnessColor = ColorEffects.applyBrightness(topColor, io.bldcnt, io.bldy, topFirstTarget)
  val semiTransparentObjAlpha = objWins && io.obj.semiTransparent && secondTarget && specialEffectsEnabled
  val finalColor = Mux(semiTransparentObjAlpha || (topFirstTarget && secondTarget && mode === 1.U), alphaColor, brightnessColor)

  io.outColor := finalColor
  io.outRgb18 := rgb15ToRgb18(finalColor)
  io.outLayer := Mux(objWins, 1.U, Mux(bgWins, 0.U, 2.U))
}

final class DrawerMergeCheck extends Module {
  val io = IO(new Bundle {
    val bgValid = Input(Bool())
    val bgColor = Input(UInt(15.W))
    val bgLayer = Input(UInt(3.W))
    val bgPriority = Input(UInt(2.W))
    val bgFirstTarget = Input(Bool())
    val bgSecondTarget = Input(Bool())
    val bgSemiTransparent = Input(Bool())
    val objValid = Input(Bool())
    val objColor = Input(UInt(15.W))
    val objPriority = Input(UInt(2.W))
    val objFirstTarget = Input(Bool())
    val objSecondTarget = Input(Bool())
    val objSemiTransparent = Input(Bool())
    val backdrop = Input(UInt(15.W))
    val bldcnt = Input(UInt(16.W))
    val bldalpha = Input(UInt(16.W))
    val bldy = Input(UInt(5.W))
    val x = Input(UInt(8.W))
    val y = Input(UInt(8.W))
    val dispcnt = Input(UInt(16.W))
    val win0h = Input(UInt(16.W))
    val win1h = Input(UInt(16.W))
    val win0v = Input(UInt(16.W))
    val win1v = Input(UInt(16.W))
    val winin = Input(UInt(16.W))
    val winout = Input(UInt(16.W))
    val objWindow = Input(Bool())
    val outColor = Output(UInt(15.W))
    val outRgb18 = Output(UInt(18.W))
    val outLayer = Output(UInt(2.W))
  })

  val merge = Module(new DrawerMerge)
  merge.io.bg.valid := io.bgValid
  merge.io.bg.color := io.bgColor
  merge.io.bg.layer := io.bgLayer
  merge.io.bg.priority := io.bgPriority
  merge.io.bg.firstTarget := io.bgFirstTarget
  merge.io.bg.secondTarget := io.bgSecondTarget
  merge.io.bg.semiTransparent := io.bgSemiTransparent
  merge.io.obj.valid := io.objValid
  merge.io.obj.color := io.objColor
  merge.io.obj.layer := 4.U
  merge.io.obj.priority := io.objPriority
  merge.io.obj.firstTarget := io.objFirstTarget
  merge.io.obj.secondTarget := io.objSecondTarget
  merge.io.obj.semiTransparent := io.objSemiTransparent
  merge.io.backdrop := io.backdrop
  merge.io.bldcnt := io.bldcnt
  merge.io.bldalpha := io.bldalpha
  merge.io.bldy := io.bldy
  merge.io.x := io.x
  merge.io.y := io.y
  merge.io.dispcnt := io.dispcnt
  merge.io.win0h := io.win0h
  merge.io.win1h := io.win1h
  merge.io.win0v := io.win0v
  merge.io.win1v := io.win1v
  merge.io.winin := io.winin
  merge.io.winout := io.winout
  merge.io.objWindow := io.objWindow
  io.outColor := merge.io.outColor
  io.outRgb18 := merge.io.outRgb18
  io.outLayer := merge.io.outLayer
}
