#include "VSyncRamDualCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSyncRamDualCheck &top) {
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

void initialize(VSyncRamDualCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_a_addr = 0;
  top.io_a_datain = 0;
  top.io_a_we = 0;
  top.io_a_re = 0;
  top.io_b_addr = 0;
  top.io_b_datain = 0;
  top.io_b_we = 0;
  top.io_b_re = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSyncRamDualCheck top{&context};
  initialize(top);

  top.io_a_addr = 2;
  top.io_a_datain = 0x1234;
  top.io_a_we = 1;
  top.io_a_re = 1;
  tick(top);
  expectEq("port a read-during-write returns old data", top.io_a_dataout, 0x0000);

  top.io_a_we = 0;
  tick(top);
  expectEq("port a reads stored data", top.io_a_dataout, 0x1234);

  top.io_a_addr = 6;
  top.io_a_re = 0;
  tick(top);
  expectEq("port a output holds when read disabled", top.io_a_dataout, 0x1234);

  top.io_b_addr = 2;
  top.io_b_re = 1;
  tick(top);
  expectEq("port b reads port a write", top.io_b_dataout, 0x1234);

  top.io_a_addr = 5;
  top.io_a_datain = 0xaaaa;
  top.io_a_we = 1;
  top.io_a_re = 0;
  top.io_b_addr = 5;
  top.io_b_datain = 0xbbbb;
  top.io_b_we = 1;
  top.io_b_re = 0;
  tick(top);
  top.io_a_we = 0;
  top.io_a_re = 1;
  tick(top);
  expectEq("port b write wins same-address collision", top.io_a_dataout, 0xbbbb);

  if (failures != 0) {
    std::cerr << failures << " sync dual ram checks failed\n";
    return 1;
  }

  std::cout << "Sync dual RAM checks passed\n";
  return 0;
}
