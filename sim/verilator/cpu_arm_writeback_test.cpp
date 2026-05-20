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
  top.io_doStep = 0;
  top.io_dmaCycles_newCycles = 0;
  top.io_dmaCycles_firstCycles = 0;
  top.io_dmaCycles_dwordCycles = 0;
  top.io_dmaCycles_toRom = 0;
  top.io_dmaCycles_initCycles = 0;
  top.io_dmaCycles_addrUp = 0;
  top.io_irqFlags = 0;
  top.io_irqPending = 0;
  top.io_newHalt = 0;
  top.io_debugIn_dispstat = 0;
  top.io_debugIn_fifoCount = 0;
  top.io_debugIn_timer0 = 0;
  top.io_debugIn_timer1 = 0;
  top.io_debugIn_timer2 = 0;
  top.io_debugIn_timer3 = 0;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VGbaCpu top{&context};
  initializeInputs(top);
  top.eval();

  top.io_coreReset = 1;
  top.eval();
  top.io_coreReset = 0;
  tick(top);
  expectEq("initial fetch address", top.io_busReq_addr, 0);

  top.io_busResp_readData = 0xe3a00020;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post mov r0 fetch", top.io_busReq_addr, 4);

  top.io_busResp_readData = 0xe3a01080;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post mov r1 fetch", top.io_busReq_addr, 8);

  top.io_busResp_readData = 0xe4810008;
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("post-index store request address", top.io_busReq_addr, 0x80);
  expectEq("post-index store request direction", top.io_busReq_readNotWrite, 0);
  expectEq("post-index store request value", top.io_busReq_writeData, 0x20);

  top.io_busResp_done = 1;
  tick(top);
  expectEq("post-index store next fetch", top.io_busReq_addr, 12);

  top.io_busResp_readData = 0xe5810000;
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("writeback base store request address", top.io_busReq_addr, 0x88);
  expectEq("writeback base store request direction", top.io_busReq_readNotWrite, 0);
  expectEq("writeback base store request value", top.io_busReq_writeData, 0x20);

  top.io_busResp_done = 1;
  tick(top);
  expectEq("writeback base store next fetch", top.io_busReq_addr, 16);

  if (failures != 0) {
    std::cerr << failures << " ARM writeback checks failed\n";
    return 1;
  }

  std::cout << "ARM writeback checks passed\n";
  return 0;
}
