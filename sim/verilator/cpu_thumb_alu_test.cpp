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
  top.io_doStep = 0;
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

void completeStore(VGbaCpu &top, uint32_t address, uint32_t value) {
  top.io_busResp_done = 0;
  top.eval();
  expectEq("store address", top.io_busReq_addr, address);
  expectEq("store direction", top.io_busReq_readNotWrite, 0);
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

  fetch(top, 0xe3a00080, 4);  // MOV r0,#0x80
  fetch(top, 0xe3a02011, 8);  // MOV r2,#0x11
  fetch(top, 0xe12fff12, 0x10); // BX r2 -> Thumb 0x10

  fetch(top, 0x0000210c, 0x12); // MOVS r1,#12
  fetch(top, 0x00002310, 0x14); // MOVS r3,#16
  fetch(top, 0x00004359, 0x16); // MULS r1,r3
  top.io_busResp_readData = 0x00006001; // STR r1,[r0,#0]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x80, 0xc0);

  top.reset = 1;
  tick(top);
  top.reset = 0;
  top.eval();

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("ror carry initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a00480, 4);  // MOV r0,#0x80000000
  fetch(top, 0xe3a01040, 8);  // MOV r1,#0x40
  fetch(top, 0xe3a02021, 12); // MOV r2,#0x21
  fetch(top, 0xe3a03080, 16); // MOV r3,#0x80
  fetch(top, 0xe12fff12, 0x20); // BX r2 -> Thumb 0x20

  fetch(top, 0x00002500, 0x22); // MOVS r5,#0
  fetch(top, 0x000041c8, 0x24); // RORS r0,r1, amount 64 keeps value and sets carry from bit31
  fetch(top, 0x0000416d, 0x26); // ADCS r5,r5, carry becomes bit 0
  top.io_busResp_readData = 0x0000601d; // STR r5,[r3,#0]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x80, 1);

  top.reset = 1;
  tick(top);
  top.reset = 0;
  top.eval();

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("thumb high pc source initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a00008, 4);  // MOV r0,#8
  fetch(top, 0xe3a02041, 8);  // MOV r2,#0x41
  fetch(top, 0xe12fff12, 0x40); // BX r2 -> Thumb 0x40
  fetch(top, 0x00004478, 0x42); // ADD r0,pc, must read current Thumb PC+4
  fetch(top, 0x00004687, 0x4c); // MOV pc,r0, branches to 8 + (0x40 + 4)

  top.reset = 1;
  tick(top);
  top.reset = 0;
  top.eval();

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("thumb boolean alu initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a00080, 4);  // MOV r0,#0x80
  fetch(top, 0xe3a02061, 8);  // MOV r2,#0x61
  fetch(top, 0xe12fff12, 0x60); // BX r2 -> Thumb 0x60

  fetch(top, 0x0000210f, 0x62); // MOVS r1,#15
  fetch(top, 0x000022f0, 0x64); // MOVS r2,#240
  fetch(top, 0x00004311, 0x66); // ORRS r1,r2
  top.io_busResp_readData = 0x00006001; // STR r1,[r0,#0]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x80, 0xff);

  fetch(top, 0x00004391, 0x6a); // BICS r1,r2
  top.io_busResp_readData = 0x00006041; // STR r1,[r0,#4]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x84, 0x0f);

  fetch(top, 0x000043d3, 0x6e); // MVNS r3,r2
  top.io_busResp_readData = 0x00006083; // STR r3,[r0,#8]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x88, 0xffffff0f);

  fetch(top, 0x00004254, 0x72); // NEGS r4,r2
  top.io_busResp_readData = 0x000060c4; // STR r4,[r0,#12]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x8c, 0xffffff10);

  if (failures != 0) {
    std::cerr << failures << " Thumb ALU checks failed\n";
    return 1;
  }

  std::cout << "Thumb ALU checks passed\n";
  return 0;
}
