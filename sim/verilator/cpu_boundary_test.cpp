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
  top.io_busResp_readData = 0xe280f000;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("data processing trace valid", top.io_trace_valid, 1);
  expectEq("data processing trace pc", top.io_trace_pc, 4);
  expectEq("data processing trace instr", top.io_trace_instr, 0xe280f000);
  expectEq("data processing pc writeback", top.io_busReq_addr, 0x20);
  top.io_busResp_readData = 0xea000001;
  top.io_busResp_done = 1;
  tick(top);
  expectEq("branch trace valid", top.io_trace_valid, 1);
  expectEq("branch trace pc", top.io_trace_pc, 0x20);
  expectEq("branch trace instr", top.io_trace_instr, 0xea000001);
  expectEq("branch target address", top.io_busReq_addr, 0x2c);

  if (failures != 0) {
    std::cerr << failures << " CPU boundary checks failed\n";
    return 1;
  }

  std::cout << "CPU boundary checks passed\n";
  return 0;
}
