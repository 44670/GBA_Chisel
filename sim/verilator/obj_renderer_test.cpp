#include "VObjRendererCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>

namespace {

int failures = 0;

void tick(VObjRendererCheck &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
}

void initialize(VObjRendererCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_display_dispcnt = 0;
  top.io_display_dispstat = 0;
  top.io_display_vcount = 5;
  top.io_display_dot = 0;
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
  top.io_display_bg3cnt = 0;
  top.io_display_bg3hofs = 0;
  top.io_display_bg3vofs = 0;
  top.io_display_bldcnt = 0;
  top.io_display_bldalpha = 0;
  top.io_display_bldy = 0;
  top.io_oamScanReadData = 0;
  top.io_oamScanReadValid = 0;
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

template <typename Predicate>
void waitUntil(VObjRendererCheck &top, const char *name, Predicate pred) {
  for (int i = 0; i < 256; ++i) {
    if (pred()) {
      return;
    }
    tick(top);
  }
  std::cerr << name << ": timed out\n";
  ++failures;
}

template <typename Driver, typename Predicate>
void waitUntilDriven(VObjRendererCheck &top, const char *name, Driver drive, Predicate pred) {
  for (int i = 0; i < 256; ++i) {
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
void waitUntilDrivenLong(VObjRendererCheck &top, const char *name, Driver drive, Predicate pred) {
  for (int i = 0; i < 4096; ++i) {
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
  const uint32_t r = (color & 0x1f) << 1 | ((color >> 4) & 1);
  const uint32_t g = ((color >> 5) & 0x1f) << 1 | ((color >> 9) & 1);
  const uint32_t b = ((color >> 10) & 0x1f) << 1 | ((color >> 14) & 1);
  return (r << 12) | (g << 6) | b;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VObjRendererCheck top{&context};
  initialize(top);

  top.io_display_dispcnt = (1u << 12) | (1u << 6); // OBJ enabled, one-dimensional mapping.
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;

  tick(top);
  expectEq("first object attr01 address", top.io_oamScanAddr, 0);

  top.io_oamScanReadData = (0x0007u << 16) | 0x0005u; // 8x8 4bpp OBJ at x=7, y=5.
  waitUntil(top, "first object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  expectEq("first object attr2 address", top.io_oamScanAddr, 1);

  top.io_oamScanReadData = 0x2003u; // Tile 3, palette bank 2.
  waitUntil(top, "first object tile address", [&] { return top.io_vramScanAddr == 0x4018; });
  expectEq("first object tile address", top.io_vramScanAddr, 0x4018);

  top.io_vramScanReadData = 0x00000005u; // First 4bpp pixel has palette index 5.
  waitUntil(top, "first object palette address", [&] { return top.io_paletteScanAddr == 0x92; });
  expectEq("first object palette address", top.io_paletteScanAddr, 0x92);

  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "first object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("first object pixel we", top.io_pixel_we, 1);
  expectEq("first object pixel x", top.io_pixel_x, 7);
  expectEq("first object pixel y", top.io_pixel_y, 5);
  expectEq("first object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  auto driveOverlappingObjPriority = [&] {
    switch (top.io_oamScanAddr) {
      case 0:
      case 2:
        top.io_oamScanReadData = (0x0007u << 16) | 0x0005u;
        break;
      case 1:
        top.io_oamScanReadData = 0x2803u; // Tile 3, priority 2, palette bank 2.
        break;
      case 3:
        top.io_oamScanReadData = 0x0404u; // Tile 4, priority 1, palette bank 0.
        break;
      default:
        top.io_oamScanReadData = 0x0200u; // Disabled non-affine OBJ.
        break;
    }
    top.io_vramScanReadData =
        top.io_vramScanAddr == 0x4018 ? 0x00000005u :
        top.io_vramScanAddr == 0x4020 ? 0x00000006u : 0u;
    top.io_paletteScanReadData =
        top.io_paletteScanAddr == 0x92 ? 0x7c00001fu :
        top.io_paletteScanAddr == 0x83 ? 0x000003e0u : 0u;
  };
  waitUntilDriven(top, "overlapping OBJ first OAM pixel", driveOverlappingObjPriority,
                  [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 7 && top.io_pixel_y == 5; });
  expectEq("overlapping OBJ first priority", top.io_pixel_priority, 2);
  expectEq("overlapping OBJ first color", top.io_pixel_data, expandRgb15(0x7c00));
  waitUntilDrivenLong(top, "overlapping OBJ lower priority-number pixel", driveOverlappingObjPriority, [&] {
    return top.io_pixel_we == 1 && top.io_pixel_x == 7 && top.io_pixel_y == 5 && top.io_pixel_priority == 1;
  });
  expectEq("overlapping OBJ lower priority-number color", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = (0x0007u << 16) | 0x0005u;
  waitUntil(top, "hblank object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x2003u;
  waitUntil(top, "hblank object tile address", [&] { return top.io_vramScanAddr == 0x4018; });
  top.io_vramScanReadData = 0x00000005u;
  top.io_paletteScanReadData = 0x7c00001fu;
  top.io_display_hblankTrigger = 1;
  tick(top);
  expectEq("hblank trigger suppresses object pixel", top.io_pixel_we, 0);
  top.io_display_hblankTrigger = 0;
  waitUntil(top, "hblank trigger restarts object scan", [&] { return top.io_oamScanAddr == 0; });
  expectEq("hblank trigger object restart address", top.io_oamScanAddr, 0);

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_hblank = 1;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  for (int i = 0; i < 80; ++i) {
    top.io_oamScanReadData = top.io_oamScanAddr == 0 ? ((0x0007u << 16) | 0x0005u) : 0x2003u;
    top.io_vramScanReadData = 0x00000005u;
    top.io_paletteScanReadData = 0x7c00001fu;
    top.eval();
    if (top.io_oamScanAddr != 0 || top.io_pixel_we) {
      std::cerr << "held hblank allowed object scan at cycle " << i
                << " addr=" << top.io_oamScanAddr
                << " pixel_we=" << static_cast<int>(top.io_pixel_we) << "\n";
      ++failures;
      break;
    }
    tick(top);
  }
  top.io_display_hblank = 0;
  tick(top);
  top.io_oamScanReadData = (0x0007u << 16) | 0x0005u;
  waitUntil(top, "held hblank release restarts object scan", [&] { return top.io_oamScanAddr == 1; });
  expectEq("held hblank release attr2 address", top.io_oamScanAddr, 1);

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = (0x0007u << 16) | 0x2005u; // 8x8 8bpp OBJ at x=7, y=5.
  waitUntil(top, "8bpp object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x0003u; // Tile 3; palette bank ignored in 8bpp mode.
  waitUntil(top, "8bpp object tile address", [&] { return top.io_vramScanAddr == 0x4018; });
  top.io_vramScanReadData = 0x00000005u; // First 8bpp pixel has palette index 5.
  waitUntil(top, "8bpp object palette address", [&] { return top.io_paletteScanAddr == 0x82; });
  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "8bpp object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("8bpp object pixel x", top.io_pixel_x, 7);
  expectEq("8bpp object pixel y", top.io_pixel_y, 5);
  expectEq("8bpp object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12); // OBJ enabled, two-dimensional mapping.
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = (0x0007u << 16) | 0x2005u; // 8bpp OBJ at x=7, y=5.
  waitUntil(top, "2d 8bpp object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x0003u; // Odd base tile is aligned down in 2D 8bpp mode.
  waitUntil(top, "2d 8bpp object tile address", [&] { return top.io_vramScanAddr == 0x4010; });
  top.io_vramScanReadData = 0x00000005u;
  waitUntil(top, "2d 8bpp object palette address", [&] { return top.io_paletteScanAddr == 0x82; });
  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "2d 8bpp object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("2d 8bpp object pixel x", top.io_pixel_x, 7);
  expectEq("2d 8bpp object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  for (int i = 0; i < 384; ++i) {
    top.io_oamScanReadData = top.io_oamScanAddr == 0 ? ((0x0007u << 16) | 0x0005u) : 0x2003u;
    top.io_vramScanReadData = 0x00000000u;
    top.io_paletteScanReadData = 0x7c00001fu;
    top.eval();
    if (top.io_pixel_we) {
      std::cerr << "transparent object emitted pixel at cycle " << i << "\n";
      ++failures;
      break;
    }
    tick(top);
  }

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  for (int i = 0; i < 384; ++i) {
    top.io_oamScanReadData = (top.io_oamScanAddr & 1) == 0 ? ((0x0007u << 16) | 0x0205u) : 0x2003u;
    top.io_vramScanReadData = 0x00000005u;
    top.io_paletteScanReadData = 0x7c00001fu;
    top.eval();
    if (top.io_pixel_we) {
      std::cerr << "disabled non-affine object emitted pixel at cycle " << i << "\n";
      ++failures;
      break;
    }
    tick(top);
  }

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  for (int i = 0; i < 384; ++i) {
    top.io_oamScanReadData = (top.io_oamScanAddr & 1) == 0 ? ((0x0007u << 16) | 0xc005u) : 0x2003u;
    top.io_vramScanReadData = 0x00000005u;
    top.io_paletteScanReadData = 0x7c00001fu;
    top.eval();
    if (top.io_pixel_we) {
      std::cerr << "reserved-shape object emitted pixel at cycle " << i << "\n";
      ++failures;
      break;
    }
    tick(top);
  }

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  bool sawFinalOamAddr = false;
  bool wrappedAfterFinalOamAddr = false;
  for (int i = 0; i < 1100; ++i) {
    top.io_oamScanReadData = (top.io_oamScanAddr & 1) == 0 ? ((0x0007u << 16) | 0x0205u) : 0x2003u;
    top.io_vramScanReadData = 0x00000005u;
    top.io_paletteScanReadData = 0x7c00001fu;
    top.eval();
    if (top.io_oamScanAddr == 255) {
      sawFinalOamAddr = true;
    } else if (sawFinalOamAddr && top.io_oamScanAddr == 0) {
      wrappedAfterFinalOamAddr = true;
      break;
    }
    tick(top);
  }
  expectEq("object scan reaches final OAM address", sawFinalOamAddr ? 1 : 0, 1);
  expectEq("object scan stops after final OAM address", wrappedAfterFinalOamAddr ? 1 : 0, 0);
  top.io_display_hblankTrigger = 1;
  tick(top);
  top.io_display_hblankTrigger = 0;
  waitUntil(top, "object scan restarts after hblank", [&] { return top.io_oamScanAddr == 0; });
  expectEq("object scan restart address after hblank", top.io_oamScanAddr, 0);

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = (0x0007u << 16) | 0x0c05u; // OBJ mode 3 follows the VHDL normal-OBJ data path.
  waitUntil(top, "mode3 object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x2003u;
  waitUntil(top, "mode3 object tile address", [&] { return top.io_vramScanAddr == 0x4018; });
  top.io_vramScanReadData = 0x00000005u;
  waitUntil(top, "mode3 object palette address", [&] { return top.io_paletteScanAddr == 0x92; });
  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "mode3 object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("mode3 object is not semi-transparent", top.io_pixel_semiTransparent, 0);
  expectEq("mode3 object is not obj-window", top.io_pixel_objWindow, 0);
  expectEq("mode3 object color", top.io_pixel_color15, 0x7c00);

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6) | 3u; // Bitmap mode 3 reserves low OBJ tile VRAM.
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  for (int i = 0; i < 384; ++i) {
    top.io_oamScanReadData = (top.io_oamScanAddr & 1) == 0 ? ((0x0007u << 16) | 0x0005u) : 0x2003u;
    top.io_vramScanReadData = 0x00000005u;
    top.io_paletteScanReadData = 0x7c00001fu;
    top.eval();
    if (top.io_pixel_we) {
      std::cerr << "bitmap-mode low OBJ tile emitted pixel at cycle " << i << "\n";
      ++failures;
      break;
    }
    tick(top);
  }

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6) | 3u;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = (0x0007u << 16) | 0x0005u; // 8x8 4bpp OBJ at x=7, y=5.
  waitUntil(top, "bitmap-mode high object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x2200u; // Tile 512, palette bank 2: first legal OBJ tile in bitmap modes.
  waitUntil(top, "bitmap-mode high object tile address", [&] { return top.io_vramScanAddr == 0x5000; });
  top.io_vramScanReadData = 0x00000005u;
  waitUntil(top, "bitmap-mode high object palette address", [&] { return top.io_paletteScanAddr == 0x92; });
  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "bitmap-mode high object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("bitmap-mode high object pixel x", top.io_pixel_x, 7);
  expectEq("bitmap-mode high object pixel y", top.io_pixel_y, 5);
  expectEq("bitmap-mode high object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_mosaic = 1u << 8; // OBJ horizontal mosaic size 1, two-pixel source block.
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  auto driveObjMosaic = [&] {
    top.io_oamScanReadData =
        top.io_oamScanAddr == 0 ? ((0x0007u << 16) | 0x1005u) : 0x2003u; // Mosaic 8x8 OBJ at x=7,y=5.
    top.io_vramScanReadData = top.io_vramScanAddr == 0x4018 ? 0x00000021u : 0u;
    top.io_paletteScanReadData = 0x03e0001fu;
  };
  waitUntilDriven(top, "mosaic object pixel x7", driveObjMosaic, [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 7; });
  expectEq("mosaic object pixel x7 data", top.io_pixel_data, expandRgb15(0x03e0));
  waitUntilDriven(top, "mosaic object pixel x8", driveObjMosaic, [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 8; });
  expectEq("mosaic object pixel x8 data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_mosaic = 1u << 8; // OBJ horizontal mosaic size 1, two-pixel source block.
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  auto driveObjMosaicPipeline = [&] {
    top.io_oamScanReadData =
        top.io_oamScanAddr == 0 ? ((0x0007u << 16) | 0x3005u) : 0x0003u; // 8bpp mosaic OBJ.
    top.io_vramScanReadData = top.io_vramScanAddr == 0x4018 ? 0x08070605u : 0u;
    top.io_paletteScanReadData = top.io_paletteScanAddr == 0x82 ? 0x03e0001fu : 0x7c000021u;
  };
  waitUntilDriven(top, "mosaic pipeline object pixel x7", driveObjMosaicPipeline,
                  [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 7; });
  expectEq("mosaic pipeline object pixel x7 data", top.io_pixel_data, expandRgb15(0x03e0));
  bool sawSecondSourcePalette = false;
  bool sawSecondMosaicPixel = false;
  for (int i = 0; i < 64; ++i) {
    driveObjMosaicPipeline();
    top.eval();
    if (top.io_paletteScanAddr == 0x83) {
      sawSecondSourcePalette = true;
    }
    if (top.io_pixel_we == 1 && top.io_pixel_x == 8) {
      sawSecondMosaicPixel = true;
      expectEq("mosaic repeat waits for source palette address", sawSecondSourcePalette ? 1 : 0, 1);
      expectEq("mosaic repeat keeps cached pixel data", top.io_pixel_data, expandRgb15(0x03e0));
      break;
    }
    tick(top);
  }
  expectEq("mosaic repeat pixel observed", sawSecondMosaicPixel ? 1 : 0, 1);

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_mosaic = 1u << 12; // OBJ vertical mosaic size 1, two-line source block.
  top.io_display_vcount = 6;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  auto driveObjVerticalMosaic = [&] {
    top.io_oamScanReadData =
        top.io_oamScanAddr == 0 ? ((0x0007u << 16) | 0x1005u) : 0x2003u; // Mosaic 8x8 OBJ at x=7,y=5.
    top.io_vramScanReadData = (top.io_vramScanAddr == 0x4018 || top.io_vramScanAddr == 0x4019) ? 0x00000005u : 0u;
    top.io_paletteScanReadData = 0x7c00001fu;
  };
  bool sawVerticalMosaicY5 = false;
  bool sawVerticalMosaicY6 = false;
  for (int i = 0; i < 256 && !sawVerticalMosaicY6; ++i) {
    driveObjVerticalMosaic();
    top.eval();
    if (top.io_pixel_we == 1 && top.io_pixel_x == 7 && top.io_pixel_y == 5) {
      sawVerticalMosaicY5 = true;
    }
    if (top.io_pixel_we == 1 && top.io_pixel_x == 7 && top.io_pixel_y == 6) {
      sawVerticalMosaicY6 = true;
    }
    tick(top);
  }
  expectEq("vertical mosaic suppresses screen-line y5", sawVerticalMosaicY5 ? 1 : 0, 0);
  expectEq("vertical mosaic object pixel y6 observed", sawVerticalMosaicY6 ? 1 : 0, 1);
  expectEq("vertical mosaic object pixel y6 data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  auto driveAffineObj = [&] {
    switch (top.io_oamScanAddr) {
      case 0:
        top.io_oamScanReadData = (0x0007u << 16) | 0x0105u; // Affine 8x8 OBJ at x=7,y=5.
        break;
      case 1:
        top.io_oamScanReadData = (0x0100u << 16) | 0x2003u; // PA=1.0, tile 3, palette bank 2.
        break;
      case 3:
        top.io_oamScanReadData = 0; // PB=0.
        break;
      case 5:
        top.io_oamScanReadData = 0; // PC=0.
        break;
      case 7:
        top.io_oamScanReadData = 0x0100u << 16; // PD=1.0.
        break;
      default:
        top.io_oamScanReadData = 0;
        break;
    }
    top.io_vramScanReadData = top.io_vramScanAddr == 0x4018 ? 0x00000005u : 0u;
    top.io_paletteScanReadData = 0x7c00001fu;
  };
  waitUntilDriven(top, "affine object pixel we", driveAffineObj, [&] { return top.io_pixel_we == 1; });
  expectEq("affine object pixel x", top.io_pixel_x, 7);
  expectEq("affine object pixel y", top.io_pixel_y, 5);
  expectEq("affine object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  auto driveAffineMatrixAttr2Obj = [&] {
    switch (top.io_oamScanAddr) {
      case 0:
        top.io_oamScanReadData = ((0x0200u | 0x0007u) << 16) | 0x0105u; // Matrix index 1, x=7, y=5.
        break;
      case 1:
        top.io_oamScanReadData = 0x2003u; // Current OBJ attr2 is not used by the VHDL affine fetch path.
        break;
      case 9:
        top.io_oamScanReadData = (0x0100u << 16) | 0x2004u; // Matrix-group attr2 plus PA=1.0.
        break;
      case 11:
      case 13:
        top.io_oamScanReadData = 0;
        break;
      case 15:
        top.io_oamScanReadData = 0x0100u << 16;
        break;
      default:
        top.io_oamScanReadData = 0;
        break;
    }
    top.io_vramScanReadData = top.io_vramScanAddr == 0x4020 ? 0x00000005u : 0u;
    top.io_paletteScanReadData = 0x7c00001fu;
  };
  waitUntilDriven(top, "affine matrix attr2 tile address", driveAffineMatrixAttr2Obj, [&] {
    return top.io_vramScanAddr == 0x4020;
  });
  expectEq("affine matrix attr2 tile address", top.io_vramScanAddr, 0x4020);
  waitUntilDriven(top, "affine matrix attr2 pixel we", driveAffineMatrixAttr2Obj, [&] { return top.io_pixel_we == 1; });
  expectEq("affine matrix attr2 pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_mosaic = 1u << 8;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  auto driveAffineMosaicObj = [&] {
    switch (top.io_oamScanAddr) {
      case 0:
        top.io_oamScanReadData = (0x0007u << 16) | 0x1105u; // Affine mosaic 8x8 OBJ at x=7,y=5.
        break;
      case 1:
        top.io_oamScanReadData = (0x0100u << 16) | 0x2003u;
        break;
      case 3:
      case 5:
        top.io_oamScanReadData = 0;
        break;
      case 7:
        top.io_oamScanReadData = 0x0100u << 16;
        break;
      default:
        top.io_oamScanReadData = 0;
        break;
    }
    top.io_vramScanReadData = top.io_vramScanAddr == 0x4018 ? 0x00000021u : 0u;
    top.io_paletteScanReadData = 0x03e0001fu;
  };
  waitUntilDriven(top, "affine mosaic object pixel x7", driveAffineMosaicObj, [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 7; });
  expectEq("affine mosaic object pixel x7 data", top.io_pixel_data, expandRgb15(0x03e0));
  waitUntilDriven(top, "affine mosaic object pixel x8", driveAffineMosaicObj, [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 8; });
  expectEq("affine mosaic object pixel x8 data", top.io_pixel_data, expandRgb15(0x03e0));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_mosaic = 2u << 8; // Horizontal OBJ mosaic period is 3 pixels.
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = (0x01fcu << 16) | 0x1005u; // Mosaic 8x8 OBJ wrapping from x=-4.
  waitUntil(top, "cropped mosaic object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x2003u;
  waitUntil(top, "cropped mosaic object tile address", [&] { return top.io_vramScanAddr == 0x4018; });
  expectEq("cropped mosaic object first visible tile address", top.io_vramScanAddr, 0x4018);
  top.io_vramScanReadData = 0x00050000u; // First visible local x=4 has color 5 on scanline y=5.
  waitUntil(top, "cropped mosaic object palette address", [&] { return top.io_paletteScanAddr == 0x92; });
  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "cropped mosaic object first visible pixel", [&] { return top.io_pixel_we == 1; });
  expectEq("cropped mosaic object first visible x", top.io_pixel_x, 0);
  expectEq("cropped mosaic object first visible data", top.io_pixel_data, expandRgb15(0x7c00));
  waitUntil(top, "cropped mosaic object repeated pixel", [&] { return top.io_pixel_we == 1 && top.io_pixel_x == 1; });
  expectEq("cropped mosaic object repeated data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_mosaic = 1u << 12;
  top.io_display_vcount = 6;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  auto driveAffineVerticalMosaicObj = [&] {
    switch (top.io_oamScanAddr) {
      case 0:
        top.io_oamScanReadData = (0x0007u << 16) | 0x1105u; // Affine mosaic 8x8 OBJ at x=7,y=5.
        break;
      case 1:
        top.io_oamScanReadData = (0x0100u << 16) | 0x2003u;
        break;
      case 3:
      case 5:
        top.io_oamScanReadData = 0;
        break;
      case 7:
        top.io_oamScanReadData = 0x0100u << 16;
        break;
      default:
        top.io_oamScanReadData = 0;
        break;
    }
    top.io_vramScanReadData = (top.io_vramScanAddr == 0x4018 || top.io_vramScanAddr == 0x4019) ? 0x00000005u : 0u;
    top.io_paletteScanReadData = 0x7c00001fu;
  };
  bool sawAffineVerticalMosaicY5 = false;
  bool sawAffineVerticalMosaicY6 = false;
  for (int i = 0; i < 256 && !sawAffineVerticalMosaicY6; ++i) {
    driveAffineVerticalMosaicObj();
    top.eval();
    if (top.io_pixel_we == 1 && top.io_pixel_x == 7 && top.io_pixel_y == 5) {
      sawAffineVerticalMosaicY5 = true;
    }
    if (top.io_pixel_we == 1 && top.io_pixel_x == 7 && top.io_pixel_y == 6) {
      sawAffineVerticalMosaicY6 = true;
    }
    tick(top);
  }
  expectEq("affine vertical mosaic suppresses screen-line y5", sawAffineVerticalMosaicY5 ? 1 : 0, 0);
  expectEq("affine vertical mosaic object pixel y6 observed", sawAffineVerticalMosaicY6 ? 1 : 0, 1);
  expectEq("affine vertical mosaic object pixel y6 data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_vcount = 9;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  auto driveDoubleAffineObj = [&] {
    switch (top.io_oamScanAddr) {
      case 0:
        top.io_oamScanReadData = (0x0007u << 16) | 0x0305u; // Affine double-size 8x8 OBJ at x=7,y=5.
        break;
      case 1:
        top.io_oamScanReadData = (0x0100u << 16) | 0x2003u;
        break;
      case 3:
      case 5:
        top.io_oamScanReadData = 0;
        break;
      case 7:
        top.io_oamScanReadData = 0x0100u << 16;
        break;
      default:
        top.io_oamScanReadData = 0;
        break;
    }
    top.io_vramScanReadData = top.io_vramScanAddr == 0x4018 ? 0x00000005u : 0u;
    top.io_paletteScanReadData = 0x7c00001fu;
  };
  waitUntilDriven(top, "double affine object pixel we", driveDoubleAffineObj, [&] { return top.io_pixel_we == 1; });
  expectEq("double affine object first visible x", top.io_pixel_x, 11);
  expectEq("double affine object first visible y", top.io_pixel_y, 9);
  expectEq("double affine object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  top.io_display_dispcnt = 0;
  tick(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_vcount = 0;
  top.io_oamScanReadData = 0;
  top.io_vramScanReadData = 0;
  top.io_paletteScanReadData = 0;
  top.eval();
  waitUntil(top, "wrapped object attr01 address", [&] { return top.io_oamScanAddr == 0; });

  top.io_oamScanReadData = (0x01fcu << 16) | 0x00fcu; // 8x8 OBJ wrapping from x=-4, y=-4.
  waitUntil(top, "wrapped object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  expectEq("wrapped object attr2 address", top.io_oamScanAddr, 1);

  top.io_oamScanReadData = 0x2003u; // Tile 3, palette bank 2.
  waitUntil(top, "wrapped object tile address", [&] { return top.io_vramScanAddr == 0x401c; });
  expectEq("wrapped object tile address", top.io_vramScanAddr, 0x401c);

  top.io_vramScanReadData = 0x00050000u; // Pixel at local x=4,y=4 has palette index 5.
  waitUntil(top, "wrapped object palette address", [&] { return top.io_paletteScanAddr == 0x92; });
  expectEq("wrapped object palette address", top.io_paletteScanAddr, 0x92);

  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "wrapped object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("wrapped object pixel we", top.io_pixel_we, 1);
  expectEq("wrapped object pixel x", top.io_pixel_x, 0);
  expectEq("wrapped object pixel y", top.io_pixel_y, 0);
  expectEq("wrapped object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = ((0x1000u | 0x0007u) << 16) | 0x0005u; // H-flip 8x8 OBJ at x=7, y=5.
  waitUntil(top, "hflip object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x2003u;
  waitUntil(top, "hflip object tile address", [&] { return top.io_vramScanAddr == 0x4018; });
  top.io_vramScanReadData = 0x50000000u; // local x=7 uses byte lane 3 high nibble.
  waitUntil(top, "hflip object palette address", [&] { return top.io_paletteScanAddr == 0x92; });
  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "hflip object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("hflip object pixel x", top.io_pixel_x, 7);
  expectEq("hflip object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = ((0x2000u | 0x0007u) << 16) | 0x0005u; // V-flip 8x8 OBJ at x=7, y=5.
  waitUntil(top, "vflip object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x2003u;
  waitUntil(top, "vflip object tile address", [&] { return top.io_vramScanAddr == 0x401f; });
  top.io_vramScanReadData = 0x00000005u; // local y=7, x=0 uses the last 4bpp row.
  waitUntil(top, "vflip object palette address", [&] { return top.io_paletteScanAddr == 0x92; });
  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "vflip object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("vflip object pixel y", top.io_pixel_y, 5);
  expectEq("vflip object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12); // OBJ enabled, two-dimensional mapping.
  top.io_display_vcount = 0;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = (((1u << 14) | 0x0007u) << 16) | 0x00f8u; // 16x16 OBJ wrapping from y=-8.
  waitUntil(top, "2d object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x2003u;
  waitUntil(top, "2d object second tile row address", [&] { return top.io_vramScanAddr == 0x4118; });
  expectEq("2d object second tile row address", top.io_vramScanAddr, 0x4118);
  top.io_vramScanReadData = 0x00000005u;
  waitUntil(top, "2d object palette address", [&] { return top.io_paletteScanAddr == 0x92; });
  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "2d object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("2d object pixel x", top.io_pixel_x, 7);
  expectEq("2d object pixel y", top.io_pixel_y, 0);
  expectEq("2d object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_bldcnt = (2u << 6) | (1u << 4);
  top.io_display_bldy = 16;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = (0x0007u << 16) | 0x0005u;
  waitUntil(top, "bright object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x2003u;
  waitUntil(top, "bright object tile address", [&] { return top.io_vramScanAddr == 0x4018; });
  top.io_vramScanReadData = 0x00000005u;
  waitUntil(top, "bright object palette address", [&] { return top.io_paletteScanAddr == 0x92; });
  top.io_paletteScanReadData = 0x00000000u;
  waitUntil(top, "bright object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("object raw color before merge", top.io_pixel_color15, 0x0000);
  expectEq("object raw pixel data", top.io_pixel_data, expandRgb15(0x0000));

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_bldcnt = 0;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;
  tick(top);
  top.io_oamScanReadData = (0x0007u << 16) | 0x0405u; // OBJ mode 1, semi-transparent.
  waitUntil(top, "semi-transparent object attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x2003u;
  waitUntil(top, "semi-transparent object tile address", [&] { return top.io_vramScanAddr == 0x4018; });
  top.io_vramScanReadData = 0x00000005u;
  waitUntil(top, "semi-transparent object palette address", [&] { return top.io_paletteScanAddr == 0x92; });
  top.io_paletteScanReadData = 0x7c00001fu;
  waitUntil(top, "semi-transparent object pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("semi-transparent object metadata", top.io_pixel_semiTransparent, 1);
  expectEq("semi-transparent object color", top.io_pixel_color15, 0x7c00);

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_bldcnt = 0;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 0;
  tick(top);
  top.io_oamScanReadData = (0x0007u << 16) | 0x0805u; // OBJ mode 2, OBJ window.
  waitUntil(top, "obj-window attr2 address", [&] { return top.io_oamScanAddr == 1; });
  top.io_oamScanReadData = 0x2003u;
  waitUntil(top, "obj-window tile address", [&] { return top.io_vramScanAddr == 0x4018; });
  top.io_vramScanReadData = 0x00000005u;
  waitUntil(top, "obj-window pixel we", [&] { return top.io_pixel_we == 1; });
  expectEq("obj-window pixel x", top.io_pixel_x, 7);
  expectEq("obj-window pixel y", top.io_pixel_y, 5);
  expectEq("obj-window metadata", top.io_pixel_objWindow, 1);
  expectEq("obj-window is not semi-transparent", top.io_pixel_semiTransparent, 0);

  initialize(top);
  top.io_display_dispcnt = (1u << 12) | (1u << 6);
  top.io_display_bldcnt = 0;
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 0;
  tick(top);
  auto driveAffineObjWindow = [&] {
    switch (top.io_oamScanAddr) {
      case 0:
        top.io_oamScanReadData = (0x0007u << 16) | 0x0905u; // Affine OBJ-window 8x8 OBJ at x=7,y=5.
        break;
      case 1:
        top.io_oamScanReadData = (0x0100u << 16) | 0x2003u; // PA=1.0, tile 3, palette bank 2.
        break;
      case 3:
      case 5:
        top.io_oamScanReadData = 0;
        break;
      case 7:
        top.io_oamScanReadData = 0x0100u << 16; // PD=1.0.
        break;
      default:
        top.io_oamScanReadData = 0;
        break;
    }
    top.io_vramScanReadData = top.io_vramScanAddr == 0x4018 ? 0x00000005u : 0u;
  };
  waitUntilDriven(top, "affine obj-window pixel we", driveAffineObjWindow, [&] { return top.io_pixel_we == 1; });
  expectEq("affine obj-window pixel x", top.io_pixel_x, 7);
  expectEq("affine obj-window pixel y", top.io_pixel_y, 5);
  expectEq("affine obj-window metadata", top.io_pixel_objWindow, 1);
  expectEq("affine obj-window is not semi-transparent", top.io_pixel_semiTransparent, 0);

  if (failures != 0) {
    std::cerr << failures << " OBJ renderer checks failed\n";
    return 1;
  }

  std::cout << "OBJ renderer checks passed\n";
  return 0;
}
