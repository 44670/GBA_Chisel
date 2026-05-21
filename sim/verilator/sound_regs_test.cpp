#include "VSoundRegsCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSoundRegsCheck &top) {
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

void initialize(VSoundRegsCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

uint32_t read(VSoundRegsCheck &top, uint32_t addr, uint8_t access) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("read done", top.io_resp_done, 1);
  const uint32_t value = top.io_resp_readData;
  top.io_req_enable = 0;
  top.eval();
  return value;
}

void write(VSoundRegsCheck &top, uint32_t addr, uint32_t data, uint8_t access, uint8_t byteEnable) {
  top.io_req_addr = addr;
  top.io_req_writeData = data;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = byteEnable;
  top.eval();
  expectEq("write done", top.io_resp_done, 1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSoundRegsCheck top{&context};
  initialize(top);

  expectEq("soundbias reset", read(top, 0x04000088, 1), 0x0200);

  write(top, 0x04000060, 0xffffffff, 2, 0xf);
  expectEq("sound1 read mask", read(top, 0x04000060, 2), 0xffc0007f);

  write(top, 0x04000064, 0x0000ffff, 1, 0x3);
  expectEq("sound1 frequency read mask", read(top, 0x04000064, 1), 0x4000);

  write(top, 0x04000080, 0xffffffff, 2, 0xf);
  expectEq("soundcnt read mask", read(top, 0x04000080, 2), 0x770fffff);

  write(top, 0x04000084, 0x000000ff, 1, 0x3);
  expectEq("soundcnt_x master enable", read(top, 0x04000084, 1), 0x0080);

  write(top, 0x04000088, 0x0000ffff, 1, 0x3);
  expectEq("soundbias read mask", read(top, 0x04000088, 1), 0xc3ff);

  write(top, 0x04000090, 0x11223344, 2, 0xf);
  expectEq("wave ram readback", read(top, 0x04000090, 2), 0x11223344);

  write(top, 0x040000a0, 0x55667788, 2, 0xf);
  expectEq("fifo a write-only read", read(top, 0x040000a0, 2), 0);

  if (failures != 0) {
    std::cerr << failures << " sound register checks failed\n";
    return 1;
  }

  std::cout << "Sound register checks passed\n";
  return 0;
}
