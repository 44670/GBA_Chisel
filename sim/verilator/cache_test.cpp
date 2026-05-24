#include "VCacheCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VCacheCheck &top) {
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

void initialize(VCacheCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_gbOn = 0;
  top.io_readEnable = 0;
  top.io_readAddr = 0;
  top.io_memReadDone = 0;
  top.io_memReadData = 0;
  top.io_memReadData2 = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void request(VCacheCheck &top, uint32_t addr) {
  top.io_readAddr = addr;
  top.io_readEnable = 1;
  tick(top);
  top.io_readEnable = 0;
  top.eval();
}

void fillMiss(VCacheCheck &top, uint32_t first, uint32_t second) {
  expectEq("miss waits before memory read pulse", top.io_memReadEna, 0);
  tick(top);
  expectEq("miss asserts memory read", top.io_memReadEna, 1);
  top.io_memReadDone = 1;
  top.io_memReadData = first;
  top.io_memReadData2 = second;
  tick(top);
  expectEq("filled miss does not assert cache hit while accepting memory data", top.io_readDone, 0);
  tick(top);
  expectEq("filled miss completes without cache read_done", top.io_readDone, 0);
  top.io_memReadDone = 0;
  top.io_memReadData = 0;
  top.io_memReadData2 = 0;
  top.eval();
}

void fillDelayedMiss(VCacheCheck &top, uint32_t first, uint32_t second, uint32_t selected) {
  const uint32_t requestedAddr = top.io_readAddr;
  expectEq("delayed miss waits before memory read pulse", top.io_memReadEna, 0);
  tick(top);
  expectEq("delayed miss asserts memory read", top.io_memReadEna, 1);
  tick(top);
  expectEq("delayed miss waits without done", top.io_readDone, 0);
  top.io_memReadDone = 1;
  top.io_memReadData = first;
  top.io_memReadData2 = second;
  tick(top);
  expectEq("delayed miss does not assert cache hit while accepting memory data", top.io_readDone, 0);
  tick(top);
  expectEq("delayed miss completes without cache read_done", top.io_readDone, 0);
  top.io_memReadDone = 0;
  top.io_memReadData = 0;
  top.io_memReadData2 = 0;
  top.eval();
  request(top, requestedAddr);
  expectEq("delayed-filled later hit returns done", top.io_readDone, 1);
  expectEq("delayed-filled later hit returns selected word", top.io_readData, selected);
  tick(top);
}

void drainClear(VCacheCheck &top) {
  for (int i = 0; i < 16; ++i) {
    tick(top);
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VCacheCheck top{&context};
  initialize(top);

  top.io_gbOn = 1;
  drainClear(top);
  request(top, 0x00000010);
  expectEq("miss memory address", top.io_memReadAddr, 0x00000010);
  fillMiss(top, 0x11223344, 0x55667788);

  request(top, 0x00000010);
  expectEq("low dword hit done", top.io_readDone, 1);
  expectEq("low dword hit data", top.io_readData, 0x11223344);
  expectEq("low dword hit suppresses memory read", top.io_memReadEna, 0);
  expectEq("full line low request", static_cast<uint32_t>(top.io_readFull), 0x11223344);
  expectEq("full line high half", static_cast<uint32_t>(top.io_readFull >> 32), 0x55667788);
  tick(top);

  request(top, 0x00000011);
  expectEq("upper dword hit done", top.io_readDone, 1);
  expectEq("upper dword hit data", top.io_readData, 0x55667788);
  tick(top);

  request(top, 0x00000031);
  expectEq("alias miss waits before memory read pulse", top.io_memReadEna, 0);
  expectEq("alias miss memory address", top.io_memReadAddr, 0x00000031);
  fillMiss(top, 0xaabbccdd, 0xeeff0011);

  request(top, 0x00000031);
  expectEq("upper-filled line hit data", top.io_readData, 0xaabbccdd);
  expectEq("upper-filled line lower pair", static_cast<uint32_t>(top.io_readFull), 0xeeff0011);
  expectEq("upper-filled line upper pair", static_cast<uint32_t>(top.io_readFull >> 32), 0xaabbccdd);
  tick(top);

  request(top, 0x00000030);
  expectEq("odd miss preserves even neighbor", top.io_readDone, 1);
  expectEq("odd miss even neighbor hit data", top.io_readData, 0xeeff0011);
  tick(top);

  top.io_gbOn = 0;
  tick(top);
  top.io_gbOn = 1;
  request(top, 0x00000031);
  expectEq("cache clear ignores request", top.io_memReadEna, 0);
  expectEq("cache clear request not done", top.io_readDone, 0);
  drainClear(top);
  request(top, 0x00000031);
  expectEq("gb off invalidates cache after request lookup", top.io_memReadEna, 0);
  fillDelayedMiss(top, 0x13572468, 0x24681357, 0x13572468);

  if (failures != 0) {
    std::cerr << failures << " cache checks failed\n";
    return 1;
  }

  std::cout << "Cache checks passed\n";
  return 0;
}
