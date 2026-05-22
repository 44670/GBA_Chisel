#include "VPaletteRamCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VPaletteRamCheck &top) {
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

void initialize(VPaletteRamCheck &top) {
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

void waitDone(VPaletteRamCheck &top) {
  tick(top);
  for (int i = 0; i < 6 && !top.io_resp_done; ++i) {
    tick(top);
  }
  expectEq("done", top.io_resp_done, 1);
}

void write(VPaletteRamCheck &top, uint32_t addr, uint32_t data, uint8_t access) {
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

uint32_t read(VPaletteRamCheck &top, uint32_t addr, uint8_t access) {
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

void expectInvalidRead(VPaletteRamCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid palette read not done", top.io_resp_done, 0);
  expectEq("invalid palette read unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidWrite(VPaletteRamCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0xa5a5a5a5;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid palette write not done", top.io_resp_done, 0);
  expectEq("invalid palette write unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VPaletteRamCheck top{&context};
  initialize(top);
  expectEq("initial backdrop", top.io_backdropColor, 0);
  expectInvalidRead(top, 0x06000000);
  expectInvalidWrite(top, 0x06000000);

  write(top, 0x05000000, 0x11223344, 2);
  expectEq("word read", read(top, 0x05000000, 2), 0x11223344);
  expectEq("byte lane 0 read", read(top, 0x05000000, 0), 0x44);
  expectEq("byte lane 1 read", read(top, 0x05000001, 0), 0x33);
  expectEq("byte lane 2 read", read(top, 0x05000002, 0), 0x22);
  expectEq("byte lane 3 read", read(top, 0x05000003, 0), 0x11);
  expectEq("word write updates backdrop", top.io_backdropColor, 0x3344);
  write(top, 0x05000000, 0x000000aa, 0);
  expectEq("byte lane 0 write duplicates low half", read(top, 0x05000000, 2), 0x1122aaaa);
  expectEq("byte lane 0 write updates backdrop", top.io_backdropColor, 0x2aaa);
  write(top, 0x05000001, 0x000000bb, 0);
  expectEq("byte lane 1 write duplicates low half", read(top, 0x05000000, 2), 0x1122bbbb);
  expectEq("byte lane 1 write updates backdrop", top.io_backdropColor, 0x3bbb);
  write(top, 0x05000002, 0x000000cc, 0);
  expectEq("byte lane 2 write duplicates high half", read(top, 0x05000000, 2), 0xccccbbbb);
  expectEq("byte lane 2 write leaves backdrop", top.io_backdropColor, 0x3bbb);
  write(top, 0x05000003, 0x000000dd, 0);
  expectEq("byte lane 3 write duplicates high half", read(top, 0x05000000, 2), 0xddddbbbb);
  expectEq("byte lane 3 write leaves backdrop", top.io_backdropColor, 0x3bbb);
  expectEq("half low", read(top, 0x05000000, 1), 0xbbbb);
  expectEq("half high", read(top, 0x05000002, 1), 0xdddd);

  write(top, 0x05000002, 0x0000a55a, 1);
  expectEq("halfword write high lane", read(top, 0x05000000, 2), 0xa55abbbb);
  expectEq("high half write leaves backdrop", top.io_backdropColor, 0x3bbb);
  write(top, 0x05000000, 0x0000fc1f, 1);
  expectEq("low half write updates backdrop", top.io_backdropColor, 0x7c1f);
  write(top, 0x05000400, 0x0f0e0d0c, 2);
  expectEq("palette 1kb mirror writes base", read(top, 0x05000000, 2), 0x0f0e0d0c);
  expectEq("palette mirror write updates backdrop", top.io_backdropColor, 0x0d0c);

  top.io_scanAddr = 0;
  top.io_scanAddr2 = 1;
  write(top, 0x05000004, 0x55667788, 2);
  tick(top);
  expectEq("scan read first word", top.io_scanReadData, 0x0f0e0d0c);
  expectEq("scan read valid", top.io_scanReadValid, 1);
  expectEq("scan port 2 reads second word", top.io_scanReadData2, 0x55667788);
  expectEq("scan port 2 read valid", top.io_scanReadValid2, 1);

  if (failures != 0) {
    std::cerr << failures << " palette RAM checks failed\n";
    return 1;
  }

  std::cout << "Palette RAM checks passed\n";
  return 0;
}
