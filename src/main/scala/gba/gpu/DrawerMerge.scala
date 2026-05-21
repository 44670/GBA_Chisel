package gba.gpu

import chisel3._
import chisel3.util.Cat

final class MergeLayerPixel extends Bundle {
  val valid = Bool()
  val color = UInt(15.W)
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
  val outColor = Output(UInt(15.W))
  val outRgb18 = Output(UInt(18.W))
  val outLayer = Output(UInt(2.W))
}

final class DrawerMerge extends Module {
  val io = IO(new DrawerMergeIo)

  private def expand5(value: UInt): UInt = Cat(value, value(4))
  private def rgb15ToRgb18(value: UInt): UInt = Cat(expand5(value(14, 10)), expand5(value(9, 5)), expand5(value(4, 0)))

  val objWins = io.obj.valid && (!io.bg.valid || io.obj.priority <= io.bg.priority)
  val bgWins = io.bg.valid && !objWins
  val backdropFirstTarget = io.bldcnt(5)
  val backdropSecondTarget = io.bldcnt(13)

  val topColor = Mux(objWins, io.obj.color, Mux(bgWins, io.bg.color, io.backdrop))
  val topFirstTarget = Mux(objWins, io.obj.firstTarget, Mux(bgWins, io.bg.firstTarget, backdropFirstTarget))

  val bgSecondCandidate = io.bg.valid && io.bg.secondTarget
  val objSecondCandidate = io.obj.valid && io.obj.secondTarget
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
    val outColor = Output(UInt(15.W))
    val outRgb18 = Output(UInt(18.W))
    val outLayer = Output(UInt(2.W))
  })

  val merge = Module(new DrawerMerge)
  merge.io.bg.valid := io.bgValid
  merge.io.bg.color := io.bgColor
  merge.io.bg.priority := io.bgPriority
  merge.io.bg.firstTarget := io.bgFirstTarget
  merge.io.bg.secondTarget := io.bgSecondTarget
  merge.io.bg.semiTransparent := io.bgSemiTransparent
  merge.io.obj.valid := io.objValid
  merge.io.obj.color := io.objColor
  merge.io.obj.priority := io.objPriority
  merge.io.obj.firstTarget := io.objFirstTarget
  merge.io.obj.secondTarget := io.objSecondTarget
  merge.io.obj.semiTransparent := io.objSemiTransparent
  merge.io.backdrop := io.backdrop
  merge.io.bldcnt := io.bldcnt
  merge.io.bldalpha := io.bldalpha
  merge.io.bldy := io.bldy
  io.outColor := merge.io.outColor
  io.outRgb18 := merge.io.outRgb18
  io.outLayer := merge.io.outLayer
}
