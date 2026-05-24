#include "VGbaCpu.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VGbaCpu &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
  top.clock = 0;
  top.eval();
}

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

void initializeInputs(VGbaCpu &top) {
  top.clock = 0;
  top.reset = 0;
  top.io_gbaOn = 1;
  top.io_coreReset = 0;
  top.io_busResp_readData = 0;
  top.io_busResp_done = 0;
  top.io_busResp_unread = 0;
  top.io_waitCntValue = 0;
  top.io_waitCntUpdate = 0;
  top.io_settle = 0;
  top.io_dmaOn = 0;
  top.io_doStep = 1;
  top.io_dmaCycles_newCycles = 0;
  top.io_dmaCycles_firstCycles = 0;
  top.io_dmaCycles_dwordCycles = 0;
  top.io_dmaCycles_toRom = 0;
  top.io_dmaCycles_initCycles = 0;
  top.io_dmaCycles_addrUp = 0;
  top.io_irqFlags = 0;
  top.io_irqPending = 0;
  top.io_irqWake = 0;
  top.io_newHalt = 0;
  top.io_debugIn_dispstat = 0;
  top.io_debugIn_fifoCount = 0;
  top.io_debugIn_timer0 = 0;
  top.io_debugIn_timer1 = 0;
  top.io_debugIn_timer2 = 0;
  top.io_debugIn_timer3 = 0;
}

void fetch(VGbaCpu &top, uint32_t instruction, uint32_t nextAddress) {
  top.io_busResp_readData = instruction;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("next fetch address", top.io_busReq_addr, nextAddress);
}

void completePrefetch(VGbaCpu &top, uint32_t expectedAddress, uint32_t instruction) {
  top.io_busResp_done = 0;
  top.eval();
  expectEq("prefetch address", top.io_busReq_addr, expectedAddress);
  expectEq("prefetch direction", top.io_busReq_readNotWrite, 1);
  top.io_busResp_readData = instruction;
  top.io_busResp_done = 1;
  tick(top);
}

void storeInstruction(VGbaCpu &top, uint32_t instruction, uint32_t storeAddress,
                      uint32_t prefetchAddress, uint32_t prefetchInstruction) {
  top.io_busResp_readData = instruction;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, prefetchAddress, prefetchInstruction);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("store address", top.io_busReq_addr, storeAddress);
  top.io_busResp_done = 1;
  tick(top);
}

void loadInstruction(VGbaCpu &top, uint32_t instruction, uint32_t loadAddress,
                     uint32_t loadData, uint32_t prefetchAddress,
                     uint32_t prefetchInstruction) {
  top.io_busResp_readData = instruction;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, prefetchAddress, prefetchInstruction);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("load address", top.io_busReq_addr, loadAddress);
  top.io_busResp_readData = loadData;
  top.io_busResp_done = 1;
  tick(top);
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VGbaCpu top{&context};
  initializeInputs(top);

  top.reset = 1;
  tick(top);
  top.reset = 0;
  top.eval();

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a03301, 4);  // MOV r3,#0x04000000
  fetch(top, 0xe3b00000, 8);  // MOVS r0,#0
  fetch(top, 0xe2501008, 12); // SUBS r1,r0,#8

  storeInstruction(top, 0xe7830001, 0x3fffff8, 16, 0xe2911004); // STR r0,[r3,r1]
  fetch(top, 0xe2911004, 20);                   // ADDS r1,r1,#4 keeps N=1
  fetch(top, 0xbafffffc, 12);                   // BLT back

  storeInstruction(top, 0xe7830001, 0x3fffffc, 16, 0xe2911004); // STR r0,[r3,r1]
  fetch(top, 0xe2911004, 20);                   // ADDS r1,r1,#4 reaches zero
  fetch(top, 0xbafffffc, 24);                   // BLT not taken

  fetch(top, 0xe3a03301, 28);  // MOV r3,#0x04000000
  loadInstruction(top, 0xe1d320b6, 0x04000006, 160, 32, 0xe352009f); // LDRH r2,[r3,#6]
  fetch(top, 0xe352009f, 36);   // CMP r2,#159 sets C=1,Z=0
  fetch(top, 0x9afffffc, 40);   // BLS not taken

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("system loop initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a0005f, 4);  // MOV r0,#0x5f
  fetch(top, 0xe129f000, 8);  // MSR CPSR_fc,r0 -> system mode
  fetch(top, 0xe3a03301, 12); // MOV r3,#0x04000000
  fetch(top, 0xe3b00000, 16); // MOVS r0,#0
  fetch(top, 0xe2501c02, 20); // SUBS r1,r0,#0x200
  for (uint32_t i = 0; i < 128; ++i) {
    const uint32_t offset = 0xfffffe00u + i * 4u;
    storeInstruction(top, 0xe7830001, 0x04000000u + offset, 24, 0xe2911004); // STR r0,[r3,r1]
    fetch(top, 0xe2911004, 28); // ADDS r1,r1,#4
    fetch(top, 0xbafffffc, i == 127 ? 32 : 20); // BLT until r1 reaches zero
  }

  if (failures != 0) {
    std::cerr << failures << " ARM loop checks failed\n";
    return 1;
  }

  std::cout << "ARM loop checks passed\n";
  return 0;
}
