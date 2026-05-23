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

void tickMany(VGpioPeripheralCheck &top, int cycles) {
  for (int i = 0; i < cycles; ++i) {
    tick(top);
  }
}

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

uint64_t packRtcTime(uint8_t year, uint8_t month, uint8_t day, uint8_t wday,
                     uint8_t hour, uint8_t minute, uint8_t second) {
  return (static_cast<uint64_t>(year) << 34) |
         (static_cast<uint64_t>(month & 0x1f) << 29) |
         (static_cast<uint64_t>(day & 0x3f) << 23) |
         (static_cast<uint64_t>(wday & 0x7) << 20) |
         (static_cast<uint64_t>(hour & 0x3f) << 14) |
         (static_cast<uint64_t>(minute & 0x7f) << 7) |
         static_cast<uint64_t>(second & 0x7f);
}

void initialize(VGpioPeripheralCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_gbaOn = 1;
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

uint8_t readGyroBit(VGpioPeripheralCheck &top, int bitIndex) {
  writeGpio(top, 0, 0x1);
  for (int i = 15; i > bitIndex; --i) {
    writeGpio(top, 0, 0x2);
  }
  return (readGpio(top, 0) >> 2) & 1;
}

void expectSolarThreshold(VGpioPeripheralCheck &top, uint8_t solarIn, uint8_t threshold) {
  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0x7);
  top.io_solarIn = solarIn;
  writeGpio(top, 0, 0x2);
  for (int i = 0; i < threshold - 1; ++i) {
    writeGpio(top, 0, 0x1);
  }
  expectEq("solar below selected threshold", readGpio(top, 0), 0x1);
  writeGpio(top, 0, 0x1);
  expectEq("solar reaches selected threshold", readGpio(top, 0), 0x9);
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VGpioPeripheralCheck top{&context};
  initialize(top);

  expectEq("initial rumble off", top.io_rumble, 0);
  writeGpio(top, 1, 0xf);
  writeGpio(top, 0, 0xf);
  expectEq("gpio data read disabled", readGpio(top, 0), 0);
  writeGpio(top, 2, 1);
  expectEq("enable readback", readGpio(top, 2), 1);
  tick(top);
  expectEq("gpio read done clears", top.io_gpio_done, 0);
  writeGpio(top, 1, 0x8);
  expectEq("select readback", readGpio(top, 1), 0x8);
  writeGpio(top, 3, 0xf);
  expectEq("unused gpio addr 3 reads zero", readGpio(top, 3), 0x0);
  expectEq("unused gpio addr 3 write leaves select", readGpio(top, 1), 0x8);
  expectEq("unused gpio addr 3 write leaves enable", readGpio(top, 2), 0x1);
  writeGpio(top, 0, 0x8);
  expectEq("rumble set by selected data bit", top.io_rumble, 1);
  writeGpio(top, 1, 0x0);
  expectEq("clearing rumble select clears rumble", top.io_rumble, 0);

  initialize(top);
  top.io_gbaOn = 0;
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0xf);
  top.io_gpio_addr = 1;
  top.io_gpio_readEna = 1;
  tick(top);
  top.io_gpio_readEna = 0;
  top.eval();
  expectEq("gba off suppresses gpio read done", top.io_gpio_done, 0);
  expectEq("gba off ignores gpio writes", top.io_gpio_din & 0xf, 0);
  top.io_gbaOn = 1;
  expectEq("gpio remains disabled after gba-off writes", readGpio(top, 2), 0);
  writeGpio(top, 2, 1);

  writeGpio(top, 1, 0x7);
  top.io_solarIn = 7;
  writeGpio(top, 0, 0x2);
  for (int i = 0; i < 0x43; ++i) {
    writeGpio(top, 0, 0x1);
  }
  expectEq("solar below threshold", readGpio(top, 0), 1);
  writeGpio(top, 0, 0x1);
  expectEq("solar reaches threshold", readGpio(top, 0), 0x9);

  expectSolarThreshold(top, 0, 0xfa);
  expectSolarThreshold(top, 1, 0xf0);
  expectSolarThreshold(top, 2, 0xe9);
  expectSolarThreshold(top, 3, 0xd5);
  expectSolarThreshold(top, 4, 0xb4);
  expectSolarThreshold(top, 5, 0xa7);
  expectSolarThreshold(top, 6, 0x75);
  expectSolarThreshold(top, 7, 0x44);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0x7);
  top.io_solarIn = 7;
  writeGpio(top, 0, 0x2);
  for (int i = 0; i < 0x43; ++i) {
    writeGpio(top, 0, 0x1);
  }
  expectEq("solar reset precedence setup below threshold", readGpio(top, 0), 0x1);
  writeGpio(top, 0, 0x3);
  expectEq("solar reset beats simultaneous increment", readGpio(top, 0), 0x3);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0x7);
  top.io_solarIn = 7;
  writeGpio(top, 0, 0x2);
  for (int i = 0; i < 0x44; ++i) {
    writeGpio(top, 0, 0x1);
  }
  expectEq("solar registered threshold high before input change", readGpio(top, 0), 0x9);
  top.io_solarIn = 0;
  expectEq("solar registered threshold one-cycle latency", readGpio(top, 0), 0x9);
  expectEq("solar registered threshold updates after read cycle", readGpio(top, 0), 0x1);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0xb);
  writeGpio(top, 0, 0x1);
  for (int i = 0; i < 4; ++i) {
    writeGpio(top, 0, 0x2);
  }
  expectEq("gyro middle bit read", readGpio(top, 0), 0x4);
  writeGpio(top, 0, 0x4);
  writeGpio(top, 1, 0x4);
  expectEq("gyro masks retained retval with selected bits", readGpio(top, 0), 0x0);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0xb);
  top.io_analogX = 120;
  expectEq("gyro positive saturation bit10", readGyroBit(top, 10), 1);
  expectEq("gyro positive saturation bit8", readGyroBit(top, 8), 0);
  top.io_analogX = static_cast<uint8_t>(-120);
  expectEq("gyro negative saturation bit10", readGyroBit(top, 10), 0);
  expectEq("gyro negative saturation bit8", readGyroBit(top, 8), 1);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0xb);
  writeGpio(top, 0, 0x1);
  for (int i = 15; i > 8; --i) {
    writeGpio(top, 0, 0x2);
  }
  expectEq("gyro middle bit8 before input change", readGpio(top, 0), 0x4);
  top.io_analogX = 120;
  expectEq("gyro registered adc one-cycle latency", readGpio(top, 0), 0x4);
  expectEq("gyro registered adc updates after read cycle", readGpio(top, 0), 0x0);

  initialize(top);
  writeGpio(top, 2, 1);
  writeGpio(top, 1, 0x4);
  rtcStart(top);
  expectEq("rtc start keeps previous retval", readGpio(top, 0), 0x1);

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
  rtcCommand(top, 0x67);
  expectEq("rtc time-only hour", rtcReadByte(top), 0x23);
  expectEq("rtc time-only minute", rtcReadByte(top), 0x59);
  expectEq("rtc time-only second", rtcReadByte(top), 0x45);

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

  initialize(top);
  expectEq("rtc default second before tick", top.io_rtc_savedTimeOut & 0x7f, 0x45);
  tickMany(top, 511);
  expectEq("rtc timestamp increments after one second", top.io_rtc_timestampOut, 1);
  expectEq("rtc seconds increment after one second", top.io_rtc_savedTimeOut & 0x7f, 0x46);

  initialize(top);
  top.io_rtc_savedTimeIn = packRtcTime(0x24, 0x12, 0x31, 0x6, 0x23, 0x59, 0x59);
  top.io_rtc_saveLoaded = 1;
  tick(top);
  top.io_rtc_saveLoaded = 0;
  tickMany(top, 510);
  expectEq("rtc carry year", (top.io_rtc_savedTimeOut >> 34) & 0xff, 0x25);
  expectEq("rtc carry month", (top.io_rtc_savedTimeOut >> 29) & 0x1f, 0x01);
  expectEq("rtc carry day", (top.io_rtc_savedTimeOut >> 23) & 0x3f, 0x01);
  expectEq("rtc carry weekday", (top.io_rtc_savedTimeOut >> 20) & 0x7, 0x00);
  expectEq("rtc carry hour", (top.io_rtc_savedTimeOut >> 14) & 0x3f, 0x00);
  expectEq("rtc carry minute", (top.io_rtc_savedTimeOut >> 7) & 0x7f, 0x00);
  expectEq("rtc carry second", top.io_rtc_savedTimeOut & 0x7f, 0x00);

  initialize(top);
  top.io_rtc_savedTimeIn = packRtcTime(0x99, 0x12, 0x31, 0x6, 0x23, 0x59, 0x59);
  top.io_rtc_saveLoaded = 1;
  tick(top);
  top.io_rtc_saveLoaded = 0;
  tickMany(top, 510);
  expectEq("rtc carry wraps year", (top.io_rtc_savedTimeOut >> 34) & 0xff, 0x00);
  expectEq("rtc carry wraps month", (top.io_rtc_savedTimeOut >> 29) & 0x1f, 0x01);
  expectEq("rtc carry wraps day", (top.io_rtc_savedTimeOut >> 23) & 0x3f, 0x01);
  expectEq("rtc carry wraps weekday", (top.io_rtc_savedTimeOut >> 20) & 0x7, 0x00);
  expectEq("rtc carry wraps hour", (top.io_rtc_savedTimeOut >> 14) & 0x3f, 0x00);
  expectEq("rtc carry wraps minute", (top.io_rtc_savedTimeOut >> 7) & 0x7f, 0x00);
  expectEq("rtc carry wraps second", top.io_rtc_savedTimeOut & 0x7f, 0x00);

  initialize(top);
  top.io_rtc_savedTimeIn = packRtcTime(0x24, 0x02, 0x28, 0x2, 0x23, 0x59, 0x59);
  top.io_rtc_saveLoaded = 1;
  tick(top);
  top.io_rtc_saveLoaded = 0;
  tickMany(top, 510);
  expectEq("rtc february carry year", (top.io_rtc_savedTimeOut >> 34) & 0xff, 0x24);
  expectEq("rtc february carry month", (top.io_rtc_savedTimeOut >> 29) & 0x1f, 0x03);
  expectEq("rtc february carry day", (top.io_rtc_savedTimeOut >> 23) & 0x3f, 0x01);
  expectEq("rtc february carry weekday", (top.io_rtc_savedTimeOut >> 20) & 0x7, 0x03);
  expectEq("rtc february carry hour", (top.io_rtc_savedTimeOut >> 14) & 0x3f, 0x00);
  expectEq("rtc february carry minute", (top.io_rtc_savedTimeOut >> 7) & 0x7f, 0x00);
  expectEq("rtc february carry second", top.io_rtc_savedTimeOut & 0x7f, 0x00);

  initialize(top);
  top.io_rtc_timestampIn = 20;
  top.io_rtc_timestampNew = 1;
  tick(top);
  top.io_rtc_timestampNew = 0;
  top.io_rtc_timestampSaved = 17;
  top.io_rtc_savedTimeIn = packRtcTime(0x24, 0x05, 0x22, 0x3, 0x14, 0x36, 0x10);
  top.io_rtc_saveLoaded = 1;
  tick(top);
  top.io_rtc_saveLoaded = 0;
  tickMany(top, 3);
  expectEq("rtc timestamp catch-up seconds", top.io_rtc_savedTimeOut & 0x7f, 0x13);
  expectEq("rtc timestamp catch-up keeps timestamp", top.io_rtc_timestampOut, 20);

  initialize(top);
  top.io_rtc_timestampIn = 20;
  top.io_rtc_timestampNew = 1;
  tick(top);
  top.io_rtc_timestampNew = 0;
  top.io_rtc_timestampSaved = 25;
  top.io_rtc_savedTimeIn = packRtcTime(0x24, 0x05, 0x22, 0x3, 0x14, 0x36, 0x10);
  top.io_rtc_saveLoaded = 1;
  tick(top);
  top.io_rtc_saveLoaded = 0;
  tickMany(top, 3);
  expectEq("rtc future save does not catch up seconds", top.io_rtc_savedTimeOut & 0x7f, 0x10);
  expectEq("rtc future save keeps timestamp", top.io_rtc_timestampOut, 20);

  initialize(top);
  top.io_rtc_timestampIn = 1000;
  top.io_rtc_timestampNew = 1;
  tick(top);
  top.io_rtc_timestampNew = 0;
  top.io_rtc_timestampSaved = 400;
  top.io_rtc_savedTimeIn = packRtcTime(0x24, 0x05, 0x22, 0x3, 0x14, 0x00, 0x00);
  top.io_rtc_saveLoaded = 1;
  tick(top);
  top.io_rtc_saveLoaded = 0;
  tickMany(top, 510);
  expectEq("rtc catch-up across real tick hour", (top.io_rtc_savedTimeOut >> 14) & 0x3f, 0x14);
  expectEq("rtc catch-up across real tick minute", (top.io_rtc_savedTimeOut >> 7) & 0x7f, 0x08);
  expectEq("rtc catch-up across real tick second", top.io_rtc_savedTimeOut & 0x7f, 0x30);
  expectEq("rtc catch-up real tick increments timestamp", top.io_rtc_timestampOut, 1001);

  if (failures != 0) {
    std::cerr << failures << " GPIO peripheral checks failed\n";
    return 1;
  }

  std::cout << "GPIO peripheral checks passed\n";
  return 0;
}
