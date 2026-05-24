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

void loadR1(VGbaCpu &top, uint32_t value, uint32_t nextAddress) {
  top.io_busResp_readData = 0xe5951000; // LDR r1,[r5].
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "multiply timing load", nextAddress, 0xe0020190);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("multiply timing load address", top.io_busReq_addr, 0x80);
  top.io_busResp_readData = value;
  top.io_busResp_done = 1;
  tick(top);
}

void mulR2R0R1(VGbaCpu &top, const std::string &name, uint32_t expectedCycles,
               uint32_t nextAddress) {
  top.io_busResp_readData = 0xe0020190; // MUL r2,r0,r1.
  top.io_busResp_done = 1;
  tick(top);
  expectEq(name + " cycles", top.io_newCycles, expectedCycles);
  expectEq(name + " next fetch", top.io_busReq_addr, nextAddress);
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
  expectEq("mul one-byte operand cycles", top.io_newCycles, 2);
  fetch(top, 0xe3a05080, 16);

  top.io_busResp_readData = 0xe5852000;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "mul store", 20, 0xe3a03005);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("mul store request address", top.io_busReq_addr, 0x80);
  expectEq("mul store request value", top.io_busReq_writeData, 12);
  top.io_busResp_done = 1;
  tick(top);

  fetch(top, 0xe3a03005, 24);
  fetch(top, 0xe0243190, 28);
  expectEq("mla one-byte operand cycles", top.io_newCycles, 3);

  top.io_busResp_readData = 0xe5854004;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "mla store", 32, 0xe3a07000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("mla store request address", top.io_busReq_addr, 0x84);
  expectEq("mla store request value", top.io_busReq_writeData, 17);
  top.io_busResp_done = 1;
  tick(top);

  fetch(top, 0xe3a07000, 36);
  fetch(top, 0xe0160790, 40);
  expectEq("muls zero operand cycles", top.io_newCycles, 2);
  fetch(top, 0x0a000001, 0x34);

  loadR1(top, 0x00000100, 0x38);
  mulR2R0R1(top, "mul two-byte operand", 3, 0x3c);
  loadR1(top, 0x00010000, 0x40);
  mulR2R0R1(top, "mul three-byte operand", 4, 0x44);
  loadR1(top, 0x01000000, 0x48);
  mulR2R0R1(top, "mul four-byte operand", 5, 0x4c);
  loadR1(top, 0xffffffff, 0x50);
  mulR2R0R1(top, "mul sign-extended operand", 2, 0x54);

  if (failures != 0) {
    std::cerr << failures << " ARM multiply checks failed\n";
    return 1;
  }

  std::cout << "ARM multiply checks passed\n";
  return 0;
}
