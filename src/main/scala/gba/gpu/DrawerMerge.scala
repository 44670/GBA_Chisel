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
  val hblank = Input(Bool())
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
  private def firstTargetFor(layer: UInt, bldcnt: UInt): Bool =
    MuxLookup(layer, false.B)(
      Seq(0.U -> bldcnt(0), 1.U -> bldcnt(1), 2.U -> bldcnt(2), 3.U -> bldcnt(3), 4.U -> bldcnt(4), 5.U -> bldcnt(5))
    )
  private def secondTargetFor(layer: UInt, bldcnt: UInt): Bool =
    MuxLookup(layer, false.B)(
      Seq(0.U -> bldcnt(8), 1.U -> bldcnt(9), 2.U -> bldcnt(10), 3.U -> bldcnt(11), 4.U -> bldcnt(12), 5.U -> bldcnt(13))
    )

  val dispcntReg = RegInit(0.U(16.W))
  val win0hReg = RegInit(0.U(16.W))
  val win1hReg = RegInit(0.U(16.W))
  val win0vReg = RegInit(0.U(16.W))
  val win1vReg = RegInit(0.U(16.W))
  val wininReg = RegInit(0.U(16.W))
  val winoutReg = RegInit(0.U(16.W))
  val bldcntReg = RegInit(0.U(16.W))
  val bldalphaReg = RegInit(0.U(16.W))
  val bldyReg = RegInit(0.U(5.W))

  when(io.hblank) {
    dispcntReg := io.dispcnt
    win0hReg := io.win0h
    win1hReg := io.win1h
    win0vReg := io.win0v
    win1vReg := io.win1v
    wininReg := io.winin
    winoutReg := io.winout
    bldcntReg := io.bldcnt
    bldalphaReg := io.bldalpha
    bldyReg := io.bldy
  }

  val win0On = dispcntReg(13)
  val win1On = dispcntReg(14)
  val anyWindow = win0On || win1On || dispcntReg(15)
  val inWin0 =
    win0On &&
      inWindow(io.x, win0hReg(15, 8), win0hReg(7, 0)) &&
      inWindow(io.y, win0vReg(15, 8), win0vReg(7, 0))
  val inWin1 =
    win1On &&
      inWindow(io.x, win1hReg(15, 8), win1hReg(7, 0)) &&
      inWindow(io.y, win1vReg(15, 8), win1vReg(7, 0))
  val windowEnables = Mux(
    anyWindow,
    Mux(inWin0, wininReg(5, 0), Mux(inWin1, wininReg(13, 8), Mux(io.objWindow, winoutReg(13, 8), winoutReg(5, 0)))),
    "h3f".U
  )
  val specialEffectsEnabled = windowEnables(5)
  val bgVisible = io.bg.valid && bgWindowEnable(windowEnables, io.bg.layer)
  val objVisible = io.obj.valid && windowEnables(4)

  val objWins = objVisible && (!bgVisible || io.obj.priority <= io.bg.priority)
  val bgWins = bgVisible && !objWins
  val backdropLayer = 5.U(3.W)
  val bgFirstTarget = firstTargetFor(io.bg.layer, bldcntReg)
  val bgSecondTarget = secondTargetFor(io.bg.layer, bldcntReg)
  val objFirstTarget = firstTargetFor(4.U, bldcntReg)
  val objSecondTarget = secondTargetFor(4.U, bldcntReg)
  val backdropFirstTarget = firstTargetFor(backdropLayer, bldcntReg)
  val backdropSecondTarget = secondTargetFor(backdropLayer, bldcntReg)

  val topColor = Mux(objWins, io.obj.color, Mux(bgWins, io.bg.color, io.backdrop))
  val topFirstTarget = specialEffectsEnabled && Mux(objWins, objFirstTarget, Mux(bgWins, bgFirstTarget, backdropFirstTarget))

  val bgSecondCandidate = bgVisible
  val objSecondCandidate = objVisible
  val secondColor = Mux(
    objWins,
    Mux(bgSecondCandidate, io.bg.color, io.backdrop),
    Mux(bgWins, Mux(objSecondCandidate, io.obj.color, io.backdrop), io.backdrop)
  )
  val secondTarget = Mux(
    objWins,
    Mux(bgSecondCandidate, bgSecondTarget, backdropSecondTarget),
    Mux(bgWins, Mux(objSecondCandidate, objSecondTarget, backdropSecondTarget), false.B)
  )

  val mode = bldcntReg(7, 6)
  val alphaColor = ColorEffects.alphaBlend(topColor, secondColor, bldalphaReg)
  val brightnessColor = ColorEffects.applyBrightness(topColor, bldcntReg, bldyReg, topFirstTarget)
  val semiTransparentObjAlpha = objWins && io.obj.semiTransparent && secondTarget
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
    val hblank = Input(Bool())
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
  merge.io.hblank := io.hblank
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
