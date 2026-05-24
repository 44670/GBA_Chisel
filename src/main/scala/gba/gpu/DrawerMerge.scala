package gba.gpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.MuxLookup

final class MergeLayerPixel extends Bundle {
  val valid = Bool()
  val color = UInt(15.W)
  val layer = UInt(3.W)
  val priority = UInt(2.W)
  val semiTransparent = Bool()
}

final class DrawerMergeIo extends Bundle {
  val bg = Input(Vec(4, new MergeLayerPixel))
  val bgPriority = Input(Vec(4, UInt(2.W)))
  val obj = Input(new MergeLayerPixel)
  val backdrop = Input(UInt(15.W))
  val bldcnt = Input(UInt(16.W))
  val bldalpha = Input(UInt(16.W))
  val bldy = Input(UInt(5.W))
  val hblank = Input(Bool())
  val enable = Input(Bool())
  val x = Input(UInt(8.W))
  val y = Input(UInt(8.W))
  val addr = Input(UInt(16.W))
  val forcedBlank = Input(Bool())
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
  val outLayer = Output(UInt(3.W))
  val pixelColor = Output(UInt(15.W))
  val pixelRgb18 = Output(UInt(18.W))
  val pixelLayer = Output(UInt(3.W))
  val pixelX = Output(UInt(8.W))
  val pixelY = Output(UInt(8.W))
  val pixelAddr = Output(UInt(16.W))
  val pixelWe = Output(Bool())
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

  private def emptyLayer(layer: Int): MergeLayerPixel = {
    val wire = Wire(new MergeLayerPixel)
    wire.valid := false.B
    wire.color := 0.U
    wire.layer := layer.U
    wire.priority := 0.U
    wire.semiTransparent := false.B
    wire
  }

  private def chooseTop(candidates: Vec[MergeLayerPixel], obj: MergeLayerPixel): MergeLayerPixel = {
    var bestBg = candidates(0)
    for (i <- 1 until 4) {
      val take = candidates(i).valid && (!bestBg.valid || candidates(i).priority < bestBg.priority)
      val next = Wire(new MergeLayerPixel)
      next := Mux(take, candidates(i), bestBg)
      bestBg = next
    }

    val backdrop = Wire(new MergeLayerPixel)
    backdrop := emptyLayer(5)
    backdrop.valid := true.B
    val bestWithBackdrop = Mux(bestBg.valid, bestBg, backdrop)
    val top = Wire(new MergeLayerPixel)
    top := bestWithBackdrop
    when(obj.valid && (!bestBg.valid || obj.priority <= bestBg.priority)) {
      top := obj
    }
    top
  }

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
  val bgPriorityRegs = RegInit(VecInit(Seq.fill(4)(0.U(2.W))))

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
    for (i <- 0 until 4) {
      bgPriorityRegs(i) := io.bgPriority(i)
    }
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
  val backdropLayer = 5.U(3.W)
  val bgCandidates = Wire(Vec(4, new MergeLayerPixel))
  for (i <- 0 until 4) {
    bgCandidates(i) := io.bg(i)
    bgCandidates(i).valid := io.bg(i).valid && bgWindowEnable(windowEnables, i.U) && dispcntReg(8 + i)
    bgCandidates(i).layer := i.U
    bgCandidates(i).priority := bgPriorityRegs(i)
  }
  val objCandidate = Wire(new MergeLayerPixel)
  objCandidate := io.obj
  objCandidate.valid := io.obj.valid && windowEnables(4) && dispcntReg(12)
  objCandidate.layer := 4.U
  val topLayer = chooseTop(bgCandidates, objCandidate)
  val secondCandidates = Wire(Vec(4, new MergeLayerPixel))
  for (i <- 0 until 4) {
    secondCandidates(i) := bgCandidates(i)
    when(topLayer.valid && topLayer.layer === i.U) {
      secondCandidates(i).valid := false.B
    }
  }
  val secondObjCandidate = Wire(new MergeLayerPixel)
  secondObjCandidate := objCandidate
  when(topLayer.valid && topLayer.layer === 4.U) {
    secondObjCandidate.valid := false.B
  }
  val secondLayer = chooseTop(secondCandidates, secondObjCandidate)

  val topColor = Mux(topLayer.layer === backdropLayer, io.backdrop, topLayer.color)
  val topFirstTarget = specialEffectsEnabled && firstTargetFor(topLayer.layer, bldcntReg)
  val secondColor = Mux(secondLayer.layer === backdropLayer, io.backdrop, secondLayer.color)
  val secondTarget = secondTargetFor(secondLayer.layer, bldcntReg)

  val mode = bldcntReg(7, 6)
  val alphaColor = ColorEffects.alphaBlend(topColor, secondColor, bldalphaReg)
  val brightnessColor = ColorEffects.applyBrightness(topColor, bldcntReg, bldyReg, topFirstTarget)
  val semiTransparentObjAlpha = topLayer.layer === 4.U && topLayer.semiTransparent && secondTarget
  val finalColor = Mux(semiTransparentObjAlpha || (topFirstTarget && secondTarget && mode === 1.U), alphaColor, brightnessColor)

  io.outColor := finalColor
  io.outRgb18 := rgb15ToRgb18(finalColor)
  io.outLayer := topLayer.layer

  val mergeLatency = 5
  val pixelValidPipe = RegInit(VecInit(Seq.fill(mergeLatency)(false.B)))
  val pixelColorPipe = RegInit(VecInit(Seq.fill(mergeLatency)(0.U(15.W))))
  val pixelRgbPipe = RegInit(VecInit(Seq.fill(mergeLatency)(0.U(18.W))))
  val pixelLayerPipe = RegInit(VecInit(Seq.fill(mergeLatency)(0.U(3.W))))
  val pixelXPipe = RegInit(VecInit(Seq.fill(mergeLatency)(0.U(8.W))))
  val pixelYPipe = RegInit(VecInit(Seq.fill(mergeLatency)(0.U(8.W))))
  val pixelAddrPipe = RegInit(VecInit(Seq.fill(mergeLatency)(0.U(16.W))))

  val finalPixelColor = Mux(io.forcedBlank, "h7fff".U(15.W), finalColor)
  val finalRgb18 = Mux(io.forcedBlank, "h3ffff".U(18.W), rgb15ToRgb18(finalColor))
  pixelValidPipe(0) := io.enable
  pixelColorPipe(0) := finalPixelColor
  pixelRgbPipe(0) := finalRgb18
  pixelLayerPipe(0) := topLayer.layer
  pixelXPipe(0) := io.x
  pixelYPipe(0) := io.y
  pixelAddrPipe(0) := io.addr
  for (i <- 1 until mergeLatency) {
    pixelValidPipe(i) := pixelValidPipe(i - 1)
    pixelColorPipe(i) := pixelColorPipe(i - 1)
    pixelRgbPipe(i) := pixelRgbPipe(i - 1)
    pixelLayerPipe(i) := pixelLayerPipe(i - 1)
    pixelXPipe(i) := pixelXPipe(i - 1)
    pixelYPipe(i) := pixelYPipe(i - 1)
    pixelAddrPipe(i) := pixelAddrPipe(i - 1)
  }

  val pixelColorOut = RegInit(0.U(15.W))
  val pixelRgbOut = RegInit(0.U(18.W))
  val pixelLayerOut = RegInit(0.U(3.W))
  val pixelXOut = RegInit(0.U(8.W))
  val pixelYOut = RegInit(0.U(8.W))
  val pixelAddrOut = RegInit(0.U(16.W))

  when(pixelValidPipe(mergeLatency - 1)) {
    pixelColorOut := pixelColorPipe(mergeLatency - 1)
    pixelRgbOut := pixelRgbPipe(mergeLatency - 1)
    pixelLayerOut := pixelLayerPipe(mergeLatency - 1)
    pixelXOut := pixelXPipe(mergeLatency - 1)
    pixelYOut := pixelYPipe(mergeLatency - 1)
    pixelAddrOut := pixelAddrPipe(mergeLatency - 1)
  }

  val pixelOutValid = pixelValidPipe(mergeLatency - 1)
  io.pixelColor := Mux(pixelOutValid, pixelColorPipe(mergeLatency - 1), pixelColorOut)
  io.pixelRgb18 := Mux(pixelOutValid, pixelRgbPipe(mergeLatency - 1), pixelRgbOut)
  io.pixelLayer := Mux(pixelOutValid, pixelLayerPipe(mergeLatency - 1), pixelLayerOut)
  io.pixelX := Mux(pixelOutValid, pixelXPipe(mergeLatency - 1), pixelXOut)
  io.pixelY := Mux(pixelOutValid, pixelYPipe(mergeLatency - 1), pixelYOut)
  io.pixelAddr := Mux(pixelOutValid, pixelAddrPipe(mergeLatency - 1), pixelAddrOut)
  io.pixelWe := pixelOutValid
}

final class DrawerMergeCheck extends Module {
  val io = IO(new Bundle {
    val bgValid = Input(Bool())
    val bgColor = Input(UInt(15.W))
    val bgLayer = Input(UInt(3.W))
    val bgPriority = Input(UInt(2.W))
    val bgSemiTransparent = Input(Bool())
    val bg1Valid = Input(Bool())
    val bg1Color = Input(UInt(15.W))
    val bg1Priority = Input(UInt(2.W))
    val bg2Valid = Input(Bool())
    val bg2Color = Input(UInt(15.W))
    val bg2Priority = Input(UInt(2.W))
    val bg3Valid = Input(Bool())
    val bg3Color = Input(UInt(15.W))
    val bg3Priority = Input(UInt(2.W))
    val bgPriorityOverrideValid = Input(Bool())
    val bgPriorityOverride = Input(Vec(4, UInt(2.W)))
    val objValid = Input(Bool())
    val objColor = Input(UInt(15.W))
    val objPriority = Input(UInt(2.W))
    val objSemiTransparent = Input(Bool())
    val backdrop = Input(UInt(15.W))
    val bldcnt = Input(UInt(16.W))
    val bldalpha = Input(UInt(16.W))
    val bldy = Input(UInt(5.W))
    val hblank = Input(Bool())
    val enable = Input(Bool())
    val x = Input(UInt(8.W))
    val y = Input(UInt(8.W))
    val addr = Input(UInt(16.W))
    val forcedBlank = Input(Bool())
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
    val outLayer = Output(UInt(3.W))
    val pixelColor = Output(UInt(15.W))
    val pixelRgb18 = Output(UInt(18.W))
    val pixelLayer = Output(UInt(3.W))
    val pixelX = Output(UInt(8.W))
    val pixelY = Output(UInt(8.W))
    val pixelAddr = Output(UInt(16.W))
    val pixelWe = Output(Bool())
  })

  val merge = Module(new DrawerMerge)
  for (i <- 0 until 4) {
    merge.io.bg(i).valid := io.bgValid && io.bgLayer === i.U
    merge.io.bg(i).color := io.bgColor
    merge.io.bg(i).layer := i.U
    merge.io.bg(i).priority := io.bgPriority
    merge.io.bg(i).semiTransparent := io.bgSemiTransparent
    merge.io.bgPriority(i) := Mux(io.bgPriorityOverrideValid, io.bgPriorityOverride(i), merge.io.bg(i).priority)
  }
  when(io.bg1Valid) {
    merge.io.bg(1).valid := true.B
    merge.io.bg(1).color := io.bg1Color
    merge.io.bg(1).priority := io.bg1Priority
    merge.io.bgPriority(1) := Mux(io.bgPriorityOverrideValid, io.bgPriorityOverride(1), io.bg1Priority)
  }
  when(io.bg2Valid) {
    merge.io.bg(2).valid := true.B
    merge.io.bg(2).color := io.bg2Color
    merge.io.bg(2).priority := io.bg2Priority
    merge.io.bgPriority(2) := Mux(io.bgPriorityOverrideValid, io.bgPriorityOverride(2), io.bg2Priority)
  }
  when(io.bg3Valid) {
    merge.io.bg(3).valid := true.B
    merge.io.bg(3).color := io.bg3Color
    merge.io.bg(3).priority := io.bg3Priority
    merge.io.bgPriority(3) := Mux(io.bgPriorityOverrideValid, io.bgPriorityOverride(3), io.bg3Priority)
  }
  merge.io.obj.valid := io.objValid
  merge.io.obj.color := io.objColor
  merge.io.obj.layer := 4.U
  merge.io.obj.priority := io.objPriority
  merge.io.obj.semiTransparent := io.objSemiTransparent
  merge.io.backdrop := io.backdrop
  merge.io.bldcnt := io.bldcnt
  merge.io.bldalpha := io.bldalpha
  merge.io.bldy := io.bldy
  merge.io.hblank := io.hblank
  merge.io.enable := io.enable
  merge.io.x := io.x
  merge.io.y := io.y
  merge.io.addr := io.addr
  merge.io.forcedBlank := io.forcedBlank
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
  io.pixelColor := merge.io.pixelColor
  io.pixelRgb18 := merge.io.pixelRgb18
  io.pixelLayer := merge.io.pixelLayer
  io.pixelX := merge.io.pixelX
  io.pixelY := merge.io.pixelY
  io.pixelAddr := merge.io.pixelAddr
  io.pixelWe := merge.io.pixelWe
}
