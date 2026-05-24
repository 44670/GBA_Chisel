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

  fetch(top, 0xe3a00002, 4);   // MOV r0,#2
  fetch(top, 0xe1a00c00, 8);   // MOV r0,r0,LSL #24 -> 0x02000000
  fetch(top, 0xe3a01011, 12);  // MOV r1,#0x11
  fetch(top, 0xe3a02022, 16);  // MOV r2,#0x22
  fetch(top, 0xe3a03033, 20);  // MOV r3,#0x33

  top.io_busResp_readData = 0xe8a0000e;  // STMIA r0!,{r1-r3}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "stm", 24, 0xe240400c);
  completeStore(top, "stm r1", 0x02000000, 0x11);
  completeStore(top, "stm r2", 0x02000004, 0x22);
  completeStore(top, "stm r3", 0x02000008, 0x33);
  expectEq("post stm fetch", top.io_busReq_addr, 28);

  fetch(top, 0xe240400c, 28);  // SUB r4,r0,#12
  top.io_busResp_readData = 0xe89400e0;  // LDMIA r4,{r5-r7}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "ldm", 32, 0xe584500c);
  completeLoad(top, "ldm r5", 0x02000000, 0x11);
  completeLoad(top, "ldm r6", 0x02000004, 0x22);
  completeLoad(top, "ldm r7", 0x02000008, 0x33);
  expectEq("post ldm fetch", top.io_busReq_addr, 36);

  top.io_busResp_readData = 0xe584500c;  // STR r5,[r4,#12]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "store loaded r5", 36, 0xe5846010);
  completeStore(top, "store loaded r5", 0x0200000c, 0x11);
  top.io_busResp_readData = 0xe5846010;  // STR r6,[r4,#16]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "store loaded r6", 40, 0xe5847014);
  completeStore(top, "store loaded r6", 0x02000010, 0x22);
  top.io_busResp_readData = 0xe5847014;  // STR r7,[r4,#20]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "store loaded r7", 44, 0xe8b40030);
  completeStore(top, "store loaded r7", 0x02000014, 0x33);

  top.io_busResp_readData = 0xe8b40030;  // LDMIA r4!,{r4,r5}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "base-in-list ldm", 48, 0xe5804018);
  completeLoad(top, "ldm base-in-list r4", 0x02000000, 0x88);
  completeLoad(top, "ldm base-in-list r5", 0x02000004, 0x99);
  expectEq("post base-in-list ldm fetch", top.io_busReq_addr, 52);

  top.io_busResp_readData = 0xe5804018;  // STR r4,[r0,#24]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "base-in-list ldm suppresses writeback", 52, 0xe240400c);
  completeStore(top, "base-in-list ldm suppresses writeback", 0x02000024, 0x88);

  fetch(top, 0xe240400c, 56);  // SUB r4,r0,#12

  fetch(top, 0xe3a00080, 60);  // MOV r0,#0x80
  top.io_busResp_readData = 0xe8a00000;  // STMIA r0!,{}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "empty stm", 64, 0xe5840018);
  completeStore(top, "empty stm pc", 0x00000080, 0x4c);
  expectEq("post empty stm fetch", top.io_busReq_addr, 68);

  top.io_busResp_readData = 0xe5840018;  // STR r0,[r4,#24]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "empty stm writeback", 68, 0xe3a0105f);
  completeStore(top, "empty stm writeback", 0x02000018, 0xc0);

  fetch(top, 0xe3a0105f, 72);  // MOV r1,#0x5f
  fetch(top, 0xe129f001, 76);  // MSR CPSR_fc,r1 -> system mode
  fetch(top, 0xe3a0e066, 80);  // MOV lr,#0x66 in user/system bank
  fetch(top, 0xe3a01053, 84);  // MOV r1,#0x53
  fetch(top, 0xe129f001, 88);  // MSR CPSR_fc,r1 -> supervisor mode
  fetch(top, 0xe3a0e044, 92);  // MOV lr,#0x44 in supervisor bank
  top.io_busResp_readData = 0xe8c04000;  // STMIA r0,{lr}^
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "user-bank stm", 96, 0xe8d04002);
  completeStore(top, "user-bank stm lr", 0x000000c0, 0x66);
  expectEq("post user-bank stm fetch", top.io_busReq_addr, 100);

  top.io_busResp_readData = 0xe8d04002;  // LDMIA r0,{r1,lr}^
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "user-bank ldm", 100, 0xe8844002);
  completeLoad(top, "user-bank ldm low r1 ignored", 0x000000c0, 0x88);
  completeLoad(top, "user-bank ldm lr", 0x000000c4, 0x77);
  expectEq("post user-bank ldm fetch", top.io_busReq_addr, 104);

  top.io_busResp_readData = 0xe8844002;  // STMIA r4,{r1,lr}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "supervisor bank storeback", 104, 0xe3a0105f);
  completeStore(top, "supervisor r1 after user ldm low ignored", 0x02000000, 0x53);
  completeStore(top, "supervisor lr after user ldm", 0x02000004, 0x44);

  fetch(top, 0xe3a0105f, 108); // MOV r1,#0x5f
  fetch(top, 0xe129f001, 112); // MSR CPSR_fc,r1 -> system mode
  top.io_busResp_readData = 0xe584e020;  // STR lr,[r4,#32]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "user lr after user ldm", 116, 0xe3a01053);
  completeStore(top, "user lr after user ldm", 0x02000020, 0x77);

  fetch(top, 0xe3a01053, 120); // MOV r1,#0x53
  fetch(top, 0xe129f001, 124); // MSR CPSR_fc,r1 -> supervisor mode
  fetch(top, 0xe3a0d080, 128); // MOV sp,#0x80
  fetch(top, 0xe3a04012, 132); // MOV r4,#0x12
  fetch(top, 0xe3a0e044, 136); // MOV lr,#0x44
  top.io_busResp_readData = 0xe92d4010;  // STMDB sp!,{r4,lr}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "push", 140, 0xe8bd4010);
  completeStore(top, "push r4", 0x00000078, 0x12);
  completeStore(top, "push lr", 0x0000007c, 0x44);
  expectEq("post push fetch", top.io_busReq_addr, 144);

  top.io_busResp_readData = 0xe8bd4010;  // LDMIA sp!,{r4,lr}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "pop", 144, 0xe3a08080);
  completeLoad(top, "pop r4", 0x00000078, 0x12);
  completeLoad(top, "pop lr", 0x0000007c, 0x44);
  expectEq("pop writeback bubble enable", top.io_busReq_enable, 0);
  top.io_busResp_done = 0;
  tick(top);
  expectEq("post pop fetch", top.io_busReq_addr, 148);

  fetch(top, 0xe3a08080, 148); // MOV r8,#0x80
  top.io_busResp_readData = 0xe8a80101;  // STMIA r8!,{r0,r8}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "stm base-in-list", 152, 0xe3a00080);
  completeStore(top, "stm base-in-list first lower", 0x00000080, 0xc0);
  completeStore(top, "stm base-in-list updated base", 0x00000084, 0x88);
  expectEq("post stm base-in-list fetch", top.io_busReq_addr, 156);

  fetch(top, 0xe3a00080, 156); // MOV r0,#0x80
  top.io_busResp_readData = 0xe8b00000;  // LDMIA r0!,{}
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "empty ldm pc", 160, 0xe1a00000);
  completeLoad(top, "empty ldm pc", 0x00000080, 0x00000200);
  expectEq("empty ldm writeback bubble enable", top.io_busReq_enable, 0);
  top.io_busResp_done = 0;
  tick(top);
  expectEq("post empty ldm pc fetch", top.io_busReq_addr, 0x200);

  top.io_busResp_readData = 0xe5880008;  // STR r0,[r8,#8]
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "empty ldm writeback", 0x204, 0xe8c08002);
  completeStore(top, "empty ldm writeback", 0x00000090, 0xc0);

  top.io_busResp_readData = 0xe8c08002;  // STMIA r0,{r1,pc}^ uses VHDL user-bank store mux.
  top.io_busResp_done = 1;
  tick(top);
  completePrefetch(top, "user-bank low/pc stm", 0x208, 0xe12fff1e);
  completeStore(top, "user-bank stm low register zero", 0x000000c0, 0x0);
  completeStore(top, "user-bank stm pc zero", 0x000000c4, 0x0);
  expectEq("post user-bank low/pc stm fetch", top.io_busReq_addr, 0x20c);

  fetch(top, 0xe12fff1e, 0x44);  // BX lr

  if (failures != 0) {
    std::cerr << failures << " ARM block transfer checks failed\n";
    return 1;
  }

  std::cout << "ARM block transfer checks passed\n";
  return 0;
}
