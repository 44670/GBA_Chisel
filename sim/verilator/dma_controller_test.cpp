#include "VDmaControllerCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VDmaControllerCheck &top) {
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

void initialize(VDmaControllerCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_cpuReq_addr = 0;
  top.io_cpuReq_writeData = 0;
  top.io_cpuReq_readNotWrite = 1;
  top.io_cpuReq_enable = 0;
  top.io_cpuReq_access = 2;
  top.io_cpuReq_byteEnable = 0xf;
  top.io_cpuReq_reset = 0;
  top.io_soundDmaReq = 0;
  top.io_busResp_readData = 0;
  top.io_busResp_done = 0;
  top.io_busResp_unread = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void writeReg(VDmaControllerCheck &top, uint32_t addr, uint32_t data,
              uint8_t byteEnable = 0xf) {
  top.io_cpuReq_addr = addr;
  top.io_cpuReq_writeData = data;
  top.io_cpuReq_readNotWrite = 0;
  top.io_cpuReq_enable = 1;
  top.io_cpuReq_access = 2;
  top.io_cpuReq_byteEnable = byteEnable;
  tick(top);
  top.io_cpuReq_enable = 0;
  top.io_cpuReq_readNotWrite = 1;
  top.io_cpuReq_writeData = 0;
  top.eval();
}

uint32_t readReg(VDmaControllerCheck &top, uint32_t addr, uint8_t access) {
  top.io_cpuReq_addr = addr;
  top.io_cpuReq_writeData = 0;
  top.io_cpuReq_readNotWrite = 1;
  top.io_cpuReq_enable = 1;
  top.io_cpuReq_access = access;
  top.io_cpuReq_byteEnable = 0xf;
  top.eval();
  return top.io_cpuResp_readData;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VDmaControllerCheck top{&context};
  initialize(top);

  writeReg(top, 0x040000b0, 0x02000000);
  writeReg(top, 0x040000b4, 0x03000000);
  writeReg(top, 0x040000b8, 0xc4000001);

  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x11223344;
  top.eval();
  expectEq("dma active after enable", top.io_active, 1);
  expectEq("first bus request is read", top.io_busReq_readNotWrite, 1);
  expectEq("read source address", top.io_busReq_addr, 0x02000000);
  expectEq("word access", top.io_busReq_access, 2);
  tick(top);

  top.io_busResp_readData = 0;
  top.eval();
  expectEq("second bus request is write", top.io_busReq_readNotWrite, 0);
  expectEq("write destination address", top.io_busReq_addr, 0x03000000);
  expectEq("write data latched", top.io_busReq_writeData, 0x11223344);
  expectEq("dma0 irq pulse on final beat", top.io_irqFlags, 0x0100);
  tick(top);

  top.io_busResp_done = 0;
  top.eval();
  expectEq("dma inactive after one word", top.io_active, 0);
  expectEq("irq pulse clears", top.io_irqFlags, 0x0000);

  (void)readReg(top, 0x040000b0, 2);
  expectEq("source register does not complete reads", top.io_cpuResp_done, 0);
  expectEq("control halfword read completes", readReg(top, 0x040000ba, 1), 0x4400);
  expectEq("control read done", top.io_cpuResp_done, 1);
  expectEq("count/control word read returns masked control", readReg(top, 0x040000b8, 2), 0x44000000);
  expectEq("count/control word read done", top.io_cpuResp_done, 1);

  top.io_cpuReq_enable = 0;
  top.io_busResp_done = 0;
  writeReg(top, 0x040000bc, 0x02000100);
  writeReg(top, 0x040000c0, 0x040000a0);
  writeReg(top, 0x040000c4, 0xb4000000);
  expectEq("sound dma waits for request", top.io_active, 0);
  top.io_soundDmaReq = 1;
  tick(top);
  top.io_soundDmaReq = 0;
  top.io_busResp_done = 1;
  for (uint32_t i = 0; i < 4; ++i) {
    top.io_busResp_readData = 0xa0000000 | i;
    top.eval();
    expectEq("sound dma read request", top.io_busReq_readNotWrite, 1);
    expectEq("sound dma read address", top.io_busReq_addr, 0x02000100 + i * 4);
    expectEq("sound dma word access", top.io_busReq_access, 2);
    tick(top);
    top.io_busResp_readData = 0;
    top.eval();
    expectEq("sound dma write request", top.io_busReq_readNotWrite, 0);
    expectEq("sound dma fixed fifo address", top.io_busReq_addr, 0x040000a0);
    expectEq("sound dma write data", top.io_busReq_writeData, 0xa0000000 | i);
    tick(top);
  }
  top.io_busResp_done = 0;
  top.eval();
  expectEq("sound dma clears enable without repeat", readReg(top, 0x040000c6, 1), 0x3400);

  if (failures != 0) {
    std::cerr << failures << " DMA controller checks failed\n";
    return 1;
  }

  std::cout << "DMA controller checks passed\n";
  return 0;
}
