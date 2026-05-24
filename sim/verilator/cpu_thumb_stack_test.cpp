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

void stepBlock(VGbaCpu &top, uint32_t readData, uint32_t nextAddress) {
  top.io_busResp_readData = readData;
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  for (int i = 0; i < 4 && !top.io_busReq_enable; ++i) {
    tick(top);
    top.io_busResp_done = 0;
    top.eval();
  }
  expectEq("next block address", top.io_busReq_addr, nextAddress);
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

  fetch(top, 0xe3a0d080, 4);  // MOV sp,#0x80
  fetch(top, 0xe3a0e045, 8);  // MOV lr,#0x45
  fetch(top, 0xe3a03011, 12); // MOV r3,#0x11
  fetch(top, 0xe12fff13, 0x10); // BX r3 -> Thumb 0x10

  fetch(top, 0x00002011, 0x12); // MOV r0,#0x11
  fetch(top, 0x00002222, 0x14); // MOV r2,#0x22

  fetch(top, 0x0000b505, 0x16); // PUSH {r0,r2,lr}
  completePrefetch(top, "push", 0x16, 0x00002000);
  expectEq("push first write", top.io_busReq_readNotWrite, 0);
  expectEq("push r0", top.io_busReq_writeData, 0x11);
  stepBlock(top, 0, 0x78);
  expectEq("push r2", top.io_busReq_writeData, 0x22);
  stepBlock(top, 0, 0x7c);
  expectEq("push lr", top.io_busReq_writeData, 0x45);
  stepBlock(top, 0, 0x18);

  fetch(top, 0x00002200, 0x1a); // MOV r2,#0

  fetch(top, 0x0000bd05, 0x1c); // POP {r0,r2,pc}
  completePrefetch(top, "pop", 0x1c, 0x000046c0);
  expectEq("pop first read", top.io_busReq_readNotWrite, 1);
  stepBlock(top, 0x11110000, 0x78);
  stepBlock(top, 0x22220000, 0x7c);
  stepBlock(top, 0x45, 0x44);
  tick(top); // Complete SP writeback after the final load.
  expectEq("pop pc fetch", top.io_busReq_addr, 0x44);
  expectEq("pop pc keeps thumb", top.io_busReq_access, 1);

  top.io_busResp_readData = 0x00009000; // STR r0,[sp,#0]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "store restored r0", 0x46, 0x00009201);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("store restored r0 address", top.io_busReq_addr, 0x80);
  expectEq("store restored r0 value", top.io_busReq_writeData, 0x11110000);
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0x00009201; // STR r2,[sp,#4]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "store restored r2", 0x48, 0x000046c0);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("store restored r2 address", top.io_busReq_addr, 0x84);
  expectEq("store restored r2 value", top.io_busReq_writeData, 0x22220000);
  top.io_busResp_done = 1;
  tick(top);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("empty pop initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a0d080, 4);  // MOV sp,#0x80
  fetch(top, 0xe3a00012, 8);  // MOV r0,#0x12
  fetch(top, 0xe3a03011, 12); // MOV r3,#0x11
  fetch(top, 0xe12fff13, 0x10); // BX r3 -> Thumb 0x10

  fetch(top, 0x0000bc00, 0x12); // POP {}
  completePrefetch(top, "empty pop", 0x12, 0x000046c0);
  expectEq("empty pop read", top.io_busReq_readNotWrite, 1);
  stepBlock(top, 0x45, 0x44);
  tick(top); // Complete SP writeback after the PC load.
  expectEq("empty pop pc fetch", top.io_busReq_addr, 0x44);

  top.io_busResp_readData = 0x00009000; // STR r0,[sp,#0]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "empty pop sp writeback", 0x46, 0x000046c0);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("empty pop sp writeback address", top.io_busReq_addr, 0xc0);
  expectEq("empty pop sp writeback value", top.io_busReq_writeData, 0x12);

  if (failures != 0) {
    std::cerr << failures << " Thumb stack checks failed\n";
    return 1;
  }

  std::cout << "Thumb stack checks passed\n";
  return 0;
}
