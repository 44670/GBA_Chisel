#include "VGpioPeripheralCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VGpioPeripheralCheck &top) {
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

void initialize(VGpioPeripheralCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_gpio_readEna = 0;
  top.io_gpio_dout = 0;
  top.io_gpio_writeEna = 0;
  top.io_gpio_addr = 0;
  top.io_solarIn = 0;
  top.io_analogX = 0;
  top.io_rtc_timestampNew = 0;
  top.io_rtc_timestampIn = 0;
  top.io_rtc_timestampSaved = 0;
  top.io_rtc_savedTimeIn = 0;
  top.io_rtc_saveLoaded = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void writeGpio(VGpioPeripheralCheck &top, uint8_t addr, uint8_t value) {
  top.io_gpio_addr = addr;
  top.io_gpio_dout = value;
  top.io_gpio_writeEna = 1;
  tick(top);
  top.io_gpio_writeEna = 0;
  top.eval();
}

uint8_t readGpio(VGpioPeripheralCheck &top, uint8_t addr) {
  top.io_gpio_addr = addr;
  top.io_gpio_readEna = 1;
  tick(top);
  top.io_gpio_readEna = 0;
  top.eval();
  expectEq("gpio read done", top.io_gpio_done, 1);
  return top.io_gpio_din & 0xf;
}

void rtcStart(VGpioPeripheralCheck &top) {
  writeGpio(top, 0, 0x1);
  writeGpio(top, 0, 0x5);
}

void rtcBit(VGpioPeripheralCheck &top, uint8_t bit) {
  writeGpio(top, 0, static_cast<uint8_t>(bit << 1));
  writeGpio(top, 0, static_cast<uint8_t>((bit << 1) | 1));
}

void rtcCommand(VGpioPeripheralCheck &top, uint8_t command) {
  rtcStart(top);
  for (int i = 7; i >= 0; --i) {
    rtcBit(top, static_cast<uint8_t>((command >> i) & 1));
  }
}

uint8_t rtcReadByte(VGpioPeripheralCheck &top) {
  uint8_t value = 0;
  for (int i = 0; i < 8; ++i) {
    rtcBit(top, 0);
    value |= static_cast<uint8_t>(((readGpio(top, 0) >> 1) & 1) << i);
  }
  return value;
}

void rtcWriteByte(VGpioPeripheralCheck &top, uint8_t value) {
  for (int i = 0; i < 8; ++i) {
    rtcBit(top, static_cast<uint8_t>((value >> i) & 1));
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VGpioPeripheralCheck top{&context};
  initialize(top);

  expectEq("initial rumble off", top.io_rumble, 0);
  writeGpio(top, 2, 1);
  expectEq("enable readback", readGpio(top, 2), 1);
  writeGpio(top, 1, 0x8);
  expectEq("select readback", readGpio(top, 1), 0x8);
  writeGpio(top, 0, 0x8);
  expectEq("rumble set by selected data bit", top.io_rumble, 1);
  writeGpio(top, 1, 0x0);
  expectEq("clearing rumble select clears rumble", top.io_rumble, 0);

  writeGpio(top, 1, 0x7);
  top.io_solarIn = 7;
  writeGpio(top, 0, 0x2);
  for (int i = 0; i < 0x43; ++i) {
    writeGpio(top, 0, 0x1);
  }
  expectEq("solar below threshold", readGpio(top, 0), 1);
  writeGpio(top, 0, 0x1);
  expectEq("solar reaches threshold", readGpio(top, 0), 0x9);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0xb);
  writeGpio(top, 0, 0x1);
  for (int i = 0; i < 4; ++i) {
    writeGpio(top, 0, 0x2);
  }
  expectEq("gyro middle bit read", readGpio(top, 0), 0x4);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0x4);
  rtcCommand(top, 0x63);
  expectEq("rtc control read", rtcReadByte(top), 0x40);
  expectEq("rtc in use after command", top.io_rtc_inUse, 1);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0x4);
  rtcCommand(top, 0x65);
  expectEq("rtc date year", rtcReadByte(top), 0x09);
  expectEq("rtc date month", rtcReadByte(top), 0x12);
  expectEq("rtc date day", rtcReadByte(top), 0x31);
  expectEq("rtc date weekday", rtcReadByte(top), 0x06);
  expectEq("rtc time hour", rtcReadByte(top), 0x23);
  expectEq("rtc time minute", rtcReadByte(top), 0x59);
  expectEq("rtc time second", rtcReadByte(top), 0x45);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0x4);
  rtcCommand(top, 0x62);
  writeGpio(top, 1, 0x2);
  rtcWriteByte(top, 0x96);
  writeGpio(top, 1, 0x4);
  rtcCommand(top, 0x63);
  expectEq("rtc control writeback", rtcReadByte(top), 0x96);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0x4);
  rtcCommand(top, 0x64);
  writeGpio(top, 1, 0x2);
  rtcWriteByte(top, 0x24);
  rtcWriteByte(top, 0x05);
  rtcWriteByte(top, 0x22);
  rtcWriteByte(top, 0x03);
  rtcWriteByte(top, 0x14);
  rtcWriteByte(top, 0x36);
  rtcWriteByte(top, 0x58);
  writeGpio(top, 1, 0x4);
  rtcCommand(top, 0x65);
  expectEq("rtc written year", rtcReadByte(top), 0x24);
  expectEq("rtc written month", rtcReadByte(top), 0x05);
  expectEq("rtc written day", rtcReadByte(top), 0x22);
  expectEq("rtc written weekday", rtcReadByte(top), 0x03);
  expectEq("rtc written hour", rtcReadByte(top), 0x14);
  expectEq("rtc written minute", rtcReadByte(top), 0x36);
  expectEq("rtc written second", rtcReadByte(top), 0x58);

  if (failures != 0) {
    std::cerr << failures << " GPIO peripheral checks failed\n";
    return 1;
  }

  std::cout << "GPIO peripheral checks passed\n";
  return 0;
}
