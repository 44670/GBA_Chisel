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

  fetch(top, 0xe3a00080, 4);   // MOV r0,#0x80
  fetch(top, 0xe3a010ab, 8);   // MOV r1,#0xab
  fetch(top, 0xe3a03011, 12);  // MOV r3,#0x11
  fetch(top, 0xe12fff13, 0x10); // BX r3 -> Thumb 0x10

  top.io_busResp_readData = 0x000070c1; // STRB r1,[r0,#3]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb immediate byte store", 0x12, 0x000078c2);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb immediate byte store address", top.io_busReq_addr, 0x83);
  expectEq("thumb immediate byte store access", top.io_busReq_access, 0);
  expectEq("thumb immediate byte store byte enable", top.io_busReq_byteEnable, 0x8);
  expectEq("thumb immediate byte store direction", top.io_busReq_readNotWrite, 0);
  expectEq("thumb immediate byte store value", top.io_busReq_writeData, 0xab);
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0x000078c2; // LDRB r2,[r0,#3]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb immediate byte load", 0x14, 0x00006042);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb immediate byte load address", top.io_busReq_addr, 0x83);
  expectEq("thumb immediate byte load access", top.io_busReq_access, 0);
  expectEq("thumb immediate byte load byte enable", top.io_busReq_byteEnable, 0x8);
  expectEq("thumb immediate byte load direction", top.io_busReq_readNotWrite, 1);
  top.io_busResp_readData = 0x0000005a;
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0x00006042; // STR r2,[r0,#4]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb loaded byte zero-extended store", 0x16, 0x00008041);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb loaded byte zero-extended store address", top.io_busReq_addr, 0x84);
  expectEq("thumb loaded byte zero-extended store access", top.io_busReq_access, 2);
  expectEq("thumb loaded byte zero-extended store value", top.io_busReq_writeData, 0x5a);
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0x00008041; // STRH r1,[r0,#2]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb immediate halfword store", 0x18, 0x00008842);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb immediate halfword store address", top.io_busReq_addr, 0x82);
  expectEq("thumb immediate halfword store access", top.io_busReq_access, 1);
  expectEq("thumb immediate halfword store byte enable", top.io_busReq_byteEnable, 0xc);
  expectEq("thumb immediate halfword store direction", top.io_busReq_readNotWrite, 0);
  expectEq("thumb immediate halfword store value", top.io_busReq_writeData, 0xab);
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0x00008842; // LDRH r2,[r0,#2]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb immediate halfword load", 0x1a, 0x00006082);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb immediate halfword load address", top.io_busReq_addr, 0x82);
  expectEq("thumb immediate halfword load access", top.io_busReq_access, 1);
  expectEq("thumb immediate halfword load byte enable", top.io_busReq_byteEnable, 0xc);
  expectEq("thumb immediate halfword load direction", top.io_busReq_readNotWrite, 1);
  top.io_busResp_readData = 0x00001234;
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0x00006082; // STR r2,[r0,#8]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb loaded halfword zero-extended store", 0x1c, 0x00005ac4);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb loaded halfword zero-extended store address", top.io_busReq_addr, 0x88);
  expectEq("thumb loaded halfword zero-extended store access", top.io_busReq_access, 2);
  expectEq("thumb loaded halfword zero-extended store value", top.io_busReq_writeData, 0x1234);
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0x00005ac4; // LDRH r4,[r0,r3]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb register-offset odd halfword load", 0x1e, 0x000060c4);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb register-offset odd halfword load address", top.io_busReq_addr, 0x91);
  expectEq("thumb register-offset odd halfword load access", top.io_busReq_access, 1);
  expectEq("thumb register-offset odd halfword load direction", top.io_busReq_readNotWrite, 1);
  top.io_busResp_readData = 0x78000056;
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0x000060c4; // STR r4,[r0,#12]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb odd halfword raw storeback", 0x20, 0x000046c0);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb odd halfword raw storeback address", top.io_busReq_addr, 0x8c);
  expectEq("thumb odd halfword raw storeback access", top.io_busReq_access, 2);
  expectEq("thumb odd halfword raw storeback value", top.io_busReq_writeData, 0x78000056);

  if (failures != 0) {
    std::cerr << failures << " Thumb load/store checks failed\n";
    return 1;
  }

  std::cout << "Thumb load/store checks passed\n";
  return 0;
}
