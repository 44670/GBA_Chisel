#include "VCacheSoftmapCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VCacheSoftmapCheck &top) {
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

void initialize(VCacheSoftmapCheck &top) {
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

void drainClear(VCacheSoftmapCheck &top) {
  for (int i = 0; i < 16; ++i) {
    tick(top);
  }
}

void request(VCacheSoftmapCheck &top, uint32_t addr) {
  top.io_readAddr = addr;
  top.io_readEnable = 1;
  tick(top);
  top.io_readEnable = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VCacheSoftmapCheck top{&context};
  initialize(top);

  top.io_gbOn = 1;
  drainClear(top);

  request(top, 0x00000123);
  expectEq("softmap miss waits before memory read pulse", top.io_memReadEna, 0);
  tick(top);
  expectEq("softmap miss asserts memory read", top.io_memReadEna, 1);
  expectEq("softmap miss requests selected dword", top.io_memReadAddr, 0x00100123);

  top.io_memReadDone = 1;
  top.io_memReadData = 0x01020304;
  top.io_memReadData2 = 0x05060708;
  tick(top);
  expectEq("softmap fill does not assert cache hit while accepting memory data", top.io_readDone, 0);
  tick(top);
  expectEq("softmap fill completes without cache read_done", top.io_readDone, 0);
  top.io_memReadDone = 0;
  top.io_memReadData = 0;
  top.io_memReadData2 = 0;
  top.eval();

  request(top, 0x00000123);
  expectEq("softmap later hit returns selected upper word", top.io_readData, 0x01020304);
  expectEq("softmap later hit returns done", top.io_readDone, 1);
  tick(top);

  request(top, 0x00000122);
  expectEq("softmap lower neighbor hits without refill", top.io_memReadEna, 0);
  expectEq("softmap lower neighbor data", top.io_readData, 0x05060708);

  if (failures != 0) {
    std::cerr << failures << " cache softmap checks failed\n";
    return 1;
  }

  std::cout << "Cache softmap checks passed\n";
  return 0;
}
