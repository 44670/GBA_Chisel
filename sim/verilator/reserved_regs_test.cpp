#include "VMemoryMux.h"
#include "verilated.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>

namespace {

int failures = 0;

void tick(VMemoryMux &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
  top.clock = 0;
  top.eval();
}

uint8_t byteEnable(uint32_t addr, uint8_t access) {
  const uint32_t lane = addr & 3;
  switch (access) {
  case 0:
    return 1u << lane;
  case 1:
    return lane & 2 ? 0xc : 0x3;
  default:
    return 0xf;
  }
}

uint32_t rotateOpenBus(uint32_t word, uint32_t addr, uint8_t access) {
  const uint32_t lane = addr & 3;
  switch (access) {
  case 0:
    return (word >> (lane * 8)) & 0xff;
  case 1:
    switch (lane) {
    case 0:
      return word & 0xffff;
    case 1:
      return ((word & 0xff) << 24) | ((word >> 8) & 0xff);
    case 2:
      return (word >> 16) & 0xffff;
    default:
      return (((word >> 16) & 0xff) << 24) | ((word >> 24) & 0xff);
    }
  default:
    switch (lane) {
    case 0:
      return word;
    case 1:
      return ((word & 0xff) << 24) | (word >> 8);
    case 2:
      return ((word & 0xffff) << 16) | (word >> 16);
    default:
      return ((word & 0xffffff) << 8) | (word >> 24);
    }
  }
}

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

std::string label(const char *prefix, uint32_t addr, uint8_t access) {
  std::ostringstream out;
  out << prefix << " addr=0x" << std::hex << addr << " access=" << std::dec
      << static_cast<unsigned>(access);
  return out.str();
}

void initialize(VMemoryMux &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0;
  top.io_req_reset = 0;
  top.io_coreReset = 0;
  top.io_pcInBios = 1;
  top.io_busLowBits = 0;
  top.io_lastRead = 0;
  top.io_lastReadDma = 0;
  top.io_lastAccessDma = 0;
  top.io_rom_data = 0;
  top.io_rom_secondDword = 0;
  top.io_rom_done = 1;
  top.io_saveMemory_writeData = 0;
  top.io_saveMemory_done = 1;
  top.io_cartFlash1m = 0;
  top.io_cartSaveEnable = 1;
  top.io_cartMaxAddr = 0;
  top.io_memoryRemap = 0;
  top.io_dmaEepromCount = 0;
  top.io_cartGpioEnable = 0;
  top.io_tiltEnable = 0;
  top.io_analogTiltX = 0;
  top.io_analogTiltY = 0;
  top.io_gpio_done = 0;
  top.io_gpio_din = 0;
  top.io_biosLoad_addr = 0;
  top.io_biosLoad_data = 0;
  top.io_biosLoad_write = 0;
  top.io_irqLineFlags = 0;
  top.io_keypad = 0;
  top.io_timerNewCycles = 0;
  top.io_timerNewCyclesValid = 0;
  top.io_vramScanAddr = 0;
  top.io_vramObjScanAddr = 0;
  top.io_paletteScanAddr = 0;
  top.io_paletteObjScanAddr = 0;
  top.io_oamScanAddr = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void clearRequest(VMemoryMux &top) {
  top.io_req_enable = 0;
  tick(top);
}

void driveAccess(VMemoryMux &top, uint32_t addr, uint8_t access, bool read) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0x5aa55aa5;
  top.io_req_readNotWrite = read ? 1 : 0;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = byteEnable(addr, access);
  top.io_req_reset = 0;
  top.eval();
}

void expectReservedRead(VMemoryMux &top, uint32_t addr, uint8_t access) {
  constexpr uint32_t kLastRead = 0xa1b2c3d4;
  top.io_lastRead = kLastRead;
  top.io_lastAccessDma = 0;
  driveAccess(top, addr, access, true);
  expectEq(label("reserved read done", addr, access), top.io_resp_done, 1);
  expectEq(label("reserved read unread", addr, access), top.io_resp_unread, 1);
  expectEq(label("reserved read open bus", addr, access), top.io_resp_readData,
           rotateOpenBus(kLastRead, addr, access));
  expectEq(label("reserved read no ROM", addr, access), top.io_rom_enable, 0);
  expectEq(label("reserved read no save", addr, access), top.io_saveMemory_enable, 0);
  clearRequest(top);
}

void expectReservedWrite(VMemoryMux &top, uint32_t addr, uint8_t access) {
  constexpr uint32_t kLastRead = 0x55667788;
  top.io_lastRead = kLastRead;
  top.io_lastAccessDma = 0;
  driveAccess(top, addr, access, false);
  expectEq(label("reserved write done", addr, access), top.io_resp_done, 1);
  expectEq(label("reserved write unread", addr, access), top.io_resp_unread, 1);
  expectEq(label("reserved write open bus", addr, access), top.io_resp_readData,
           rotateOpenBus(kLastRead, addr, access));
  expectEq(label("reserved write no ROM", addr, access), top.io_rom_enable, 0);
  expectEq(label("reserved write no save", addr, access), top.io_saveMemory_enable, 0);
  clearRequest(top);
}

void expectMappedRead(VMemoryMux &top, uint32_t addr, uint8_t access) {
  driveAccess(top, addr, access, true);
  expectEq(label("mapped read done", addr, access), top.io_resp_done, 1);
  expectEq(label("mapped read not reserved unread", addr, access), top.io_resp_unread, 0);
  clearRequest(top);
}

} // namespace

int main(int argc, char **argv) {
  Verilated::commandArgs(argc, argv);
  VMemoryMux top;
  initialize(top);

  const std::array<uint32_t, 13> reservedWords = {
      0x058, 0x05c, 0x08c, 0x0a8, 0x0ac, 0x0e0, 0x0e4,
      0x0e8, 0x0ec, 0x0f0, 0x0f4, 0x0f8, 0x0fc};
  for (uint32_t wordOffset : reservedWords) {
    const uint32_t base = 0x04000000u + wordOffset;
    for (uint32_t lane = 0; lane < 4; ++lane) {
      expectReservedRead(top, base + lane, 0);
    }
    expectReservedRead(top, base, 1);
    expectReservedRead(top, base + 2, 1);
    expectReservedRead(top, base, 2);
  }

  expectReservedWrite(top, 0x04000058, 2);
  expectReservedWrite(top, 0x0400008d, 0);
  expectReservedWrite(top, 0x040000aa, 1);
  expectReservedWrite(top, 0x040000f0, 2);

  top.io_lastRead = 0x01020304;
  top.io_lastReadDma = 0x11223344;
  top.io_lastAccessDma = 1;
  driveAccess(top, 0x0400005e, 1, true);
  expectEq("reserved read uses DMA open-bus source when active", top.io_resp_readData,
           rotateOpenBus(0x11223344, 0x0400005e, 1));
  clearRequest(top);

  expectMappedRead(top, 0x04000060, 2);
  expectMappedRead(top, 0x04000088, 1);

  if (failures != 0) {
    std::cerr << failures << " reserved register checks failed\n";
    return 1;
  }

  std::cout << "Reserved register checks passed\n";
  return 0;
}
