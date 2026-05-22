#include "VMaskedRamCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VMaskedRamCheck &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
  top.clock = 0;
  top.eval();
}

void initialize(VMaskedRamCheck &top) {
  top.clock = 0;
  top.reset = 0;
  top.io_enable = 0;
  top.io_write = 0;
  top.io_addr = 0;
  top.io_writeData = 0;
  top.io_byteEnable = 0;
}

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

void write(VMaskedRamCheck &top, uint8_t addr, uint32_t data, uint8_t mask) {
  top.io_enable = 1;
  top.io_write = 1;
  top.io_addr = addr;
  top.io_writeData = data;
  top.io_byteEnable = mask;
  tick(top);
  expectEq("write done pulse", top.io_done, 1);
  top.io_enable = 0;
  top.io_write = 0;
  tick(top);
  expectEq("write done clears", top.io_done, 0);
}

uint32_t read(VMaskedRamCheck &top, uint8_t addr) {
  top.io_enable = 1;
  top.io_write = 0;
  top.io_addr = addr;
  tick(top);
  expectEq("read done pulse", top.io_done, 1);
  top.io_enable = 0;
  tick(top);
  expectEq("read done clears", top.io_done, 0);
  return top.io_readData;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VMaskedRamCheck top{&context};
  initialize(top);
  top.eval();
  expectEq("initial done clear", top.io_done, 0);

  write(top, 3, 0x11223344, 0xf);
  expectEq("word write", read(top, 3), 0x11223344);
  write(top, 3, 0xaa0000bb, 0x9);
  expectEq("byte lane write", read(top, 3), 0xaa2233bb);
  write(top, 3, 0x0000ccdd, 0x3);
  expectEq("low halfword write", read(top, 3), 0xaa22ccdd);
  write(top, 3, 0xeeff0000, 0xc);
  expectEq("high halfword write", read(top, 3), 0xeeffccdd);
  write(top, 3, 0x00000000, 0x0);
  expectEq("zero mask write ignored", read(top, 3), 0xeeffccdd);
  write(top, 4, 0x55667788, 0xf);
  expectEq("independent word", read(top, 4), 0x55667788);
  expectEq("original preserved", read(top, 3), 0xeeffccdd);

  if (failures != 0) {
    std::cerr << failures << " masked RAM checks failed\n";
    return 1;
  }

  std::cout << "Masked RAM checks passed\n";
  return 0;
}
