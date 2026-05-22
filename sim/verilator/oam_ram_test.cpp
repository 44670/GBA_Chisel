#include "VOamRamCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VOamRamCheck &top) {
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

void initialize(VOamRamCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 0;
  top.io_scanAddr = 0;
  top.io_scanAddr2 = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void waitDone(VOamRamCheck &top) {
  tick(top);
  for (int i = 0; i < 8 && !top.io_resp_done; ++i) {
    tick(top);
  }
  expectEq("done", top.io_resp_done, 1);
}

void write(VOamRamCheck &top, uint32_t addr, uint32_t data, uint8_t access) {
  top.io_req_addr = addr;
  top.io_req_writeData = data;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable =
      access == 0 ? (1u << (addr & 3)) : (access == 1 ? (addr & 2 ? 0xc : 0x3) : 0xf);
  waitDone(top);
  top.io_req_enable = 0;
  tick(top);
}

uint32_t read(VOamRamCheck &top, uint32_t addr, uint8_t access) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = 0xf;
  waitDone(top);
  const uint32_t value = top.io_resp_readData;
  top.io_req_enable = 0;
  tick(top);
  return value;
}

void expectInvalidRead(VOamRamCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid oam read not done", top.io_resp_done, 0);
  expectEq("invalid oam read unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidWrite(VOamRamCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0xa5a5a5a5;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid oam write not done", top.io_resp_done, 0);
  expectEq("invalid oam write unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VOamRamCheck top{&context};
  initialize(top);
  expectInvalidRead(top, 0x06000000);
  expectInvalidWrite(top, 0x06000000);

  write(top, 0x07000000, 0x55667788, 2);
  expectEq("word read", read(top, 0x07000000, 2), 0x55667788);
  expectEq("byte lane 0 read", read(top, 0x07000000, 0), 0x88);
  expectEq("byte lane 1 read", read(top, 0x07000001, 0), 0x77);
  expectEq("byte lane 2 read", read(top, 0x07000002, 0), 0x66);
  expectEq("byte lane 3 read", read(top, 0x07000003, 0), 0x55);
  write(top, 0x07000000, 0x000000aa, 0);
  expectEq("byte lane 0 write ignored", read(top, 0x07000000, 2), 0x55667788);
  write(top, 0x07000001, 0x000000bb, 0);
  expectEq("byte lane 1 write ignored", read(top, 0x07000000, 2), 0x55667788);
  write(top, 0x07000002, 0x000000cc, 0);
  expectEq("byte lane 2 write ignored", read(top, 0x07000000, 2), 0x55667788);
  write(top, 0x07000003, 0x000000dd, 0);
  expectEq("byte lane 3 write ignored", read(top, 0x07000000, 2), 0x55667788);
  write(top, 0x07000000, 0x0000cdef, 1);
  expectEq("low half write", read(top, 0x07000000, 2), 0x5566cdef);
  write(top, 0x07000002, 0x00001234, 1);
  expectEq("high half write", read(top, 0x07000000, 2), 0x1234cdef);
  write(top, 0x07000400, 0x01020304, 2);
  expectEq("oam 1kb mirror writes base", read(top, 0x07000000, 2), 0x01020304);

  top.io_scanAddr = 0;
  top.io_scanAddr2 = 1;
  write(top, 0x07000004, 0x99aabbcc, 2);
  tick(top);
  expectEq("scan read first word", top.io_scanReadData, 0x01020304);
  expectEq("scan read valid", top.io_scanReadValid, 1);
  expectEq("scan port 2 reads second word", top.io_scanReadData2, 0x99aabbcc);
  expectEq("scan port 2 read valid", top.io_scanReadValid2, 1);

  if (failures != 0) {
    std::cerr << failures << " OAM RAM checks failed\n";
    return 1;
  }

  std::cout << "OAM RAM checks passed\n";
  return 0;
}
