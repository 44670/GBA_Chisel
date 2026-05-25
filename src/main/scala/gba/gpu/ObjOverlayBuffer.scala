package gba.gpu

import chisel3._
import chisel3.util.Cat

final class ObjOverlayBufferIo extends Bundle {
  val vblankEnter = Input(Bool())
  val readAddr = Input(UInt(16.W))
  val readEnable = Input(Bool())
  val writePixel = Input(new PixelOut)
  val objValid = Output(Bool())
  val objColor = Output(UInt(15.W))
  val objPriority = Output(UInt(2.W))
  val objSemiTransparent = Output(Bool())
  val objWindow = Output(Bool())
  val initClearing = Output(Bool())
}

final class ObjOverlayBuffer(overlayWords: Int = 240 * 160) extends Module {
  val io = IO(new ObjOverlayBufferIo)

  val objOverlay0 = SyncReadMem(overlayWords, UInt(20.W))
  val objOverlay1 = SyncReadMem(overlayWords, UInt(20.W))
  val objWindowOverlay0 = SyncReadMem(overlayWords, UInt(2.W))
  val objWindowOverlay1 = SyncReadMem(overlayWords, UInt(2.W))
  val overlayReadBank = RegInit(false.B)
  val overlayWriteBank = RegInit(true.B)
  val overlayReadTag = RegInit(false.B)
  val overlayWriteTag = RegInit(true.B)
  val overlayInitClearAddr = RegInit(0.U(16.W))
  val overlayInitClearBank = RegInit(false.B)
  val overlayInitClearing = RegInit(true.B)

  val overlayReadEnable = io.readEnable && !overlayInitClearing
  val overlayReadData0 = objOverlay0.read(io.readAddr, overlayReadEnable && !overlayReadBank)
  val overlayReadData1 = objOverlay1.read(io.readAddr, overlayReadEnable && overlayReadBank)
  val objWindowReadData0 = objWindowOverlay0.read(io.readAddr, overlayReadEnable && !overlayReadBank)
  val objWindowReadData1 = objWindowOverlay1.read(io.readAddr, overlayReadEnable && overlayReadBank)
  val objOverlayWriteReadEnable = io.writePixel.we && !overlayInitClearing
  val objOverlayReadData0 = objOverlay0.read(io.writePixel.addr, objOverlayWriteReadEnable && !overlayWriteBank)
  val objOverlayReadData1 = objOverlay1.read(io.writePixel.addr, objOverlayWriteReadEnable && overlayWriteBank)
  val overlayReadBankReg = RegNext(overlayReadBank, false.B)
  val overlayReadTagReg = RegNext(overlayReadTag, false.B)
  val objWriteBankReg = RegNext(overlayWriteBank, false.B)
  val objWriteTagReg = RegNext(overlayWriteTag, false.B)
  val overlayReadData = Mux(overlayReadBankReg, overlayReadData1, overlayReadData0)
  val objWindowReadData = Mux(overlayReadBankReg, objWindowReadData1, objWindowReadData0)
  val objOverlayReadData = Mux(objWriteBankReg, objOverlayReadData1, objOverlayReadData0)
  val objPixelWriteReg = RegNext(io.writePixel, 0.U.asTypeOf(new PixelOut))
  val objOverlayOccupied = objOverlayReadData(18) && (objOverlayReadData(19) === objWriteTagReg)
  val objOverlayPriority = objOverlayReadData(16, 15)
  val objWindowShouldWrite = objPixelWriteReg.we && objPixelWriteReg.objWindow
  val objOverlayShouldWrite =
    objPixelWriteReg.we && !objPixelWriteReg.objWindow && (!objOverlayOccupied || objPixelWriteReg.priority < objOverlayPriority)

  when(overlayInitClearing) {
    when(overlayInitClearBank) {
      objOverlay1.write(overlayInitClearAddr, 0.U)
      objWindowOverlay1.write(overlayInitClearAddr, 0.U)
    }.otherwise {
      objOverlay0.write(overlayInitClearAddr, 0.U)
      objWindowOverlay0.write(overlayInitClearAddr, 0.U)
    }
    when(overlayInitClearAddr === (overlayWords - 1).U) {
      overlayInitClearAddr := 0.U
      when(overlayInitClearBank) {
        overlayInitClearing := false.B
      }.otherwise {
        overlayInitClearBank := true.B
      }
    }.otherwise {
      overlayInitClearAddr := overlayInitClearAddr + 1.U
    }
  }.otherwise {
    when(io.vblankEnter) {
      overlayReadBank := overlayWriteBank
      overlayWriteBank := !overlayWriteBank
      overlayReadTag := overlayWriteTag
      overlayWriteTag := !overlayWriteTag
    }
    when(objWindowShouldWrite) {
      when(objWriteBankReg) {
        objWindowOverlay1.write(objPixelWriteReg.addr, Cat(objWriteTagReg, true.B))
      }.otherwise {
        objWindowOverlay0.write(objPixelWriteReg.addr, Cat(objWriteTagReg, true.B))
      }
    }.elsewhen(objOverlayShouldWrite) {
      val overlayWriteData = Cat(
        objWriteTagReg,
        1.U(1.W),
        objPixelWriteReg.semiTransparent,
        objPixelWriteReg.priority,
        objPixelWriteReg.color15
      )
      when(objWriteBankReg) {
        objOverlay1.write(objPixelWriteReg.addr, overlayWriteData)
      }.otherwise {
        objOverlay0.write(objPixelWriteReg.addr, overlayWriteData)
      }
    }
  }

  io.objValid := overlayReadData(18) && (overlayReadData(19) === overlayReadTagReg)
  io.objColor := overlayReadData(14, 0)
  io.objPriority := overlayReadData(16, 15)
  io.objSemiTransparent := overlayReadData(17)
  io.objWindow := objWindowReadData(0) && (objWindowReadData(1) === overlayReadTagReg)
  io.initClearing := overlayInitClearing
}

final class ObjOverlayBufferCheck extends Module {
  val io = IO(new Bundle {
    val vblankEnter = Input(Bool())
    val readAddr = Input(UInt(16.W))
    val readEnable = Input(Bool())
    val writeAddr = Input(UInt(16.W))
    val writeColor = Input(UInt(15.W))
    val writePriority = Input(UInt(2.W))
    val writeSemiTransparent = Input(Bool())
    val writeObjWindow = Input(Bool())
    val writeWe = Input(Bool())
    val objValid = Output(Bool())
    val objColor = Output(UInt(15.W))
    val objPriority = Output(UInt(2.W))
    val objSemiTransparent = Output(Bool())
    val objWindow = Output(Bool())
    val initClearing = Output(Bool())
  })

  val buffer = Module(new ObjOverlayBuffer(overlayWords = 16))
  buffer.io.vblankEnter := io.vblankEnter
  buffer.io.readAddr := io.readAddr
  buffer.io.readEnable := io.readEnable
  buffer.io.writePixel.x := 0.U
  buffer.io.writePixel.y := 0.U
  buffer.io.writePixel.addr := io.writeAddr
  buffer.io.writePixel.color15 := io.writeColor
  buffer.io.writePixel.layer := 4.U
  buffer.io.writePixel.priority := io.writePriority
  buffer.io.writePixel.semiTransparent := io.writeSemiTransparent
  buffer.io.writePixel.objWindow := io.writeObjWindow
  buffer.io.writePixel.data := 0.U
  buffer.io.writePixel.we := io.writeWe
  io.objValid := buffer.io.objValid
  io.objColor := buffer.io.objColor
  io.objPriority := buffer.io.objPriority
  io.objSemiTransparent := buffer.io.objSemiTransparent
  io.objWindow := buffer.io.objWindow
  io.initClearing := buffer.io.initClearing
}
