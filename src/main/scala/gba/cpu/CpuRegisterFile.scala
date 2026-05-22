package gba.cpu

import chisel3._
import chisel3.util.MuxLookup

final class CpuRegisterFileIo extends Bundle {
  val mode = Input(UInt(4.W))
  val cpsr = Input(UInt(32.W))

  val readIndexA = Input(UInt(5.W))
  val readIndexB = Input(UInt(5.W))
  val readIndexC = Input(UInt(5.W))
  val readIndexD = Input(UInt(5.W))
  val readUserBank = Input(Bool())
  val readDataA = Output(UInt(32.W))
  val readDataB = Output(UInt(32.W))
  val readDataC = Output(UInt(32.W))
  val readDataD = Output(UInt(32.W))
  val debugR1 = Output(UInt(32.W))
  val debugR2 = Output(UInt(32.W))
  val debugR3 = Output(UInt(32.W))
  val debugR4 = Output(UInt(32.W))
  val debugR7 = Output(UInt(32.W))
  val debugR12 = Output(UInt(32.W))
  val debugR13 = Output(UInt(32.W))
  val debugR14 = Output(UInt(32.W))

  val writeEnable = Input(Bool())
  val writeMode = Input(UInt(4.W))
  val writeIndex = Input(UInt(5.W))
  val writeData = Input(UInt(32.W))
  val writeUserBank = Input(Bool())
  val spsrWriteEnable = Input(Bool())
  val spsrWriteMode = Input(UInt(4.W))
  val spsrWriteData = Input(UInt(32.W))
}

object CpuRegisterFile {
  private def isUserOrSystem(mode: UInt): Bool = mode === CpuMode.user || mode === CpuMode.system
  private def isFiq(mode: UInt, userBank: Bool): Bool = mode === CpuMode.fiq && !userBank

  private def bankedR13R14Value(
      index: UInt,
      mode: UInt,
      userBank: Bool,
      userRegs: Vec[UInt],
      fiqRegs: Vec[UInt],
      irqRegs: Vec[UInt],
      supervisorRegs: Vec[UInt],
      abortRegs: Vec[UInt],
      undefinedRegs: Vec[UInt]
  ): UInt = {
    val r8Offset = (index - 8.U)(2, 0)
    val r13Offset = (index - 13.U)(0)
    val userValue = userRegs(r8Offset)
    MuxLookup(mode, userValue)(
      Seq(
        CpuMode.fiq -> Mux(userBank, userValue, fiqRegs(r8Offset)),
        CpuMode.irq -> Mux(userBank, userValue, irqRegs(r13Offset)),
        CpuMode.supervisor -> Mux(userBank, userValue, supervisorRegs(r13Offset)),
        CpuMode.abort -> Mux(userBank, userValue, abortRegs(r13Offset)),
        CpuMode.undefined -> Mux(userBank, userValue, undefinedRegs(r13Offset))
      )
    )
  }

  private def spsrValue(
      mode: UInt,
      cpsr: UInt,
      fiqSpsr: UInt,
      irqSpsr: UInt,
      supervisorSpsr: UInt,
      abortSpsr: UInt,
      undefinedSpsr: UInt
  ): UInt = {
    MuxLookup(mode, cpsr)(
      Seq(
        CpuMode.fiq -> fiqSpsr,
        CpuMode.irq -> irqSpsr,
        CpuMode.supervisor -> supervisorSpsr,
        CpuMode.abort -> abortSpsr,
        CpuMode.undefined -> undefinedSpsr
      )
    )
  }
}

final class CpuRegisterFile extends Module {
  val io = IO(new CpuRegisterFileIo)

  import CpuRegisterFile._

  val sharedR0ToR7 = RegInit(VecInit(Seq.fill(8)(0.U(32.W))))
  val userR8ToR14 = RegInit(VecInit(Seq.fill(7)(0.U(32.W))))
  val fiqR8ToR14 = RegInit(VecInit(Seq.fill(7)(0.U(32.W))))
  val irqR13ToR14 = RegInit(VecInit(Seq.fill(2)(0.U(32.W))))
  val supervisorR13ToR14 = RegInit(VecInit(Seq.fill(2)(0.U(32.W))))
  val abortR13ToR14 = RegInit(VecInit(Seq.fill(2)(0.U(32.W))))
  val undefinedR13ToR14 = RegInit(VecInit(Seq.fill(2)(0.U(32.W))))
  val pc = RegInit(0.U(32.W))

  val fiqSpsr = RegInit(0.U(32.W))
  val irqSpsr = RegInit(0.U(32.W))
  val supervisorSpsr = RegInit(0.U(32.W))
  val abortSpsr = RegInit(0.U(32.W))
  val undefinedSpsr = RegInit(0.U(32.W))

  def read(index: UInt): UInt = {
    val userBank = io.readUserBank || isUserOrSystem(io.mode)
    val r8Offset = (index - 8.U)(2, 0)
    val r8ToR12 = Mux(isFiq(io.mode, userBank), fiqR8ToR14(r8Offset), userR8ToR14(r8Offset))
    val r13ToR14 = bankedR13R14Value(
      index,
      io.mode,
      userBank,
      userR8ToR14,
      fiqR8ToR14,
      irqR13ToR14,
      supervisorR13ToR14,
      abortR13ToR14,
      undefinedR13ToR14
    )

    MuxLookup(index, 0.U)(
      Seq(
        0.U -> sharedR0ToR7(0),
        1.U -> sharedR0ToR7(1),
        2.U -> sharedR0ToR7(2),
        3.U -> sharedR0ToR7(3),
        4.U -> sharedR0ToR7(4),
        5.U -> sharedR0ToR7(5),
        6.U -> sharedR0ToR7(6),
        7.U -> sharedR0ToR7(7),
        8.U -> r8ToR12,
        9.U -> r8ToR12,
        10.U -> r8ToR12,
        11.U -> r8ToR12,
        12.U -> r8ToR12,
        13.U -> r13ToR14,
        14.U -> r13ToR14,
        15.U -> pc,
        16.U -> io.cpsr,
        17.U -> spsrValue(io.mode, io.cpsr, fiqSpsr, irqSpsr, supervisorSpsr, abortSpsr, undefinedSpsr)
      )
    )
  }

  io.readDataA := read(io.readIndexA)
  io.readDataB := read(io.readIndexB)
  io.readDataC := read(io.readIndexC)
  io.readDataD := read(io.readIndexD)
  io.debugR1 := sharedR0ToR7(1)
  io.debugR2 := sharedR0ToR7(2)
  io.debugR3 := sharedR0ToR7(3)
  io.debugR4 := sharedR0ToR7(4)
  io.debugR7 := sharedR0ToR7(7)
  io.debugR12 := Mux(io.mode === CpuMode.fiq, fiqR8ToR14(4), userR8ToR14(4))
  io.debugR13 := read(13.U)
  io.debugR14 := read(14.U)

  when(io.writeEnable) {
    val userBank = io.writeUserBank || isUserOrSystem(io.writeMode)
    for (i <- 0 until 8) {
      when(io.writeIndex === i.U) {
        sharedR0ToR7(i) := io.writeData
      }
    }
    for (i <- 8 until 13) {
      when(io.writeIndex === i.U) {
        when(isFiq(io.writeMode, userBank)) {
          fiqR8ToR14(i - 8) := io.writeData
        }.otherwise {
          userR8ToR14(i - 8) := io.writeData
        }
      }
    }
    when(io.writeIndex === 13.U || io.writeIndex === 14.U) {
      val r8Offset = (io.writeIndex - 8.U)(2, 0)
      val r13Offset = (io.writeIndex - 13.U)(0)
      when(userBank) {
        userR8ToR14(r8Offset) := io.writeData
      }.elsewhen(io.writeMode === CpuMode.fiq) {
        fiqR8ToR14(r8Offset) := io.writeData
      }.elsewhen(io.writeMode === CpuMode.irq) {
        irqR13ToR14(r13Offset) := io.writeData
      }.elsewhen(io.writeMode === CpuMode.supervisor) {
        supervisorR13ToR14(r13Offset) := io.writeData
      }.elsewhen(io.writeMode === CpuMode.abort) {
        abortR13ToR14(r13Offset) := io.writeData
      }.elsewhen(io.writeMode === CpuMode.undefined) {
        undefinedR13ToR14(r13Offset) := io.writeData
      }
    }
    when(io.writeIndex === 15.U) {
      pc := io.writeData
    }
    when(io.writeIndex === 17.U && !isUserOrSystem(io.writeMode)) {
      when(io.writeMode === CpuMode.fiq) {
        fiqSpsr := io.writeData
      }.elsewhen(io.writeMode === CpuMode.irq) {
        irqSpsr := io.writeData
      }.elsewhen(io.writeMode === CpuMode.supervisor) {
        supervisorSpsr := io.writeData
      }.elsewhen(io.writeMode === CpuMode.abort) {
        abortSpsr := io.writeData
      }.elsewhen(io.writeMode === CpuMode.undefined) {
        undefinedSpsr := io.writeData
      }
    }
  }

  when(io.spsrWriteEnable && !isUserOrSystem(io.spsrWriteMode)) {
    when(io.spsrWriteMode === CpuMode.fiq) {
      fiqSpsr := io.spsrWriteData
    }.elsewhen(io.spsrWriteMode === CpuMode.irq) {
      irqSpsr := io.spsrWriteData
    }.elsewhen(io.spsrWriteMode === CpuMode.supervisor) {
      supervisorSpsr := io.spsrWriteData
    }.elsewhen(io.spsrWriteMode === CpuMode.abort) {
      abortSpsr := io.spsrWriteData
    }.elsewhen(io.spsrWriteMode === CpuMode.undefined) {
      undefinedSpsr := io.spsrWriteData
    }
  }
}

final class CpuRegisterFileCheck extends Module {
  val io = IO(new CpuRegisterFileIo)
  val regs = Module(new CpuRegisterFile)
  regs.io <> io
}
