#include "VSyncRamCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSyncRamCheck &top) {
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

void initialize(VSyncRamCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_addr = 0;
  top.io_datain = 0;
  top.io_we = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSyncRamCheck top{&context};
  initialize(top);

  top.io_addr = 3;
  top.io_datain = 0x5a;
  top.io_we = 1;
  tick(top);
  expectEq("write-first dataout", top.io_dataout, 0x5a);

  top.io_we = 0;
  top.io_datain = 0;
  tick(top);
  expectEq("read stored byte", top.io_dataout, 0x5a);

  top.io_addr = 4;
  tick(top);
  expectEq("unwritten address reset value", top.io_dataout, 0x00);

  if (failures != 0) {
    std::cerr << failures << " sync ram checks failed\n";
    return 1;
  }

  std::cout << "Sync RAM checks passed\n";
  return 0;
}
