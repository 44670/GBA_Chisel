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

void completePrefetch(VGbaCpu &top, const std::string &name, uint32_t address,
                      uint32_t instruction) {
  top.io_busResp_done = 0;
  top.eval();
  expectEq(name + " prefetch address", top.io_busReq_addr, address);
  expectEq(name + " prefetch direction", top.io_busReq_readNotWrite, 1);
  top.io_busResp_readData = instruction;
  top.io_busResp_done = 1;
  tick(top);
}

void completeRead(VGbaCpu &top, const std::string &name, uint32_t address,
                  uint32_t value, uint32_t access) {
  top.io_busResp_done = 0;
  top.eval();
  for (int i = 0; i < 4 && !top.io_busReq_enable; ++i) {
    tick(top);
    top.io_busResp_done = 0;
    top.eval();
  }
  expectEq(name + " address", top.io_busReq_addr, address);
  expectEq(name + " direction", top.io_busReq_readNotWrite, 1);
  expectEq(name + " access", top.io_busReq_access, access);
  top.io_busResp_readData = value;
  top.io_busResp_done = 1;
  tick(top);
}

void completeStore(VGbaCpu &top, const std::string &name, uint32_t address,
                   uint32_t value, uint32_t access, uint32_t byteEnable) {
  top.io_busResp_done = 0;
  top.eval();
  for (int i = 0; i < 4 && !top.io_busReq_enable; ++i) {
    tick(top);
    top.io_busResp_done = 0;
    top.eval();
  }
  expectEq(name + " address", top.io_busReq_addr, address);
  expectEq(name + " direction", top.io_busReq_readNotWrite, 0);
  expectEq(name + " access", top.io_busReq_access, access);
  expectEq(name + " byte enable", top.io_busReq_byteEnable, byteEnable);
  expectEq(name + " value", top.io_busReq_writeData, value);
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

  fetch(top, 0xe3a00002, 4);   // MOV r0,#2
  fetch(top, 0xe1a00c00, 8);   // MOV r0,r0,LSL #24 -> 0x02000000
  fetch(top, 0xe3a01055, 12);  // MOV r1,#0x55

  top.io_busResp_readData = 0xe1002091;  // SWP r2,r1,[r0]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "swp", 16, 0xe5802004);
  completeRead(top, "swp read", 0x02000000, 0xaabbccdd, 2);
  completeStore(top, "swp write", 0x02000000, 0x55, 2, 0xf);

  top.io_busResp_readData = 0xe5802004;  // STR r2,[r0,#4]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "store swapped word", 20, 0xe3a01066);
  completeStore(top, "store swapped word", 0x02000004, 0xaabbccdd, 2, 0xf);

  fetch(top, 0xe3a01066, 24);  // MOV r1,#0x66
  top.io_busResp_readData = 0xe1403091;  // SWPB r3,r1,[r0]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "swpb", 28, 0xe5803008);
  completeRead(top, "swpb read", 0x02000000, 0xab, 0);
  completeStore(top, "swpb write", 0x02000000, 0x66, 0, 0x1);

  top.io_busResp_readData = 0xe5803008;  // STR r3,[r0,#8]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "store swapped byte", 32, 0xe1a00000);
  completeStore(top, "store swapped byte", 0x02000008, 0xab, 2, 0xf);

  if (failures != 0) {
    std::cerr << failures << " ARM swap checks failed\n";
    return 1;
  }

  std::cout << "ARM swap checks passed\n";
  return 0;
}
