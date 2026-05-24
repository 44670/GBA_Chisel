package gba.mem

import chisel3._
import chisel3.util.Cat
import chisel3.util.Enum
import chisel3.util.is
import chisel3.util.log2Ceil
import chisel3.util.switch

final class CacheIo extends Bundle {
  val gbOn = Input(Bool())
  val readEnable = Input(Bool())
  val readAddr = Input(UInt(25.W))
  val readData = Output(UInt(32.W))
  val readDone = Output(Bool())
  val readFull = Output(UInt(64.W))
  val memReadEna = Output(Bool())
  val memReadDone = Input(Bool())
  val memReadAddr = Output(UInt(25.W))
  val memReadData = Input(UInt(32.W))
  val memReadData2 = Input(UInt(32.W))
}

final class Cache(entries: Int = 16, softmapBase: Int = 0) extends Module {
  require(entries > 0 && (entries & (entries - 1)) == 0, "cache entries must be a power of two")

  val io = IO(new CacheIo)
  private val indexBits = log2Ceil(entries)
  private val tagBits = 25 - indexBits - 1

  val idle :: clearCache :: readOut :: waitDone :: fillLine :: Nil = Enum(5)
  val state = RegInit(idle)
  val dataMem = RegInit(VecInit(Seq.fill(entries)(0.U(64.W))))
  val tagMem = RegInit(VecInit(Seq.fill(entries)(0.U(tagBits.W))))
  val validMem = RegInit(VecInit(Seq.fill(entries)(false.B)))
  val clearIndexReg = RegInit(0.U(indexBits.W))
  val indexReg = RegInit(0.U(indexBits.W))
  val tagReg = RegInit(0.U(tagBits.W))
  val selectUpperReg = RegInit(false.B)
  val readAddrReg = RegInit(0.U(25.W))
  val firstWordReg = RegInit(0.U(32.W))
  val secondWordReg = RegInit(0.U(32.W))
  val dataOutReg = RegInit(0.U(64.W))
  val tagOutReg = RegInit(0.U(tagBits.W))
  val validOutReg = RegInit(false.B)
  val memReadEnaReg = RegInit(false.B)

  val requestIndex = io.readAddr(indexBits, 1)
  val requestTag = io.readAddr(24, indexBits + 1)
  val fillLineData = Mux(selectUpperReg, Cat(firstWordReg, secondWordReg), Cat(secondWordReg, firstWordReg))
  val hit = validOutReg && tagOutReg === tagReg

  when(!io.gbOn) {
    clearIndexReg := 0.U
    state := clearCache
    memReadEnaReg := false.B
  }.otherwise {
    dataOutReg := dataMem(requestIndex)
    tagOutReg := tagMem(requestIndex)
    validOutReg := validMem(requestIndex)
    memReadEnaReg := false.B
    switch(state) {
      is(clearCache) {
        validMem(clearIndexReg) := false.B
        when(clearIndexReg === (entries - 1).U) {
          state := idle
        }.otherwise {
          clearIndexReg := clearIndexReg + 1.U
        }
      }
      is(idle) {
        when(io.readEnable) {
          indexReg := requestIndex
          tagReg := requestTag
          selectUpperReg := io.readAddr(0)
          readAddrReg := io.readAddr
          state := readOut
        }
      }
      is(readOut) {
        when(hit) {
          state := idle
        }.otherwise {
          memReadEnaReg := true.B
          state := waitDone
        }
      }
      is(waitDone) {
        when(io.memReadDone) {
          firstWordReg := io.memReadData
          secondWordReg := io.memReadData2
          state := fillLine
        }
      }
      is(fillLine) {
        dataMem(indexReg) := fillLineData
        tagMem(indexReg) := tagReg
        validMem(indexReg) := true.B
        state := idle
      }
    }
  }

  io.readFull := dataOutReg
  io.readData := Mux(selectUpperReg, dataOutReg(63, 32), dataOutReg(31, 0))
  io.readDone := state === readOut && hit
  io.memReadEna := memReadEnaReg
  io.memReadAddr := softmapBase.U(25.W) + readAddrReg
}

final class CacheCheck extends Module {
  val io = IO(new CacheIo)
  val cache = Module(new Cache(entries = 16))
  cache.io <> io
}

final class CacheSoftmapCheck extends Module {
  val io = IO(new CacheIo)
  val cache = Module(new Cache(entries = 16, softmapBase = 0x100000))
  cache.io <> io
}
