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
  completePrefetch(top, "post-index store", 12, 0xe5810000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("post-index store request address", top.io_busReq_addr, 0x80);
  expectEq("post-index store request direction", top.io_busReq_readNotWrite, 0);
  expectEq("post-index store request value", top.io_busReq_writeData, 0x20);

  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe5810000;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "writeback base store", 16, 0xe3a02004);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("writeback base store request address", top.io_busReq_addr, 0x88);
  expectEq("writeback base store request direction", top.io_busReq_readNotWrite, 0);
  expectEq("writeback base store request value", top.io_busReq_writeData, 0x20);

  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_readData = 0xe3a02004;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post mov r2 fetch", top.io_busReq_addr, 20);

  top.io_busResp_readData = 0xe7810002;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "register-offset store", 24, 0xe7913082);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("register-offset store request address", top.io_busReq_addr, 0x8c);
  expectEq("register-offset store request direction", top.io_busReq_readNotWrite, 0);
  expectEq("register-offset store request value", top.io_busReq_writeData, 0x20);

  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe7913082;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "shifted register-offset load", 28, 0xe5813000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("shifted register-offset load request address", top.io_busReq_addr, 0x90);
  expectEq("shifted register-offset load request direction", top.io_busReq_readNotWrite, 1);

  top.io_busResp_readData = 0x000000ab;
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe5813000;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "shifted register-offset loaded storeback", 32, 0xe4913004);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("shifted register-offset loaded storeback address", top.io_busReq_addr, 0x88);
  expectEq("shifted register-offset loaded storeback value", top.io_busReq_writeData, 0xab);
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe4913004;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "load post-index", 36, 0xe5810000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("load post-index request address", top.io_busReq_addr, 0x88);
  expectEq("load post-index request direction", top.io_busReq_readNotWrite, 1);

  top.io_busResp_readData = 0x000000cd;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("load post-index writeback bubble enable", top.io_busReq_enable, 0);
  top.io_busResp_done = 0;
  tick(top);

  top.io_busResp_readData = 0xe5810000;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "load post-index updated base store", 40, 0xe3a0d080);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("load post-index updated base store address", top.io_busReq_addr, 0x8c);
  expectEq("load post-index updated base store value", top.io_busReq_writeData, 0x20);

  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe3a0d080;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("stack mov sp fetch", top.io_busReq_addr, 44);

  top.io_busResp_readData = 0xe3a0405a;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("stack mov r4 fetch", top.io_busReq_addr, 48);

  top.io_busResp_readData = 0xe52d4004; // STR r4,[sp,#-4]!
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "pre-index stack store", 52, 0xe59d5000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("pre-index stack store address", top.io_busReq_addr, 0x7c);
  expectEq("pre-index stack store value", top.io_busReq_writeData, 0x5a);

  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe59d5000; // LDR r5,[sp]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "pre-index updated sp load", 56, 0xe5cd4003);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("pre-index updated sp load address", top.io_busReq_addr, 0x7c);
  top.io_busResp_readData = 0x00000066;
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe5cd4003; // STRB r4,[sp,#3]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "arm byte store", 60, 0xe5dd6003);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("arm byte store request address", top.io_busReq_addr, 0x7f);
  expectEq("arm byte store request access", top.io_busReq_access, 0);
  expectEq("arm byte store byte enable", top.io_busReq_byteEnable, 0x8);
  expectEq("arm byte store request direction", top.io_busReq_readNotWrite, 0);
  expectEq("arm byte store request value", top.io_busReq_writeData, 0x5a);

  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe5dd6003; // LDRB r6,[sp,#3]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "arm byte load", 64, 0xe58d6008);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("arm byte load request address", top.io_busReq_addr, 0x7f);
  expectEq("arm byte load request access", top.io_busReq_access, 0);
  expectEq("arm byte load byte enable", top.io_busReq_byteEnable, 0x8);
  expectEq("arm byte load request direction", top.io_busReq_readNotWrite, 1);
  top.io_busResp_readData = 0x000000f1;
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe58d6008; // STR r6,[sp,#8]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "arm loaded byte zero-extended store", 68, 0xe58df00c);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("arm loaded byte zero-extended store address", top.io_busReq_addr, 0x84);
  expectEq("arm loaded byte zero-extended store access", top.io_busReq_access, 2);
  expectEq("arm loaded byte zero-extended store value", top.io_busReq_writeData, 0xf1);

  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe58df00c; // STR pc,[sp,#12]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "arm pc store", 72, 0xe4911004);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("arm pc store request address", top.io_busReq_addr, 0x88);
  expectEq("arm pc store request direction", top.io_busReq_readNotWrite, 0);
  expectEq("arm pc store request value", top.io_busReq_writeData, 0x50);

  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe4911004; // LDR r1,[r1],#4
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "load base-dest writeback suppress", 76, 0xe58d1010);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("load base-dest writeback suppress request address", top.io_busReq_addr, 0x8c);
  expectEq("load base-dest writeback suppress direction", top.io_busReq_readNotWrite, 1);

  top.io_busResp_readData = 0x12345678;
  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe58d1010; // STR r1,[sp,#16]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "load base-dest retained loaded store", 80, 0xe3a01080);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("load base-dest retained loaded store address", top.io_busReq_addr, 0x8c);
  expectEq("load base-dest retained loaded store value", top.io_busReq_writeData, 0x12345678);

  top.io_busResp_done = 1;
  tick(top);

  top.io_busResp_readData = 0xe3a01080; // MOV r1,#0x80
  top.io_busResp_done = 1;
  tick(top);
  expectEq("reload base for pc-offset transfer fetch", top.io_busReq_addr, 84);

  top.io_busResp_readData = 0xe781000f; // STR r0,[r1,pc]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "register-offset pc source store", 88, 0xe1a00000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("register-offset pc source store address", top.io_busReq_addr, 0xdc);
  expectEq("register-offset pc source store value", top.io_busReq_writeData, 0x20);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("register-shift pc rs initial fetch address", top.io_busReq_addr, 0);

  top.io_busResp_readData = 0xe3a00001; // MOV r0,#1
  top.io_busResp_done = 1;
  tick(top);
  expectEq("register-shift pc rs mov r0 fetch", top.io_busReq_addr, 4);

  top.io_busResp_readData = 0xe3a03301; // MOV r3,#0x04000000
  top.io_busResp_done = 1;
  tick(top);
  expectEq("register-shift pc rs mov r3 fetch", top.io_busReq_addr, 8);

  top.io_busResp_readData = 0xe1a02f10; // MOV r2,r0,LSL pc
  top.io_busResp_done = 1;
  tick(top);
  expectEq("register-shift pc rs result fetch", top.io_busReq_addr, 12);

  top.io_busResp_readData = 0xe5832000; // STR r2,[r3]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "register-shift pc rs store", 16, 0xe1a00000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("register-shift pc rs store address", top.io_busReq_addr, 0x04000000);
  expectEq("register-shift pc rs uses pc plus 12", top.io_busReq_writeData, 0x00100000);

  if (failures != 0) {
    std::cerr << failures << " ARM writeback checks failed\n";
    return 1;
  }

  std::cout << "ARM writeback checks passed\n";
  return 0;
}
