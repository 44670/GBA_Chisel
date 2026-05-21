#include "VCpuRegisterFileCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

constexpr uint8_t kUser = 0x0;
constexpr uint8_t kFiq = 0x1;
constexpr uint8_t kIrq = 0x2;
constexpr uint8_t kSupervisor = 0x3;
constexpr uint8_t kAbort = 0x7;
constexpr uint8_t kUndefined = 0xb;
constexpr uint8_t kSystem = 0xf;

int failures = 0;

void tick(VCpuRegisterFileCheck &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
  top.clock = 0;
  top.eval();
}

void initializeInputs(VCpuRegisterFileCheck &top) {
  top.clock = 0;
  top.reset = 0;
  top.io_mode = kSupervisor;
  top.io_cpsr = 0xa00000d3;
  top.io_readIndexA = 0;
  top.io_readIndexB = 0;
  top.io_readIndexC = 0;
  top.io_readIndexD = 0;
  top.io_readUserBank = 0;
  top.io_writeEnable = 0;
  top.io_writeMode = kSupervisor;
  top.io_writeIndex = 0;
  top.io_writeData = 0;
  top.io_writeUserBank = 0;
  top.io_spsrWriteEnable = 0;
  top.io_spsrWriteMode = kSupervisor;
  top.io_spsrWriteData = 0;
}

void reset(VCpuRegisterFileCheck &top) {
  initializeInputs(top);
  top.reset = 1;
  tick(top);
  top.reset = 0;
}

void writeReg(VCpuRegisterFileCheck &top, uint8_t mode, uint8_t index, uint32_t value,
              bool userBank = false) {
  top.io_mode = mode;
  top.io_writeMode = mode;
  top.io_writeIndex = index;
  top.io_writeData = value;
  top.io_writeUserBank = userBank;
  top.io_writeEnable = 1;
  tick(top);
  top.io_writeEnable = 0;
  top.io_writeMode = mode;
  top.io_writeUserBank = 0;
  top.eval();
}

void writeRegAs(VCpuRegisterFileCheck &top, uint8_t readMode, uint8_t writeMode,
                uint8_t index, uint32_t value) {
  top.io_mode = readMode;
  top.io_writeMode = writeMode;
  top.io_writeIndex = index;
  top.io_writeData = value;
  top.io_writeUserBank = 0;
  top.io_writeEnable = 1;
  tick(top);
  top.io_writeEnable = 0;
  top.eval();
}

void writeSpsr(VCpuRegisterFileCheck &top, uint8_t mode, uint32_t value) {
  top.io_spsrWriteMode = mode;
  top.io_spsrWriteData = value;
  top.io_spsrWriteEnable = 1;
  tick(top);
  top.io_spsrWriteEnable = 0;
  top.eval();
}

uint32_t readReg(VCpuRegisterFileCheck &top, uint8_t mode, uint8_t index, bool userBank = false) {
  top.io_mode = mode;
  top.io_readIndexA = index;
  top.io_readUserBank = userBank;
  top.eval();
  return top.io_readDataA;
}

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VCpuRegisterFileCheck top{&context};
  reset(top);

  expectEq("r0 reset", readReg(top, kSupervisor, 0), 0);
  expectEq("cpsr passthrough", readReg(top, kSupervisor, 16), 0xa00000d3);
  expectEq("user mode spsr reads cpsr", readReg(top, kUser, 17), 0xa00000d3);
  expectEq("system mode spsr reads cpsr", readReg(top, kSystem, 17), 0xa00000d3);

  writeReg(top, kSupervisor, 0, 0x11111111);
  expectEq("shared r0 visible in irq", readReg(top, kIrq, 0), 0x11111111);
  top.io_mode = kIrq;
  top.io_readIndexB = 0;
  top.io_readIndexC = 0;
  top.io_readIndexD = 0;
  top.eval();
  expectEq("shared r0 visible on read port b", top.io_readDataB, 0x11111111);
  expectEq("shared r0 visible on read port c", top.io_readDataC, 0x11111111);
  expectEq("shared r0 visible on read port d", top.io_readDataD, 0x11111111);

  writeReg(top, kSupervisor, 13, 0x33330013);
  expectEq("supervisor r13", readReg(top, kSupervisor, 13), 0x33330013);
  expectEq("irq r13 initially separate", readReg(top, kIrq, 13), 0);
  writeReg(top, kIrq, 13, 0x22220013);
  expectEq("irq r13", readReg(top, kIrq, 13), 0x22220013);
  expectEq("supervisor r13 preserved", readReg(top, kSupervisor, 13), 0x33330013);

  writeReg(top, kUser, 14, 0x0000beef);
  expectEq("system uses user r14", readReg(top, kSystem, 14), 0x0000beef);
  expectEq("supervisor r14 separate from user", readReg(top, kSupervisor, 14), 0);

  writeReg(top, kUser, 8, 0x88880000);
  expectEq("fiq r8 initially separate", readReg(top, kFiq, 8), 0);
  writeReg(top, kFiq, 8, 0xf1f10008);
  expectEq("fiq r8", readReg(top, kFiq, 8), 0xf1f10008);
  expectEq("fiq user-bank r8", readReg(top, kFiq, 8, true), 0x88880000);
  expectEq("user r8 preserved", readReg(top, kUser, 8), 0x88880000);

  writeReg(top, kSupervisor, 17, 0x600000d3);
  expectEq("supervisor spsr", readReg(top, kSupervisor, 17), 0x600000d3);
  expectEq("irq spsr initially separate", readReg(top, kIrq, 17), 0);
  writeRegAs(top, kUser, kSupervisor, 14, 0x13572468);
  expectEq("targeted supervisor r14 write", readReg(top, kSupervisor, 14), 0x13572468);
  expectEq("targeted write does not alter user r14", readReg(top, kUser, 14), 0x0000beef);
  writeSpsr(top, kIrq, 0x800000d2);
  expectEq("dedicated irq spsr write", readReg(top, kIrq, 17), 0x800000d2);
  writeReg(top, kAbort, 13, 0x77770013);
  writeReg(top, kUndefined, 14, 0xbbbb0014);
  expectEq("abort r13", readReg(top, kAbort, 13), 0x77770013);
  expectEq("undefined r14", readReg(top, kUndefined, 14), 0xbbbb0014);

  if (failures != 0) {
    std::cerr << failures << " CPU register file checks failed\n";
    return 1;
  }

  std::cout << "CPU register file checks passed\n";
  return 0;
}
