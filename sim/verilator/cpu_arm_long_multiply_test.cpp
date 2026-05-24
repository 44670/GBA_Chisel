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

void fetchLongMultiply(VGbaCpu &top, uint32_t instruction, uint32_t nextAddress,
                       const std::string &name, uint32_t expectedCycles) {
  top.io_busResp_readData = instruction;
  top.io_busResp_done = 1;
  top.eval();
  expectEq(name + " pre-edge cycle valid", top.io_newCyclesValid, 0);
  expectEq(name + " pre-edge cycles", top.io_newCycles, 0);
  tick(top);
  expectEq(name + " cycles", top.io_newCycles, expectedCycles);
  expectEq(name + " next fetch address", top.io_busReq_addr, nextAddress);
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

void store(VGbaCpu &top, uint32_t instruction, uint32_t address, uint32_t value,
           uint32_t prefetchAddress, uint32_t prefetchInstruction) {
  top.io_busResp_readData = instruction;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, prefetchAddress, prefetchInstruction);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("store address", top.io_busReq_addr, address);
  expectEq("store value", top.io_busReq_writeData, value);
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

  fetch(top, 0xe3a00003, 4);  // MOV r0,#3
  fetch(top, 0xe3a01007, 8);  // MOV r1,#7
  fetch(top, 0xe3a04080, 12); // MOV r4,#0x80
  fetchLongMultiply(top, 0xe0832190, 16, "umull one-byte operand", 3); // UMULL r2,r3,r0,r1
  tick(top);                  // High-word writeback cycle.
  expectEq("post umull fetch", top.io_busReq_addr, 16);

  store(top, 0xe5842000, 0x80, 21, 20, 0xe5843004); // STR r2,[r4]
  store(top, 0xe5843004, 0x84, 0, 24, 0xe0a32190);  // STR r3,[r4,#4]

  fetchLongMultiply(top, 0xe0a32190, 28, "umlal one-byte operand", 4); // UMLAL r2,r3,r0,r1
  tick(top);                  // High-word writeback cycle.
  expectEq("post umlal fetch", top.io_busReq_addr, 28);
  store(top, 0xe5842008, 0x88, 42, 32, 0xe584300c); // STR r2,[r4,#8]
  store(top, 0xe584300c, 0x8c, 0, 36, 0xe3e00001);  // STR r3,[r4,#12]

  fetch(top, 0xe3e00001, 40); // MVN r0,#1 -> -2
  fetch(top, 0xe3a01007, 44); // MOV r1,#7
  fetchLongMultiply(top, 0xe0c65190, 48, "smull one-byte operand", 3); // SMULL r5,r6,r0,r1
  tick(top);                  // High-word writeback cycle.
  expectEq("post smull fetch", top.io_busReq_addr, 48);

  store(top, 0xe5845010, 0x90, 0xfffffff2, 52, 0xe5846014); // STR r5,[r4,#16]
  store(top, 0xe5846014, 0x94, 0xffffffff, 56, 0xe0e65190); // STR r6,[r4,#20]

  fetchLongMultiply(top, 0xe0e65190, 60, "smlal one-byte operand", 4); // SMLAL r5,r6,r0,r1
  tick(top);                  // High-word writeback cycle.
  expectEq("post smlal fetch", top.io_busReq_addr, 60);
  store(top, 0xe5845018, 0x98, 0xffffffe4, 64, 0xe584601c); // STR r5,[r4,#24]
  store(top, 0xe584601c, 0x9c, 0xffffffff, 68, 0xe1a00000); // STR r6,[r4,#28]

  if (failures != 0) {
    std::cerr << failures << " ARM long multiply checks failed\n";
    return 1;
  }

  std::cout << "ARM long multiply checks passed\n";
  return 0;
}
