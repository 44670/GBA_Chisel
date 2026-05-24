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

void completePrefetch(VGbaCpu &top, uint32_t address, uint32_t instruction) {
  top.io_busResp_done = 0;
  top.eval();
  expectEq("prefetch address", top.io_busReq_addr, address);
  expectEq("prefetch direction", top.io_busReq_readNotWrite, 1);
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

  fetch(top, 0xef000123, 8);  // ARM SWI
  expectEq("arm swi jump pulse", top.io_jump, 1);
  expectEq("arm swi mixed", top.io_trace_mixed, 0xcc0);
  fetch(top, 0xe1b0f00e, 4);  // MOVS PC,LR from SWI vector
  expectEq("arm swi return jump pulse", top.io_jump, 1);

  fetch(top, 0xe3a03011, 8);  // MOV r3,#0x11
  expectEq("mov clears jump pulse", top.io_jump, 0);
  fetch(top, 0xe12fff13, 16); // BX r3 -> Thumb 0x10
  expectEq("arm bx thumb jump pulse", top.io_jump, 1);
  fetch(top, 0x0000df42, 8);  // Thumb SWI
  expectEq("thumb swi jump pulse", top.io_jump, 1);
  expectEq("thumb swi enters arm fetch", top.io_busReq_access, 2);
  expectEq("thumb swi mixed", top.io_trace_mixed, 0xcc0);
  fetch(top, 0xe1b0f00e, 18); // MOVS PC,LR restores Thumb state
  expectEq("thumb swi return access", top.io_busReq_access, 1);
  expectEq("thumb swi return address", top.io_busReq_addr, 0x12);
  expectEq("thumb restored mixed", top.io_trace_mixed, 0xce0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe6000010, 4);  // ARM undefined instruction class.
  expectEq("arm undefined jump pulse", top.io_jump, 1);
  expectEq("arm undefined mixed", top.io_trace_mixed, 0xec0);
  fetch(top, 0xe1b0f00e, 4);  // MOVS PC,LR restores SPSR_und.
  expectEq("arm undefined restored mixed", top.io_trace_mixed, 0xcc0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xee000010, 4);  // ARM coprocessor instruction on ARM7TDMI.
  expectEq("arm coprocessor undefined jump pulse", top.io_jump, 1);
  expectEq("arm coprocessor undefined mixed", top.io_trace_mixed, 0xec0);
  fetch(top, 0xe1b0f00e, 4);  // MOVS PC,LR restores SPSR_und.
  expectEq("arm coprocessor undefined restored mixed", top.io_trace_mixed, 0xcc0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe3a03011, 4);  // MOV r3,#0x11
  fetch(top, 0xe12fff13, 16); // BX r3 -> Thumb 0x10
  fetch(top, 0x0000de00, 0x14); // VHDL decodes Thumb cond=E as a branch, not undefined.
  expectEq("thumb cond-e branch jump pulse", top.io_jump, 1);
  expectEq("thumb cond-e branch keeps thumb access", top.io_busReq_access, 1);
  expectEq("thumb cond-e branch mixed", top.io_trace_mixed, 0xce0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe3a00020, 4);  // MOV r0,#0x20; flags remain Z=0.
  fetch(top, 0xe3a01080, 8);  // MOV r1,#0x80.
  fetch(top, 0x05810000, 12); // STREQ r0,[r1] is skipped because Z=0.
  expectEq("failed ARM memory condition keeps fetch direction", top.io_busReq_readNotWrite, 1);
  expectEq("failed ARM memory condition keeps word fetch", top.io_busReq_access, 2);
  expectEq("failed ARM memory condition does not jump", top.io_jump, 0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe3a00020, 4);  // MOV r0,#0x20; flags remain Z=0.
  fetch(top, 0xe3a01080, 8);  // MOV r1,#0x80.
  fetch(top, 0x03b000ff, 12); // MOVEQS r0,#0xff is skipped because Z=0.
  fetch(top, 0x0a000001, 16); // BEQ is still not taken, so flags were not changed.
  top.io_busResp_readData = 0xe5810000; // STR r0,[r1] stores the original r0.
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, 20, 0xe1a00000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("failed ARM data-processing condition keeps register", top.io_busReq_writeData, 0x20);
  expectEq("failed ARM data-processing condition store address", top.io_busReq_addr, 0x80);
  expectEq("failed ARM data-processing condition store direction", top.io_busReq_readNotWrite, 0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe3a0e044, 4);  // MOV lr,#0x44.
  fetch(top, 0xe3a01080, 8);  // MOV r1,#0x80.
  fetch(top, 0x0b000001, 12); // BLEQ is skipped because Z=0.
  expectEq("failed ARM branch-link condition does not jump", top.io_jump, 0);
  top.io_busResp_readData = 0xe581e000; // STR lr,[r1] stores the original LR.
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, 16, 0xe1a00000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("failed ARM branch-link condition keeps lr", top.io_busReq_writeData, 0x44);
  expectEq("failed ARM branch-link condition store address", top.io_busReq_addr, 0x80);
  expectEq("failed ARM branch-link condition store direction", top.io_busReq_readNotWrite, 0);

  if (failures != 0) {
    std::cerr << failures << " SWI checks failed\n";
    return 1;
  }

  std::cout << "SWI checks passed\n";
  return 0;
}
