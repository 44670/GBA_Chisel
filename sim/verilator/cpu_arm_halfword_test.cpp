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

void finishRequest(VGbaCpu &top, uint32_t nextAddress) {
  top.io_busResp_done = 1;
  tick(top);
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

  fetch(top, 0xe3a00055, 4);
  fetch(top, 0xe3a01080, 8);
  fetch(top, 0xe3a02004, 12);

  top.io_busResp_readData = 0xe1c100b2;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "strh immediate", 16, 0xe1d130b2);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("strh immediate address", top.io_busReq_addr, 0x82);
  expectEq("strh immediate access", top.io_busReq_access, 1);
  expectEq("strh immediate direction", top.io_busReq_readNotWrite, 0);
  expectEq("strh immediate value", top.io_busReq_writeData, 0x55);
  finishRequest(top, 16);

  top.io_busResp_readData = 0xe1d130b2;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrh immediate", 20, 0xe5813000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrh immediate address", top.io_busReq_addr, 0x82);
  expectEq("ldrh immediate access", top.io_busReq_access, 1);
  top.io_busResp_readData = 0x00000066;
  finishRequest(top, 20);

  top.io_busResp_readData = 0xe5813000;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrh storeback", 24, 0xe1d140d2);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrh storeback value", top.io_busReq_writeData, 0x66);
  finishRequest(top, 24);

  top.io_busResp_readData = 0xe1d140d2;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrsb immediate", 28, 0xe5814004);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrsb immediate address", top.io_busReq_addr, 0x82);
  expectEq("ldrsb immediate access", top.io_busReq_access, 0);
  top.io_busResp_readData = 0x00000080;
  finishRequest(top, 28);

  top.io_busResp_readData = 0xe5814004;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrsb storeback", 32, 0xe1d150f2);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrsb storeback value", top.io_busReq_writeData, 0xffffff80);
  finishRequest(top, 32);

  top.io_busResp_readData = 0xe1d150f2;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrsh immediate", 36, 0xe5815008);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrsh immediate address", top.io_busReq_addr, 0x82);
  expectEq("ldrsh immediate access", top.io_busReq_access, 1);
  top.io_busResp_readData = 0x00008001;
  finishRequest(top, 36);

  top.io_busResp_readData = 0xe5815008;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrsh storeback", 40, 0xe18100b2);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrsh storeback value", top.io_busReq_writeData, 0xffff8001);
  finishRequest(top, 40);

  top.io_busResp_readData = 0xe18100b2;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "strh register", 44, 0xe19160b2);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("strh register address", top.io_busReq_addr, 0x84);
  expectEq("strh register access", top.io_busReq_access, 1);
  expectEq("strh register value", top.io_busReq_writeData, 0x55);
  finishRequest(top, 44);

  top.io_busResp_readData = 0xe19160b2;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrh register", 48, 0xe581600c);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrh register address", top.io_busReq_addr, 0x84);
  expectEq("ldrh register access", top.io_busReq_access, 1);
  top.io_busResp_readData = 0x00000077;
  finishRequest(top, 48);

  top.io_busResp_readData = 0xe581600c;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrh register storeback", 52, 0xe1c1f0b4);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrh register storeback value", top.io_busReq_writeData, 0x77);
  finishRequest(top, 52);

  top.io_busResp_readData = 0xe1c1f0b4; // STRH pc,[r1,#4]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "strh pc immediate", 56, 0xe0d110b2);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("strh pc immediate address", top.io_busReq_addr, 0x84);
  expectEq("strh pc immediate access", top.io_busReq_access, 1);
  expectEq("strh pc immediate direction", top.io_busReq_readNotWrite, 0);
  expectEq("strh pc immediate value", top.io_busReq_writeData, 0x40);
  finishRequest(top, 56);

  top.io_busResp_readData = 0xe0d110b2; // LDRH r1,[r1],#2
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrh base-dest writeback suppress", 60, 0xe5821000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrh base-dest writeback suppress address", top.io_busReq_addr, 0x80);
  expectEq("ldrh base-dest writeback suppress access", top.io_busReq_access, 1);
  top.io_busResp_readData = 0x0000abcd;
  finishRequest(top, 60);

  top.io_busResp_readData = 0xe5821000; // STR r1,[r2]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrh base-dest retained loaded store", 64, 0xe1d270f1);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrh base-dest retained loaded store address", top.io_busReq_addr, 4);
  expectEq("ldrh base-dest retained loaded store value", top.io_busReq_writeData, 0xabcd);
  finishRequest(top, 64);

  top.io_busResp_readData = 0xe1d270f1; // LDRSH r7,[r2,#1]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrsh odd", 68, 0xe5827004);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrsh odd address", top.io_busReq_addr, 5);
  expectEq("ldrsh odd access", top.io_busReq_access, 1);
  top.io_busResp_readData = 0x00000080;
  finishRequest(top, 68);

  top.io_busResp_readData = 0xe5827004; // STR r7,[r2,#4]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrsh odd signed-byte store", 72, 0xe1d280b1);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrsh odd signed-byte store address", top.io_busReq_addr, 8);
  expectEq("ldrsh odd signed-byte store value", top.io_busReq_writeData, 0xffffff80);

  finishRequest(top, 72);

  top.io_busResp_readData = 0xe1d280b1; // LDRH r8,[r2,#1]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrh odd", 76, 0xe5828008);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrh odd address", top.io_busReq_addr, 5);
  expectEq("ldrh odd access", top.io_busReq_access, 1);
  top.io_busResp_readData = 0x12000034;
  finishRequest(top, 76);

  top.io_busResp_readData = 0xe5828008; // STR r8,[r2,#8]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldrh odd rotated store", 80, 0xe3a02004);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("ldrh odd rotated store address", top.io_busReq_addr, 12);
  expectEq("ldrh odd rotated store value", top.io_busReq_writeData, 0x12000034);

  finishRequest(top, 80);

  top.io_busResp_readData = 0xe3a02004; // MOV r2,#4
  top.io_busResp_done = 1;
  tick(top);
  expectEq("reload base for halfword pc-offset transfer fetch", top.io_busReq_addr, 84);

  top.io_busResp_readData = 0xe18200bf; // STRH r0,[r2,pc]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "halfword register-offset pc source store", 88, 0xe1a00000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("halfword register-offset pc source store address", top.io_busReq_addr, 0x60);
  expectEq("halfword register-offset pc source store value", top.io_busReq_writeData, 0x55);

  if (failures != 0) {
    std::cerr << failures << " ARM halfword checks failed\n";
    return 1;
  }

  std::cout << "ARM halfword checks passed\n";
  return 0;
}
