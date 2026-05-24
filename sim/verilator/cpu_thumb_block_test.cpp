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

void completeStore(VGbaCpu &top, const std::string &name, uint32_t address,
                   uint32_t value) {
  top.io_busResp_done = 0;
  top.eval();
  for (int i = 0; i < 4 && !top.io_busReq_enable; ++i) {
    tick(top);
    top.io_busResp_done = 0;
    top.eval();
  }
  expectEq(name + " address", top.io_busReq_addr, address);
  expectEq(name + " direction", top.io_busReq_readNotWrite, 0);
  expectEq(name + " value", top.io_busReq_writeData, value);
  top.io_busResp_done = 1;
  tick(top);
}

void fetchOnly(VGbaCpu &top, uint32_t instruction) {
  top.io_busResp_readData = instruction;
  top.io_busResp_done = 1;
  tick(top);
}

void completeLoad(VGbaCpu &top, const std::string &name, uint32_t address,
                  uint32_t value) {
  top.io_busResp_done = 0;
  top.eval();
  for (int i = 0; i < 4 && !top.io_busReq_enable; ++i) {
    tick(top);
    top.io_busResp_done = 0;
    top.eval();
  }
  expectEq(name + " address", top.io_busReq_addr, address);
  expectEq(name + " direction", top.io_busReq_readNotWrite, 1);
  top.io_busResp_readData = value;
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

  fetch(top, 0xe3a00044, 4);  // MOV r0,#0x44
  fetch(top, 0xe3a01080, 8);  // MOV r1,#0x80
  fetch(top, 0xe3a03011, 12); // MOV r3,#0x11
  fetch(top, 0xe12fff13, 16); // BX r3 -> Thumb 0x10
  expectEq("thumb fetch access", top.io_busReq_access, 1);

  top.io_busResp_readData = 0x0000c101;  // STMIA r1!,{r0}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb stm", 18, 0x0000c910);
  completeStore(top, "thumb stm r0", 0x80, 0x44);
  expectEq("post thumb stm fetch", top.io_busReq_addr, 20);

  top.io_busResp_readData = 0x0000c910;  // LDMIA r1!,{r4}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb ldm", 20, 0x0000600c);
  completeLoad(top, "thumb ldm r4", 0x84, 0x77);
  top.io_busResp_done = 0;
  tick(top);
  expectEq("post thumb ldm fetch", top.io_busReq_addr, 22);

  top.io_busResp_readData = 0x0000600c;  // STR r4,[r1,#0]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb store loaded r4", 22, 0x00002180);
  completeStore(top, "thumb store loaded r4", 0x88, 0x77);

  fetch(top, 0x00002180, 24); // MOV r1,#0x80
  fetch(top, 0x00002090, 26); // MOV r0,#0x90
  top.io_busResp_readData = 0x0000c906; // LDMIA r1!,{r1,r2}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb base-in-list ldm", 28, 0x00006001);
  completeLoad(top, "thumb ldm base-in-list r1", 0x80, 0xaa);
  completeLoad(top, "thumb ldm base-in-list r2", 0x84, 0xbb);
  expectEq("post thumb base-in-list ldm fetch", top.io_busReq_addr, 30);

  top.io_busResp_readData = 0x00006001; // STR r1,[r0,#0]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "thumb base-in-list ldm suppresses writeback", 30, 0x000046c0);
  completeStore(top, "thumb base-in-list ldm suppresses writeback", 0x90, 0xaa);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("loop initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a00080, 4); // MOV r0,#0x80
  fetch(top, 0xe3a01003, 8); // MOV r1,#3
  fetch(top, 0xe3a02055, 12); // MOV r2,#0x55
  fetch(top, 0xe3a03011, 16); // MOV r3,#0x11
  fetch(top, 0xe12fff13, 16); // BX r3 -> Thumb 0x10

  fetchOnly(top, 0x0000c004); // STMIA r0!,{r2}
  completePrefetch(top, "thumb loop store 0", 18, 0x00003901);
  completeStore(top, "thumb loop store 0", 0x80, 0x55);
  fetch(top, 0x00003901, 20); // SUB r1,#1
  fetch(top, 0x0000d1fc, 16); // BNE 0x10

  fetchOnly(top, 0x0000c004);
  completePrefetch(top, "thumb loop store 1", 18, 0x00003901);
  completeStore(top, "thumb loop store 1", 0x84, 0x55);
  fetch(top, 0x00003901, 20);
  fetch(top, 0x0000d1fc, 16);

  fetchOnly(top, 0x0000c004);
  completePrefetch(top, "thumb loop store 2", 18, 0x00003901);
  completeStore(top, "thumb loop store 2", 0x88, 0x55);
  fetch(top, 0x00003901, 20);
  fetch(top, 0x0000d1fc, 22); // Z set, branch not taken.
  expectEq("thumb failed conditional branch does not jump", top.io_jump, 0);
  expectEq("thumb failed conditional branch keeps halfword fetch", top.io_busReq_access, 1);

  if (failures != 0) {
    std::cerr << failures << " Thumb block transfer checks failed\n";
    return 1;
  }

  std::cout << "Thumb block transfer checks passed\n";
  return 0;
}
