#include "VMemoryMux.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

constexpr uint32_t kRomData = 0x44332211;

int failures = 0;

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

void evalRead(VMemoryMux &top, uint32_t addr, uint32_t access) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 0;
  top.io_rom_data = kRomData;
  top.io_rom_secondDword = 0x88776655;
  top.io_rom_done = 1;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VMemoryMux top{&context};

  evalRead(top, 0x08000000, 2);
  expectEq("word read data", top.io_resp_readData, kRomData);
  expectEq("word rom enable", top.io_rom_enable, 1);
  expectEq("word rom addr", top.io_rom_addr, 0);
  expectEq("word done", top.io_resp_done, 1);
  expectEq("word unread", top.io_resp_unread, 0);

  evalRead(top, 0x08000001, 0);
  expectEq("byte lane 1 replicated", top.io_resp_readData, 0x22222222);
  expectEq("byte lane 1 rom addr", top.io_rom_addr, 1);

  evalRead(top, 0x08000002, 1);
  expectEq("half lane 1 replicated", top.io_resp_readData, 0x44334433);
  expectEq("half lane 1 rom addr", top.io_rom_addr, 2);

  evalRead(top, 0x0D000004, 2);
  expectEq("waitstate 2 rom enable", top.io_rom_enable, 1);
  expectEq("waitstate 2 rom addr", top.io_rom_addr, 0x01000004);

  evalRead(top, 0x02000000, 2);
  expectEq("ewram rom disabled", top.io_rom_enable, 0);
  expectEq("ewram done", top.io_resp_done, 0);
  expectEq("ewram unread", top.io_resp_unread, 1);
  expectEq("ewram read data", top.io_resp_readData, 0);

  top.io_req_enable = 0;
  top.eval();
  expectEq("disabled unread", top.io_resp_unread, 0);

  if (failures != 0) {
    std::cerr << failures << " MemoryMux checks failed\n";
    return 1;
  }

  std::cout << "MemoryMux ROM read checks passed\n";
  return 0;
}
