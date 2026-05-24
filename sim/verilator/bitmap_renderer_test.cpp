#include "VBitmapRendererCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>

namespace {

int failures = 0;

void tick(VBitmapRendererCheck &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
}

void initialize(VBitmapRendererCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_display_dispcnt = 0;
  top.io_display_dispstat = 0;
  top.io_display_vcount = 0;
  top.io_display_dot = 240;
  top.io_display_hblank = 0;
  top.io_display_vblank = 0;
  top.io_display_hblankTrigger = 0;
  top.io_display_bg0cnt = 0;
  top.io_display_bg0hofs = 0;
  top.io_display_bg0vofs = 0;
  top.io_display_bg1cnt = 0;
  top.io_display_bg1hofs = 0;
  top.io_display_bg1vofs = 0;
  top.io_display_bg2cnt = 0;
  top.io_display_bg2hofs = 0;
  top.io_display_bg2vofs = 0;
  top.io_display_bg2pa = 0x0100;
  top.io_display_bg2pb = 0;
  top.io_display_bg2pc = 0;
  top.io_display_bg2pd = 0x0100;
  top.io_display_bg2x = 0;
  top.io_display_bg2y = 0;
  top.io_display_bg2MosaicX = 0;
  top.io_display_bg2MosaicY = 0;
  top.io_display_bg3cnt = 0;
  top.io_display_bg3hofs = 0;
  top.io_display_bg3vofs = 0;
  top.io_display_bg3pa = 0x0100;
  top.io_display_bg3pb = 0;
  top.io_display_bg3pc = 0;
  top.io_display_bg3pd = 0x0100;
  top.io_display_bg3x = 0;
  top.io_display_bg3y = 0;
  top.io_display_bg3MosaicX = 0;
  top.io_display_bg3MosaicY = 0;
  top.io_display_bldcnt = 0;
  top.io_display_bldalpha = 0;
  top.io_display_bldy = 0;
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 0;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void expectEq(const char *name, uint64_t got, uint64_t want) {
  if (got != want) {
    std::cerr << name << ": got 0x" << std::hex << got << " want 0x" << want << std::dec << "\n";
    ++failures;
  }
}

void expectNoPixelFor(VBitmapRendererCheck &top, const char *name, int cycles) {
  for (int i = 0; i < cycles; ++i) {
    if (top.io_pixel_we != 0) {
      std::cerr << name << ": unexpected pixel write at cycle " << i << "\n";
      ++failures;
      return;
    }
    tick(top);
  }
}

template <typename Predicate>
void waitUntil(VBitmapRendererCheck &top, const char *name, Predicate pred) {
  for (int i = 0; i < 128; ++i) {
    if (pred()) {
      return;
    }
    tick(top);
  }
  std::cerr << name << ": timed out\n";
  ++failures;
}

template <typename Driver, typename Predicate>
void waitUntilDriven(VBitmapRendererCheck &top, const char *name, Driver drive, Predicate pred) {
  for (int i = 0; i < 128; ++i) {
    drive();
    top.eval();
    if (pred()) {
      return;
    }
    tick(top);
  }
  std::cerr << name << ": timed out\n";
  ++failures;
}

template <typename Driver, typename Predicate>
void waitUntilDrivenFor(VBitmapRendererCheck &top, const char *name, Driver drive, Predicate pred, int cycles) {
  for (int i = 0; i < cycles; ++i) {
    drive();
    top.eval();
    if (pred()) {
      return;
    }
    tick(top);
  }
  std::cerr << name << ": timed out\n";
  ++failures;
}

constexpr uint32_t expandRgb15(uint16_t color) {
  const uint32_t r = ((color >> 10) & 0x1f) << 1 | ((color >> 14) & 1);
  const uint32_t g = ((color >> 5) & 0x1f) << 1 | ((color >> 9) & 1);
  const uint32_t b = (color & 0x1f) << 1 | ((color >> 4) & 1);
  return (r << 12) | (g << 6) | b;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VBitmapRendererCheck top{&context};
  initialize(top);

  top.io_display_dispcnt = (1u << 10) | 3u;
  top.io_display_vcount = 1;
  top.io_display_dot = 2;
  top.io_display_bg2y = 1u << 8;
  top.io_vramScanReadData = 0x7c1f03e0;
  top.io_vramScanReadValid = 1;
  top.eval();
  expectEq("mode3 vram address", top.io_vramScanAddr, 121);
  tick(top);

  top.io_display_dot = 3;
  top.io_vramScanReadData = 0x001f7c00;
  tick(top);
  expectEq("mode3 pixel we", top.io_pixel_we, 1);
  expectEq("mode3 pixel x", top.io_pixel_x, 2);
  expectEq("mode3 pixel y", top.io_pixel_y, 1);
  expectEq("mode3 pixel addr", top.io_pixel_addr, 242);
  expectEq("mode3 pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | (1u << 4) | 3u;
  top.io_display_vcount = 1;
  top.io_display_dot = 2;
  top.io_display_bg2y = 1u << 8;
  top.io_vramScanReadData = 0x7c1f03e0;
  top.io_vramScanReadValid = 1;
  top.eval();
  expectEq("mode3 ignores second-frame bit vram address", top.io_vramScanAddr, 121);
  tick(top);
  tick(top);
  expectEq("mode3 ignores second-frame bit pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 3u;
  top.io_display_vcount = 0;
  bool mode3CacheFirstPixelSeen = false;
  bool mode3CacheSecondPixelSeen = false;
  for (int cycle = 0; cycle < 16 && !mode3CacheSecondPixelSeen; ++cycle) {
    top.io_display_dot = cycle;
    top.io_vramScanReadData = 0x7c0003e0;
    top.io_vramScanReadValid = cycle == 0 ? 1 : 0;
    tick(top);
    if (top.io_pixel_we && top.io_pixel_x == 0) {
      mode3CacheFirstPixelSeen = true;
      expectEq("mode3 cached low half data", top.io_pixel_data, expandRgb15(0x03e0));
    }
    if (top.io_pixel_we && top.io_pixel_x == 1) {
      mode3CacheSecondPixelSeen = true;
      expectEq("mode3 cached high half without vram valid", top.io_pixel_data, expandRgb15(0x7c00));
    }
  }
  expectEq("mode3 cached first pixel observed", mode3CacheFirstPixelSeen, true);
  expectEq("mode3 cached second pixel observed", mode3CacheSecondPixelSeen, true);

  initialize(top);
  top.io_display_dispcnt = 3u;
  top.io_display_vcount = 0;
  top.io_display_dot = 0;
  top.io_vramScanReadData = 0x7c1f03e0;
  top.io_vramScanReadValid = 1;
  top.eval();
  tick(top);
  tick(top);
  expectEq("mode3 bg2 disabled emits transparent scan pixel", top.io_pixel_we, 1);
  expectEq("mode3 bg2 disabled transparent layer", top.io_pixel_layer, 7);
  expectEq("mode3 bg2 disabled transparent x", top.io_pixel_x, 0);
  expectEq("mode3 bg2 disabled transparent y", top.io_pixel_y, 0);

  initialize(top);
  top.io_display_dispcnt = 0;
  top.io_display_vcount = 5;
  top.io_display_dot = 6;
  top.eval();
  tick(top);
  tick(top);
  expectEq("mode0 no bg emits transparent scan pixel", top.io_pixel_we, 1);
  expectEq("mode0 no bg transparent layer", top.io_pixel_layer, 7);
  expectEq("mode0 no bg transparent x", top.io_pixel_x, 6);
  expectEq("mode0 no bg transparent y", top.io_pixel_y, 5);

  initialize(top);
  top.io_display_dispcnt = 0;
  top.io_display_vcount = 0;
  top.io_display_dot = 239;
  top.eval();
  tick(top);
  top.io_display_dot = 240;
  top.eval();
  tick(top);
  expectEq("mode0 edge no bg emits delayed transparent scan pixel", top.io_pixel_we, 1);
  expectEq("mode0 edge no bg transparent layer", top.io_pixel_layer, 7);
  expectEq("mode0 edge no bg transparent x", top.io_pixel_x, 239);
  expectEq("mode0 edge no bg transparent y", top.io_pixel_y, 0);

  initialize(top);
  top.io_display_dispcnt = 1u << 7;
  top.io_display_vcount = 2;
  top.io_display_dot = 4;
  top.io_vramScanReadValid = 0;
  top.io_paletteScanReadValid = 0;
  top.eval();
  waitUntil(top, "forced blank pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("forced blank pixel x", top.io_pixel_x, 4);
  expectEq("forced blank pixel y", top.io_pixel_y, 2);
  expectEq("forced blank pixel data", top.io_pixel_data, expandRgb15(0x7fff));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 4u;
  top.io_display_vcount = 0;
  top.io_display_dot = 3;
  top.io_vramScanReadData = 0x05000000;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0x7c00001f;
  top.io_paletteScanReadValid = 1;
  top.eval();
  expectEq("mode4 vram address", top.io_vramScanAddr, 0);
  tick(top);
  expectEq("mode4 palette address", top.io_paletteScanAddr, 2);
  tick(top);
  expectEq("mode4 pixel we", top.io_pixel_we, 1);
  expectEq("mode4 pixel x", top.io_pixel_x, 3);
  expectEq("mode4 pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 4u;
  top.io_display_vcount = 0;
  top.io_display_dot = 0;
  top.io_vramScanReadData = 0x00000000;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0x03e0001f;
  top.io_paletteScanReadValid = 1;
  top.eval();
  expectEq("mode4 palette zero vram address", top.io_vramScanAddr, 0);
  tick(top);
  expectEq("mode4 palette zero palette address", top.io_paletteScanAddr, 0);
  tick(top);
  expectEq("mode4 palette zero pixel we", top.io_pixel_we, 1);
  expectEq("mode4 palette zero pixel data", top.io_pixel_data, expandRgb15(0x001f));
  expectEq("mode4 palette zero remains visible BG2 layer", top.io_pixel_layer, 2);

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 4u;
  top.io_display_vcount = 0;
  bool mode4CacheFirstPixelSeen = false;
  bool mode4CacheSecondPixelSeen = false;
  for (int cycle = 0; cycle < 16 && !mode4CacheSecondPixelSeen; ++cycle) {
    top.io_display_dot = cycle;
    top.io_vramScanReadData = 0x00000201;
    top.io_vramScanReadValid = cycle == 0 ? 1 : 0;
    top.io_paletteScanReadData = top.io_paletteScanAddr == 1 ? 0x00007c00 : 0x03e0001f;
    top.io_paletteScanReadValid = 1;
    tick(top);
    if (top.io_pixel_we && top.io_pixel_x == 0) {
      mode4CacheFirstPixelSeen = true;
      expectEq("mode4 cached byte0 data", top.io_pixel_data, expandRgb15(0x03e0));
    }
    if (top.io_pixel_we && top.io_pixel_x == 1) {
      mode4CacheSecondPixelSeen = true;
      expectEq("mode4 cached byte1 without vram valid", top.io_pixel_data, expandRgb15(0x7c00));
    }
  }
  expectEq("mode4 cached first pixel observed", mode4CacheFirstPixelSeen, true);
  expectEq("mode4 cached second pixel observed", mode4CacheSecondPixelSeen, true);

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 4u;
  top.io_display_bg2cnt = 1u << 6; // BG2 bitmap mosaic.
  top.io_display_mosaic = 1;
  top.io_display_vcount = 0;
  bool mode4MosaicFirstPixelSeen = false;
  bool mode4MosaicRepeatPixelSeen = false;
  bool mode4MosaicRepeatBeforeCache = false;
  for (int cycle = 0; cycle < 16 && !mode4MosaicRepeatPixelSeen; ++cycle) {
    top.io_display_dot = cycle;
    top.io_vramScanReadData = 0x00000001; // Source x0 palette index 1; x1 reuses source x0 under mosaic.
    top.io_vramScanReadValid = 1;
    top.io_paletteScanReadData = 0x03e0001f;
    top.io_paletteScanReadValid = mode4MosaicFirstPixelSeen ? 0 : 1;
    tick(top);
    if (top.io_pixel_we && top.io_pixel_x == 0) {
      mode4MosaicFirstPixelSeen = true;
      expectEq("mode4 mosaic x0 data", top.io_pixel_data, expandRgb15(0x03e0));
    }
    if (top.io_pixel_we && top.io_pixel_x == 1) {
      mode4MosaicRepeatPixelSeen = true;
      mode4MosaicRepeatBeforeCache = !mode4MosaicFirstPixelSeen;
      expectEq("mode4 mosaic x1 data without palette", top.io_pixel_data, expandRgb15(0x03e0));
    }
  }
  expectEq("mode4 mosaic first pixel observed", mode4MosaicFirstPixelSeen, true);
  expectEq("mode4 mosaic repeat pixel observed", mode4MosaicRepeatPixelSeen, true);
  expectEq("mode4 mosaic repeat waited for first cache", mode4MosaicRepeatBeforeCache, false);

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | (1u << 4) | 4u;
  top.io_display_vcount = 0;
  top.io_display_dot = 2;
  top.io_vramScanReadData = 0x00050000;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0x7c00001f;
  top.io_paletteScanReadValid = 1;
  top.eval();
  expectEq("mode4 second-frame vram address", top.io_vramScanAddr, 0x2800);
  tick(top);
  expectEq("mode4 second-frame palette address", top.io_paletteScanAddr, 2);
  tick(top);
  expectEq("mode4 second-frame pixel we", top.io_pixel_we, 1);
  expectEq("mode4 second-frame pixel x", top.io_pixel_x, 2);
  expectEq("mode4 second-frame pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 5u;
  top.io_display_vcount = 0;
  top.io_display_dot = 1;
  top.io_vramScanReadData = 0x7c00001f;
  top.io_vramScanReadValid = 1;
  top.eval();
  expectEq("mode5 high-half vram address", top.io_vramScanAddr, 0);
  tick(top);
  tick(top);
  expectEq("mode5 high-half pixel we", top.io_pixel_we, 1);
  expectEq("mode5 high-half pixel x", top.io_pixel_x, 1);
  expectEq("mode5 high-half pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 5u;
  top.io_display_vcount = 0;
  bool mode5CacheFirstPixelSeen = false;
  bool mode5CacheSecondPixelSeen = false;
  for (int cycle = 0; cycle < 16 && !mode5CacheSecondPixelSeen; ++cycle) {
    top.io_display_dot = cycle;
    top.io_vramScanReadData = 0x7c00001f;
    top.io_vramScanReadValid = cycle == 0 ? 1 : 0;
    tick(top);
    if (top.io_pixel_we && top.io_pixel_x == 0) {
      mode5CacheFirstPixelSeen = true;
      expectEq("mode5 cached low half data", top.io_pixel_data, expandRgb15(0x001f));
    }
    if (top.io_pixel_we && top.io_pixel_x == 1) {
      mode5CacheSecondPixelSeen = true;
      expectEq("mode5 cached high half without vram valid", top.io_pixel_data, expandRgb15(0x7c00));
    }
  }
  expectEq("mode5 cached first pixel observed", mode5CacheFirstPixelSeen, true);
  expectEq("mode5 cached second pixel observed", mode5CacheSecondPixelSeen, true);

  top.io_display_dispcnt = (1u << 10) | (1u << 4) | 5u;
  top.io_display_vcount = 10;
  top.io_display_dot = 4;
  top.io_display_bg2y = 10u << 8;
  top.io_vramScanReadData = 0x0000001f;
  top.io_vramScanReadValid = 1;
  top.eval();
  expectEq("mode5 second-frame vram address", top.io_vramScanAddr, 0x2800 + 802);
  tick(top);
  tick(top);
  expectEq("mode5 pixel we", top.io_pixel_we, 1);
  expectEq("mode5 pixel x", top.io_pixel_x, 4);
  expectEq("mode5 pixel data", top.io_pixel_data, expandRgb15(0x001f));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 5u;
  top.io_display_vcount = 0;
  top.io_display_dot = 160;
  top.io_vramScanReadData = 0x0000001f;
  top.io_vramScanReadValid = 1;
  top.eval();
  tick(top);
  tick(top);
  expectEq("mode5 x out of bounds emits transparent scan pixel", top.io_pixel_we, 1);
  expectEq("mode5 x out of bounds transparent layer", top.io_pixel_layer, 7);
  expectEq("mode5 x out of bounds transparent x", top.io_pixel_x, 160);
  expectEq("mode5 x out of bounds transparent y", top.io_pixel_y, 0);

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 5u;
  top.io_display_vcount = 128;
  top.io_display_dot = 0;
  top.io_display_bg2y = 128u << 8;
  top.io_vramScanReadData = 0x0000001f;
  top.io_vramScanReadValid = 1;
  top.eval();
  tick(top);
  tick(top);
  expectEq("mode5 y out of bounds emits transparent scan pixel", top.io_pixel_we, 1);
  expectEq("mode5 y out of bounds transparent layer", top.io_pixel_layer, 7);
  expectEq("mode5 y out of bounds transparent x", top.io_pixel_x, 0);
  expectEq("mode5 y out of bounds transparent y", top.io_pixel_y, 128);

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 3u;
  top.io_display_vcount = 0;
  top.io_display_dot = 0;
  top.io_display_bg2x = 5u << 8;
  top.io_display_bg2y = 1u << 8;
  top.io_vramScanReadData = 0x001f7c00;
  top.io_vramScanReadValid = 1;
  top.eval();
  expectEq("mode3 affine vram address", top.io_vramScanAddr, 122);
  tick(top);
  tick(top);
  expectEq("mode3 affine pixel we", top.io_pixel_we, 1);
  expectEq("mode3 affine screen x", top.io_pixel_x, 0);
  expectEq("mode3 affine screen y", top.io_pixel_y, 0);
  expectEq("mode3 affine pixel data", top.io_pixel_data, expandRgb15(0x001f));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 3u;
  top.io_display_vcount = 3;
  top.io_display_dot = 0;
  top.io_display_bg2x = 10u << 8; // DisplayRegs has already advanced the active line ref.
  top.io_display_bg2pb = 1u << 8;
  top.io_display_bg2pd = 0;
  top.io_vramScanReadData = 0x001f7c00;
  top.io_vramScanReadValid = 1;
  top.eval();
  expectEq("mode3 active ref does not double count PB by vcount", top.io_vramScanAddr, 5);

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 3u;
  top.io_display_bg2cnt = (1u << 6);
  top.io_display_mosaic = (1u << 4) | 1u;
  top.io_display_vcount = 3;
  top.io_display_dot = 3;
  top.io_display_bg2MosaicY = 2u << 8; // Active mosaic ref for the 2-line block covering line 3.
  top.io_vramScanReadData = 0x7c00001f;
  top.io_vramScanReadValid = 1;
  top.eval();
  expectEq("mode3 mosaic vram address", top.io_vramScanAddr, 241);
  tick(top);
  tick(top);
  expectEq("mode3 mosaic screen x", top.io_pixel_x, 3);
  expectEq("mode3 mosaic screen y", top.io_pixel_y, 3);
  expectEq("mode3 mosaic pixel data", top.io_pixel_data, expandRgb15(0x001f));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 3u;
  top.io_display_bg2cnt = 1u << 6; // BG2 bitmap mosaic.
  top.io_display_mosaic = 1;
  top.io_display_vcount = 0;
  bool mode3MosaicFirstPixelSeen = false;
  bool mode3MosaicRepeatPixelSeen = false;
  for (int cycle = 0; cycle < 16 && !mode3MosaicRepeatPixelSeen; ++cycle) {
    top.io_display_dot = cycle;
    top.io_vramScanReadData = cycle >= 2 ? 0x00007c00 : 0x000003e0;
    top.io_vramScanReadValid = 1;
    tick(top);
    if (top.io_pixel_we && top.io_pixel_x == 0) {
      mode3MosaicFirstPixelSeen = true;
      expectEq("mode3 mosaic cached x0 data", top.io_pixel_data, expandRgb15(0x03e0));
    }
    if (top.io_pixel_we && top.io_pixel_x == 1) {
      mode3MosaicRepeatPixelSeen = true;
      expectEq("mode3 mosaic cached x1 data", top.io_pixel_data, expandRgb15(0x03e0));
    }
  }
  expectEq("mode3 mosaic cached first pixel observed", mode3MosaicFirstPixelSeen, true);
  expectEq("mode3 mosaic cached repeat pixel observed", mode3MosaicRepeatPixelSeen, true);

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 3u;
  top.io_display_bg2cnt = (1u << 6);
  top.io_display_mosaic = 0;
  top.io_display_dot = 0;
  top.io_display_bg2x = 2u << 8;
  top.io_display_bg2MosaicX = 0;
  top.io_vramScanReadData = 0x7c00001f;
  top.io_vramScanReadValid = 1;
  top.eval();
  expectEq("mode3 zero-size mosaic ref vram address", top.io_vramScanAddr, 0);
  tick(top);
  tick(top);
  expectEq("mode3 zero-size mosaic ref pixel data", top.io_pixel_data, expandRgb15(0x001f));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 3u;
  top.io_display_vcount = 0;
  top.io_display_dot = 0;
  top.io_display_bldcnt = (2u << 6) | (1u << 2);
  top.io_display_bldy = 16;
  top.io_vramScanReadData = 0x00000000;
  top.io_vramScanReadValid = 1;
  top.eval();
  tick(top);
  expectEq("mode3 raw color before merge", top.io_pixel_color15, 0x0000);
  expectEq("mode3 raw pixel data", top.io_pixel_data, expandRgb15(0x0000));

  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (2u << 8); // screen block 2, char block 0, 4bpp, 256x256.
  top.io_display_bldcnt = 0;
  top.io_display_bldy = 0;
  top.io_display_bg0hofs = 0;
  top.io_display_bg0vofs = 0;
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode0 map address", [&] { return top.io_vramScanAddr == 0x400; });
  expectEq("mode0 map address", top.io_vramScanAddr, 0x400);

  top.io_vramScanReadData = 0x00002001; // tile 1, palette bank 2.
  waitUntil(top, "mode0 tile address", [&] { return top.io_vramScanAddr == 8; });
  expectEq("mode0 tile address", top.io_vramScanAddr, 8);

  top.io_vramScanReadData = 0x00000005; // first pixel color index 5.
  waitUntil(top, "mode0 palette address", [&] { return top.io_paletteScanAddr == 0x12; });
  expectEq("mode0 palette address", top.io_paletteScanAddr, 0x12);

  top.io_paletteScanReadData = 0x7c00001f;
  waitUntil(top, "mode0 pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode0 pixel we", top.io_pixel_we, 1);
  expectEq("mode0 pixel x", top.io_pixel_x, 0);
  expectEq("mode0 pixel y", top.io_pixel_y, 0);
  expectEq("mode0 pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (2u << 8); // screen block 2, char block 0, 4bpp, 256x256.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  bool firstCachedPixelSeen = false;
  auto driveMode0CachedColor = [&] {
    if (top.io_pixel_we && top.io_pixel_x == 0) {
      firstCachedPixelSeen = true;
    }
    if (top.io_vramScanAddr == 0x400) {
      top.io_vramScanReadData = 0x00000001; // tile 1, palette bank 0.
      top.io_vramScanReadValid = 1;
    } else if (top.io_vramScanAddr == 8) {
      top.io_vramScanReadData = 0x00000043; // x0 index 3, x1 index 4 from the same color word.
      top.io_vramScanReadValid = firstCachedPixelSeen ? 0 : 1;
    } else {
      top.io_vramScanReadData = 0;
      top.io_vramScanReadValid = 1;
    }
    top.io_paletteScanReadData = top.io_paletteScanAddr == 2 ? 0x00007c00 : 0x03e0001f;
    top.io_paletteScanReadValid = 1;
  };
  waitUntilDriven(top, "mode0 cached color first pixel", driveMode0CachedColor, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 0;
  });
  expectEq("mode0 cached color first pixel data", top.io_pixel_data, expandRgb15(0x03e0));
  waitUntilDriven(top, "mode0 cached color second pixel without vram valid", driveMode0CachedColor, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 1;
  });
  expectEq("mode0 cached color second pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (2u << 8); // screen block 2, char block 0, 4bpp, 256x256.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode0 hflip map address", [&] { return top.io_vramScanAddr == 0x400; });
  top.io_vramScanReadData = 0x00000401; // tile 1, horizontal flip.
  waitUntil(top, "mode0 hflip tile address", [&] { return top.io_vramScanAddr == 8; });
  top.io_vramScanReadData = 0x50000000; // flipped source x7 uses high nibble of byte lane 3, color index 5.
  waitUntil(top, "mode0 hflip palette address", [&] { return top.io_paletteScanAddr == 2; });
  top.io_paletteScanReadData = 0x7c00001f;
  waitUntil(top, "mode0 hflip pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode0 hflip pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (2u << 8); // screen block 2, char block 0, 4bpp, 256x256.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode0 vflip map address", [&] { return top.io_vramScanAddr == 0x400; });
  top.io_vramScanReadData = 0x00000801; // tile 1, vertical flip.
  waitUntil(top, "mode0 vflip tile address", [&] { return top.io_vramScanAddr == 15; });
  top.io_vramScanReadData = 0x00000005; // flipped source y7, x0 uses color index 5.
  waitUntil(top, "mode0 vflip palette address", [&] { return top.io_paletteScanAddr == 2; });
  top.io_paletteScanReadData = 0x7c00001f;
  waitUntil(top, "mode0 vflip pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode0 vflip pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 8) | (1u << 9);
  top.io_display_bg0cnt = 3u | (2u << 8); // BG0 enabled but lower display priority.
  top.io_display_bg1cnt = 0u | (3u << 8); // BG1 has the highest display priority.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode0 bg priority map address", [&] { return top.io_vramScanAddr == 0x600; });
  expectEq("mode0 bg priority map address", top.io_vramScanAddr, 0x600);
  top.io_vramScanReadData = 0x00000001; // BG1 tile 1, palette bank 0.
  waitUntil(top, "mode0 bg priority tile address", [&] { return top.io_vramScanAddr == 8; });
  top.io_vramScanReadData = 0x00000003;
  waitUntil(top, "mode0 bg priority palette address", [&] { return top.io_paletteScanAddr == 1; });
  top.io_paletteScanReadData = 0x03e0001f;
  waitUntil(top, "mode0 bg priority pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode0 bg priority pixel priority", top.io_pixel_priority, 0);
  expectEq("mode0 bg priority pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (1u << 6) | (2u << 8); // BG0 mosaic, screen block 2, char block 0, 4bpp.
  top.io_display_mosaic = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  bool firstMosaicPixelSeen = false;
  bool secondMosaicSourceSeen = false;
  bool earlyMosaicRepeatPixel = false;
  auto driveMode0Mosaic = [&] {
    if (top.io_pixel_we && top.io_pixel_x == 0) {
      firstMosaicPixelSeen = true;
    }
    if (firstMosaicPixelSeen && top.io_pixel_we && top.io_pixel_x == 1 && !secondMosaicSourceSeen) {
      earlyMosaicRepeatPixel = true;
    }
    if (top.io_vramScanAddr == 0x400) {
      top.io_vramScanReadData = firstMosaicPixelSeen ? 0x00000002 : 0x00000001;
    } else if (top.io_vramScanAddr == 8) {
      top.io_vramScanReadData = 0x00000001; // First source tile returns visible palette index 1.
    } else if (top.io_vramScanAddr == 0x10) {
      top.io_vramScanReadData = 0x00000002; // Repeated pixel still waits for the second source tile.
      if (firstMosaicPixelSeen) {
        secondMosaicSourceSeen = true;
      }
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_vramScanReadValid =
        !firstMosaicPixelSeen || top.io_vramScanAddr == 0x400 || top.io_vramScanAddr == 0x10;
    top.io_paletteScanReadData = 0x03e0001f;
    top.io_paletteScanReadValid = firstMosaicPixelSeen ? 0 : 1;
  };
  waitUntilDriven(top, "mode0 mosaic pixel x0", driveMode0Mosaic, [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 0; });
  expectEq("mode0 mosaic pixel x0 data", top.io_pixel_data, expandRgb15(0x03e0));
  waitUntilDriven(top, "mode0 mosaic pixel x1", driveMode0Mosaic, [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 1; });
  expectEq("mode0 mosaic second source observed", secondMosaicSourceSeen, true);
  expectEq("mode0 mosaic x1 waited for source", earlyMosaicRepeatPixel, false);
  expectEq("mode0 mosaic pixel x1 data after source fetch", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (1u << 6) | (2u << 8); // BG0 mosaic, screen block 2, char block 0, 4bpp.
  top.io_display_mosaic = 1u << 4;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode0VerticalMosaic = [&] {
    if (top.io_vramScanAddr == 0x400) {
      top.io_vramScanReadData = 0x00000001; // Tile 1, palette bank 0.
    } else if (top.io_vramScanAddr == 8) {
      top.io_vramScanReadData = 0x00000005; // Source y0 is index 5; y1 would read a different word without mosaic.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x7c00001f;
  };
  waitUntilDrivenFor(top, "mode0 vertical mosaic pixel y1", driveMode0VerticalMosaic, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 0 && top.io_pixel_y == 1;
  }, 4096);
  expectEq("mode0 vertical mosaic pixel y1 data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (1u << 6) | (2u << 8); // BG0 mosaic, screen block 2, char block 0, 4bpp.
  top.io_display_mosaic = 6; // Seven-pixel horizontal mosaic groups leave x239 inside a repeat run.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode0HorizontalMosaicLineReset = [&] {
    if (top.io_vramScanAddr >= 0x400 && top.io_vramScanAddr < 0x420) {
      top.io_vramScanReadData = 0x00010001; // Tile 1 for all map entries on the first line.
    } else if (top.io_vramScanAddr == 8) {
      top.io_vramScanReadData = 0x00000001; // Line 0 source row: palette index 1.
    } else if (top.io_vramScanAddr == 9) {
      top.io_vramScanReadData = 0x00000002; // Line 1 source row: palette index 2.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = top.io_paletteScanAddr == 1 ? 0x00007c00 : 0x03e0001f;
  };
  waitUntilDrivenFor(top, "mode0 horizontal mosaic resets at new line", driveMode0HorizontalMosaicLineReset, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 0 && top.io_pixel_y == 1;
  }, 20000);
  expectEq("mode0 horizontal mosaic line reset data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (1u << 6) | (2u << 8); // BG0 mosaic, screen block 2, char block 0, 4bpp.
  top.io_display_mosaic = 1u << 4; // Vertical mosaic makes line 1 reuse source row 0.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  bool line0EndSeen = false;
  bool line1ColorBlocked = false;
  bool earlyLine1PixelFromCache = false;
  bool releaseLine1Color = false;
  int line1ColorBlockCycles = 0;
  auto driveMode0LineCacheInvalidation = [&] {
    if (top.io_pixel_we && top.io_pixel_x == 239 && top.io_pixel_y == 0) {
      line0EndSeen = true;
    }
    top.io_vramScanReadValid = 1;
    if (top.io_vramScanAddr >= 0x400 && top.io_vramScanAddr < 0x420) {
      top.io_vramScanReadData = 0x00010001;
    } else if (top.io_vramScanAddr == 8) {
      top.io_vramScanReadData = 0x00000001;
      if (line0EndSeen && !releaseLine1Color) {
        top.io_vramScanReadValid = 0;
        line1ColorBlocked = true;
        ++line1ColorBlockCycles;
        if (line1ColorBlockCycles >= 4) {
          releaseLine1Color = true;
        }
      }
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
    if (line0EndSeen && line1ColorBlocked && !releaseLine1Color && top.io_pixel_we && top.io_pixel_x == 0 &&
        top.io_pixel_y == 1) {
      earlyLine1PixelFromCache = true;
    }
  };
  waitUntilDrivenFor(top, "mode0 line cache invalidates at new line", driveMode0LineCacheInvalidation, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 0 && top.io_pixel_y == 1;
  }, 20000);
  expectEq("mode0 line cache blocked color fetch", line1ColorBlocked, true);
  expectEq("mode0 line cache no early pixel", earlyLine1PixelFromCache, false);
  expectEq("mode0 line cache pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (2u << 8); // screen block 2, char block 0, 4bpp, 256x256.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode0 transparent map address", [&] { return top.io_vramScanAddr == 0x400; });
  top.io_vramScanReadData = 0x00000001; // tile 1, palette bank 0.
  waitUntil(top, "mode0 transparent tile address", [&] { return top.io_vramScanAddr == 8; });
  top.io_vramScanReadData = 0x00000000; // color index 0 is transparent.
  waitUntil(top, "mode0 transparent scan pixel", [&] { return top.io_pixel_we == 1; });
  expectEq("mode0 transparent scan layer", top.io_pixel_layer, 7);
  expectEq("mode0 transparent scan x", top.io_pixel_x, 0);

  initialize(top);
  top.io_display_dispcnt = (1u << 8) | (1u << 9);
  top.io_display_bg0cnt = 0u | (2u << 8); // Top BG0 uses transparent color index 0.
  top.io_display_bg1cnt = 1u | (3u << 8); // BG1 is the next priority layer.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode0TransparentFallback = [&] {
    if (top.io_vramScanAddr == 0x400) {
      top.io_vramScanReadData = 0x00000001; // BG0 tile 1.
    } else if (top.io_vramScanAddr == 0x600) {
      top.io_vramScanReadData = 0x00000002; // BG1 tile 2.
    } else if (top.io_vramScanAddr == 8) {
      top.io_vramScanReadData = 0x00000000; // BG0 transparent pixel.
    } else if (top.io_vramScanAddr == 16) {
      top.io_vramScanReadData = 0x00000003; // BG1 visible pixel, palette index 3.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
  };
  waitUntilDriven(top, "mode0 transparent fallback pixel", driveMode0TransparentFallback, [&] { return top.io_pixel_we == 1; });
  expectEq("mode0 transparent fallback priority", top.io_pixel_priority, 1);
  expectEq("mode0 transparent fallback data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 8) | (1u << 9);
  top.io_display_bg0cnt = 0u | (2u << 8); // BG0 wins the equal-priority tie but is transparent.
  top.io_display_bg1cnt = 0u | (3u << 8); // BG1 is the equal-priority fallback.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode0EqualPriorityFallback = [&] {
    if (top.io_vramScanAddr == 0x400) {
      top.io_vramScanReadData = 0x00000001; // BG0 tile 1.
    } else if (top.io_vramScanAddr == 0x600) {
      top.io_vramScanReadData = 0x00000002; // BG1 tile 2.
    } else if (top.io_vramScanAddr == 8) {
      top.io_vramScanReadData = 0x00000000; // BG0 transparent pixel.
    } else if (top.io_vramScanAddr == 16) {
      top.io_vramScanReadData = 0x00000003; // BG1 visible pixel, palette index 3.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
  };
  waitUntilDriven(top, "mode0 equal-priority transparent fallback pixel", driveMode0EqualPriorityFallback, [&] {
    return top.io_pixel_we == 1;
  });
  expectEq("mode0 equal-priority fallback priority", top.io_pixel_priority, 0);
  expectEq("mode0 equal-priority fallback layer", top.io_pixel_layer, 1);
  expectEq("mode0 equal-priority fallback data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 8) | (1u << 9) | (1u << 10);
  top.io_display_bg0cnt = 0u | (2u << 8); // BG0 priority 0, screen block 2.
  top.io_display_bg1cnt = 1u | (3u << 8); // BG1 priority 1, screen block 3.
  top.io_display_bg2cnt = 2u | (4u << 8); // BG2 priority 2, screen block 4.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode0MultiBgLayers = [&] {
    switch (top.io_vramScanAddr) {
      case 0x400:
        top.io_vramScanReadData = 0x00000001; // BG0 tile 1.
        break;
      case 0x600:
        top.io_vramScanReadData = 0x00000002; // BG1 tile 2.
        break;
      case 0x800:
        top.io_vramScanReadData = 0x00000003; // BG2 tile 3.
        break;
      case 8:
        top.io_vramScanReadData = 0x00000001; // BG0 palette index 1.
        break;
      case 16:
        top.io_vramScanReadData = 0x00000002; // BG1 palette index 2.
        break;
      case 24:
        top.io_vramScanReadData = 0x00000003; // BG2 palette index 3.
        break;
      default:
        top.io_vramScanReadData = 0;
        break;
    }
    top.io_paletteScanReadData = top.io_paletteScanAddr == 0 ? 0x001f0000 : 0x7c0003e0;
  };
  waitUntilDrivenFor(top, "mode0 emits all merge-visible BG layers", driveMode0MultiBgLayers, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 0;
  }, 4096);
  expectEq("mode0 multi-bg primary layer", top.io_pixel_layer, 0);
  expectEq("mode0 multi-bg primary color", top.io_pixel_data, expandRgb15(0x001f));
  expectEq("mode0 bg0 merge lane valid", top.io_bgPixels_0_we, 1);
  expectEq("mode0 bg0 merge lane color", top.io_bgPixels_0_color15, 0x001f);
  expectEq("mode0 bg0 merge lane priority", top.io_bgPixels_0_priority, 0);
  expectEq("mode0 bg1 merge lane valid", top.io_bgPixels_1_we, 1);
  expectEq("mode0 bg1 merge lane color", top.io_bgPixels_1_color15, 0x03e0);
  expectEq("mode0 bg1 merge lane priority", top.io_bgPixels_1_priority, 1);
  expectEq("mode0 bg2 merge lane valid", top.io_bgPixels_2_we, 1);
  expectEq("mode0 bg2 merge lane color", top.io_bgPixels_2_color15, 0x7c00);
  expectEq("mode0 bg2 merge lane priority", top.io_bgPixels_2_priority, 2);
  expectEq("mode0 bg3 merge lane invalid", top.io_bgPixels_3_we, 0);

  top.io_display_dispcnt = 0;
  top.eval();
  tick(top);
  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (2u << 8);
  top.io_display_bldcnt = (3u << 6) | 1u;
  top.io_display_bldy = 16;
  top.io_display_bg0hofs = 0;
  top.io_display_bg0vofs = 0;
  top.io_vramScanReadData = 0x00002001;
  top.io_paletteScanReadData = 0x00007fff;
  waitUntil(top, "mode0 darken pixel we", [&] { return top.io_pixel_we == 1 && top.io_pixel_color15 == 0x7fff; });
  expectEq("mode0 raw color before merge", top.io_pixel_color15, 0x7fff);
  expectEq("mode0 raw pixel data", top.io_pixel_data, expandRgb15(0x7fff));
  top.io_display_bldcnt = 0;
  top.io_display_bldy = 0;

  top.io_display_dispcnt = 0;
  top.eval();
  tick(top);

  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (1u << 14) | (6u << 8); // 512x256, screen block 6.
  top.io_display_bg0hofs = 256;
  top.io_display_bg0vofs = 0;
  top.io_vramScanReadData = 0;
  top.eval();
  waitUntil(top, "mode0 size1 map address", [&] { return top.io_vramScanAddr == 0xe00; });
  expectEq("mode0 size1 map address", top.io_vramScanAddr, 0xe00);

  top.io_display_dispcnt = 0;
  top.eval();
  tick(top);

  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (2u << 14) | (7u << 8); // 256x512, screen block 7.
  top.io_display_bg0hofs = 0;
  top.io_display_bg0vofs = 256;
  top.io_vramScanReadData = 0;
  top.eval();
  waitUntil(top, "mode0 size2 map address", [&] { return top.io_vramScanAddr == 0x1000; });
  expectEq("mode0 size2 map address", top.io_vramScanAddr, 0x1000);

  top.io_display_dispcnt = 0;
  top.eval();
  tick(top);

  top.io_display_dispcnt = (1u << 8);
  top.io_display_bg0cnt = (3u << 14) | (8u << 8); // 512x512, screen block 8.
  top.io_display_bg0hofs = 256;
  top.io_display_bg0vofs = 256;
  top.io_vramScanReadData = 0;
  top.eval();
  waitUntil(top, "mode0 size3 map address", [&] { return top.io_vramScanAddr == 0x1600; });
  expectEq("mode0 size3 map address", top.io_vramScanAddr, 0x1600);

  top.io_display_dispcnt = 0;
  top.eval();
  tick(top);

  top.io_display_dispcnt = (1u << 9);
  top.io_display_bg1cnt = (1u << 2) | (3u << 8); // BG1: char block 1, screen block 3, 4bpp.
  top.io_display_bg1hofs = 0;
  top.io_display_bg1vofs = 0;
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode0 bg1 map address", [&] { return top.io_vramScanAddr == 0x600; });
  expectEq("mode0 bg1 map address", top.io_vramScanAddr, 0x600);

  top.io_vramScanReadData = 0x00001004; // tile 4, palette bank 1.
  waitUntil(top, "mode0 bg1 tile address", [&] { return top.io_vramScanAddr == 0x1020; });
  expectEq("mode0 bg1 tile address", top.io_vramScanAddr, 0x1020);

  top.io_vramScanReadData = 0x00000006; // first pixel color index 6.
  waitUntil(top, "mode0 bg1 palette address", [&] { return top.io_paletteScanAddr == 0x0b; });
  expectEq("mode0 bg1 palette address", top.io_paletteScanAddr, 0x0b);

  top.io_paletteScanReadData = 0x03e0001f;
  waitUntil(top, "mode0 bg1 pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode0 bg1 pixel we", top.io_pixel_we, 1);
  expectEq("mode0 bg1 pixel x", top.io_pixel_x, 0);
  expectEq("mode0 bg1 pixel y", top.io_pixel_y, 0);
  expectEq("mode0 bg1 pixel data", top.io_pixel_data, expandRgb15(0x001f));

  top.io_display_dispcnt = 0;
  top.eval();
  tick(top);

  top.io_display_dispcnt = (1u << 10);
  top.io_display_bg2cnt = (2u << 2) | (4u << 8); // BG2 mode 0 fallback: char block 2, screen block 4.
  top.io_display_bg2hofs = 0;
  top.io_display_bg2vofs = 0;
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode0 bg2 map address", [&] { return top.io_vramScanAddr == 0x800; });
  expectEq("mode0 bg2 map address", top.io_vramScanAddr, 0x800);

  top.io_vramScanReadData = 0x00000008; // tile 8, palette bank 0.
  waitUntil(top, "mode0 bg2 tile address", [&] { return top.io_vramScanAddr == 0x2040; });
  expectEq("mode0 bg2 tile address", top.io_vramScanAddr, 0x2040);

  top.io_vramScanReadData = 0x00000003; // first pixel color index 3.
  waitUntil(top, "mode0 bg2 palette address", [&] { return top.io_paletteScanAddr == 1; });
  expectEq("mode0 bg2 palette address", top.io_paletteScanAddr, 1);

  top.io_paletteScanReadData = 0x03e0001f;
  waitUntil(top, "mode0 bg2 pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode0 bg2 pixel we", top.io_pixel_we, 1);
  expectEq("mode0 bg2 pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  top.io_display_dispcnt = 0;
  top.eval();
  tick(top);

  top.io_display_dispcnt = (1u << 11);
  top.io_display_bg3cnt = (5u << 8); // BG3 mode 0 fallback: screen block 5, char block 0.
  top.io_display_bg3hofs = 0;
  top.io_display_bg3vofs = 0;
  top.io_vramScanReadData = 0;
  top.eval();
  waitUntil(top, "mode0 bg3 map address", [&] { return top.io_vramScanAddr == 0xa00; });
  expectEq("mode0 bg3 map address", top.io_vramScanAddr, 0xa00);

  top.io_vramScanReadData = 0x00000001; // tile 1, palette bank 0.
  waitUntil(top, "mode0 bg3 tile address", [&] { return top.io_vramScanAddr == 8; });
  expectEq("mode0 bg3 tile address", top.io_vramScanAddr, 8);

  top.io_display_dispcnt = 0;
  top.eval();
  tick(top);

  top.io_display_dispcnt = (1u << 8) | 1u;
  top.io_display_bg0cnt = (1u << 7) | (24u << 8); // mode1 BG0, 8bpp, screen block 24.
  top.io_display_bg0hofs = 0;
  top.io_display_bg0vofs = 0;
  top.io_display_vcount = 0;
  top.io_display_dot = 0;
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode1 bg0 map address", [&] { return top.io_vramScanAddr == 0x3000; });
  expectEq("mode1 bg0 map address", top.io_vramScanAddr, 0x3000);

  top.io_vramScanReadData = 0x00000002; // tile 2.
  waitUntil(top, "mode1 bg0 8bpp tile address", [&] { return top.io_vramScanAddr == 0x20; });
  expectEq("mode1 bg0 8bpp tile address", top.io_vramScanAddr, 0x20);

  top.io_vramScanReadData = 0x00000007; // first pixel palette index 7.
  waitUntil(top, "mode1 bg0 8bpp palette address", [&] { return top.io_paletteScanAddr == 3; });
  expectEq("mode1 bg0 8bpp palette address", top.io_paletteScanAddr, 3);

  top.io_paletteScanReadData = 0x03e07c00;
  waitUntil(top, "mode1 bg0 8bpp pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode1 bg0 8bpp pixel we", top.io_pixel_we, 1);
  expectEq("mode1 bg0 8bpp pixel data", top.io_pixel_data, expandRgb15(0x03e0));
  expectEq("mode1 bg0 8bpp pixel x0", top.io_pixel_x, 0);

  top.io_vramScanReadData = 0x00000002; // Same tile for x=1.
  waitUntil(top, "mode1 bg0 8bpp x1 tile address", [&] { return top.io_vramScanAddr == 0x20; });
  expectEq("mode1 bg0 8bpp x1 tile address", top.io_vramScanAddr, 0x20);

  top.io_vramScanReadData = 0x04030201; // x=1 uses byte lane 1, palette index 2.
  waitUntil(top, "mode1 bg0 8bpp x1 palette address", [&] { return top.io_paletteScanAddr == 1; });
  expectEq("mode1 bg0 8bpp x1 palette address", top.io_paletteScanAddr, 1);

  top.io_paletteScanReadData = 0x7c00001f;
  waitUntil(top, "mode1 bg0 8bpp pixel x1 we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode1 bg0 8bpp pixel x1 we", top.io_pixel_we, 1);
  expectEq("mode1 bg0 8bpp pixel x1", top.io_pixel_x, 1);
  expectEq("mode1 bg0 8bpp pixel x1 data", top.io_pixel_data, expandRgb15(0x001f));

  top.io_vramScanReadData = 0x00000002; // Same tile for x=2.
  waitUntil(top, "mode1 bg0 8bpp x2 tile address", [&] { return top.io_vramScanAddr == 0x20; });
  expectEq("mode1 bg0 8bpp x2 tile address", top.io_vramScanAddr, 0x20);

  top.io_vramScanReadData = 0x04030201; // x=2 uses byte lane 2, palette index 3.
  waitUntil(top, "mode1 bg0 8bpp x2 palette address", [&] { return top.io_paletteScanAddr == 1; });
  expectEq("mode1 bg0 8bpp x2 palette address", top.io_paletteScanAddr, 1);

  top.io_paletteScanReadData = 0x03e0001f;
  waitUntil(top, "mode1 bg0 8bpp pixel x2 we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode1 bg0 8bpp pixel x2 we", top.io_pixel_we, 1);
  expectEq("mode1 bg0 8bpp pixel x2", top.io_pixel_x, 2);
  expectEq("mode1 bg0 8bpp pixel x2 data", top.io_pixel_data, expandRgb15(0x03e0));

  top.io_vramScanReadData = 0x00000002; // Same tile for x=3.
  waitUntil(top, "mode1 bg0 8bpp x3 tile address", [&] { return top.io_vramScanAddr == 0x20; });
  expectEq("mode1 bg0 8bpp x3 tile address", top.io_vramScanAddr, 0x20);

  top.io_vramScanReadData = 0x04030201; // x=3 uses byte lane 3, palette index 4.
  waitUntil(top, "mode1 bg0 8bpp x3 palette address", [&] { return top.io_paletteScanAddr == 2; });
  expectEq("mode1 bg0 8bpp x3 palette address", top.io_paletteScanAddr, 2);

  top.io_paletteScanReadData = 0x001f7c00;
  waitUntil(top, "mode1 bg0 8bpp pixel x3 we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode1 bg0 8bpp pixel x3 we", top.io_pixel_we, 1);
  expectEq("mode1 bg0 8bpp pixel x3", top.io_pixel_x, 3);
  expectEq("mode1 bg0 8bpp pixel x3 data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 8) | 1u;
  top.io_display_bg0cnt = (1u << 7) | (24u << 8); // mode1 BG0, 8bpp, screen block 24.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode1 bg0 8bpp hflip map address", [&] { return top.io_vramScanAddr == 0x3000; });
  top.io_vramScanReadData = 0x00000402; // Tile 2, horizontal flip.
  waitUntil(top, "mode1 bg0 8bpp hflip tile address", [&] { return top.io_vramScanAddr == 33; });
  top.io_vramScanReadData = 0x05000000; // flipped source x7 uses byte lane 3, palette index 5.
  waitUntil(top, "mode1 bg0 8bpp hflip palette address", [&] { return top.io_paletteScanAddr == 2; });
  top.io_paletteScanReadData = 0x7c00001f;
  waitUntil(top, "mode1 bg0 8bpp hflip pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode1 bg0 8bpp hflip pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 8) | 1u;
  top.io_display_bg0cnt = (1u << 7) | (24u << 8); // mode1 BG0, 8bpp, screen block 24.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode1 bg0 8bpp vflip map address", [&] { return top.io_vramScanAddr == 0x3000; });
  top.io_vramScanReadData = 0x00000802; // Tile 2, vertical flip.
  waitUntil(top, "mode1 bg0 8bpp vflip tile address", [&] { return top.io_vramScanAddr == 46; });
  top.io_vramScanReadData = 0x00000005; // flipped source y7, x0 uses palette index 5.
  waitUntil(top, "mode1 bg0 8bpp vflip palette address", [&] { return top.io_paletteScanAddr == 2; });
  top.io_paletteScanReadData = 0x7c00001f;
  waitUntil(top, "mode1 bg0 8bpp vflip pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode1 bg0 8bpp vflip pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 8) | 1u;
  top.io_display_bg0cnt = (1u << 7) | (24u << 8); // mode1 BG0, 8bpp, screen block 24.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode1 bg0 8bpp transparent map address", [&] { return top.io_vramScanAddr == 0x3000; });
  top.io_vramScanReadData = 0x00000002; // Tile 2.
  waitUntil(top, "mode1 bg0 8bpp transparent tile address", [&] { return top.io_vramScanAddr == 0x20; });
  top.io_vramScanReadData = 0x00000000; // 8bpp color index 0 is transparent.
  waitUntil(top, "mode1 bg0 8bpp transparent scan pixel", [&] { return top.io_pixel_we == 1; });
  expectEq("mode1 bg0 8bpp transparent scan layer", top.io_pixel_layer, 7);
  expectEq("mode1 bg0 8bpp transparent scan x", top.io_pixel_x, 0);

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 1u;
  top.io_display_bg2cnt = (2u << 2) | (4u << 8); // Mode 1 BG2 affine fallback: char block 2, screen block 4.
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode1 bg2 affine map address", [&] { return top.io_vramScanAddr == 0x800; });
  expectEq("mode1 bg2 affine map address", top.io_vramScanAddr, 0x800);

  top.io_vramScanReadData = 0x00000006; // Tile 6 in affine byte map lane 0.
  waitUntil(top, "mode1 bg2 affine tile address", [&] { return top.io_vramScanAddr == 0x2060; });
  expectEq("mode1 bg2 affine tile address", top.io_vramScanAddr, 0x2060);

  top.io_vramScanReadData = 0x00000007; // First 8bpp pixel has palette index 7.
  waitUntil(top, "mode1 bg2 affine palette address", [&] { return top.io_paletteScanAddr == 3; });
  expectEq("mode1 bg2 affine palette address", top.io_paletteScanAddr, 3);

  top.io_paletteScanReadData = 0x03e0001f;
  waitUntil(top, "mode1 bg2 affine pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode1 bg2 affine pixel we", top.io_pixel_we, 1);
  expectEq("mode1 bg2 affine pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 8) | (1u << 10) | 1u;
  top.io_display_bg0cnt = 3u | (2u << 8); // BG0 regular is enabled but lower priority.
  top.io_display_bg2cnt = 0u | (2u << 2) | (4u << 8); // BG2 affine has the highest priority.
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode1 bg2 priority map address", [&] { return top.io_vramScanAddr == 0x800; });
  expectEq("mode1 bg2 priority map address", top.io_vramScanAddr, 0x800);
  top.io_vramScanReadData = 0x00000006;
  waitUntil(top, "mode1 bg2 priority tile address", [&] { return top.io_vramScanAddr == 0x2060; });
  top.io_vramScanReadData = 0x00000007;
  waitUntil(top, "mode1 bg2 priority palette address", [&] { return top.io_paletteScanAddr == 3; });
  top.io_paletteScanReadData = 0x03e0001f;
  waitUntil(top, "mode1 bg2 priority pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode1 bg2 priority pixel priority", top.io_pixel_priority, 0);
  expectEq("mode1 bg2 priority pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 8) | (1u << 10) | 1u;
  top.io_display_bg0cnt = 3u | (2u << 8); // BG0 regular is lower priority fallback.
  top.io_display_bg2cnt = 0u | (2u << 2) | (4u << 8); // BG2 affine is top but transparent.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode1AffineTransparentFallback = [&] {
    if (top.io_vramScanAddr == 0x800) {
      top.io_vramScanReadData = 0x00000006; // BG2 affine tile 6.
    } else if (top.io_vramScanAddr == 0x2060) {
      top.io_vramScanReadData = 0x00000000; // BG2 transparent palette index 0.
    } else if (top.io_vramScanAddr == 0x400) {
      top.io_vramScanReadData = 0x00000001; // BG0 regular tile 1.
    } else if (top.io_vramScanAddr == 8) {
      top.io_vramScanReadData = 0x00000003; // BG0 visible palette index 3.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
  };
  waitUntilDriven(top, "mode1 affine transparent regular fallback pixel", driveMode1AffineTransparentFallback, [&] {
    return top.io_pixel_we == 1;
  });
  expectEq("mode1 affine regular fallback priority", top.io_pixel_priority, 3);
  expectEq("mode1 affine regular fallback layer", top.io_pixel_layer, 0);
  expectEq("mode1 affine regular fallback data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 8) | (1u << 10) | 1u;
  top.io_display_bg0cnt = 3u | (2u << 8); // BG0 regular is lower priority fallback.
  top.io_display_bg2cnt = 0u | (2u << 2) | (4u << 8); // BG2 affine is top but out of bounds.
  top.io_display_bg2x = 200u << 8;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode1AffineOutOfBoundsFallback = [&] {
    if (top.io_vramScanAddr == 0x400) {
      top.io_vramScanReadData = 0x00000001; // BG0 regular tile 1.
    } else if (top.io_vramScanAddr == 8) {
      top.io_vramScanReadData = 0x00000003; // BG0 visible palette index 3.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
  };
  waitUntilDriven(top, "mode1 affine out-of-bounds regular fallback pixel", driveMode1AffineOutOfBoundsFallback, [&] {
    return top.io_pixel_we == 1;
  });
  expectEq("mode1 affine out-of-bounds regular fallback priority", top.io_pixel_priority, 3);
  expectEq("mode1 affine out-of-bounds regular fallback layer", top.io_pixel_layer, 0);
  expectEq("mode1 affine out-of-bounds regular fallback data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 2u;
  top.io_display_bg2cnt = (2u << 2) | (4u << 8); // BG2 affine: char block 2, screen block 4, 128x128.
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode2 bg2 map address", [&] { return top.io_vramScanAddr == 0x800; });
  expectEq("mode2 bg2 map address", top.io_vramScanAddr, 0x800);

  top.io_vramScanReadData = 0x00000006; // Tile 6 in affine byte map lane 0.
  waitUntil(top, "mode2 bg2 tile address", [&] { return top.io_vramScanAddr == 0x2060; });
  expectEq("mode2 bg2 tile address", top.io_vramScanAddr, 0x2060);

  top.io_vramScanReadData = 0x00000007; // First 8bpp pixel has palette index 7.
  waitUntil(top, "mode2 bg2 palette address", [&] { return top.io_paletteScanAddr == 3; });
  expectEq("mode2 bg2 palette address", top.io_paletteScanAddr, 3);

  top.io_paletteScanReadData = 0x03e0001f;
  waitUntil(top, "mode2 bg2 pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode2 bg2 pixel we", top.io_pixel_we, 1);
  expectEq("mode2 bg2 pixel x", top.io_pixel_x, 0);
  expectEq("mode2 bg2 pixel y", top.io_pixel_y, 0);
  expectEq("mode2 bg2 pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 2u;
  top.io_display_bg2cnt = (2u << 2) | (4u << 8); // BG2 affine: char block 2, screen block 4, 128x128.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  bool firstAffineMapCachedPixelSeen = false;
  auto driveMode2CachedMap = [&] {
    if (top.io_pixel_we && top.io_pixel_x == 0) {
      firstAffineMapCachedPixelSeen = true;
    }
    if (top.io_vramScanAddr == 0x800) {
      top.io_vramScanReadData = 0x00000006; // Tile 6 in affine byte map lane 0.
      top.io_vramScanReadValid = firstAffineMapCachedPixelSeen ? 0 : 1;
    } else if (top.io_vramScanAddr == 0x2060) {
      top.io_vramScanReadData = 0x00000201; // x0 index 1, x1 index 2.
      top.io_vramScanReadValid = 1;
    } else {
      top.io_vramScanReadData = 0;
      top.io_vramScanReadValid = 1;
    }
    top.io_paletteScanReadData = top.io_paletteScanAddr == 1 ? 0x00007c00 : 0x03e0001f;
    top.io_paletteScanReadValid = 1;
  };
  waitUntilDriven(top, "mode2 cached map first pixel", driveMode2CachedMap, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 0;
  });
  expectEq("mode2 cached map first pixel data", top.io_pixel_data, expandRgb15(0x03e0));
  waitUntilDriven(top, "mode2 cached map second pixel without map valid", driveMode2CachedMap, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 1;
  });
  expectEq("mode2 cached map second pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 2u;
  top.io_display_bg2cnt = (2u << 2) | (4u << 8); // BG2 affine: char block 2, screen block 4, 128x128.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  bool firstAffineColorCachedPixelSeen = false;
  auto driveMode2CachedColor = [&] {
    if (top.io_pixel_we && top.io_pixel_x == 0) {
      firstAffineColorCachedPixelSeen = true;
    }
    if (top.io_vramScanAddr == 0x800) {
      top.io_vramScanReadData = 0x00000006; // Tile 6 in affine byte map lane 0.
      top.io_vramScanReadValid = 1;
    } else if (top.io_vramScanAddr == 0x2060) {
      top.io_vramScanReadData = 0x00000201; // x0 index 1, x1 index 2 from the same color word.
      top.io_vramScanReadValid = firstAffineColorCachedPixelSeen ? 0 : 1;
    } else {
      top.io_vramScanReadData = 0;
      top.io_vramScanReadValid = 1;
    }
    top.io_paletteScanReadData = top.io_paletteScanAddr == 1 ? 0x00007c00 : 0x03e0001f;
    top.io_paletteScanReadValid = 1;
  };
  waitUntilDriven(top, "mode2 cached color first pixel", driveMode2CachedColor, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 0;
  });
  expectEq("mode2 cached color first pixel data", top.io_pixel_data, expandRgb15(0x03e0));
  waitUntilDriven(top, "mode2 cached color second pixel without color valid", driveMode2CachedColor, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 1;
  });
  expectEq("mode2 cached color second pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 2u;
  top.io_display_bg2cnt = (2u << 2) | (4u << 8); // BG2 affine: char block 2, screen block 4, 128x128.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  bool mode2Line0EndSeenForMap = false;
  bool mode2Line1MapBlocked = false;
  bool mode2EarlyLine1PixelFromMapCache = false;
  bool mode2ReleaseLine1Map = false;
  int mode2Line1MapBlockCycles = 0;
  auto driveMode2LineMapInvalidation = [&] {
    if (top.io_pixel_we && top.io_pixel_x == 239 && top.io_pixel_y == 0) {
      mode2Line0EndSeenForMap = true;
    }
    top.io_vramScanReadValid = 1;
    if (top.io_vramScanAddr == 0x800) {
      top.io_vramScanReadData = 0x00000006;
      if (mode2Line0EndSeenForMap && !mode2ReleaseLine1Map) {
        top.io_vramScanReadValid = 0;
        mode2Line1MapBlocked = true;
        ++mode2Line1MapBlockCycles;
        if (mode2Line1MapBlockCycles >= 4) {
          mode2ReleaseLine1Map = true;
        }
      }
    } else if (top.io_vramScanAddr == 0x2060) {
      top.io_vramScanReadData = 0x00000007;
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
    if (mode2Line0EndSeenForMap && mode2Line1MapBlocked && !mode2ReleaseLine1Map && top.io_pixel_we &&
        top.io_pixel_x == 0 && top.io_pixel_y == 1) {
      mode2EarlyLine1PixelFromMapCache = true;
    }
  };
  waitUntilDrivenFor(top, "mode2 line map cache invalidates at new line", driveMode2LineMapInvalidation, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 0 && top.io_pixel_y == 1;
  }, 20000);
  expectEq("mode2 line map cache blocked fetch", mode2Line1MapBlocked, true);
  expectEq("mode2 line map cache no early pixel", mode2EarlyLine1PixelFromMapCache, false);
  expectEq("mode2 line map cache pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 2u;
  top.io_display_bg2cnt = (2u << 2) | (4u << 8); // BG2 affine: char block 2, screen block 4, 128x128.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  bool mode2Line0EndSeenForColor = false;
  bool mode2Line1ColorBlocked = false;
  bool mode2EarlyLine1PixelFromColorCache = false;
  bool mode2ReleaseLine1Color = false;
  int mode2Line1ColorBlockCycles = 0;
  auto driveMode2LineColorInvalidation = [&] {
    if (top.io_pixel_we && top.io_pixel_x == 239 && top.io_pixel_y == 0) {
      mode2Line0EndSeenForColor = true;
    }
    top.io_vramScanReadValid = 1;
    if (top.io_vramScanAddr == 0x800) {
      top.io_vramScanReadData = 0x00000006;
    } else if (top.io_vramScanAddr == 0x2060) {
      top.io_vramScanReadData = 0x00000007;
      if (mode2Line0EndSeenForColor && !mode2ReleaseLine1Color) {
        top.io_vramScanReadValid = 0;
        mode2Line1ColorBlocked = true;
        ++mode2Line1ColorBlockCycles;
        if (mode2Line1ColorBlockCycles >= 4) {
          mode2ReleaseLine1Color = true;
        }
      }
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
    if (mode2Line0EndSeenForColor && mode2Line1ColorBlocked && !mode2ReleaseLine1Color && top.io_pixel_we &&
        top.io_pixel_x == 0 && top.io_pixel_y == 1) {
      mode2EarlyLine1PixelFromColorCache = true;
    }
  };
  waitUntilDrivenFor(top, "mode2 line color cache invalidates at new line", driveMode2LineColorInvalidation, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 0 && top.io_pixel_y == 1;
  }, 20000);
  expectEq("mode2 line color cache blocked fetch", mode2Line1ColorBlocked, true);
  expectEq("mode2 line color cache no early pixel", mode2EarlyLine1PixelFromColorCache, false);
  expectEq("mode2 line color cache pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 2u;
  top.io_display_bg2cnt = (2u << 2) | (4u << 8); // BG2 affine, overflow transparent.
  top.io_display_bg2x = 200u << 8;
  top.io_vramScanReadData = 0xffffffff;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0xffffffff;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode2 affine out-of-bounds scan pixel", [&] { return top.io_pixel_we == 1; });
  expectEq("mode2 affine out-of-bounds scan layer", top.io_pixel_layer, 7);
  expectEq("mode2 affine out-of-bounds scan x", top.io_pixel_x, 0);

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 2u;
  top.io_display_bg2cnt = (1u << 13) | (2u << 2) | (4u << 8); // BG2 affine, overflow wraps.
  top.io_display_bg2x = 128u << 8;
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode2 affine wrap map address", [&] { return top.io_vramScanAddr == 0x800; });
  top.io_vramScanReadData = 0x00000006; // Wrapped source x0 maps to tile 6.
  waitUntil(top, "mode2 affine wrap tile address", [&] { return top.io_vramScanAddr == 0x2060; });
  top.io_vramScanReadData = 0x00000007; // First 8bpp pixel has palette index 7.
  waitUntil(top, "mode2 affine wrap palette address", [&] { return top.io_paletteScanAddr == 3; });
  top.io_paletteScanReadData = 0x03e0001f;
  waitUntil(top, "mode2 affine wrap pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode2 affine wrap pixel data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | (1u << 11) | 2u;
  top.io_display_bg2cnt = 3u | (2u << 2) | (4u << 8); // BG2 affine is enabled but lower priority.
  top.io_display_bg3cnt = 0u | (3u << 2) | (5u << 8); // BG3 affine has the highest priority.
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode2 bg3 priority map address", [&] { return top.io_vramScanAddr == 0xa00; });
  expectEq("mode2 bg3 priority map address", top.io_vramScanAddr, 0xa00);
  top.io_vramScanReadData = 0x00000004;
  waitUntil(top, "mode2 bg3 priority tile address", [&] { return top.io_vramScanAddr == 0x3040; });
  top.io_vramScanReadData = 0x00000005;
  waitUntil(top, "mode2 bg3 priority palette address", [&] { return top.io_paletteScanAddr == 2; });
  top.io_paletteScanReadData = 0x7c00001f;
  waitUntil(top, "mode2 bg3 priority pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode2 bg3 priority pixel priority", top.io_pixel_priority, 0);
  expectEq("mode2 bg3 priority pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | (1u << 11) | 2u;
  top.io_display_bg2cnt = 3u | (2u << 2) | (4u << 8); // BG2 affine is lower priority fallback.
  top.io_display_bg3cnt = 0u | (3u << 2) | (5u << 8); // BG3 affine is top but transparent.
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode2AffineTransparentFallback = [&] {
    if (top.io_vramScanAddr == 0xa00) {
      top.io_vramScanReadData = 0x00000004; // BG3 tile 4.
    } else if (top.io_vramScanAddr == 0x3040) {
      top.io_vramScanReadData = 0x00000000; // BG3 transparent palette index 0.
    } else if (top.io_vramScanAddr == 0x800) {
      top.io_vramScanReadData = 0x00000006; // BG2 tile 6.
    } else if (top.io_vramScanAddr == 0x2060) {
      top.io_vramScanReadData = 0x00000007; // BG2 visible palette index 7.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
  };
  waitUntilDriven(
      top, "mode2 affine transparent fallback pixel", driveMode2AffineTransparentFallback,
      [&] { return top.io_pixel_we == 1; });
  expectEq("mode2 affine fallback priority", top.io_pixel_priority, 3);
  expectEq("mode2 affine fallback layer", top.io_pixel_layer, 2);
  expectEq("mode2 affine fallback data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | (1u << 11) | 2u;
  top.io_display_bg2cnt = 3u | (2u << 2) | (4u << 8); // BG2 affine is lower priority fallback.
  top.io_display_bg3cnt = 0u | (3u << 2) | (5u << 8); // BG3 affine is top but out of bounds.
  top.io_display_bg3x = 200u << 8;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode2AffineOutOfBoundsFallback = [&] {
    if (top.io_vramScanAddr == 0x800) {
      top.io_vramScanReadData = 0x00000006; // BG2 tile 6.
    } else if (top.io_vramScanAddr == 0x2060) {
      top.io_vramScanReadData = 0x00000007; // BG2 visible palette index 7.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
  };
  waitUntilDriven(
      top, "mode2 affine out-of-bounds fallback pixel", driveMode2AffineOutOfBoundsFallback,
      [&] { return top.io_pixel_we == 1; });
  expectEq("mode2 affine out-of-bounds fallback priority", top.io_pixel_priority, 3);
  expectEq("mode2 affine out-of-bounds fallback layer", top.io_pixel_layer, 2);
  expectEq("mode2 affine out-of-bounds fallback data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 2u;
  top.io_display_bg2cnt = (1u << 6) | (2u << 2) | (4u << 8); // BG2 affine mosaic, char block 2, screen block 4.
  top.io_display_mosaic = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode2Mosaic = [&] {
    if (top.io_vramScanAddr == 0x800) {
      top.io_vramScanReadData = 0x00000006; // Tile 6 in affine byte map lane 0.
    } else if (top.io_vramScanAddr == 0x2060) {
      top.io_vramScanReadData = 0x04030201; // Source x0 is palette index 1, x1 would be index 2 without mosaic.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
  };
  waitUntilDriven(top, "mode2 mosaic pixel x0", driveMode2Mosaic, [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 0; });
  expectEq("mode2 mosaic pixel x0 data", top.io_pixel_data, expandRgb15(0x03e0));
  waitUntilDriven(top, "mode2 mosaic pixel x1", driveMode2Mosaic, [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 1; });
  expectEq("mode2 mosaic pixel x1 data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 2u;
  top.io_display_bg2cnt = (1u << 6) | (2u << 2) | (4u << 8); // BG2 affine mosaic, char block 2, screen block 4.
  top.io_display_mosaic = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  bool firstAffineMosaicPixelSeen = false;
  auto driveMode2MosaicPaletteSkip = [&] {
    if (top.io_pixel_we && top.io_pixel_x == 0) {
      firstAffineMosaicPixelSeen = true;
    }
    if (top.io_vramScanAddr == 0x800) {
      top.io_vramScanReadData = 0x00000006; // Tile 6 in affine byte map lane 0.
    } else if (top.io_vramScanAddr == 0x2060) {
      top.io_vramScanReadData = 0x04030201; // Source x0 is palette index 1.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x03e0001f;
    top.io_paletteScanReadValid = firstAffineMosaicPixelSeen ? 0 : 1;
  };
  waitUntilDriven(
      top, "mode2 mosaic palette-skip x0", driveMode2MosaicPaletteSkip,
      [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 0; });
  expectEq("mode2 mosaic palette-skip x0 data", top.io_pixel_data, expandRgb15(0x03e0));
  waitUntilDriven(
      top, "mode2 mosaic palette-skip x1", driveMode2MosaicPaletteSkip,
      [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 1; });
  expectEq("mode2 mosaic palette-skip x1 data without palette", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 10) | 2u;
  top.io_display_bg2cnt = (1u << 6) | (2u << 2) | (4u << 8); // BG2 affine mosaic, char block 2, screen block 4.
  top.io_display_mosaic = 1u << 4;
  top.io_display_bg2y = 1u << 8;
  top.io_display_bg2MosaicY = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  top.eval();
  auto driveMode2VerticalMosaic = [&] {
    if (top.io_vramScanAddr == 0x800) {
      top.io_vramScanReadData = 0x00000006; // Tile 6 in affine byte map lane 0.
    } else if (top.io_vramScanAddr == 0x2062) {
      top.io_vramScanReadData = 0x00000005; // VHDL mode2 does not use mosaic ref when only vertical mosaic is enabled.
    } else {
      top.io_vramScanReadData = 0;
    }
    top.io_paletteScanReadData = 0x7c00001f;
  };
  waitUntilDrivenFor(top, "mode2 vertical-only mosaic pixel y0", driveMode2VerticalMosaic, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 0 && top.io_pixel_y == 0;
  }, 4096);
  expectEq("mode2 vertical-only mosaic keeps active ref data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 11) | 2u;
  top.io_display_bg3cnt = (3u << 2) | (5u << 8); // BG3 affine fallback: char block 3, screen block 5.
  top.io_vramScanReadData = 0;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadData = 0;
  top.io_paletteScanReadValid = 1;
  top.eval();
  waitUntil(top, "mode2 bg3 map address", [&] { return top.io_vramScanAddr == 0xa00; });
  expectEq("mode2 bg3 map address", top.io_vramScanAddr, 0xa00);

  top.io_vramScanReadData = 0x00000004; // Tile 4 in affine byte map lane 0.
  waitUntil(top, "mode2 bg3 tile address", [&] { return top.io_vramScanAddr == 0x3040; });
  expectEq("mode2 bg3 tile address", top.io_vramScanAddr, 0x3040);

  top.io_vramScanReadData = 0x00000005; // First 8bpp pixel has palette index 5.
  waitUntil(top, "mode2 bg3 palette address", [&] { return top.io_paletteScanAddr == 2; });
  expectEq("mode2 bg3 palette address", top.io_paletteScanAddr, 2);

  top.io_paletteScanReadData = 0x7c00001f;
  waitUntil(top, "mode2 bg3 pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode2 bg3 pixel we", top.io_pixel_we, 1);
  expectEq("mode2 bg3 pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  if (failures != 0) {
    std::cerr << failures << " bitmap renderer checks failed\n";
    return 1;
  }

  std::cout << "Bitmap renderer checks passed\n";
  return 0;
}
