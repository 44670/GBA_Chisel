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
  top.eval();

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe10f0000, 4);
  fetch(top, 0xe3a01080, 8);

  top.io_busResp_readData = 0xe5810000;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "mrs cpsr store", 12, 0xe14f2000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("mrs cpsr store address", top.io_busReq_addr, 0x80);
  expectEq("mrs cpsr store value", top.io_busReq_writeData, 0xd3);
  top.io_busResp_done = 1;
  tick(top);

  fetch(top, 0xe14f2000, 16);
  top.io_busResp_readData = 0xe5812004;
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "mrs spsr store", 20, 0xe328f101);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("mrs spsr store address", top.io_busReq_addr, 0x84);
  expectEq("mrs spsr store value", top.io_busReq_writeData, 0);
  top.io_busResp_done = 1;
  tick(top);

  fetch(top, 0xe328f101, 24);  // MSR CPSR_f,#0x40000000
  fetch(top, 0xe10f3000, 28);  // MRS r3,CPSR
  top.io_busResp_readData = 0xe5813008;  // STR r3,[r1,#8]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "msr cpsr immediate store", 32, 0xe3a04001);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("msr cpsr immediate store address", top.io_busReq_addr, 0x88);
  expectEq("msr cpsr immediate store value", top.io_busReq_writeData, 0x400000d3);
  top.io_busResp_done = 1;
  tick(top);

  fetch(top, 0xe3a04001, 36);  // MOV r4,#1
  fetch(top, 0xe1a04f84, 40);  // MOV r4,r4,LSL #31
  fetch(top, 0xe128f004, 44);  // MSR CPSR_f,r4
  fetch(top, 0xe10f5000, 48);  // MRS r5,CPSR
  top.io_busResp_readData = 0xe581500c;  // STR r5,[r1,#12]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "msr cpsr register store", 52, 0xe368f101);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("msr cpsr register store address", top.io_busReq_addr, 0x8c);
  expectEq("msr cpsr register store value", top.io_busReq_writeData, 0x800000d3);

  top.io_busResp_done = 1;
  tick(top);

  fetch(top, 0xe368f101, 56);  // MSR SPSR_f,#0x40000000
  fetch(top, 0xe14f6000, 60);  // MRS r6,SPSR
  top.io_busResp_readData = 0xe5816010;  // STR r6,[r1,#16]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "msr spsr immediate store", 64, 0xe321f0df);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("msr spsr immediate store address", top.io_busReq_addr, 0x90);
  expectEq("msr spsr immediate store value", top.io_busReq_writeData, 0x40000000);

  top.io_busResp_done = 1;
  tick(top);

  fetch(top, 0xe321f0df, 68);  // MSR CPSR_c,#0xdf
  fetch(top, 0xe10f7000, 72);  // MRS r7,CPSR
  top.io_busResp_readData = 0xe5817014;  // STR r7,[r1,#20]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "msr cpsr control store", 76, 0xe321f0d0);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("msr cpsr control store address", top.io_busReq_addr, 0x94);
  expectEq("msr cpsr control store value", top.io_busReq_writeData, 0x800000df);
  top.io_busResp_done = 1;
  tick(top);

  fetch(top, 0xe321f0d0, 80);  // MSR CPSR_c,#0xd0 -> user mode, preserving flags
  fetch(top, 0xe10f8000, 84);  // MRS r8,CPSR
  top.io_busResp_readData = 0xe5818018;  // STR r8,[r1,#24]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "msr cpsr user mode store", 88, 0xe321f0df);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("msr cpsr user mode store address", top.io_busReq_addr, 0x98);
  expectEq("msr cpsr user mode store value", top.io_busReq_writeData, 0x800000d0);
  top.io_busResp_done = 1;
  tick(top);

  fetch(top, 0xe321f0df, 92);  // User-mode MSR CPSR_c must not regain privileged mode
  fetch(top, 0xe10f9000, 96);  // MRS r9,CPSR
  top.io_busResp_readData = 0xe581901c;  // STR r9,[r1,#28]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "user msr cpsr control ignored store", 100, 0xe1a00000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("user msr cpsr control ignored store address", top.io_busReq_addr, 0x9c);
  expectEq("user msr cpsr control ignored store value", top.io_busReq_writeData, 0x800000d0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe3a000f3, 4);  // MOV r0,#0xf3: supervisor, I/F set, Thumb set
  top.io_busResp_readData = 0xe121f000;  // MSR CPSR_c,r0
  top.io_busResp_done = 1;
  tick(top);
  expectEq("msr cpsr thumb switch jump pulse", top.io_jump, 1);
  expectEq("msr cpsr thumb switch target", top.io_busReq_addr, 8);
  expectEq("msr cpsr thumb switch fetch access", top.io_busReq_access, 1);
  top.io_busResp_readData = 0x00002012;  // Thumb MOVS r0,#0x12
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post msr cpsr thumb fetch address", top.io_busReq_addr, 10);
  expectEq("post msr cpsr thumb trace instr", top.io_trace_instr, 0x2012);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe3a000f0, 4);  // MOV r0,#0xf0
  fetch(top, 0xe3a0100f, 8);  // MOV r1,#0x0f
  fetch(top, 0xe3a02055, 12); // MOV r2,#0x55
  fetch(top, 0xe3a03080, 16); // MOV r3,#0x80
  fetch(top, 0xe1102001, 20); // TST r0,r1 with Rd bits set must only update flags.
  fetch(top, 0x0a000001, 32); // BEQ is taken because TST produced zero.
  top.io_busResp_readData = 0xe5832000; // STR r2,[r3] stores the original r2.
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "tst no-writeback store", 36, 0xe1a00000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("tst no-writeback store address", top.io_busReq_addr, 0x80);
  expectEq("tst no-writeback store value", top.io_busReq_writeData, 0x55);
  expectEq("tst no-writeback store direction", top.io_busReq_readNotWrite, 0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe3a000aa, 4);  // MOV r0,#0xaa
  fetch(top, 0xe3a010aa, 8);  // MOV r1,#0xaa
  fetch(top, 0xe3a02066, 12); // MOV r2,#0x66
  fetch(top, 0xe3a03080, 16); // MOV r3,#0x80
  fetch(top, 0xe1302001, 20); // TEQ r0,r1 with Rd bits set must only update flags.
  fetch(top, 0x0a000001, 32); // BEQ is taken because TEQ produced zero.
  top.io_busResp_readData = 0xe5832000; // STR r2,[r3] stores the original r2.
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "teq no-writeback store", 36, 0xe1a00000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("teq no-writeback store address", top.io_busReq_addr, 0x80);
  expectEq("teq no-writeback store value", top.io_busReq_writeData, 0x66);
  expectEq("teq no-writeback store direction", top.io_busReq_readNotWrite, 0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe3a00005, 4);  // MOV r0,#5
  fetch(top, 0xe3a01005, 8);  // MOV r1,#5
  fetch(top, 0xe3a02077, 12); // MOV r2,#0x77
  fetch(top, 0xe3a03080, 16); // MOV r3,#0x80
  fetch(top, 0xe1502001, 20); // CMP r0,r1 with Rd bits set must only update flags.
  fetch(top, 0x0a000001, 32); // BEQ is taken because CMP produced zero.
  top.io_busResp_readData = 0xe5832000; // STR r2,[r3] stores the original r2.
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "cmp no-writeback store", 36, 0xe1a00000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("cmp no-writeback store address", top.io_busReq_addr, 0x80);
  expectEq("cmp no-writeback store value", top.io_busReq_writeData, 0x77);
  expectEq("cmp no-writeback store direction", top.io_busReq_readNotWrite, 0);

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  fetch(top, 0xe3e00000, 4);  // MVN r0,#0
  fetch(top, 0xe3a01001, 8);  // MOV r1,#1
  fetch(top, 0xe3a02088, 12); // MOV r2,#0x88
  fetch(top, 0xe3a03080, 16); // MOV r3,#0x80
  fetch(top, 0xe1702001, 20); // CMN r0,r1 with Rd bits set must only update flags.
  fetch(top, 0x0a000001, 32); // BEQ is taken because CMN produced zero.
  top.io_busResp_readData = 0xe5832000; // STR r2,[r3] stores the original r2.
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "cmn no-writeback store", 36, 0xe1a00000);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("cmn no-writeback store address", top.io_busReq_addr, 0x80);
  expectEq("cmn no-writeback store value", top.io_busReq_writeData, 0x88);
  expectEq("cmn no-writeback store direction", top.io_busReq_readNotWrite, 0);

  if (failures != 0) {
    std::cerr << failures << " ARM PSR checks failed\n";
    return 1;
  }

  std::cout << "ARM PSR checks passed\n";
  return 0;
}
