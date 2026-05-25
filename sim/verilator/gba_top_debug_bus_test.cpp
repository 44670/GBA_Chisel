#include "VGbaTop.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VGbaTop &top) {
  top.io_rom_readDone = top.io_rom_readEna ? 1 : 0;
  top.io_rom_readData = 0;
  top.io_rom_secondDword = 0;
  top.io_externalMem_done = top.io_externalMem_enable ? 1 : 0;
  top.io_externalMem_writeData = 0;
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

uint32_t expandRgb15(uint16_t color) {
  const uint32_t r = (color & 0x1f) << 1 | ((color >> 4) & 1);
  const uint32_t g = ((color >> 5) & 0x1f) << 1 | ((color >> 9) & 1);
  const uint32_t b = ((color >> 10) & 0x1f) << 1 | ((color >> 14) & 1);
  return (r << 12) | (g << 6) | b;
}

void initializeInputs(VGbaTop &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_resetN = 0;
  top.io_gbaOn = 0;
  top.io_cartFlash1m = 0;
  top.io_cartSaveEnable = 1;
  top.io_cartMaxAddr = 0;
  top.io_memoryRemap = 0;
  top.io_rom_readDone = 0;
  top.io_rom_readData = 0;
  top.io_rom_secondDword = 0;
  top.io_externalMem_writeData = 0;
  top.io_externalMem_done = 0;
  top.io_biosWrite_addr = 0;
  top.io_biosWrite_data = 0;
  top.io_biosWrite_write = 0;
  top.io_keypad = 0;
  top.io_analogTiltX = 0;
  top.io_analogTiltY = 0;
  top.io_cartGpioEnable = 0;
  top.io_solarIn = 0;
  top.io_tiltEnable = 0;
  top.io_rtc_timestampNew = 0;
  top.io_rtc_timestampIn = 0;
  top.io_rtc_timestampSaved = 0;
  top.io_rtc_savedTimeIn = 0;
  top.io_rtc_saveLoaded = 0;
  top.io_debugBus_addr = 0;
  top.io_debugBus_readNotWrite = 1;
  top.io_debugBus_access = 0;
  top.io_debugBus_writeData = 0;
  top.io_debugBus_written = 0;
}

void loadBiosWords(VGbaTop &top, const uint32_t *words, int count) {
  for (int i = 0; i < count; ++i) {
    top.io_biosWrite_addr = i;
    top.io_biosWrite_data = words[i];
    top.io_biosWrite_write = 1;
    tick(top);
  }
  top.io_biosWrite_write = 0;
  top.io_biosWrite_addr = 0;
  top.io_biosWrite_data = 0;
}

void initialize(VGbaTop &top) {
  initializeInputs(top);
  tick(top);
  const uint32_t loop = 0xeafffffe;  // ARM B .; keep the CPU from disturbing test RAM.
  loadBiosWords(top, &loop, 1);
  top.reset = 0;
  top.io_resetN = 1;
  top.io_gbaOn = 1;
  tick(top);
}

void initializeWithProgram(VGbaTop &top, const uint32_t *program, int words) {
  initializeInputs(top);
  tick(top);
  loadBiosWords(top, program, words);
  top.reset = 0;
  top.io_resetN = 1;
  top.io_gbaOn = 1;
  tick(top);
}

uint32_t debugAccess(VGbaTop &top, uint32_t addr, bool read, uint8_t access,
                     uint32_t writeData) {
  top.io_debugBus_addr = addr;
  top.io_debugBus_readNotWrite = read ? 1 : 0;
  top.io_debugBus_access = access;
  top.io_debugBus_writeData = writeData;
  top.io_debugBus_written = 1;
  tick(top);
  top.io_debugBus_written = 0;
  for (int i = 0; i < 32; ++i) {
    tick(top);
  }
  return top.io_debugBus_readData;
}

bool waitForPixelData(VGbaTop &top, uint32_t expected, uint32_t *x,
                      uint32_t *y) {
  bool sawPixel = false;
  uint32_t firstX = 0;
  uint32_t firstY = 0;
  uint32_t firstData = 0;
  uint32_t firstDisplay = 0;
  uint32_t firstBitmap = 0;
  bool sawNonzeroPixel = false;
  uint32_t nonzeroX = 0;
  uint32_t nonzeroY = 0;
  uint32_t nonzeroData = 0;
  uint32_t nonzeroDisplay = 0;
  uint32_t nonzeroBitmap = 0;
  uint32_t pixelCount = 0;
  uint32_t lastDisplay = 0;
  uint32_t lastBitmap = 0;
  for (int i = 0; i < 900000; ++i) {
    tick(top);
    lastDisplay = top.io_debug_display;
    lastBitmap = top.io_debug_bitmap;
    if (top.io_pixel_out_we && top.io_pixel_out_data == expected) {
      *x = top.io_pixel_out_x;
      *y = top.io_pixel_out_y;
      return true;
    }
    if (top.io_pixel_out_we) {
      ++pixelCount;
    }
    if (top.io_pixel_out_we && !sawPixel) {
      sawPixel = true;
      firstX = top.io_pixel_out_x;
      firstY = top.io_pixel_out_y;
      firstData = top.io_pixel_out_data;
      firstDisplay = top.io_debug_display;
      firstBitmap = top.io_debug_bitmap;
    }
    if (top.io_pixel_out_we && top.io_pixel_out_data != 0 && !sawNonzeroPixel) {
      sawNonzeroPixel = true;
      nonzeroX = top.io_pixel_out_x;
      nonzeroY = top.io_pixel_out_y;
      nonzeroData = top.io_pixel_out_data;
      nonzeroDisplay = top.io_debug_display;
      nonzeroBitmap = top.io_debug_bitmap;
    }
  }
  std::cerr << "timed out waiting for pixel data 0x" << std::hex << expected
            << std::dec;
  if (sawPixel) {
    std::cerr << "; first pixel x=" << firstX << " y=" << firstY << " data=0x"
              << std::hex << firstData << " display=0x" << firstDisplay
              << " bitmap=0x" << firstBitmap << std::dec
              << " pixel_count=" << pixelCount;
    if (sawNonzeroPixel) {
      std::cerr << " first_nonzero x=" << nonzeroX << " y=" << nonzeroY
                << " data=0x" << std::hex << nonzeroData << " display=0x"
                << nonzeroDisplay << " bitmap=0x" << nonzeroBitmap
                << std::dec;
    }
  } else {
    std::cerr << "; no pixel_out_we observed";
  }
  std::cerr << " last_display=0x" << std::hex << lastDisplay
            << " last_bitmap=0x" << lastBitmap << std::dec;
  std::cerr << "\n";
  ++failures;
  return false;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VGbaTop top{&context};
  initialize(top);

  debugAccess(top, 0x02000000, false, 2, 0x11223344);
  expectEq("debug word readback", debugAccess(top, 0x02000000, true, 2, 0),
           0x11223344);

  debugAccess(top, 0x02000001, false, 0, 0x000000aa);
  expectEq("debug byte write lane", debugAccess(top, 0x02000000, true, 2, 0),
           0x1122aa44);
  expectEq("debug halfword read lane", debugAccess(top, 0x02000002, true, 1, 0),
           0x00001122);

  debugAccess(top, 0x05000000, false, 2, 0x03e00000);
  expectEq("debug palette word readback", debugAccess(top, 0x05000000, true, 2, 0),
           0x03e00000);
  debugAccess(top, 0x06000000, false, 2, 0x001f001f);
  expectEq("debug vram word readback", debugAccess(top, 0x06000000, true, 2, 0),
           0x001f001f);
  debugAccess(top, 0x04000020, false, 1, 0x00000000);
  debugAccess(top, 0x04000026, false, 1, 0x00000000);
  debugAccess(top, 0x04000000, false, 1, 0x00000403);
  expectEq("debug display register write", debugAccess(top, 0x04000000, true, 1, 0),
           0x00000403);
  uint32_t pixelX = 0;
  uint32_t pixelY = 0;
  if (waitForPixelData(top, expandRgb15(0x001f), &pixelX, &pixelY)) {
    if (pixelY >= 160) {
      std::cerr << "debug-seeded mode3 pixel outside visible area: y="
                << pixelY << "\n";
      ++failures;
    }
  }

  const uint32_t dmaProgram[] = {
      0xe59f002c,  // LDR r0, =0xa5c33c5a
      0xe59f102c,  // LDR r1, =0x02000100
      0xe59f202c,  // LDR r2, =0x02000104
      0xe59f302c,  // LDR r3, =0x040000b0
      0xe59f402c,  // LDR r4, =0x04000300
      0xe5810000,  // STR r0, [r1]
      0xe5831000,  // STR r1, [r3]
      0xe5832004,  // STR r2, [r3, #4]
      0xe59f5020,  // LDR r5, =0x84000001
      0xe5835008,  // STR r5, [r3, #8]
      0xe3a06000,  // MOV r6, #0
      0xe1c460b0,  // STRH r6, [r4]
      0xeafffffe,  // B .
      0xa5c33c5a,
      0x02000100,
      0x02000104,
      0x040000b0,
      0x04000300,
      0x84000001,
  };
  VGbaTop dmaTop{&context};
  initializeWithProgram(dmaTop, dmaProgram, static_cast<int>(sizeof(dmaProgram) / sizeof(dmaProgram[0])));
  for (int i = 0; i < 20000; ++i) {
    tick(dmaTop);
  }
  expectEq("program dma word copy", debugAccess(dmaTop, 0x02000104, true, 2, 0),
           0xa5c33c5a);
  expectEq("program open bus after dma source",
           debugAccess(dmaTop, 0x01000000, true, 2, 0), 0xa5c33c5a);

  if (failures != 0) {
    std::cerr << failures << " GbaTop debug bus checks failed\n";
    return 1;
  }
  std::cout << "GbaTop debug bus checks passed\n";
  return 0;
}
