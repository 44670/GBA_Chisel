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

void completeStore(VGbaCpu &top, uint32_t address, uint32_t value) {
  top.io_busResp_done = 0;
  top.eval();
  expectEq("store address", top.io_busReq_addr, address);
  expectEq("store direction", top.io_busReq_readNotWrite, 0);
  expectEq("store value", top.io_busReq_writeData, value);
  top.io_busResp_done = 1;
  tick(top);
}

void completePrefetch(VGbaCpu &top, uint32_t address, uint32_t instruction) {
  top.io_busResp_done = 0;
  top.eval();
  expectEq("prefetch address", top.io_busReq_addr, address);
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

  fetch(top, 0xe3a01080, 4);  // MOV r1,#0x80
  fetch(top, 0xe3a03011, 8);  // MOV r3,#0x11
  fetch(top, 0xe12fff13, 16); // BX r3 -> Thumb 0x10
  expectEq("arm bx to thumb jump pulse", top.io_jump, 1);
  expectEq("thumb fetch access", top.io_busReq_access, 1);

  fetch(top, 0x0000f000, 18); // BL high: LR = 0x14
  expectEq("thumb bl high does not jump", top.io_jump, 0);
  fetch(top, 0x0000f802, 24); // BL low: target 0x18, LR = 0x15
  expectEq("thumb bl low jump pulse", top.io_jump, 1);
  fetch(top, 0x0000205a, 26); // MOVS r0,#0x5a
  fetch(top, 0x00004770, 20); // BX LR -> return to 0x14
  expectEq("thumb bx lr jump pulse", top.io_jump, 1);

  top.io_busResp_readData = 0x00006008; // STR r0,[r1,#0]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, 22, 0x000046c0);
  completeStore(top, 0x80, 0x5a);

  if (failures != 0) {
    std::cerr << failures << " Thumb BL checks failed\n";
    return 1;
  }

  std::cout << "Thumb BL checks passed\n";
  return 0;
}
