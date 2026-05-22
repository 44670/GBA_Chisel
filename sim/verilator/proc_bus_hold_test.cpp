#include "VProcBusHoldCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VProcBusHoldCheck &top) {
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

void driveIdle(VProcBusHoldCheck &top) {
  top.io_in_addr = 0;
  top.io_in_writeData = 0;
  top.io_in_readNotWrite = 1;
  top.io_in_enable = 0;
  top.io_in_access = 2;
  top.io_in_byteEnable = 0xf;
  top.io_in_reset = 0;
  top.io_respIn_readData = 0;
  top.io_respIn_done = 0;
  top.io_respIn_unread = 0;
  top.io_clear = 0;
}

void initialize(VProcBusHoldCheck &top) {
  top.clock = 0;
  top.reset = 1;
  driveIdle(top);
  tick(top);
  top.reset = 0;
  tick(top);
}

void driveRequest(
    VProcBusHoldCheck &top,
    uint32_t addr,
    uint32_t writeData,
    uint8_t readNotWrite,
    uint8_t access,
    uint8_t byteEnable) {
  top.io_in_addr = addr;
  top.io_in_writeData = writeData;
  top.io_in_readNotWrite = readNotWrite;
  top.io_in_enable = 1;
  top.io_in_access = access;
  top.io_in_byteEnable = byteEnable;
  top.io_in_reset = 0;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VProcBusHoldCheck top{&context};
  initialize(top);

  driveRequest(top, 0x08000124, 0xaabbccdd, 1, 2, 0xf);
  top.io_respIn_done = 1;
  top.io_respIn_readData = 0x11223344;
  top.eval();
  expectEq("zero-latency forwards enable", top.io_out_enable, 1);
  expectEq("zero-latency forwards addr", top.io_out_addr, 0x08000124);
  expectEq("zero-latency forwards done", top.io_respOut_done, 1);
  expectEq("zero-latency forwards data", top.io_respOut_readData, 0x11223344);
  tick(top);

  driveRequest(top, 0x08000400, 0x55667788, 0, 1, 0x3);
  top.io_respIn_done = 0;
  tick(top);
  driveIdle(top);
  top.eval();
  expectEq("held request keeps enable", top.io_out_enable, 1);
  expectEq("held request keeps addr", top.io_out_addr, 0x08000400);
  expectEq("held request keeps write data", top.io_out_writeData, 0x55667788);
  expectEq("held request keeps rnw", top.io_out_readNotWrite, 0);
  expectEq("held request keeps access", top.io_out_access, 1);
  expectEq("held request keeps byte enable", top.io_out_byteEnable, 0x3);

  top.io_in_addr = 0x02000000;
  top.io_in_enable = 1;
  top.io_respIn_done = 0;
  top.eval();
  expectEq("new input does not replace held addr", top.io_out_addr, 0x08000400);
  expectEq("new input does not replace held write data", top.io_out_writeData, 0x55667788);

  top.io_respIn_done = 1;
  top.io_respIn_readData = 0xfeedface;
  top.eval();
  expectEq("held response forwards done", top.io_respOut_done, 1);
  expectEq("held response forwards data", top.io_respOut_readData, 0xfeedface);
  tick(top);
  driveIdle(top);
  top.eval();
  expectEq("done releases held request", top.io_out_enable, 0);

  driveRequest(top, 0x08000800, 0, 1, 2, 0xf);
  top.io_respIn_done = 0;
  tick(top);
  driveIdle(top);
  top.io_clear = 1;
  tick(top);
  top.io_clear = 0;
  top.eval();
  expectEq("clear drops held request", top.io_out_enable, 0);

  driveRequest(top, 0x08000c00, 0, 1, 2, 0xf);
  top.io_respIn_done = 0;
  tick(top);
  driveIdle(top);
  top.io_in_reset = 1;
  tick(top);
  top.io_in_reset = 0;
  top.eval();
  expectEq("input reset drops held request", top.io_out_enable, 0);

  if (failures != 0) {
    std::cerr << failures << " ProcBusHold checks failed\n";
    return 1;
  }

  std::cout << "ProcBusHold checks passed\n";
  return 0;
}
