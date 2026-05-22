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

  fetch(top, 0xe3a00003, 4);
  fetch(top, 0xe3a01004, 8);
  fetch(top, 0xe0020190, 12);
  fetch(top, 0xe3a05080, 16);

  top.io_busResp_readData = 0xe5852000;
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("mul store request address", top.io_busReq_addr, 0x80);
  expectEq("mul store request value", top.io_busReq_writeData, 12);
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post mul store fetch", top.io_busReq_addr, 20);

  fetch(top, 0xe3a03005, 24);
  fetch(top, 0xe0243190, 28);

  top.io_busResp_readData = 0xe5854004;
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("mla store request address", top.io_busReq_addr, 0x84);
  expectEq("mla store request value", top.io_busReq_writeData, 17);
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post mla store fetch", top.io_busReq_addr, 32);

  fetch(top, 0xe3a07000, 36);
  fetch(top, 0xe0160790, 40);
  fetch(top, 0x0a000001, 0x34);

  if (failures != 0) {
    std::cerr << failures << " ARM multiply checks failed\n";
    return 1;
  }

  std::cout << "ARM multiply checks passed\n";
  return 0;
}
