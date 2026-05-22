#include "VSyncFifoCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSyncFifoCheck &top) {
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

void initialize(VSyncFifoCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_din = 0;
  top.io_wr = 0;
  top.io_rd = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void write(VSyncFifoCheck &top, uint32_t value) {
  top.io_din = value;
  top.io_wr = 1;
  top.io_rd = 0;
  tick(top);
  top.io_wr = 0;
  top.eval();
}

uint32_t read(VSyncFifoCheck &top) {
  top.io_wr = 0;
  top.io_rd = 1;
  tick(top);
  top.io_rd = 0;
  top.eval();
  return top.io_dout;
}

uint32_t readWrite(VSyncFifoCheck &top, uint32_t value) {
  top.io_din = value;
  top.io_wr = 1;
  top.io_rd = 1;
  tick(top);
  top.io_wr = 0;
  top.io_rd = 0;
  top.eval();
  return top.io_dout;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSyncFifoCheck top{&context};
  initialize(top);

  expectEq("empty after reset", top.io_empty, 1);
  expectEq("not full after reset", top.io_full, 0);
  expectEq("near full after reset", top.io_nearFull, 0);

  expectEq("empty simultaneous read/write keeps old output", readWrite(top, 0x01020304), 0x00000000);
  expectEq("empty simultaneous read/write queues data", top.io_empty, 0);
  expectEq("empty simultaneous read/write readback", read(top), 0x01020304);
  expectEq("empty after empty simultaneous read/write drain", top.io_empty, 1);

  write(top, 0x11111111);
  expectEq("simultaneous read/write returns old head", readWrite(top, 0x22222222), 0x11111111);
  expectEq("simultaneous read/write keeps fifo non-empty", top.io_empty, 0);
  expectEq("simultaneous read/write preserves new data", read(top), 0x22222222);
  expectEq("empty after simultaneous read/write drain", top.io_empty, 1);

  for (uint32_t i = 0; i < 4; ++i) {
    write(top, 0x1000 + i);
  }
  expectEq("near full threshold is registered", top.io_nearFull, 0);
  tick(top);
  expectEq("near full threshold", top.io_nearFull, 1);
  expectEq("not full at four entries", top.io_full, 0);

  for (uint32_t i = 4; i < 7; ++i) {
    write(top, 0x1000 + i);
  }
  expectEq("full at seven entries", top.io_full, 1);
  write(top, 0xdeadbeef);
  expectEq("still full after ignored write", top.io_full, 1);

  for (uint32_t i = 0; i < 7; ++i) {
    expectEq("fifo read order", read(top), 0x1000 + i);
  }
  expectEq("empty after reads", top.io_empty, 1);
  expectEq("not near full after reads", top.io_nearFull, 0);

  if (failures != 0) {
    std::cerr << failures << " sync fifo checks failed\n";
    return 1;
  }

  std::cout << "Sync FIFO checks passed\n";
  return 0;
}
