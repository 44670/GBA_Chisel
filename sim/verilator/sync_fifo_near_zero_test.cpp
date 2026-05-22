#include "VSyncFifoNearZeroCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSyncFifoNearZeroCheck &top) {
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

void initializeResetHeld(VSyncFifoNearZeroCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_din = 0;
  top.io_wr = 0;
  top.io_rd = 0;
  tick(top);
}

void write(VSyncFifoNearZeroCheck &top, uint32_t value) {
  top.io_din = value;
  top.io_wr = 1;
  top.io_rd = 0;
  tick(top);
  top.io_wr = 0;
  top.eval();
}

uint32_t read(VSyncFifoNearZeroCheck &top) {
  top.io_wr = 0;
  top.io_rd = 1;
  tick(top);
  top.io_rd = 0;
  top.eval();
  return top.io_dout;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSyncFifoNearZeroCheck top{&context};
  initializeResetHeld(top);

  expectEq("near full held clear during reset", top.io_nearFull, 0);
  top.reset = 0;
  tick(top);
  expectEq("near full asserts after reset release", top.io_nearFull, 1);
  expectEq("empty after reset release", top.io_empty, 1);
  expectEq("not full after reset release", top.io_full, 0);

  write(top, 0x11111111);
  expectEq("near full remains asserted after write", top.io_nearFull, 1);
  expectEq("read near-zero fifo data", read(top), 0x11111111);
  expectEq("near full remains asserted after drain", top.io_nearFull, 1);
  expectEq("empty after drain", top.io_empty, 1);

  if (failures != 0) {
    std::cerr << failures << " sync fifo near-zero checks failed\n";
    return 1;
  }

  std::cout << "Sync FIFO near-zero checks passed\n";
  return 0;
}
