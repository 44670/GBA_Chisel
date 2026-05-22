#include "VSyncRamDualByteEnableCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSyncRamDualByteEnableCheck &top) {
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

void setAData(VSyncRamDualByteEnableCheck &top, uint32_t value) {
  top.io_a_datain_0 = value & 0xff;
  top.io_a_datain_1 = (value >> 8) & 0xff;
  top.io_a_datain_2 = (value >> 16) & 0xff;
  top.io_a_datain_3 = (value >> 24) & 0xff;
}

void setBData(VSyncRamDualByteEnableCheck &top, uint32_t value) {
  top.io_b_datain_0 = value & 0xff;
  top.io_b_datain_1 = (value >> 8) & 0xff;
  top.io_b_datain_2 = (value >> 16) & 0xff;
  top.io_b_datain_3 = (value >> 24) & 0xff;
}

void initialize(VSyncRamDualByteEnableCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_a_addr = 0;
  setAData(top, 0);
  top.io_a_we = 0;
  top.io_a_be = 0;
  top.io_b_addr = 0;
  setBData(top, 0);
  top.io_b_we = 0;
  top.io_b_be = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSyncRamDualByteEnableCheck top{&context};
  initialize(top);

  top.io_a_addr = 3;
  setAData(top, 0x11223344);
  top.io_a_be = 0xf;
  top.io_a_we = 1;
  tick(top);
  expectEq("read-during-write returns old word", top.io_a_dataout, 0x00000000);

  top.io_a_we = 0;
  tick(top);
  expectEq("full word write", top.io_a_dataout, 0x11223344);

  setAData(top, 0xaabbccdd);
  top.io_a_be = 0x5;
  top.io_a_we = 1;
  tick(top);
  top.io_a_we = 0;
  tick(top);
  expectEq("byte-enable write", top.io_a_dataout, 0x11bb33dd);

  setAData(top, 0xffffffff);
  top.io_a_be = 0x0;
  top.io_a_we = 1;
  tick(top);
  top.io_a_we = 0;
  tick(top);
  expectEq("zero byte-enable write ignored", top.io_a_dataout, 0x11bb33dd);

  top.io_b_addr = 3;
  tick(top);
  expectEq("port b sees byte-enabled result", top.io_b_dataout, 0x11bb33dd);

  top.io_b_addr = 4;
  setBData(top, 0x55667788);
  top.io_b_be = 0xa;
  top.io_b_we = 1;
  tick(top);
  top.io_b_we = 0;
  top.io_a_addr = 4;
  tick(top);
  expectEq("port a sees port b byte-enabled result", top.io_a_dataout, 0x55007700);

  top.io_a_addr = 6;
  setAData(top, 0x11223344);
  top.io_a_be = 0x3;
  top.io_a_we = 1;
  top.io_b_addr = 6;
  setBData(top, 0xaabbccdd);
  top.io_b_be = 0x6;
  top.io_b_we = 1;
  tick(top);
  top.io_a_we = 0;
  top.io_b_we = 0;
  tick(top);
  expectEq("port b bytes win same-address byte collision", top.io_a_dataout, 0x00bbcc44);

  if (failures != 0) {
    std::cerr << failures << " sync byte-enable RAM checks failed\n";
    return 1;
  }

  std::cout << "Sync byte-enable RAM checks passed\n";
  return 0;
}
