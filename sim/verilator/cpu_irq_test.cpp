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

  top.io_irqPending = 1;
  fetch(top, 0xe1a00000, 4);  // MOV r0,r0; IRQ masked after reset.
  expectEq("masked irq stays supervisor", top.io_trace_mixed, 0xcc0);

  top.io_irqPending = 0;
  top.io_irqWake = 0;
  fetch(top, 0xe321f013, 8);  // MSR CPSR_c,#0x13 clears I/F in supervisor.

  top.io_irqPending = 1;
  fetch(top, 0xe1a00000, 12);  // Pending IRQ starts the reference-style delay.
  fetch(top, 0xe1a00000, 16);
  fetch(top, 0xe1a00000, 20);
  fetch(top, 0xe1a00000, 24);
  fetch(top, 0xe1a00000, 28);
  fetch(top, 0xe1a00000, 0x18);  // Delayed IRQ wins at the fetch boundary.
  expectEq("arm irq mode", top.io_trace_mixed, 0x480);
  expectEq("arm irq fetch access", top.io_busReq_access, 2);
  top.io_irqPending = 0;
  top.io_irqWake = 0;

  fetch(top, 0xe25ef004, 0x1c);  // SUBS PC,LR,#4 restores SPSR_irq.
  expectEq("arm irq restored status", top.io_trace_mixed, 0xc0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe321f013, 4);  // MSR CPSR_c,#0x13 clears I/F in supervisor.
  top.io_irqPending = 1;
  fetch(top, 0xe1a00000, 8);  // Pending IRQ starts the reference-style delay.
  top.io_busResp_done = 0;
  top.io_busResp_readData = 0;
  top.io_dmaOn = 1;
  top.io_dmaCycles_initCycles = 1;
  tick(top);
  top.io_dmaCycles_initCycles = 0;
  tick(top);
  top.io_dmaCycles_initCycles = 1;
  tick(top);
  top.io_dmaCycles_initCycles = 0;
  top.io_dmaOn = 0;
  fetch(top, 0xe1a00000, 0x18); // DMA cycles have completed the IRQ delay.
  expectEq("dma-cycle irq mode", top.io_trace_mixed, 0x480);
  top.io_irqPending = 0;
  fetch(top, 0xe25ef004, 8); // SUBS PC,LR,#4 restores supervisor state.
  expectEq("dma-cycle irq restored status", top.io_trace_mixed, 0xc0);
  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);

  fetch(top, 0xe321f013, 4);  // MSR CPSR_c,#0x13 clears I/F in supervisor.
  fetch(top, 0xe3a03021, 8);  // MOV r3,#0x21
  fetch(top, 0xe12fff13, 0x20); // BX r3 -> Thumb 0x20

  top.io_irqPending = 1;
  fetch(top, 0x00000000, 0x22); // Pending IRQ starts the Thumb delay.
  fetch(top, 0x00000000, 0x24);
  fetch(top, 0x00000000, 0x26);
  fetch(top, 0x00000000, 0x28);
  fetch(top, 0x00000000, 0x2a);
  fetch(top, 0x00000000, 0x18); // Delayed IRQ wins at the fetch boundary.
  expectEq("thumb irq mode", top.io_trace_mixed, 0x482);
  expectEq("thumb irq enters arm fetch", top.io_busReq_access, 2);
  top.io_irqPending = 0;
  top.io_irqWake = 0;

  fetch(top, 0xe25ef004, 0x2a); // SUBS PC,LR,#4 restores Thumb state.
  expectEq("thumb irq return access", top.io_busReq_access, 1);
  expectEq("thumb irq restored status", top.io_trace_mixed, 0xe2);

  fetch(top, 0x00002080, 0x2c); // Thumb MOV r0,#0x80.
  top.io_irqPending = 1;
  fetch(top, 0x00000000, 0x2e); // Pending IRQ starts the LDM restore delay.
  fetch(top, 0x00000000, 0x30);
  fetch(top, 0x00000000, 0x32);
  fetch(top, 0x00000000, 0x34);
  fetch(top, 0x00000000, 0x36);
  fetch(top, 0x00000000, 0x18); // Delayed IRQ wins at the fetch boundary.
  expectEq("ldm restore irq mode", top.io_trace_mixed, 0x480);
  top.io_irqPending = 0;
  top.io_irqWake = 0;
  top.io_busResp_readData = 0xe8f08000; // LDMIA r0!,{pc}^
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, 0x1c, 0xe1a00000);
  completeLoad(top, "ldm pc restore", 0x80, 0x21);
  expectEq("ldm pc restore access", top.io_busReq_access, 1);
  expectEq("ldm pc restore target", top.io_busReq_addr, 0x20);
  expectEq("ldm restored thumb status", top.io_trace_mixed, 0xe0);

  if (failures != 0) {
    std::cerr << failures << " IRQ checks failed\n";
    return 1;
  }

  std::cout << "IRQ checks passed\n";
  return 0;
}
