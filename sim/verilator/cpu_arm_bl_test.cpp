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

void completeStore(VGbaCpu &top, uint32_t expectedAddress, uint32_t expectedData) {
  top.io_busResp_done = 0;
  top.eval();
  expectEq("store address", top.io_busReq_addr, expectedAddress);
  expectEq("store data", top.io_busReq_writeData, expectedData);
  top.io_busResp_done = 1;
  tick(top);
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
  expectEq("initial jump clear", top.io_jump, 0);

  fetch(top, 0xeb000000, 8);  // BL +0, LR should become 0x4.
  expectEq("arm bl jump pulse", top.io_jump, 1);
  fetch(top, 0xe12fff1e, 4);  // BX LR returns to the instruction after BL.
  expectEq("arm bx jump pulse", top.io_jump, 1);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("mode switch initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a000df, 4);  // MOV r0,#0xdf
  fetch(top, 0xe129f000, 8);  // MSR CPSR_fc,r0 -> system mode
  fetch(top, 0xeb000004, 0x20); // BL 0x20, system LR should become 0x0c.
  fetch(top, 0xe3a000d3, 0x24); // MOV r0,#0xd3
  fetch(top, 0xe129f000, 0x28); // MSR CPSR_fc,r0 -> supervisor mode
  fetch(top, 0xe3a0e000, 0x2c); // MOV lr,#0 in supervisor bank
  fetch(top, 0xe3a000df, 0x30); // MOV r0,#0xdf
  fetch(top, 0xe129f000, 0x34); // MSR CPSR_fc,r0 -> system mode
  fetch(top, 0xe12fff1e, 0x0c); // BX LR returns through preserved system LR.
  fetch(top, 0xe3a03080, 0x10); // MOV r3,#0x80
  top.io_busResp_readData = 0xe5830000; // STR r0,[r3]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, 0x14, 0xe1a00000);
  completeStore(top, 0x80, 0xdf);

  if (failures != 0) {
    std::cerr << failures << " ARM BL checks failed\n";
    return 1;
  }

  std::cout << "ARM BL checks passed\n";
  return 0;
}
