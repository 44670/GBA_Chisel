#include "VVramCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VVramCheck &top) {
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

void initialize(VVramCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 0;
  top.io_bitmapMode = 0;
  top.io_scanAddr = 0;
  top.io_scanAddr2 = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void waitDone(VVramCheck &top) {
  tick(top);
  for (int i = 0; i < 8 && !top.io_resp_done; ++i) {
    tick(top);
  }
  expectEq("done", top.io_resp_done, 1);
}

void write(VVramCheck &top, uint32_t addr, uint32_t data, uint8_t access) {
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

uint32_t read(VVramCheck &top, uint32_t addr, uint8_t access) {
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

void expectInvalidRead(VVramCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid vram read not done", top.io_resp_done, 0);
  expectEq("invalid vram read unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidWrite(VVramCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0xa5a5a5a5;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid vram write not done", top.io_resp_done, 0);
  expectEq("invalid vram write unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VVramCheck top{&context};
  initialize(top);
  expectInvalidRead(top, 0x05000000);
  expectInvalidWrite(top, 0x05000000);

  write(top, 0x06000000, 0x11223344, 2);
  expectEq("word read", read(top, 0x06000000, 2), 0x11223344);
  expectEq("half high", read(top, 0x06000002, 1), 0x1122);
  expectEq("byte lane 0 read", read(top, 0x06000000, 0), 0x44);
  expectEq("byte lane 1 read", read(top, 0x06000001, 0), 0x33);
  expectEq("byte lane 2 read", read(top, 0x06000002, 0), 0x22);
  expectEq("byte lane 3 read", read(top, 0x06000003, 0), 0x11);
  write(top, 0x06000001, 0x000000aa, 0);
  expectEq("byte write duplicates low half", read(top, 0x06000000, 2), 0x1122aaaa);
  write(top, 0x06000003, 0x00000055, 0);
  expectEq("byte write duplicates high half", read(top, 0x06000000, 2), 0x5555aaaa);
  write(top, 0x06000000, 0x00000f0e, 1);
  expectEq("halfword write low lane", read(top, 0x06000000, 2), 0x55550f0e);
  write(top, 0x06000002, 0x0000abcd, 1);
  expectEq("halfword write high lane", read(top, 0x06000000, 2), 0xabcd0f0e);

  write(top, 0x06010000, 0xaabbccdd, 2);
  expectEq("mirror high block", read(top, 0x06018000, 2), 0xaabbccdd);
  write(top, 0x06010000, 0x01020304, 0);
  expectEq("non-bitmap obj byte write ignored", read(top, 0x06010000, 2), 0xaabbccdd);
  write(top, 0x06020000, 0x01020304, 2);
  expectEq("vram 128kb wrap writes base", read(top, 0x06000000, 2), 0x01020304);

  top.io_bitmapMode = 1;
  write(top, 0x06014000, 0x11112222, 2);
  write(top, 0x06014000, 0x000000aa, 0);
  expectEq("bitmap obj byte write ignored", read(top, 0x06014000, 2), 0x11112222);
  write(top, 0x06013ffc, 0x33334444, 2);
  write(top, 0x06013fff, 0x000000bb, 0);
  expectEq("bitmap byte before obj gap duplicates", read(top, 0x06013ffc, 2), 0xbbbb4444);
  write(top, 0x06010000, 0x55667788, 2);
  write(top, 0x06018000, 0xdeadbeef, 2);
  expectEq("bitmap mirrored wide write ignored", read(top, 0x06010000, 2), 0x55667788);
  top.io_bitmapMode = 0;

  top.io_scanAddr = 0;
  top.io_scanAddr2 = 1;
  write(top, 0x06000004, 0x66778899, 2);
  tick(top);
  expectEq("scan read first word", top.io_scanReadData, 0x01020304);
  expectEq("scan read valid", top.io_scanReadValid, 1);
  expectEq("scan port 2 reads second word", top.io_scanReadData2, 0x66778899);
  expectEq("scan port 2 read valid", top.io_scanReadValid2, 1);

  if (failures != 0) {
    std::cerr << failures << " VRAM checks failed\n";
    return 1;
  }

  std::cout << "VRAM checks passed\n";
  return 0;
}
