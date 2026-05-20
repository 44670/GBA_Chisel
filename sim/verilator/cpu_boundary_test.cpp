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
  top.io_newHalt = 0;
  top.io_debugIn_dispstat = 0;
  top.io_debugIn_fifoCount = 0;
  top.io_debugIn_timer0 = 0;
  top.io_debugIn_timer1 = 0;
  top.io_debugIn_timer2 = 0;
  top.io_debugIn_timer3 = 0;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VGbaCpu top{&context};
  initializeInputs(top);
  top.eval();

  expectEq("initial bus request disabled", top.io_busReq_enable, 0);
  expectEq("initial bus read direction", top.io_busReq_readNotWrite, 1);
  expectEq("initial bus access word", top.io_busReq_access, 2);
  expectEq("initial byte enable", top.io_busReq_byteEnable, 0xf);
  expectEq("initial bus idle", top.io_busIdle, 1);
  expectEq("initial trace valid", top.io_trace_valid, 0);
  expectEq("initial debug mixed", top.io_trace_mixed, 0x00000cc0);

  top.io_coreReset = 1;
  top.eval();
  expectEq("bus reset follows core reset", top.io_busReq_reset, 1);
  top.io_coreReset = 0;
  tick(top);
  expectEq("fetch request enabled", top.io_busReq_enable, 1);
  expectEq("fetch request address", top.io_busReq_addr, 0);
  expectEq("fetch pc in bios", top.io_pcInBios, 1);
  top.io_busResp_readData = 0xe3a00020;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("fetch done follows response", top.io_done, 1);
  expectEq("fetch trace valid", top.io_trace_valid, 1);
  expectEq("fetch trace pc", top.io_trace_pc, 0);
  expectEq("fetch trace instr", top.io_trace_instr, 0xe3a00020);
  expectEq("fetch last read", top.io_lastRead, 0xe3a00020);
  expectEq("next fetch address", top.io_busReq_addr, 4);
  top.io_busResp_readData = 0xe3a01080;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("second mov trace valid", top.io_trace_valid, 1);
  expectEq("second mov trace pc", top.io_trace_pc, 4);
  expectEq("second mov trace instr", top.io_trace_instr, 0xe3a01080);
  expectEq("post second mov fetch address", top.io_busReq_addr, 8);
  top.io_busResp_readData = 0xe5810004;
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("store data request address", top.io_busReq_addr, 0x84);
  expectEq("store data request direction", top.io_busReq_readNotWrite, 0);
  expectEq("store data request value", top.io_busReq_writeData, 0x20);
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post store fetch address", top.io_busReq_addr, 12);
  top.io_busResp_readData = 0xe5912004;
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("load data request address", top.io_busReq_addr, 0x84);
  expectEq("load data request direction", top.io_busReq_readNotWrite, 1);
  top.io_busResp_readData = 0x12345678;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post load fetch address", top.io_busReq_addr, 16);
  top.io_busResp_readData = 0xe282f000;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("loaded register pc writeback", top.io_busReq_addr, 0x02345678);
  top.io_busResp_readData = 0xea000001;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("branch trace valid", top.io_trace_valid, 1);
  expectEq("branch trace pc", top.io_trace_pc, 0x12345678);
  expectEq("branch trace instr", top.io_trace_instr, 0xea000001);
  expectEq("branch target address", top.io_busReq_addr, 0x02345684);
  top.io_busResp_readData = 0xe3a03041;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("bx source mov trace pc", top.io_trace_pc, 0x12345684);
  expectEq("post bx source mov fetch", top.io_busReq_addr, 0x02345688);
  top.io_busResp_readData = 0xe12fff13;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("bx trace pc", top.io_trace_pc, 0x12345688);
  expectEq("bx thumb target address", top.io_busReq_addr, 0x40);
  expectEq("thumb fetch access", top.io_busReq_access, 1);
  top.io_busResp_readData = 0x000046c0;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb trace pc", top.io_trace_pc, 0x40);
  expectEq("thumb trace instr", top.io_trace_instr, 0x46c0);
  expectEq("next thumb fetch address", top.io_busReq_addr, 0x42);
  expectEq("next thumb fetch access", top.io_busReq_access, 1);
  top.io_busResp_readData = 0x0000e001;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb branch trace pc", top.io_trace_pc, 0x42);
  expectEq("thumb branch trace instr", top.io_trace_instr, 0xe001);
  expectEq("thumb branch target address", top.io_busReq_addr, 0x48);
  expectEq("thumb branch fetch access", top.io_busReq_access, 1);
  top.io_busResp_readData = 0x00002055;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb mov immediate trace pc", top.io_trace_pc, 0x48);
  expectEq("thumb mov immediate next fetch", top.io_busReq_addr, 0x4a);
  top.io_busResp_readData = 0x00002855;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb cmp immediate trace pc", top.io_trace_pc, 0x4a);
  expectEq("thumb cmp immediate next fetch", top.io_busReq_addr, 0x4c);
  top.io_busResp_readData = 0x0000d001;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb beq trace pc", top.io_trace_pc, 0x4c);
  expectEq("thumb beq taken target", top.io_busReq_addr, 0x52);
  top.io_busResp_readData = 0x00002103;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb setup r1 trace pc", top.io_trace_pc, 0x52);
  top.io_busResp_readData = 0x00000049;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb format0 trace pc", top.io_trace_pc, 0x54);
  top.io_busResp_readData = 0x00002906;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb format0 cmp trace pc", top.io_trace_pc, 0x56);
  top.io_busResp_readData = 0x0000d001;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb format0 beq target", top.io_busReq_addr, 0x5e);
  top.io_busResp_readData = 0x00002200;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb setup r2 trace pc", top.io_trace_pc, 0x5e);
  top.io_busResp_readData = 0x000043d2;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb alu mvn trace pc", top.io_trace_pc, 0x60);
  top.io_busResp_readData = 0x00004292;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb alu cmp trace pc", top.io_trace_pc, 0x62);
  top.io_busResp_readData = 0x0000d001;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb alu beq target", top.io_busReq_addr, 0x6a);
  top.io_busResp_readData = 0x00002380;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb loadstore base setup pc", top.io_trace_pc, 0x6a);
  top.io_busResp_readData = 0x00002444;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb loadstore value setup pc", top.io_trace_pc, 0x6c);
  top.io_busResp_readData = 0x0000605c;
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb store request address", top.io_busReq_addr, 0x84);
  expectEq("thumb store request direction", top.io_busReq_readNotWrite, 0);
  expectEq("thumb store request value", top.io_busReq_writeData, 0x44);
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post thumb store fetch address", top.io_busReq_addr, 0x70);
  top.io_busResp_readData = 0x0000685d;
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb load request address", top.io_busReq_addr, 0x84);
  expectEq("thumb load request direction", top.io_busReq_readNotWrite, 1);
  top.io_busResp_readData = 0x00000099;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post thumb load fetch address", top.io_busReq_addr, 0x72);
  top.io_busResp_readData = 0x00002d99;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb loaded cmp pc", top.io_trace_pc, 0x72);
  top.io_busResp_readData = 0x0000d001;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb load beq target", top.io_busReq_addr, 0x7a);
  top.io_busResp_readData = 0x00002033;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb high mov source setup pc", top.io_trace_pc, 0x7a);
  top.io_busResp_readData = 0x00004680;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb high mov trace pc", top.io_trace_pc, 0x7c);
  top.io_busResp_readData = 0x00004580;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb high cmp trace pc", top.io_trace_pc, 0x7e);
  top.io_busResp_readData = 0x0000d001;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb high cmp beq target", top.io_busReq_addr, 0x86);
  top.io_busResp_readData = 0x00002101;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb high add source setup pc", top.io_trace_pc, 0x86);
  top.io_busResp_readData = 0x00004488;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb high add trace pc", top.io_trace_pc, 0x88);
  top.io_busResp_readData = 0x00002034;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb high add compare setup pc", top.io_trace_pc, 0x8a);
  top.io_busResp_readData = 0x00004580;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb high add cmp trace pc", top.io_trace_pc, 0x8c);
  top.io_busResp_readData = 0x0000d001;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb high add beq target", top.io_busReq_addr, 0x94);
  top.io_busResp_readData = 0x00004e01;
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("thumb pc-relative load request address", top.io_busReq_addr, 0x9c);
  expectEq("thumb pc-relative load request direction", top.io_busReq_readNotWrite, 1);
  top.io_busResp_readData = 0x00000081;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("post thumb pc-relative load fetch address", top.io_busReq_addr, 0x96);
  top.io_busResp_readData = 0x00004730;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("thumb bx trace pc", top.io_trace_pc, 0x96);
  expectEq("thumb bx target address", top.io_busReq_addr, 0x80);
  expectEq("thumb bx target fetch access", top.io_busReq_access, 1);

  if (failures != 0) {
    std::cerr << failures << " CPU boundary checks failed\n";
    return 1;
  }

  std::cout << "CPU boundary checks passed\n";
  return 0;
}
