#include "VMemoryMux.h"
#include "verilated.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>

namespace {

constexpr uint32_t kRomData = 0x44332211;

int failures = 0;

void tick(VMemoryMux &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
  top.clock = 0;
  top.eval();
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
  top.io_rom_data = kRomData;
  top.io_rom_secondDword = 0x88776655;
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

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

uint8_t byteEnable(uint32_t addr, uint8_t access);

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
  top.io_saveMemory_done = 1;
  top.eval();
}

void evalWrite(VMemoryMux &top, uint32_t addr, uint32_t data, uint32_t access) {
  top.io_req_addr = addr;
  top.io_req_writeData = data;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = byteEnable(addr, access);
  top.io_req_reset = 0;
  top.io_rom_done = 1;
  top.io_saveMemory_done = 1;
  top.eval();
}

void waitIdle(VMemoryMux &top) {
  top.io_req_enable = 0;
  for (int i = 0; i < 6 && top.io_resp_done; ++i) {
    tick(top);
  }
}

void waitDone(VMemoryMux &top) {
  tick(top);
  for (int i = 0; i < 8 && !top.io_resp_done; ++i) {
    tick(top);
  }
}

void loadBiosWord(VMemoryMux &top, uint16_t addr, uint32_t data) {
  waitIdle(top);
  top.io_biosLoad_addr = addr;
  top.io_biosLoad_data = data;
  top.io_biosLoad_write = 1;
  tick(top);
  top.io_biosLoad_write = 0;
  tick(top);
}

void writeRam(VMemoryMux &top, uint32_t addr, uint32_t data, uint8_t access) {
  waitIdle(top);
  top.io_req_addr = addr;
  top.io_req_writeData = data;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = byteEnable(addr, access);
  waitDone(top);
  top.io_req_enable = 0;
  tick(top);
}

uint32_t readRam(VMemoryMux &top, uint32_t addr, uint8_t access) {
  waitIdle(top);
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = access;
  waitDone(top);
  top.io_req_enable = 0;
  tick(top);
  return top.io_resp_readData;
}

uint32_t readImmediate(VMemoryMux &top, uint32_t addr, uint8_t access) {
  waitIdle(top);
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = byteEnable(addr, access);
  top.eval();
  const uint32_t data = top.io_resp_readData;
  tick(top);
  top.io_req_enable = 0;
  tick(top);
  return data;
}

void advanceTimer(VMemoryMux &top, uint8_t cycles) {
  top.io_req_enable = 0;
  top.io_timerNewCycles = cycles;
  top.io_timerNewCyclesValid = 1;
  top.eval();
  tick(top);
  top.io_timerNewCyclesValid = 0;
  top.io_timerNewCycles = 0;
  top.eval();
}

void advancePsgSourceCycle(VMemoryMux &top) {
  advanceTimer(top, 1);
  tick(top);
}

void advancePsgSourceCycles(VMemoryMux &top, int cycles) {
  for (int i = 0; i < cycles; ++i) {
    advancePsgSourceCycle(top);
  }
}

void settleAudioMixer(VMemoryMux &top) {
  for (int i = 0; i < 10; ++i) {
    tick(top);
  }
}

void triggerSquareCh1ForMixer(VMemoryMux &top, uint32_t soundCnt) {
  writeRam(top, 0x04000084, 0x00000080, 1);
  writeRam(top, 0x04000080, soundCnt, 2);
  writeRam(top, 0x04000060, 0xc0000000, 2);
  writeRam(top, 0x04000064, 0x0000c7ff, 1);
  writeRam(top, 0x04000064, 0x0000c7ff, 1);
  tick(top);
  settleAudioMixer(top);
}

void expectAudioEventually(VMemoryMux &top, const std::string &name, uint32_t expectedLeft, uint32_t expectedRight) {
  for (int i = 0; i < 16; ++i) {
    top.eval();
    if (top.io_audioLeft == expectedLeft && top.io_audioRight == expectedRight) {
      return;
    }
    tick(top);
  }
  expectEq(name + " left", top.io_audioLeft, expectedLeft);
  expectEq(name + " right", top.io_audioRight, expectedRight);
}

void advanceContinuousTimerCycle(VMemoryMux &top, uint8_t cycles) {
  top.io_req_enable = 0;
  top.io_timerNewCycles = cycles;
  top.io_timerNewCyclesValid = 1;
  tick(top);
}

void clearContinuousTimer(VMemoryMux &top) {
  top.io_timerNewCyclesValid = 0;
  top.io_timerNewCycles = 0;
  top.eval();
}

void expectFlashErase(VMemoryMux &top, uint32_t firstExpected, uint32_t countExpected) {
  uint32_t firstAddr = 0;
  uint32_t lastAddr = 0;
  uint32_t writes = 0;
  bool done = false;

  for (uint32_t i = 0; i < countExpected + 8 && !done; ++i) {
    top.clock = 0;
    top.eval();
    if (top.io_saveMemory_enable) {
      if (writes == 0) {
        firstAddr = top.io_saveMemory_addr;
      }
      lastAddr = top.io_saveMemory_addr;
      ++writes;
      expectEq("flash erase write direction", top.io_saveMemory_readNotWrite, 0);
      expectEq("flash erase write data", top.io_saveMemory_readData, 0xff);
      expectEq("flash erase save flag", top.io_saveFlash, 1);
    }
    if (top.io_resp_done) {
      done = true;
      break;
    }
    top.clock = 1;
    top.eval();
  }

  expectEq("flash erase completed", done ? 1 : 0, 1);
  expectEq("flash erase first addr", firstAddr, firstExpected);
  expectEq("flash erase last addr", lastAddr, firstExpected + countExpected - 1);
  expectEq("flash erase write count", writes, countExpected);
}

void writeEepromBit(VMemoryMux &top, std::array<uint8_t, 8192> &eeprom, uint8_t bit) {
  waitIdle(top);
  top.io_req_addr = 0x0d000000;
  top.io_req_writeData = bit & 1;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.io_saveMemory_done = 1;
  top.eval();
  if (top.io_saveMemory_enable && !top.io_saveMemory_readNotWrite) {
    eeprom[top.io_saveMemory_addr % eeprom.size()] =
        static_cast<uint8_t>(top.io_saveMemory_readData);
  }
  tick(top);
  top.io_req_enable = 0;
  tick(top);
}

uint8_t readEepromBit(VMemoryMux &top, std::array<uint8_t, 8192> &eeprom) {
  waitIdle(top);
  top.io_req_addr = 0x0d000000;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.io_saveMemory_writeData = eeprom[top.io_saveMemory_addr % eeprom.size()];
  top.io_saveMemory_done = 1;
  top.eval();
  top.io_saveMemory_writeData = eeprom[top.io_saveMemory_addr % eeprom.size()];
  top.eval();
  const uint8_t bit = static_cast<uint8_t>(top.io_resp_readData & 1);
  tick(top);
  top.io_req_enable = 0;
  tick(top);
  return bit;
}

uint32_t readEepromRaw(VMemoryMux &top, std::array<uint8_t, 8192> &eeprom, uint32_t addr) {
  waitIdle(top);
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.io_saveMemory_writeData = eeprom[top.io_saveMemory_addr % eeprom.size()];
  top.io_saveMemory_done = 1;
  top.eval();
  top.io_saveMemory_writeData = eeprom[top.io_saveMemory_addr % eeprom.size()];
  top.eval();
  const uint32_t data = top.io_resp_readData;
  tick(top);
  top.io_req_enable = 0;
  tick(top);
  return data;
}

uint8_t readEepromBitDelayed(VMemoryMux &top, std::array<uint8_t, 8192> &eeprom, int waitCycles) {
  waitIdle(top);
  top.io_req_addr = 0x0d000000;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.io_saveMemory_done = 0;
  top.eval();
  expectEq("eeprom delayed read save enable", top.io_saveMemory_enable, 1);
  expectEq("eeprom delayed read direction", top.io_saveMemory_readNotWrite, 1);
  expectEq("eeprom delayed read not done early", top.io_resp_done, 0);
  const uint32_t heldAddr = top.io_saveMemory_addr;
  for (int i = 0; i < waitCycles; ++i) {
    tick(top);
    expectEq("eeprom delayed read keeps save enable", top.io_saveMemory_enable, 1);
    expectEq("eeprom delayed read keeps address", top.io_saveMemory_addr, heldAddr);
    expectEq("eeprom delayed read stays pending", top.io_resp_done, 0);
  }
  top.io_saveMemory_writeData = eeprom[heldAddr % eeprom.size()];
  top.io_saveMemory_done = 1;
  top.eval();
  const uint8_t bit = static_cast<uint8_t>(top.io_resp_readData & 1);
  expectEq("eeprom delayed read completes on save done", top.io_resp_done, 1);
  tick(top);
  top.io_req_enable = 0;
  top.io_saveMemory_done = 1;
  tick(top);
  return bit;
}

void writeEepromCommandBits(VMemoryMux &top, std::array<uint8_t, 8192> &eeprom, uint8_t op, uint16_t addr, int addrBits) {
  writeEepromBit(top, eeprom, 1);
  writeEepromBit(top, eeprom, op);
  for (int bit = addrBits - 1; bit >= 0; --bit) {
    writeEepromBit(top, eeprom, static_cast<uint8_t>((addr >> bit) & 1));
  }
  writeEepromBit(top, eeprom, 0);
}

void writeEepromCommand(VMemoryMux &top, std::array<uint8_t, 8192> &eeprom, uint8_t op, uint8_t addr) {
  writeEepromCommandBits(top, eeprom, op, addr, 6);
}

uint8_t byteEnable(uint32_t addr, uint8_t access) {
  const uint8_t lane = addr & 0x3;
  if (access == 0) {
    return 1u << lane;
  }
  if (access == 1) {
    return lane & 0x2 ? 0xc : 0x3;
  }
  return 0xf;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VMemoryMux top{&context};
  initialize(top);

  evalRead(top, 0x08000000, 2);
  expectEq("word read data", top.io_resp_readData, kRomData);
  expectEq("word rom enable", top.io_rom_enable, 1);
  expectEq("word rom addr", top.io_rom_addr, 0);
  expectEq("word done", top.io_resp_done, 1);
  expectEq("word unread", top.io_resp_unread, 0);

  evalRead(top, 0x08000000, 0);
  expectEq("byte lane 0 zero extended", top.io_resp_readData, 0x00000011);
  expectEq("byte lane 0 rom addr", top.io_rom_addr, 0);
  evalRead(top, 0x08000001, 0);
  expectEq("byte lane 1 zero extended", top.io_resp_readData, 0x00000022);
  expectEq("byte lane 1 rom addr", top.io_rom_addr, 0);
  evalRead(top, 0x08000002, 0);
  expectEq("byte lane 2 zero extended", top.io_resp_readData, 0x00000033);
  expectEq("byte lane 2 rom addr", top.io_rom_addr, 0);
  evalRead(top, 0x08000003, 0);
  expectEq("byte lane 3 zero extended", top.io_resp_readData, 0x00000044);
  expectEq("byte lane 3 rom addr", top.io_rom_addr, 0);

  evalRead(top, 0x08000000, 1);
  expectEq("half lane 0 zero extended", top.io_resp_readData, 0x00002211);
  expectEq("half lane 0 rom addr", top.io_rom_addr, 0);
  evalRead(top, 0x08000002, 1);
  expectEq("half lane 1 zero extended", top.io_resp_readData, 0x00004433);
  expectEq("half lane 1 rom addr", top.io_rom_addr, 0);
  evalRead(top, 0x08000001, 1);
  expectEq("odd halfword rom rotates like reference", top.io_resp_readData, 0x11000022);
  expectEq("odd halfword rom addr", top.io_rom_addr, 0);
  evalRead(top, 0x08000001, 2);
  expectEq("unaligned word rom rotate 1", top.io_resp_readData, 0x11443322);
  evalRead(top, 0x08000002, 2);
  expectEq("unaligned word rom rotate 2", top.io_resp_readData, 0x22114433);
  evalRead(top, 0x08000003, 2);
  expectEq("unaligned word rom rotate 3", top.io_resp_readData, 0x33221144);
  top.io_lastRead = top.io_resp_readData;
  tick(top);
  top.io_req_enable = 0;
  tick(top);
  evalRead(top, 0x01000000, 2);
  expectEq("unread after cpu last-read input", top.io_resp_readData, 0x33221144);
  expectEq("unread after unaligned rom flag", top.io_resp_unread, 1);

  top.io_lastRead = 0x88776655;
  evalRead(top, 0x01000001, 0);
  expectEq("unread byte rotates cpu last-read input", top.io_resp_readData, 0x66);
  evalRead(top, 0x01000001, 1);
  expectEq("unread halfword rotates cpu last-read input", top.io_resp_readData, 0x55000066);
  top.io_lastReadDma = 0xaabbccdd;
  top.io_lastAccessDma = 1;
  evalRead(top, 0x01000002, 2);
  expectEq("unread word prefers dma last-read input", top.io_resp_readData, 0xccddaabb);
  top.io_lastAccessDma = 0;

  top.io_req_reset = 1;
  tick(top);
  top.io_req_reset = 0;
  evalRead(top, 0x0C000004, 2);
  expectEq("waitstate 2 rom enable", top.io_rom_enable, 1);
  expectEq("waitstate 2 rom addr", top.io_rom_addr, 0x00000004);

  top.io_req_reset = 1;
  tick(top);
  top.io_req_reset = 0;
  evalRead(top, 0x08000000, 2);
  top.io_rom_data = 0x11223344;
  top.io_rom_secondDword = 0x55667788;
  top.eval();
  expectEq("rom line fill lower word data", top.io_resp_readData, 0x11223344);
  expectEq("rom line fill issues rom request", top.io_rom_enable, 1);
  tick(top);
  evalRead(top, 0x08000004, 2);
  expectEq("rom line buffer upper word data", top.io_resp_readData, 0x55667788);
  expectEq("rom line buffer upper word suppresses rom", top.io_rom_enable, 0);
  expectEq("rom line buffer upper word done", top.io_resp_done, 1);
  evalRead(top, 0x08000006, 1);
  expectEq("rom line buffer upper halfword data", top.io_resp_readData, 0x00005566);
  expectEq("rom line buffer upper halfword suppresses rom", top.io_rom_enable, 0);
  evalRead(top, 0x08000005, 1);
  expectEq("rom odd halfword bypasses line buffer", top.io_rom_enable, 1);

  top.io_req_reset = 1;
  tick(top);
  top.io_req_reset = 0;
  evalRead(top, 0x08000004, 2);
  expectEq("rom line buffer reset invalidates hit", top.io_rom_enable, 1);
  top.io_rom_data = 0xa1b2c3d4;
  top.io_rom_secondDword = 0x01020304;
  top.eval();
  tick(top);
  evalRead(top, 0x08000000, 2);
  expectEq("rom line buffer lower word after upper fill", top.io_resp_readData, 0x01020304);
  expectEq("rom line buffer lower word suppresses rom", top.io_rom_enable, 0);

  evalRead(top, 0x0D000000, 0);
  expectEq("eeprom idle read data", top.io_resp_readData, 1);
  expectEq("eeprom idle read done", top.io_resp_done, 1);
  expectEq("eeprom disables rom", top.io_rom_enable, 0);
  top.io_req_addr = 0x0d000000;
  top.io_req_writeData = 1;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.io_dmaEepromCount = 0;
  top.eval();
  expectEq("eeprom count zero write completes", top.io_resp_done, 1);
  expectEq("eeprom count zero write skips save bus", top.io_saveMemory_enable, 0);
  top.io_req_enable = 0;
  tick(top);
  evalRead(top, 0x0d000000, 0);
  expectEq("eeprom count zero write leaves idle read data", top.io_resp_readData, 1);

  top.io_cartMaxAddr = 4;
  evalRead(top, 0x08000010, 2);
  expectEq("after pak disables rom", top.io_rom_enable, 0);
  expectEq("after pak word data", top.io_resp_readData, 0x00090008);
  expectEq("after pak read done", top.io_resp_done, 1);
  evalRead(top, 0x08000012, 1);
  expectEq("after pak halfword lane", top.io_resp_readData, 0x00000009);
  evalRead(top, 0x08000011, 1);
  expectEq("after pak odd halfword rotates like reference", top.io_resp_readData, 0x08000000);
  evalRead(top, 0x08000011, 2);
  expectEq("after pak unaligned word rotate 1", top.io_resp_readData, 0x08000900);
  evalRead(top, 0x08000012, 2);
  expectEq("after pak unaligned word rotate 2", top.io_resp_readData, 0x00080009);
  evalRead(top, 0x08000013, 2);
  expectEq("after pak unaligned word rotate 3", top.io_resp_readData, 0x09000800);
  evalRead(top, 0x08000010, 0);
  expectEq("after pak byte lane 0", top.io_resp_readData, 0x00000008);
  evalRead(top, 0x08000011, 0);
  expectEq("after pak byte lane 1", top.io_resp_readData, 0x00000000);
  evalRead(top, 0x08000012, 0);
  expectEq("after pak byte lane 2", top.io_resp_readData, 0x00000009);
  evalRead(top, 0x08000013, 0);
  expectEq("after pak byte lane 3", top.io_resp_readData, 0x00000000);
  top.io_memoryRemap = 1;
  evalRead(top, 0x08f00010, 2);
  expectEq("memory remap bypasses after-pak", top.io_resp_done, 1);
  expectEq("memory remap enables rom", top.io_rom_enable, 1);
  expectEq("memory remap folds rom address to 1 MiB window", top.io_rom_addr, 0x00000010);
  expectEq("memory remap read data", top.io_resp_readData, kRomData);
  top.io_memoryRemap = 0;
  top.io_cartMaxAddr = 0;
  top.io_req_enable = 0;
  tick(top);

  expectEq("idle debug state", top.io_debugState, 0);
  evalRead(top, 0x01000000, 2);
  expectEq("unread debug state", top.io_debugState, 13);
  evalRead(top, 0x08000020, 2);
  expectEq("rom debug state", top.io_debugState, 11);

  top.io_cartGpioEnable = 1;
  top.io_gpio_done = 0;
  evalRead(top, 0x080000c6, 1);
  expectEq("gpio read enables gpio", top.io_gpio_readEna, 1);
  expectEq("gpio read address", top.io_gpio_addr, 1);
  expectEq("gpio read disables rom", top.io_rom_enable, 0);
  expectEq("gpio read waits for done", top.io_resp_done, 0);
  top.io_gpio_din = 0xa;
  top.io_gpio_done = 1;
  top.eval();
  expectEq("gpio read data", top.io_resp_readData, 0xa);
  expectEq("gpio read done", top.io_resp_done, 1);
  top.io_req_addr = 0x080000c4;
  top.io_req_writeData = 0x0000000b;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.io_gpio_done = 0;
  top.eval();
  expectEq("gpio data write enable", top.io_gpio_writeEna, 1);
  expectEq("gpio data write address", top.io_gpio_addr, 0);
  expectEq("gpio data write data", top.io_gpio_dout, 0xb);
  expectEq("gpio data write completes", top.io_resp_done, 1);
  top.io_req_addr = 0x080000c8;
  top.io_req_writeData = 0x00000005;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.io_gpio_done = 0;
  top.eval();
  expectEq("gpio write enable", top.io_gpio_writeEna, 1);
  expectEq("gpio write address", top.io_gpio_addr, 2);
  expectEq("gpio write data", top.io_gpio_dout, 5);
  expectEq("gpio write completes", top.io_resp_done, 1);
  top.io_cartGpioEnable = 0;

  loadBiosWord(top, 0, 0xaabbccdd);
  loadBiosWord(top, 1, 0x11223344);
  expectEq("bios word read", readRam(top, 0x00000000, 2), 0xaabbccdd);
  expectEq("bios second word read", readRam(top, 0x00000004, 2), 0x11223344);
  expectEq("bios byte read", readRam(top, 0x00000001, 0), 0x000000cc);
  top.io_pcInBios = 0;
  expectEq("bios read outside BIOS PC", readRam(top, 0x00000000, 2), 0xaabbccdd);
  top.io_pcInBios = 1;
  expectEq("bios rom disabled", top.io_rom_enable, 0);

  writeRam(top, 0x02000000, 0x11223344, 2);
  expectEq("ewram word read", readRam(top, 0x02000000, 2), 0x11223344);
  expectEq("ewram byte read", readRam(top, 0x02000002, 0), 0x00000022);
  writeRam(top, 0x03000000, 0x55667788, 2);
  expectEq("iwram word read", readRam(top, 0x03000000, 2), 0x55667788);
  expectEq("iwram mirror read", readRam(top, 0x03008000, 2), 0x55667788);
  writeRam(top, 0x03007ef4, 0x00000258, 2);
  top.io_lastRead = 0x00000258;
  writeRam(top, 0x03007eec, 0, 2);
  expectEq("iwram reset source word", readRam(top, 0x03007eec, 2), 0);
  for (uint32_t addr = 0x03000000; addr < 0x03007e00; addr += 4) {
    writeRam(top, addr, 0, 2);
  }
  expectEq("iwram stack word survives BIOS clear through mux", readRam(top, 0x03007ef4, 2), 0x00000258);

  writeRam(top, 0x04000000, 0x00000c02, 1);
  expectEq("mode2 BG2/BG3 enable readback", readRam(top, 0x04000000, 1), 0x0c02);
  waitIdle(top);
  top.io_req_addr = 0x06000000;
  top.io_req_writeData = 0x12345678;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  tick(top);
  expectEq("mode2 low vram write blocked while visible", top.io_resp_done, 0);
  expectEq("mode2 low vram write wait emits cycle", top.io_vramCycle, 1);
  tick(top);
  expectEq("mode2 low vram write remains blocked", top.io_resp_done, 0);
  expectEq("mode2 low vram write wait keeps emitting cycles", top.io_vramCycle, 1);
  top.io_timerNewCycles = 250;
  top.io_timerNewCyclesValid = 1;
  for (int i = 0; i < 4; ++i) {
    tick(top);
  }
  top.io_timerNewCycles = 0;
  top.io_timerNewCyclesValid = 0;
  top.eval();
  expectEq("mode2 low vram write completes after visible block", top.io_resp_done, 1);
  expectEq("mode2 low vram write clears wait cycle when released", top.io_vramCycle, 0);
  top.io_req_enable = 0;
  tick(top);
  waitIdle(top);
  top.io_req_addr = 0x06010000;
  top.io_req_writeData = 0x90abcdef;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  waitDone(top);
  expectEq("mode2 high vram write bypasses block", top.io_resp_done, 1);
  top.io_req_enable = 0;
  tick(top);
  writeRam(top, 0x04000000, 0x00000000, 1);

  evalRead(top, 0x01000000, 2);
  expectEq("unmapped open bus read", top.io_resp_readData, 0x00000258);
  expectEq("unmapped done", top.io_resp_done, 1);
  expectEq("unmapped unread", top.io_resp_unread, 1);
  evalWrite(top, 0x01000000, 0x12345678, 2);
  expectEq("unmapped write completes", top.io_resp_done, 1);
  expectEq("unmapped write is not unread", top.io_resp_unread, 0);

  evalRead(top, 0x04000208, 2);
  expectEq("io rom disabled", top.io_rom_enable, 0);
  expectEq("io done", top.io_resp_done, 1);
  expectEq("io unread", top.io_resp_unread, 0);
  expectEq("io ime reset", top.io_resp_readData, 0);

  evalRead(top, 0x04000058, 2);
  expectEq("reserved display gap completes as unread", top.io_resp_done, 1);
  expectEq("reserved display gap unread", top.io_resp_unread, 1);
  evalRead(top, 0x0400005c, 2);
  expectEq("reserved display gap second word completes as unread", top.io_resp_done, 1);
  expectEq("reserved display gap second word unread", top.io_resp_unread, 1);
  evalRead(top, 0x0400004e, 1);
  expectEq("display mosaic upper gap completes as unread", top.io_resp_done, 1);
  expectEq("display mosaic upper gap unread", top.io_resp_unread, 1);
  top.io_lastRead = 0x00000258;
  expectEq("display gap open bus halfword rotates cpu last-read", readImmediate(top, 0x0400004e, 1), 0x00000000);
  expectEq("display gap open bus remains input-driven", readImmediate(top, 0x0400004e, 1), 0x00000000);
  evalRead(top, 0x04000056, 1);
  expectEq("display bldy upper gap completes as unread", top.io_resp_done, 1);
  expectEq("display bldy upper gap unread", top.io_resp_unread, 1);
  waitIdle(top);
  evalWrite(top, 0x04000010, 0x00000123, 1);
  expectEq("display write-only scroll completes as unread", top.io_resp_done, 1);
  expectEq("display write-only scroll unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  tick(top);
  evalRead(top, 0x0400008c, 2);
  expectEq("reserved sound gap completes as unread", top.io_resp_done, 1);
  expectEq("reserved sound gap unread", top.io_resp_unread, 1);
  evalRead(top, 0x040000a8, 2);
  expectEq("reserved sound fifo tail gap completes as unread", top.io_resp_done, 1);
  expectEq("reserved sound fifo tail gap unread", top.io_resp_unread, 1);
  evalRead(top, 0x040000ac, 2);
  expectEq("reserved sound fifo tail upper gap completes as unread", top.io_resp_done, 1);
  expectEq("reserved sound fifo tail upper gap unread", top.io_resp_unread, 1);
  waitIdle(top);
  evalWrite(top, 0x040000a0, 0x11223344, 2);
  expectEq("sound fifo write completes as unread", top.io_resp_done, 1);
  expectEq("sound fifo write unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  tick(top);
  evalRead(top, 0x040000e0, 2);
  expectEq("reserved dma gap completes as unread", top.io_resp_done, 1);
  expectEq("reserved dma gap unread", top.io_resp_unread, 1);
  evalRead(top, 0x040000fc, 2);
  expectEq("reserved dma gap final word completes as unread", top.io_resp_done, 1);
  expectEq("reserved dma gap final word unread", top.io_resp_unread, 1);

  top.io_tiltEnable = 1;
  top.io_analogTiltX = 16;
  top.io_analogTiltY = static_cast<uint8_t>(-32);
  evalRead(top, 0x0e008200, 0);
  expectEq("tilt x low byte", top.io_resp_readData, 0xb0);
  expectEq("tilt read bypasses save memory", top.io_saveMemory_enable, 0);
  expectEq("tilt read not sram save", top.io_saveSram, 0);
  evalRead(top, 0x0e008300, 0);
  expectEq("tilt x high nibble done", top.io_resp_readData, 0x83);
  evalRead(top, 0x0e008400, 0);
  expectEq("tilt y low byte", top.io_resp_readData, 0x80);
  evalRead(top, 0x0e008500, 0);
  expectEq("tilt y high nibble", top.io_resp_readData, 0x03);
  top.io_saveMemory_writeData = 0x0000005a;
  evalRead(top, 0x0e001234, 0);
  expectEq("tilt mode other save read returns zero", top.io_resp_readData, 0x00);
  expectEq("tilt mode other save read bypasses save memory", top.io_saveMemory_enable, 0);
  expectEq("tilt mode other save read done", top.io_resp_done, 1);
  top.io_tiltEnable = 0;

  top.io_saveMemory_writeData = 0x0000005a;
  evalRead(top, 0x0e001234, 0);
  expectEq("sram read enable", top.io_saveMemory_enable, 1);
  expectEq("sram read addr", top.io_saveMemory_addr, 0x1234);
  expectEq("sram read direction", top.io_saveMemory_readNotWrite, 1);
  expectEq("sram read byte", top.io_resp_readData, 0x5a);
  expectEq("sram read done", top.io_resp_done, 1);
  expectEq("sram read flag", top.io_saveSram, 1);
  evalRead(top, 0x0e001234, 1);
  expectEq("sram halfword read enable", top.io_saveMemory_enable, 1);
  expectEq("sram halfword read addr", top.io_saveMemory_addr, 0x1234);
  expectEq("sram halfword read direction", top.io_saveMemory_readNotWrite, 1);
  expectEq("sram halfword read repeats byte", top.io_resp_readData, 0x5a5a);
  evalRead(top, 0x0e001234, 2);
  expectEq("sram word read enable", top.io_saveMemory_enable, 1);
  expectEq("sram word read addr", top.io_saveMemory_addr, 0x1234);
  expectEq("sram word read direction", top.io_saveMemory_readNotWrite, 1);
  expectEq("sram word read repeats byte", top.io_resp_readData, 0x5a5a5a5a);
  top.io_busLowBits = 1;
  evalRead(top, 0x0e001234, 0);
  expectEq("sram read address ORs bus low bits", top.io_saveMemory_addr, 0x1235);
  top.io_busLowBits = 2;
  evalRead(top, 0x0e001234, 0);
  expectEq("sram read address ORs high bus low bit", top.io_saveMemory_addr, 0x1236);
  top.io_busLowBits = 3;
  evalRead(top, 0x0e001234, 0);
  expectEq("sram read address ORs both bus low bits", top.io_saveMemory_addr, 0x1237);
  top.io_busLowBits = 0;
  top.io_req_addr = 0x0e001236;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x4;
  top.io_saveMemory_done = 0;
  top.eval();
  expectEq("sram delayed read enable", top.io_saveMemory_enable, 1);
  expectEq("sram delayed read addr", top.io_saveMemory_addr, 0x1236);
  expectEq("sram delayed read direction", top.io_saveMemory_readNotWrite, 1);
  expectEq("sram delayed read flag", top.io_saveSram, 1);
  expectEq("sram delayed read waits for save done", top.io_resp_done, 0);
  for (int i = 0; i < 2; ++i) {
    tick(top);
    expectEq("sram delayed read keeps enable", top.io_saveMemory_enable, 1);
    expectEq("sram delayed read keeps addr", top.io_saveMemory_addr, 0x1236);
    expectEq("sram delayed read stays pending", top.io_resp_done, 0);
  }
  top.io_saveMemory_writeData = 0x0000006b;
  top.io_saveMemory_done = 1;
  top.eval();
  expectEq("sram delayed read completes", top.io_resp_done, 1);
  expectEq("sram delayed read data", top.io_resp_readData, 0x6b);
  top.io_req_addr = 0x0e001235;
  top.io_req_writeData = 0x000000a5;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x2;
  top.io_saveMemory_done = 0;
  top.eval();
  expectEq("sram write enable", top.io_saveMemory_enable, 1);
  expectEq("sram write addr", top.io_saveMemory_addr, 0x1235);
  expectEq("sram write direction", top.io_saveMemory_readNotWrite, 0);
  expectEq("sram write data", top.io_saveMemory_readData, 0xa5);
  expectEq("sram write waits for save done", top.io_resp_done, 0);
  for (int i = 0; i < 2; ++i) {
    tick(top);
    expectEq("sram write keeps enable", top.io_saveMemory_enable, 1);
    expectEq("sram write keeps addr", top.io_saveMemory_addr, 0x1235);
    expectEq("sram write stays pending", top.io_resp_done, 0);
  }
  top.io_saveMemory_done = 1;
  top.eval();
  expectEq("sram write done", top.io_resp_done, 1);
  expectEq("sram write flag", top.io_saveSram, 1);

  VMemoryMux saveDisabledTop{&context};
  initialize(saveDisabledTop);
  saveDisabledTop.io_cartSaveEnable = 0;
  saveDisabledTop.io_saveMemory_writeData = 0x0000005a;
  evalRead(saveDisabledTop, 0x0e001234, 0);
  expectEq("disabled save read bypasses save memory", saveDisabledTop.io_saveMemory_enable, 0);
  expectEq("disabled save read completes", saveDisabledTop.io_resp_done, 1);
  expectEq("disabled save read unread", saveDisabledTop.io_resp_unread, 1);
  expectEq("disabled save read returns open bus", saveDisabledTop.io_resp_readData, 0);
  evalRead(saveDisabledTop, 0x0f001234, 2);
  expectEq("disabled save mirror read bypasses save memory", saveDisabledTop.io_saveMemory_enable, 0);
  expectEq("disabled save mirror read unread", saveDisabledTop.io_resp_unread, 1);
  evalWrite(saveDisabledTop, 0x0e001234, 0x000000a7, 0);
  expectEq("disabled save still allows reference-style write enable", saveDisabledTop.io_saveMemory_enable, 1);
  expectEq("disabled save write address", saveDisabledTop.io_saveMemory_addr, 0x1234);
  expectEq("disabled save write direction", saveDisabledTop.io_saveMemory_readNotWrite, 0);

  VMemoryMux sramLowBitsWriteTop{&context};
  initialize(sramLowBitsWriteTop);
  sramLowBitsWriteTop.io_busLowBits = 3;
  evalWrite(sramLowBitsWriteTop, 0x0e001230, 0x000000c6, 0);
  expectEq("sram write address ORs bus low bits", sramLowBitsWriteTop.io_saveMemory_addr, 0x1233);
  expectEq("sram write data with bus low bits", sramLowBitsWriteTop.io_saveMemory_readData, 0xc6);
  sramLowBitsWriteTop.io_busLowBits = 0;

  VMemoryMux flashTop{&context};
  initialize(flashTop);
  writeRam(flashTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flashTop, 0x0e005555, 0x00000090, 0);
  evalRead(flashTop, 0x0e000000, 0);
  expectEq("flash autoselect manufacturer id", flashTop.io_resp_readData, 0x32);
  evalRead(flashTop, 0x0e000001, 0);
  expectEq("flash autoselect device id", flashTop.io_resp_readData, 0x1b);
  flashTop.io_busLowBits = 1;
  evalRead(flashTop, 0x0e000000, 0);
  expectEq("flash autoselect address ORs bus low bits", flashTop.io_resp_readData, 0x1b);
  flashTop.io_busLowBits = 0;
  evalRead(flashTop, 0x0e000002, 0);
  expectEq("flash autoselect unknown id offset", flashTop.io_resp_readData, 0);
  evalRead(flashTop, 0x0e000000, 1);
  expectEq("flash autoselect halfword repeats manufacturer id", flashTop.io_resp_readData, 0x3232);
  evalRead(flashTop, 0x0e000001, 2);
  expectEq("flash autoselect word repeats device id", flashTop.io_resp_readData, 0x1b1b1b1b);
  writeRam(flashTop, 0x0e000000, 0x000000f0, 0);
  flashTop.io_saveMemory_writeData = 0x0000005c;
  evalRead(flashTop, 0x0e000000, 0);
  expectEq("flash reset returns to array read", flashTop.io_saveMemory_enable, 1);
  expectEq("flash array read after reset", flashTop.io_resp_readData, 0x5c);
  flashTop.io_req_addr = 0x0e000004;
  flashTop.io_req_writeData = 0;
  flashTop.io_req_readNotWrite = 1;
  flashTop.io_req_enable = 1;
  flashTop.io_req_access = 0;
  flashTop.io_req_byteEnable = 0x1;
  flashTop.io_saveMemory_done = 0;
  flashTop.eval();
  expectEq("flash delayed array read enable", flashTop.io_saveMemory_enable, 1);
  expectEq("flash delayed array read addr", flashTop.io_saveMemory_addr, 0x0004);
  expectEq("flash delayed array read direction", flashTop.io_saveMemory_readNotWrite, 1);
  expectEq("flash delayed array read not sram flag", flashTop.io_saveSram, 0);
  expectEq("flash delayed array read waits for save done", flashTop.io_resp_done, 0);
  for (int i = 0; i < 2; ++i) {
    tick(flashTop);
    expectEq("flash delayed array read keeps enable", flashTop.io_saveMemory_enable, 1);
    expectEq("flash delayed array read keeps addr", flashTop.io_saveMemory_addr, 0x0004);
    expectEq("flash delayed array read stays pending", flashTop.io_resp_done, 0);
  }
  flashTop.io_saveMemory_writeData = 0x0000004d;
  flashTop.io_saveMemory_done = 1;
  flashTop.eval();
  expectEq("flash delayed array read completes", flashTop.io_resp_done, 1);
  expectEq("flash delayed array read data", flashTop.io_resp_readData, 0x4d);

  VMemoryMux flash1mAutoselectTop{&context};
  initialize(flash1mAutoselectTop);
  flash1mAutoselectTop.io_cartFlash1m = 1;
  writeRam(flash1mAutoselectTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flash1mAutoselectTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flash1mAutoselectTop, 0x0e005555, 0x00000090, 0);
  evalRead(flash1mAutoselectTop, 0x0e000000, 0);
  expectEq("flash 1m autoselect manufacturer id", flash1mAutoselectTop.io_resp_readData, 0x62);
  evalRead(flash1mAutoselectTop, 0x0e000001, 0);
  expectEq("flash 1m autoselect device id", flash1mAutoselectTop.io_resp_readData, 0x13);
  evalRead(flash1mAutoselectTop, 0x0e000000, 1);
  expectEq("flash 1m autoselect halfword repeats manufacturer id", flash1mAutoselectTop.io_resp_readData, 0x6262);
  evalRead(flash1mAutoselectTop, 0x0e000001, 2);
  expectEq("flash 1m autoselect word repeats device id", flash1mAutoselectTop.io_resp_readData, 0x13131313);

  VMemoryMux flashProgramTop{&context};
  initialize(flashProgramTop);
  writeRam(flashProgramTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashProgramTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flashProgramTop, 0x0e005555, 0x000000a0, 0);
  flashProgramTop.io_req_addr = 0x0e001234;
  flashProgramTop.io_req_writeData = 0x00000077;
  flashProgramTop.io_req_readNotWrite = 0;
  flashProgramTop.io_req_enable = 1;
  flashProgramTop.io_req_access = 0;
  flashProgramTop.io_req_byteEnable = 0x1;
  flashProgramTop.io_saveMemory_done = 0;
  flashProgramTop.eval();
  expectEq("flash program enable", flashProgramTop.io_saveMemory_enable, 1);
  expectEq("flash program addr", flashProgramTop.io_saveMemory_addr, 0x1234);
  expectEq("flash program direction", flashProgramTop.io_saveMemory_readNotWrite, 0);
  expectEq("flash program data", flashProgramTop.io_saveMemory_readData, 0x77);
  expectEq("flash program flag", flashProgramTop.io_saveFlash, 1);
  expectEq("flash program not sram flag", flashProgramTop.io_saveSram, 0);
  expectEq("flash program waits for save done", flashProgramTop.io_resp_done, 0);
  for (int i = 0; i < 2; ++i) {
    tick(flashProgramTop);
    expectEq("flash program keeps enable", flashProgramTop.io_saveMemory_enable, 1);
    expectEq("flash program keeps addr", flashProgramTop.io_saveMemory_addr, 0x1234);
    expectEq("flash program stays pending", flashProgramTop.io_resp_done, 0);
  }
  flashProgramTop.io_saveMemory_done = 1;
  flashProgramTop.eval();
  expectEq("flash program done", flashProgramTop.io_resp_done, 1);
  tick(flashProgramTop);
  flashProgramTop.io_req_enable = 0;
  tick(flashProgramTop);
  flashProgramTop.io_saveMemory_writeData = 0x00000077;
  evalRead(flashProgramTop, 0x0e001234, 0);
  expectEq("flash program returns to array read", flashProgramTop.io_saveMemory_enable, 1);
  expectEq("flash program array read data", flashProgramTop.io_resp_readData, 0x77);

  VMemoryMux flashBankTop{&context};
  initialize(flashBankTop);
  flashBankTop.io_cartFlash1m = 1;
  writeRam(flashBankTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashBankTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flashBankTop, 0x0e005555, 0x000000b0, 0);
  writeRam(flashBankTop, 0x0e000000, 0x00000001, 0);
  writeRam(flashBankTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashBankTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flashBankTop, 0x0e005555, 0x000000a0, 0);
  flashBankTop.io_req_addr = 0x0e000004;
  flashBankTop.io_req_writeData = 0x00000088;
  flashBankTop.io_req_readNotWrite = 0;
  flashBankTop.io_req_enable = 1;
  flashBankTop.io_req_access = 0;
  flashBankTop.io_req_byteEnable = 0x1;
  flashBankTop.io_saveMemory_done = 1;
  flashBankTop.eval();
  expectEq("flash banked program addr", flashBankTop.io_saveMemory_addr, 0x10004);
  expectEq("flash banked program data", flashBankTop.io_saveMemory_readData, 0x88);

  VMemoryMux flashLowBitsProgramTop{&context};
  initialize(flashLowBitsProgramTop);
  writeRam(flashLowBitsProgramTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashLowBitsProgramTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flashLowBitsProgramTop, 0x0e005555, 0x000000a0, 0);
  flashLowBitsProgramTop.io_busLowBits = 3;
  evalWrite(flashLowBitsProgramTop, 0x0e001230, 0x00000091, 0);
  expectEq("flash program address ORs bus low bits", flashLowBitsProgramTop.io_saveMemory_addr, 0x1233);
  expectEq("flash program data with bus low bits", flashLowBitsProgramTop.io_saveMemory_readData, 0x91);

  VMemoryMux flash512BankIgnoredTop{&context};
  initialize(flash512BankIgnoredTop);
  writeRam(flash512BankIgnoredTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flash512BankIgnoredTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flash512BankIgnoredTop, 0x0e005555, 0x000000b0, 0);
  writeRam(flash512BankIgnoredTop, 0x0e000000, 0x00000001, 0);
  writeRam(flash512BankIgnoredTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flash512BankIgnoredTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flash512BankIgnoredTop, 0x0e005555, 0x000000a0, 0);
  flash512BankIgnoredTop.io_req_addr = 0x0e000004;
  flash512BankIgnoredTop.io_req_writeData = 0x00000099;
  flash512BankIgnoredTop.io_req_readNotWrite = 0;
  flash512BankIgnoredTop.io_req_enable = 1;
  flash512BankIgnoredTop.io_req_access = 0;
  flash512BankIgnoredTop.io_req_byteEnable = 0x1;
  flash512BankIgnoredTop.io_saveMemory_done = 1;
  flash512BankIgnoredTop.eval();
  expectEq("flash 512k ignores bank select addr", flash512BankIgnoredTop.io_saveMemory_addr, 0x0004);
  expectEq("flash 512k program data after ignored bank select", flash512BankIgnoredTop.io_saveMemory_readData, 0x99);

  VMemoryMux flashSectorEraseTop{&context};
  initialize(flashSectorEraseTop);
  writeRam(flashSectorEraseTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashSectorEraseTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flashSectorEraseTop, 0x0e005555, 0x00000080, 0);
  writeRam(flashSectorEraseTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashSectorEraseTop, 0x0e002aaa, 0x00000055, 0);
  flashSectorEraseTop.io_req_addr = 0x0e003000;
  flashSectorEraseTop.io_req_writeData = 0x00000030;
  flashSectorEraseTop.io_req_readNotWrite = 0;
  flashSectorEraseTop.io_req_enable = 1;
  flashSectorEraseTop.io_req_access = 0;
  flashSectorEraseTop.io_req_byteEnable = 0x1;
  flashSectorEraseTop.io_saveMemory_done = 0;
  tick(flashSectorEraseTop);
  expectEq("flash sector erase delayed enable", flashSectorEraseTop.io_saveMemory_enable, 1);
  expectEq("flash sector erase delayed addr", flashSectorEraseTop.io_saveMemory_addr, 0x3000);
  expectEq("flash sector erase delayed direction", flashSectorEraseTop.io_saveMemory_readNotWrite, 0);
  expectEq("flash sector erase delayed data", flashSectorEraseTop.io_saveMemory_readData, 0xff);
  expectEq("flash sector erase waits for save done", flashSectorEraseTop.io_resp_done, 0);
  for (int i = 0; i < 2; ++i) {
    tick(flashSectorEraseTop);
    expectEq("flash sector erase keeps enable", flashSectorEraseTop.io_saveMemory_enable, 1);
    expectEq("flash sector erase keeps addr", flashSectorEraseTop.io_saveMemory_addr, 0x3000);
    expectEq("flash sector erase stays pending", flashSectorEraseTop.io_resp_done, 0);
  }
  flashSectorEraseTop.io_saveMemory_done = 1;
  expectFlashErase(flashSectorEraseTop, 0x3000, 4096);
  waitIdle(flashSectorEraseTop);
  evalRead(flashSectorEraseTop, 0x0e003000, 0);
  expectEq("flash sector erase complete read returns ff", flashSectorEraseTop.io_resp_readData, 0xff);
  tick(flashSectorEraseTop);
  flashSectorEraseTop.io_req_enable = 0;
  tick(flashSectorEraseTop);
  flashSectorEraseTop.io_saveMemory_writeData = 0x00000042;
  evalRead(flashSectorEraseTop, 0x0e003000, 0);
  expectEq("flash sector erase read resumes array", flashSectorEraseTop.io_saveMemory_enable, 1);
  expectEq("flash sector erase array data", flashSectorEraseTop.io_resp_readData, 0x42);

  VMemoryMux flashBankEraseTop{&context};
  initialize(flashBankEraseTop);
  flashBankEraseTop.io_cartFlash1m = 1;
  writeRam(flashBankEraseTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashBankEraseTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flashBankEraseTop, 0x0e005555, 0x000000b0, 0);
  writeRam(flashBankEraseTop, 0x0e000000, 0x00000001, 0);
  writeRam(flashBankEraseTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashBankEraseTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flashBankEraseTop, 0x0e005555, 0x00000080, 0);
  writeRam(flashBankEraseTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashBankEraseTop, 0x0e002aaa, 0x00000055, 0);
  flashBankEraseTop.io_req_addr = 0x0e004000;
  flashBankEraseTop.io_req_writeData = 0x00000030;
  flashBankEraseTop.io_req_readNotWrite = 0;
  flashBankEraseTop.io_req_enable = 1;
  flashBankEraseTop.io_req_access = 0;
  flashBankEraseTop.io_req_byteEnable = 0x1;
  flashBankEraseTop.io_saveMemory_done = 1;
  expectFlashErase(flashBankEraseTop, 0x14000, 4096);

  VMemoryMux flashChipEraseTop{&context};
  initialize(flashChipEraseTop);
  writeRam(flashChipEraseTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashChipEraseTop, 0x0e002aaa, 0x00000055, 0);
  writeRam(flashChipEraseTop, 0x0e005555, 0x00000080, 0);
  writeRam(flashChipEraseTop, 0x0e005555, 0x000000aa, 0);
  writeRam(flashChipEraseTop, 0x0e002aaa, 0x00000055, 0);
  flashChipEraseTop.io_req_addr = 0x0e005555;
  flashChipEraseTop.io_req_writeData = 0x00000010;
  flashChipEraseTop.io_req_readNotWrite = 0;
  flashChipEraseTop.io_req_enable = 1;
  flashChipEraseTop.io_req_access = 0;
  flashChipEraseTop.io_req_byteEnable = 0x1;
  flashChipEraseTop.io_saveMemory_done = 1;
  expectFlashErase(flashChipEraseTop, 0x00000, 131072);
  waitIdle(flashChipEraseTop);
  evalRead(flashChipEraseTop, 0x0e000000, 2);
  expectEq("flash chip erase complete word read returns ff", flashChipEraseTop.io_resp_readData, 0xffffffff);

  VMemoryMux eepromSerialTop{&context};
  std::array<uint8_t, 8192> eepromBacking{};
  initialize(eepromSerialTop);
  eepromSerialTop.io_dmaEepromCount = 1;
  const uint8_t eepromAddr = 3;
  const std::array<uint8_t, 8> eepromPayload{{0xa5, 0x5a, 0xc3, 0x3c, 0x00, 0xff, 0x81, 0x18}};
  writeEepromCommand(eepromSerialTop, eepromBacking, 0, eepromAddr);
  for (uint8_t value : eepromPayload) {
    for (int bit = 7; bit >= 0; --bit) {
      writeEepromBit(eepromSerialTop, eepromBacking, static_cast<uint8_t>((value >> bit) & 1));
    }
  }
  for (size_t i = 0; i < eepromPayload.size(); ++i) {
    expectEq("eeprom serial write byte", eepromBacking[eepromAddr * 8 + i], eepromPayload[i]);
  }
  writeEepromCommand(eepromSerialTop, eepromBacking, 1, eepromAddr);
  for (int i = 0; i < 4; ++i) {
    expectEq("eeprom read dummy bit", readEepromBit(eepromSerialTop, eepromBacking), 0);
  }
  for (uint8_t expected : eepromPayload) {
    uint8_t actual = 0;
    for (int bit = 7; bit >= 0; --bit) {
      actual = static_cast<uint8_t>((actual << 1) | readEepromBit(eepromSerialTop, eepromBacking));
    }
    expectEq("eeprom serial read byte", actual, expected);
  }

  VMemoryMux eepromHighLaneTop{&context};
  std::array<uint8_t, 8192> eepromHighLaneBacking{};
  initialize(eepromHighLaneTop);
  eepromHighLaneTop.io_dmaEepromCount = 1;
  eepromHighLaneBacking[eepromAddr * 8] = 0x80;
  writeEepromCommand(eepromHighLaneTop, eepromHighLaneBacking, 1, eepromAddr);
  for (int i = 0; i < 4; ++i) {
    expectEq("eeprom high-lane read dummy bit", readEepromBit(eepromHighLaneTop, eepromHighLaneBacking), 0);
  }
  expectEq(
      "eeprom read data bit at addr bit1 returns bit16",
      readEepromRaw(eepromHighLaneTop, eepromHighLaneBacking, 0x0d000002),
      0x00010000);

  writeEepromCommand(eepromSerialTop, eepromBacking, 1, eepromAddr);
  for (int i = 0; i < 4; ++i) {
    expectEq("eeprom delayed read dummy bit", readEepromBit(eepromSerialTop, eepromBacking), 0);
  }
  uint8_t delayedActual = 0;
  for (int bit = 7; bit >= 0; --bit) {
    delayedActual = static_cast<uint8_t>((delayedActual << 1) | readEepromBitDelayed(eepromSerialTop, eepromBacking, 2));
  }
  expectEq("eeprom delayed save read byte", delayedActual, eepromPayload[0]);

  VMemoryMux eepromZeroCountTop{&context};
  std::array<uint8_t, 8192> eepromZeroCountBacking{};
  initialize(eepromZeroCountTop);
  writeEepromCommand(eepromZeroCountTop, eepromZeroCountBacking, 0, 1);
  for (int i = 0; i < 64; ++i) {
    writeEepromBit(eepromZeroCountTop, eepromZeroCountBacking, 1);
  }
  for (uint8_t value : eepromZeroCountBacking) {
    expectEq("eeprom count zero full write skips save memory", value, 0);
  }

  VMemoryMux eepromLongTop{&context};
  std::array<uint8_t, 8192> eepromLongBacking{};
  initialize(eepromLongTop);
  eepromLongTop.io_dmaEepromCount = 0x51;
  const uint16_t eepromLongAddr = 0x155;
  const std::array<uint8_t, 8> eepromLongPayload{{0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf0}};
  writeEepromCommandBits(eepromLongTop, eepromLongBacking, 0, eepromLongAddr, 14);
  for (uint8_t value : eepromLongPayload) {
    for (int bit = 7; bit >= 0; --bit) {
      writeEepromBit(eepromLongTop, eepromLongBacking, static_cast<uint8_t>((value >> bit) & 1));
    }
  }
  for (size_t i = 0; i < eepromLongPayload.size(); ++i) {
    expectEq("eeprom long serial write byte", eepromLongBacking[eepromLongAddr * 8 + i], eepromLongPayload[i]);
  }
  writeEepromCommandBits(eepromLongTop, eepromLongBacking, 1, eepromLongAddr, 14);
  for (int i = 0; i < 4; ++i) {
    expectEq("eeprom long read dummy bit", readEepromBit(eepromLongTop, eepromLongBacking), 0);
  }
  for (uint8_t expected : eepromLongPayload) {
    uint8_t actual = 0;
    for (int bit = 7; bit >= 0; --bit) {
      actual = static_cast<uint8_t>((actual << 1) | readEepromBit(eepromLongTop, eepromLongBacking));
    }
    expectEq("eeprom long serial read byte", actual, expected);
  }

  VMemoryMux eepromCount11Top{&context};
  std::array<uint8_t, 8192> eepromCount11Backing{};
  initialize(eepromCount11Top);
  eepromCount11Top.io_dmaEepromCount = 0x11;
  const uint16_t eepromCount11Addr = 0x2aa;
  const std::array<uint8_t, 8> eepromCount11Payload{{0x0f, 0xf0, 0x33, 0xcc, 0x55, 0xaa, 0x87, 0x78}};
  writeEepromCommandBits(eepromCount11Top, eepromCount11Backing, 0, eepromCount11Addr, 14);
  for (uint8_t value : eepromCount11Payload) {
    for (int bit = 7; bit >= 0; --bit) {
      writeEepromBit(eepromCount11Top, eepromCount11Backing, static_cast<uint8_t>((value >> bit) & 1));
    }
  }
  for (size_t i = 0; i < eepromCount11Payload.size(); ++i) {
    expectEq("eeprom dma count 0x11 long write byte", eepromCount11Backing[eepromCount11Addr * 8 + i], eepromCount11Payload[i]);
  }
  writeEepromCommandBits(eepromCount11Top, eepromCount11Backing, 1, eepromCount11Addr, 14);
  for (int i = 0; i < 4; ++i) {
    expectEq("eeprom dma count 0x11 read dummy bit", readEepromBit(eepromCount11Top, eepromCount11Backing), 0);
  }
  for (uint8_t expected : eepromCount11Payload) {
    uint8_t actual = 0;
    for (int bit = 7; bit >= 0; --bit) {
      actual = static_cast<uint8_t>((actual << 1) | readEepromBit(eepromCount11Top, eepromCount11Backing));
    }
    expectEq("eeprom dma count 0x11 long read byte", actual, expected);
  }

  initialize(top);
  expectEq("soundbias through memory mux", readRam(top, 0x04000088, 1), 0x0200);
  writeRam(top, 0x04000090, 0x11223344, 2);
  expectEq("wave ram through memory mux", readRam(top, 0x04000090, 2), 0x11223344);
  writeRam(top, 0x040000a0, 0x01020304, 2);
  expectEq("fifo a count through sound dma", top.io_soundFifoCount & 0xf, 1);
  writeRam(top, 0x040000a4, 0x05060708, 2);
  expectEq("fifo b count through sound dma", (top.io_soundFifoCount >> 4) & 0xf, 1);
  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  top.eval();
  expectEq("core reset clears direct sound fifo a count", top.io_soundFifoCount & 0xf, 0);
  expectEq("core reset clears direct sound fifo b count", (top.io_soundFifoCount >> 4) & 0xf, 0);
  writeRam(top, 0x040000a0, 0x01020304, 2);
  expectEq("fifo a count after core reset refill", top.io_soundFifoCount & 0xf, 1);
  writeRam(top, 0x04000080, 0x08000000, 2);
  expectEq("fifo a reset through sound control", top.io_soundFifoCount & 0xf, 0);
  writeRam(top, 0x04000084, 0x00000080, 1);
  writeRam(top, 0x04000080, 0x00021177, 2);
  writeRam(top, 0x04000060, 0xc0000000, 2);
  writeRam(top, 0x04000064, 0x0000c7ff, 1);
  writeRam(top, 0x04000064, 0x0000c7ff, 1);
  tick(top);
  expectEq("soundcnt_x ch1 status through memory mux", readRam(top, 0x04000084, 1), 0x0081);
  expectEq("square channel mixer output is registered", top.io_audioLeft, 0);
  settleAudioMixer(top);
  expectEq("square channel left audio through mixer", top.io_audioLeft, 0xfac0);
  expectEq("square channel right audio through mixer", top.io_audioRight, 0xfac0);
  advancePsgSourceCycles(top, 28);
  expectEq("square channel still low before divided PSG steps", top.io_audioLeft, 0xfac0);
  advancePsgSourceCycles(top, 88);
  settleAudioMixer(top);
  expectEq("square channel high after divided PSG steps", top.io_audioLeft, 0x0540);
  top.io_coreReset = 1;
  top.eval();
  settleAudioMixer(top);
  expectEq("core reset drains and mutes left mixer", top.io_audioLeft, 0);
  expectEq("core reset drains and mutes right mixer", top.io_audioRight, 0);
  expectEq("core reset clears routed channel status", readRam(top, 0x04000084, 1), 0x0080);
  top.io_coreReset = 0;
  tick(top);
  expectEq("core reset leaves channel off after release", readRam(top, 0x04000084, 1), 0x0080);
  writeRam(top, 0x04000084, 0x00000000, 1);
  expectEq("master disable mutes left mixer", top.io_audioLeft, 0);
  expectEq("master disable mutes right mixer", top.io_audioRight, 0);
  writeRam(top, 0x04000080, 0x00022277, 2);
  writeRam(top, 0x04000084, 0x00000080, 1);
  writeRam(top, 0x04000068, 0x0000c000, 1);
  writeRam(top, 0x0400006c, 0x0000c7ff, 1);
  tick(top);
  expectEq("soundcnt_x ch2 routed status through memory mux", readRam(top, 0x04000084, 1), 0x0082);
  settleAudioMixer(top);
  expectEq("square channel 2 left audio through mixer", top.io_audioLeft, 0xfac0);
  expectEq("square channel 2 right audio through mixer", top.io_audioRight, 0xfac0);
  writeRam(top, 0x04000080, 0x00028877, 2);
  writeRam(top, 0x04000078, 0x0000c000, 1);
  writeRam(top, 0x0400007c, 0x00008000, 1);
  tick(top);
  expectEq("soundcnt_x noise routed status through memory mux", readRam(top, 0x04000084, 1), 0x0088);
  settleAudioMixer(top);
  expectEq("noise channel left audio through mixer", top.io_audioLeft, 0xfac0);
  expectEq("noise channel right audio through mixer", top.io_audioRight, 0xfac0);
  writeRam(top, 0x04000080, 0x00024477, 2);
  writeRam(top, 0x04000090, 0x000000ff, 2);
  writeRam(top, 0x04000070, 0x200000c0, 2);
  writeRam(top, 0x04000074, 0x0000c7ff, 1);
  settleAudioMixer(top);
  expectEq("soundcnt_x wave routed status through memory mux", readRam(top, 0x04000084, 1), 0x0084);
  settleAudioMixer(top);
  expectEq("wave channel left audio through mixer", top.io_audioLeft, 0x0620);
  expectEq("wave channel right audio through mixer", top.io_audioRight, 0x0620);
  writeRam(top, 0x04000070, 0x00000040, 0);
  settleAudioMixer(top);
  expectEq("wave output disable clears routed status", readRam(top, 0x04000084, 1), 0x0080);
  settleAudioMixer(top);
  expectEq("wave output disable mutes left mixer", top.io_audioLeft, 0);
  expectEq("wave output disable mutes right mixer", top.io_audioRight, 0);
  writeRam(top, 0x04000070, 0x000000c0, 0);
  settleAudioMixer(top);
  expectEq("wave output re-enable restores routed status", readRam(top, 0x04000084, 1), 0x0084);
  settleAudioMixer(top);
  expectEq("wave output re-enable restores left mixer", top.io_audioLeft, 0x0620);
  expectEq("wave output re-enable restores right mixer", top.io_audioRight, 0x0620);

  initialize(top);
  writeRam(top, 0x04000084, 0x00000080, 1);
  writeRam(top, 0x04000080, 0x00021177, 2);
  writeRam(top, 0x04000060, 0xc0000000, 2);
  writeRam(top, 0x04000064, 0x0000c7ff, 1);
  writeRam(top, 0x04000064, 0x0000c7ff, 1);
  tick(top);
  expectEq("registered gbsound_on ch1 starts", readRam(top, 0x04000084, 1), 0x0081);
  waitIdle(top);
  evalWrite(top, 0x04000084, 0x00000000, 1);
  tick(top);
  evalRead(top, 0x04000084, 1);
  expectEq("soundcnt_x master clear keeps registered channel status", top.io_resp_readData, 0x0001);
  evalWrite(top, 0x04000084, 0x00000080, 1);
  tick(top);
  evalRead(top, 0x04000084, 1);
  expectEq("registered gbsound_on one-cycle disable preserves channel before delayed clear", top.io_resp_readData, 0x0081);
  top.io_req_enable = 0;
  tick(top);
  evalRead(top, 0x04000084, 1);
  expectEq("registered gbsound_on delayed low clears channel", top.io_resp_readData, 0x0080);
  top.io_req_enable = 0;

  initialize(top);
  writeRam(top, 0x04000084, 0x00000080, 1);
  writeRam(top, 0x04000080, 0x00021177, 2);
  writeRam(top, 0x04000060, 0xc0000000, 2);
  writeRam(top, 0x04000064, 0x0000c7ff, 1);
  writeRam(top, 0x04000064, 0x0000c7ff, 1);
  settleAudioMixer(top);
  expectEq("continuous psg square starts low", top.io_audioLeft, 0xfac0);
  for (int i = 0; i < 120; ++i) {
    advanceContinuousTimerCycle(top, 1);
  }
  expectEq("continuous psg stays low while bus cycles remain valid", top.io_audioLeft, 0xfac0);
  clearContinuousTimer(top);
  for (int i = 0; i < 180; ++i) {
    tick(top);
  }
  settleAudioMixer(top);
  expectEq("continuous psg cycles advance square", top.io_audioLeft, 0x0540);

  initialize(top);
  triggerSquareCh1ForMixer(top, 0x00001177);
  expectEq("psg mix volume quarter left", top.io_audioLeft, 0xfeb0);
  expectEq("psg mix volume quarter right", top.io_audioRight, 0xfeb0);

  initialize(top);
  triggerSquareCh1ForMixer(top, 0x00011177);
  expectEq("psg mix volume half left", top.io_audioLeft, 0xfd60);
  expectEq("psg mix volume half right", top.io_audioRight, 0xfd60);

  initialize(top);
  triggerSquareCh1ForMixer(top, 0x00031177);
  expectEq("psg prohibited mix volume mutes left", top.io_audioLeft, 0);
  expectEq("psg prohibited mix volume mutes right", top.io_audioRight, 0);

  initialize(top);
  triggerSquareCh1ForMixer(top, 0x00021135);
  expectEq("psg left master volume scales independently", top.io_audioLeft, 0xfdc0);
  expectEq("psg right master volume scales independently", top.io_audioRight, 0xfc40);

  initialize(top);
  evalRead(top, 0x04000100, 1);
  expectEq("timer register read waits before VHDL IO delay", top.io_resp_done, 0);
  for (int i = 0; i < 7; ++i) {
    tick(top);
    expectEq("timer register read holds during VHDL IO delay", top.io_resp_done, 0);
  }
  tick(top);
  expectEq("timer register read completes after VHDL IO delay", top.io_resp_done, 1);
  top.io_req_enable = 0;
  tick(top);

  evalWrite(top, 0x04000000, 0x00000080, 1);
  expectEq("io register write settle waits for clock edge", top.io_settle, 0);
  tick(top);
  expectEq("io register write asserts settle after clock edge", top.io_settle, 1);
  top.io_req_enable = 0;
  for (int i = 0; i < 7; ++i) {
    tick(top);
    expectEq("io register write settle countdown holds", top.io_settle, 1);
  }
  tick(top);
  expectEq("io register write settle countdown clears", top.io_settle, 0);

  writeRam(top, 0x04000084, 0x00000080, 1);
  writeRam(top, 0x04000080, 0x0b000000, 2);
  writeRam(top, 0x040000a0, 0x00000001, 2);
  writeRam(top, 0x04000100, 0x0000ffff, 1);
  writeRam(top, 0x04000102, 0x00000080, 1);
  for (int i = 0; i < 6; ++i) {
    advanceTimer(top, 1);
    tick(top);
    tick(top);
    tick(top);
  }
  expectAudioEventually(top, "dma a subtracts before final output scaling", 0xffe0, 0xffe0);

  initialize(top);
  writeRam(top, 0x04000084, 0x00000080, 1);
  writeRam(top, 0x04000080, 0xb0000000, 2);
  writeRam(top, 0x040000a4, 0x00000001, 2);
  writeRam(top, 0x04000100, 0x0000ffff, 1);
  writeRam(top, 0x04000102, 0x00000080, 1);
  for (int i = 0; i < 6; ++i) {
    advanceTimer(top, 1);
    tick(top);
    tick(top);
    tick(top);
  }
  expectAudioEventually(top, "dma b subtracts before final output scaling", 0xffe0, 0xffe0);

  initialize(top);
  writeRam(top, 0x04000120, 0x11223344, 2);
  expectEq("serial data through memory mux", readRam(top, 0x04000120, 2), 0x11223344);
  writeRam(top, 0x04000128, 0x00004082, 1);
  expectEq("serial start through memory mux", readRam(top, 0x04000128, 1), 0x4082);
  writeRam(top, 0x04000800, 0x89abcdef, 2);
  expectEq("memctrl routed through system regs", readRam(top, 0x04000800, 2), 0x89abcdef);
  expectEq("memctrl 64k mirror routed through system regs", readRam(top, 0x04010800, 2), 0x89abcdef);
  writeRam(top, 0x04020803, 0x00000077, 0);
  expectEq("memctrl 64k mirror byte write", readRam(top, 0x04000800, 2), 0x77abcdef);
  writeRam(top, 0x04000204, 0x0000ffff, 1);
  expectEq("waitcnt bit15 masked through memory mux", readRam(top, 0x04000204, 1), 0x7fff);
  expectEq("waitcnt output is 15-bit register map", top.io_waitCnt, 0x7fff);
  writeRam(top, 0x04001800, 0x11111111, 2);
  expectEq("high io non-64k memctrl-like write ignored", readRam(top, 0x04000800, 2), 0x77abcdef);
  evalRead(top, 0x04001800, 2);
  expectEq("high io non-64k memctrl-like completes as unread", top.io_resp_done, 1);
  expectEq("high io non-64k memctrl-like unread", top.io_resp_unread, 1);
  writeRam(top, 0x04000000, 0x00000080, 1);
  writeRam(top, 0x04001000, 0x00001234, 1);
  expectEq("high io display mirror write ignored", readRam(top, 0x04000000, 1), 0x0080);
  evalRead(top, 0x04001000, 1);
  expectEq("high io display mirror completes as unread", top.io_resp_done, 1);
  expectEq("high io display mirror unread", top.io_resp_unread, 1);
  writeRam(top, 0x04000084, 0x00000080, 1);
  writeRam(top, 0x04001084, 0x00000000, 1);
  expectEq("high io sound mirror write ignored", readRam(top, 0x04000084, 1), 0x0080);
  evalRead(top, 0x0400020c, 1);
  expectEq("system unused irq gap completes", top.io_resp_done, 1);
  expectEq("system unused irq gap unread", top.io_resp_unread, 1);
  evalRead(top, 0x04000302, 1);
  expectEq("system unused halt gap completes", top.io_resp_done, 1);
  expectEq("system unused halt gap unread", top.io_resp_unread, 1);
  waitIdle(top);
  evalWrite(top, 0x04000301, 0x00000000, 0);
  expectEq("haltcnt byte write completes as unread", top.io_resp_done, 1);
  expectEq("haltcnt byte write unread", top.io_resp_unread, 1);
  tick(top);
  expectEq("haltcnt byte write still pulses halt", top.io_halt, 1);
  top.io_req_enable = 0;
  tick(top);
  expectEq("haltcnt byte write halt pulse clears", top.io_halt, 0);
  evalRead(top, 0x04000410, 1);
  expectEq("system unused 410 completes", top.io_resp_done, 1);
  expectEq("system unused 410 unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  tick(top);
  writeRam(top, 0x04000200, 0x00000080, 1);
  writeRam(top, 0x04000208, 0x00000001, 1);
  for (int i = 0; i < 8; ++i) {
    advanceTimer(top, 8);
    tick(top);
  }
  expectEq("serial irq flag latched", readRam(top, 0x04000202, 1), 0x0080);
  expectEq("serial irq pending", top.io_irqPending, 1);
  expectEq("serial start cleared through memory mux", readRam(top, 0x04000128, 1), 0x4002);
  writeRam(top, 0x04000202, 0x00000080, 1);
  expectEq("serial irq cleared", readRam(top, 0x04000202, 1), 0);
  evalRead(top, 0x04000142, 1);
  expectEq("serial unused joycnt upper half completes", top.io_resp_done, 1);
  expectEq("serial unused joycnt upper half unread", top.io_resp_unread, 1);
  evalRead(top, 0x0400015a, 1);
  expectEq("serial unused joystat upper half completes", top.io_resp_done, 1);
  expectEq("serial unused joystat upper half unread", top.io_resp_unread, 1);
  evalRead(top, 0x0400012c, 1);
  expectEq("serial unused siodata gap completes", top.io_resp_done, 1);
  expectEq("serial unused siodata gap unread", top.io_resp_unread, 1);
  evalRead(top, 0x04000138, 1);
  expectEq("serial unused rcnt gap completes", top.io_resp_done, 1);
  expectEq("serial unused rcnt gap unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  tick(top);

  writeRam(top, 0x04000132, 0x00004001, 1);
  writeRam(top, 0x04000200, 0x00001000, 1);
  writeRam(top, 0x04000208, 0x00000001, 1);
  top.io_keypad = 0;
  tick(top);
  top.io_keypad = 1;
  tick(top);
  tick(top);
  expectEq("keypad irq flag latched", readRam(top, 0x04000202, 1), 0x1000);
  expectEq("keypad irq pending", top.io_irqPending, 1);
  writeRam(top, 0x04000202, 0x00001000, 1);
  expectEq("keypad irq cleared", readRam(top, 0x04000202, 1), 0);
  top.io_keypad = 0;

  writeRam(top, 0x04000100, 0x0000fffe, 1);
  writeRam(top, 0x04000102, 0x000000c0, 1);
  writeRam(top, 0x04000200, 0x00000008, 1);
  writeRam(top, 0x04000208, 0x00000001, 1);
  advanceTimer(top, 1);
  expectEq("timer0 start delay before increment", readRam(top, 0x04000100, 1), 0xfffe);
  expectEq("timer0 no pending irq", top.io_irqPending, 0);
  advanceTimer(top, 1);
  expectEq("timer0 before overflow", readRam(top, 0x04000100, 1), 0xffff);
  advanceTimer(top, 1);
  expectEq("timer0 reload through memory mux", readRam(top, 0x04000100, 1), 0xfffe);
  tick(top);
  expectEq("timer0 irq flag latched", readRam(top, 0x04000202, 1), 0x0008);
  expectEq("timer0 irq pending", top.io_irqPending, 1);
  writeRam(top, 0x04000202, 0x00080000, 2);
  expectEq("timer0 irq cleared", readRam(top, 0x04000202, 1), 0);

  writeRam(top, 0x04000000, 0x00000000, 1);
  writeRam(top, 0x04000004, 0x00000008, 1);
  writeRam(top, 0x04000200, 0x00000001, 1);
  writeRam(top, 0x04000208, 0x00000001, 1);
  bool sawVblankIrq = false;
  for (int i = 0; i < 400000; ++i) {
    top.io_req_enable = 0;
    advanceTimer(top, 1);
    tick(top);
    if ((top.io_irqFlags & 0x1) != 0) {
      sawVblankIrq = true;
      break;
    }
  }
  expectEq("memory mux vblank irq latched", sawVblankIrq ? 1 : 0, 1);
  expectEq("memory mux irq pending", top.io_irqPending, 1);

  top.io_req_enable = 0;
  top.eval();
  expectEq("disabled unread", top.io_resp_unread, 0);

  if (failures != 0) {
    std::cerr << failures << " MemoryMux checks failed\n";
    return 1;
  }

  std::cout << "MemoryMux ROM and WRAM checks passed\n";
  return 0;
}
