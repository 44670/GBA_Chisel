#include "VBiosCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VBiosCheck &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
  top.clock = 0;
  top.eval();
}

void initialize(VBiosCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_load_addr = 0;
  top.io_load_data = 0;
  top.io_load_write = 0;
  top.io_pcInBios = 1;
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

void loadWord(VBiosCheck &top, uint16_t addr, uint32_t data) {
  top.io_load_addr = addr;
  top.io_load_data = data;
  top.io_load_write = 1;
  tick(top);
  top.io_load_write = 0;
  tick(top);
}

uint32_t read(VBiosCheck &top, uint32_t addr, uint8_t access) {
  top.io_req_addr = addr;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = access;
  tick(top);
  for (int i = 0; i < 6 && !top.io_resp_done; ++i) {
    tick(top);
  }
  top.io_req_enable = 0;
  tick(top);
  return top.io_resp_readData;
}

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VBiosCheck top{&context};
  initialize(top);

  expectEq("initial BIOS reset vector", read(top, 0x00000000, 2), 0xea00000c);
  expectEq("initial BIOS second word", read(top, 0x00000004, 2), 0xea000015);

  loadWord(top, 0, 0x11223344);
  loadWord(top, 1, 0x55667788);

  expectEq("word read", read(top, 0x00000000, 2), 0x11223344);
  expectEq("word read second", read(top, 0x00000004, 2), 0x55667788);
  top.io_pcInBios = 0;
  expectEq("last BIOS word tracks most recent read", read(top, 0x00000000, 2), 0x55667788);
  top.io_pcInBios = 1;
  expectEq("byte lane 0 read", read(top, 0x00000000, 0), 0x00000044);
  expectEq("byte lane 1 read", read(top, 0x00000001, 0), 0x00000033);
  expectEq("byte lane 2 read", read(top, 0x00000002, 0), 0x00000022);
  expectEq("byte lane 3 read", read(top, 0x00000003, 0), 0x00000011);
  expectEq("half read", read(top, 0x00000000, 1), 0x00003344);
  expectEq("rotated word read", read(top, 0x00000001, 2), 0x44112233);
  top.io_req_addr = 0x00000000;
  top.io_req_writeData = 0xffffffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.eval();
  expectEq("in-range BIOS write done", top.io_resp_done, 1);
  expectEq("in-range BIOS write mapped", top.io_resp_unread, 0);
  top.io_req_enable = 0;
  top.io_req_readNotWrite = 1;
  tick(top);
  expectEq("in-range BIOS write ignored", read(top, 0x00000000, 2), 0x11223344);
  top.io_pcInBios = 0;
  expectEq("last BIOS word when PC outside BIOS", read(top, 0x00000000, 2), 0x11223344);
  expectEq("rotated last BIOS word when PC outside BIOS", read(top, 0x00000002, 1), 0x00001122);

  top.io_pcInBios = 1;
  loadWord(top, 4095, 0x99aabbcc);
  expectEq("last in-range BIOS word read", read(top, 0x00003ffc, 2), 0x99aabbcc);
  expectEq("last in-range BIOS byte read", read(top, 0x00003fff, 0), 0x00000099);

  top.io_req_addr = 0x00004000;
  top.io_req_enable = 1;
  top.io_req_readNotWrite = 1;
  top.io_req_access = 2;
  top.eval();
  expectEq("out of range unread", top.io_resp_unread, 1);
  expectEq("out of range done", top.io_resp_done, 0);
  top.io_req_readNotWrite = 0;
  top.eval();
  expectEq("out of range write unread", top.io_resp_unread, 1);
  expectEq("out of range write not done", top.io_resp_done, 0);

  if (failures != 0) {
    std::cerr << failures << " BIOS checks failed\n";
    return 1;
  }

  std::cout << "BIOS checks passed\n";
  return 0;
}
