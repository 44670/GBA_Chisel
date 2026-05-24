#include "VGbaCpu.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

constexpr uint32_t flagZ = 1u << 1;
constexpr uint32_t flagC = 1u << 2;
constexpr uint32_t flagN = 1u << 3;
constexpr uint32_t flagV = 1u << 4;
constexpr uint32_t flagsMask = flagZ | flagC | flagN | flagV;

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

void completeStore(VGbaCpu &top, uint32_t address, uint32_t value,
                   uint32_t prefetchAddress, uint32_t prefetchInstruction) {
  completePrefetch(top, prefetchAddress, prefetchInstruction);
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
  completeStore(top, 0x80, 0xc0, 0x18, 0x000046c0);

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
  completeStore(top, 0x80, 1, 0x28, 0x000046c0);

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
  expectEq("thumb high register data initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a00080, 4);  // MOV r0,#0x80
  fetch(top, 0xe3a02051, 8);  // MOV r2,#0x51
  fetch(top, 0xe12fff12, 0x50); // BX r2 -> Thumb 0x50
  fetch(top, 0x00004480, 0x52); // ADD r8,r0
  fetch(top, 0x00004641, 0x54); // MOV r1,r8
  fetch(top, 0x00004541, 0x56); // CMP r1,r8
  expectEq("thumb high register cmp zero", top.io_trace_mixed & flagsMask, flagZ | flagC);
  top.io_busResp_readData = 0x00006001; // STR r1,[r0,#0]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x80, 0x80, 0x58, 0x000046c0);

  top.reset = 1;
  tick(top);
  top.reset = 0;
  top.eval();

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("thumb invalid high register initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a00080, 4);  // MOV r0,#0x80
  fetch(top, 0xe3a01007, 8);  // MOV r1,#7
  fetch(top, 0xe3a02007, 12); // MOV r2,#7
  fetch(top, 0xe3a03081, 16); // MOV r3,#0x81
  fetch(top, 0xe12fff13, 0x80); // BX r3 -> Thumb 0x80
  fetch(top, 0x0000440a, 0x82); // invalid high-register ADD low,low is a no-op
  top.io_busResp_readData = 0x00006002; // STR r2,[r0,#0]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x80, 7, 0x84, 0x0000450a);
  fetch(top, 0x0000450a, 0x86); // invalid high-register CMP low,low leaves flags unchanged
  fetch(top, 0x0000d001, 0x88); // BEQ must not branch after the invalid CMP no-op
  fetch(top, 0x00004780, 0x8a); // invalid high-register BX with H1 set is a no-op
  expectEq("invalid high-register BX keeps sequential PC", top.io_busReq_addr, 0x8a);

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
  fetch(top, 0x0000230f, 0x66); // MOVS r3,#15
  fetch(top, 0x00004013, 0x68); // ANDS r3,r2
  top.io_busResp_readData = 0x00006103; // STR r3,[r0,#16]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x90, 0x00, 0x6a, 0x000024aa);

  fetch(top, 0x000024aa, 0x6c); // MOVS r4,#0xaa
  fetch(top, 0x00004054, 0x6e); // EORS r4,r2
  top.io_busResp_readData = 0x00006144; // STR r4,[r0,#20]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x94, 0x5a, 0x70, 0x00004311);

  fetch(top, 0x00004311, 0x72); // ORRS r1,r2
  top.io_busResp_readData = 0x00006001; // STR r1,[r0,#0]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x80, 0xff, 0x74, 0x00004391);

  fetch(top, 0x00004391, 0x76); // BICS r1,r2
  top.io_busResp_readData = 0x00006041; // STR r1,[r0,#4]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x84, 0x0f, 0x78, 0x000043d3);

  fetch(top, 0x000043d3, 0x7a); // MVNS r3,r2
  top.io_busResp_readData = 0x00006083; // STR r3,[r0,#8]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x88, 0xffffff0f, 0x7c, 0x00004254);

  fetch(top, 0x00004254, 0x7e); // NEGS r4,r2
  top.io_busResp_readData = 0x000060c4; // STR r4,[r0,#12]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x8c, 0xffffff10, 0x80, 0x000046c0);

  top.reset = 1;
  tick(top);
  top.reset = 0;
  top.eval();

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("thumb flag alu initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a00080, 4);  // MOV r0,#0x80
  fetch(top, 0xe3a020a1, 8);  // MOV r2,#0xa1
  fetch(top, 0xe12fff12, 0xa0); // BX r2 -> Thumb 0xa0

  fetch(top, 0x00002155, 0xa2); // MOVS r1,#0x55
  fetch(top, 0x000022aa, 0xa4); // MOVS r2,#0xaa
  fetch(top, 0x00004211, 0xa6); // TST r1,r2
  expectEq("thumb tst zero flag", top.io_trace_mixed & flagsMask, flagZ);
  fetch(top, 0x00004291, 0xa8); // CMP r1,r2
  expectEq("thumb cmp negative borrow flags", top.io_trace_mixed & flagsMask, flagN);

  fetch(top, 0x00002505, 0xaa); // MOVS r5,#5
  fetch(top, 0x00002601, 0xac); // MOVS r6,#1
  fetch(top, 0x00004291, 0xae); // CMP r1,r2 clears carry
  expectEq("thumb cmp carry clear", top.io_trace_mixed & flagC, 0);
  fetch(top, 0x000041b5, 0xb0); // SBCS r5,r6 consumes carry clear: 5 - 1 - 1
  top.io_busResp_readData = 0x00006005; // STR r5,[r0,#0]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x80, 3, 0xb2, 0x00002300);

  fetch(top, 0x00002300, 0xb4); // MOVS r3,#0
  fetch(top, 0x000043db, 0xb6); // MVNS r3,r3
  fetch(top, 0x00002401, 0xb8); // MOVS r4,#1
  fetch(top, 0x000042e3, 0xba); // CMNS r3,r4
  expectEq("thumb cmn zero carry flags", top.io_trace_mixed & flagsMask, flagZ | flagC);

  top.reset = 1;
  tick(top);
  top.reset = 0;
  top.eval();

  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  tick(top);
  expectEq("thumb register shift initial fetch address", top.io_busReq_addr, 0);

  fetch(top, 0xe3a00080, 4);  // MOV r0,#0x80
  fetch(top, 0xe3a04480, 8);  // MOV r4,#0x80000000
  fetch(top, 0xe3a020c1, 12); // MOV r2,#0xc1
  fetch(top, 0xe12fff12, 0xc0); // BX r2 -> Thumb 0xc0

  fetch(top, 0x00002101, 0xc2); // MOVS r1,#1
  fetch(top, 0x00002203, 0xc4); // MOVS r2,#3
  fetch(top, 0x00004091, 0xc6); // LSLS r1,r2
  expectEq("thumb register-shift cycle valid", top.io_newCyclesValid, 1);
  expectEq("thumb register-shift cycles", top.io_newCycles, 2);
  top.io_busResp_readData = 0x00006001; // STR r1,[r0,#0]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x80, 8, 0xc8, 0x00002380);

  fetch(top, 0x00002380, 0xca); // MOVS r3,#0x80
  fetch(top, 0x000040d3, 0xcc); // LSRS r3,r2
  top.io_busResp_readData = 0x00006043; // STR r3,[r0,#4]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x84, 0x10, 0xce, 0x00002204);

  fetch(top, 0x00002204, 0xd0); // MOVS r2,#4
  fetch(top, 0x00004114, 0xd2); // ASRS r4,r2
  expectEq("thumb asr negative flag", top.io_trace_mixed & flagN, flagN);
  top.io_busResp_readData = 0x00006084; // STR r4,[r0,#8]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x88, 0xf8000000, 0xd4, 0x00002180);

  fetch(top, 0x00002180, 0xd6); // MOVS r1,#0x80
  fetch(top, 0x00002219, 0xd8); // MOVS r2,#25
  fetch(top, 0x00004091, 0xda); // LSLS r1,r2, carry from bit 7
  expectEq("thumb lsl carry zero flags", top.io_trace_mixed & (flagN | flagZ | flagC), flagZ | flagC);
  top.io_busResp_readData = 0x000060c1; // STR r1,[r0,#12]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x8c, 0, 0xdc, 0x00002380);

  fetch(top, 0x00002380, 0xde); // MOVS r3,#0x80
  fetch(top, 0x00002208, 0xe0); // MOVS r2,#8
  fetch(top, 0x000040d3, 0xe2); // LSRS r3,r2, carry from bit 7
  expectEq("thumb lsr carry zero flags", top.io_trace_mixed & (flagN | flagZ | flagC), flagZ | flagC);
  top.io_busResp_readData = 0x00006103; // STR r3,[r0,#16]
  top.io_busResp_done = 1;
  tick(top);
  completeStore(top, 0x90, 0, 0xe4, 0x000046c0);

  if (failures != 0) {
    std::cerr << failures << " Thumb ALU checks failed\n";
    return 1;
  }

  std::cout << "Thumb ALU checks passed\n";
  return 0;
}
