package gba.cpu

import chisel3._
import chisel3.util.Cat
import chisel3.util.Enum
import chisel3.util.is
import chisel3.util.switch
import gba.common._

final class DmaCycleInputs extends Bundle {
  val newCycles = Input(Bool())
  val firstCycles = Input(Bool())
  val dwordCycles = Input(Bool())
  val toRom = Input(Bool())
  val initCycles = Input(Bool())
  val addrUp = Input(UInt(4.W))
}

final class CpuDebugInputs extends Bundle {
  val dispstat = Input(UInt(32.W))
  val fifoCount = Input(UInt(16.W))
  val timer0 = Input(UInt(32.W))
  val timer1 = Input(UInt(32.W))
  val timer2 = Input(UInt(32.W))
  val timer3 = Input(UInt(32.W))
}

final class GbaCpuIo extends Bundle {
  val gbaOn = Input(Bool())
  val coreReset = Input(Bool())

  val busReq = Output(new ProcBusRequest)
  val busResp = Input(new ProcBusResponse)

  val waitCntValue = Input(UInt(15.W))
  val waitCntUpdate = Input(Bool())
  val busLowBits = Output(UInt(2.W))

  val settle = Input(Bool())
  val dmaOn = Input(Bool())
  val doStep = Input(Bool())
  val done = Output(Bool())
  val busIdle = Output(Bool())
  val pcInBios = Output(Bool())
  val lastRead = Output(UInt(32.W))
  val jump = Output(Bool())

  val newCycles = Output(UInt(8.W))
  val newCyclesValid = Output(Bool())
  val dmaCycles = new DmaCycleInputs

  val irqFlags = Input(UInt(16.W))
  val irqPending = Input(Bool())
  val newHalt = Input(Bool())

  val debugIn = new CpuDebugInputs
  val trace = new CpuTracePort
}

final class GbaCpu extends Module {
  val io = IO(new GbaCpuIo)
  val negativeReg = RegInit(false.B)
  val zeroReg = RegInit(false.B)
  val carryReg = RegInit(false.B)
  val overflowReg = RegInit(false.B)
  val status = Wire(new CpuStatus)
  status.halt := false.B
  status.zero := zeroReg
  status.carry := carryReg
  status.negative := negativeReg
  status.overflow := overflowReg
  status.thumb := false.B
  status.mode := CpuMode.supervisor
  status.irqDisable := true.B
  status.fiqDisable := true.B

  val sIdle :: sFetch :: Nil = Enum(2)
  val state = RegInit(sIdle)
  val pc = RegInit(0.U(32.W))
  val lastReadReg = RegInit(0.U(32.W))
  val traceValidReg = RegInit(false.B)
  val tracePcReg = RegInit(0.U(32.W))
  val traceInstrReg = RegInit(0.U(32.W))
  val fetchedInstruction = io.busResp.readData
  val armBranch = fetchedInstruction(27, 25) === "b101".U
  val armDataProcessing = fetchedInstruction(27, 26) === "b00".U && fetchedInstruction(7, 4) =/= "b1001".U
  val conditionPass = ArmCondition.shouldExecute(fetchedInstruction(31, 28), status)
  val branchResult = ArmBranch.execute(
    fetchedInstruction,
    pc + 8.U,
    false.B,
    false.B,
    0.U,
    false.B
  )
  val regs = Module(new CpuRegisterFile)
  regs.io.mode := status.mode
  regs.io.cpsr := status.asCpsr
  regs.io.readIndexA := fetchedInstruction(19, 16)
  regs.io.readIndexB := fetchedInstruction(3, 0)
  regs.io.readUserBank := false.B
  regs.io.writeEnable := false.B
  regs.io.writeIndex := 0.U
  regs.io.writeData := 0.U
  regs.io.writeUserBank := false.B

  val rnValue = Mux(fetchedInstruction(19, 16) === 15.U, pc + 8.U, regs.io.readDataA)
  val rmValue = Mux(fetchedInstruction(3, 0) === 15.U, pc + 8.U, regs.io.readDataB)
  val dataProcessingResult = ArmDataProcessingExecute.execute(
    fetchedInstruction,
    rnValue,
    rmValue,
    0.U,
    carryReg
  )

  traceValidReg := false.B
  when(io.coreReset || !io.gbaOn) {
    state := sIdle
    pc := 0.U
    lastReadReg := 0.U
    negativeReg := false.B
    zeroReg := false.B
    carryReg := false.B
    overflowReg := false.B
  }.otherwise {
    switch(state) {
      is(sIdle) {
        state := sFetch
      }
      is(sFetch) {
        when(io.busResp.done) {
          lastReadReg := fetchedInstruction
          traceValidReg := true.B
          tracePcReg := pc
          traceInstrReg := fetchedInstruction
          pc := pc + 4.U
          when(conditionPass) {
            when(armBranch) {
              pc := branchResult.target
            }.elsewhen(armDataProcessing) {
              when(dataProcessingResult.writeBack) {
                when(dataProcessingResult.rd === 15.U) {
                  pc := Cat(dataProcessingResult.value(31, 2), 0.U(2.W))
                }.otherwise {
                  regs.io.writeEnable := true.B
                  regs.io.writeIndex := dataProcessingResult.rd
                  regs.io.writeData := dataProcessingResult.value
                }
              }
              when(dataProcessingResult.updateFlags) {
                zeroReg := dataProcessingResult.zero
                carryReg := dataProcessingResult.carry
                negativeReg := dataProcessingResult.negative
                overflowReg := dataProcessingResult.overflow
              }
            }
          }
        }
      }
    }
  }

  io.busReq.addr := pc(27, 0)
  io.busReq.writeData := 0.U
  io.busReq.readNotWrite := true.B
  io.busReq.enable := state === sFetch && io.gbaOn && !io.coreReset
  io.busReq.access := AccessSize.word
  io.busReq.byteEnable := "b1111".U
  io.busReq.reset := io.coreReset

  io.busLowBits := pc(1, 0)
  io.done := io.busResp.done
  io.busIdle := state === sIdle
  io.pcInBios := pc(27, 14) === 0.U
  io.lastRead := lastReadReg
  io.jump := false.B

  io.newCycles := 0.U
  io.newCyclesValid := false.B

  io.trace.valid := traceValidReg
  io.trace.pc := tracePcReg
  io.trace.instr := traceInstrReg
  io.trace.mixed := status.asDebugMixed
}
