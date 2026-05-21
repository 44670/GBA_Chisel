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
  top.io_display_vcount = 0;
  top.io_display_dot = 0;
  top.io_display_hblank = 0;
  top.io_display_vblank = 0;
  top.io_display_bg0cnt = 0;
  top.io_display_bg0hofs = 0;
  top.io_display_bg0vofs = 0;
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
  VObjRendererCheck top{&context};
  initialize(top);

  top.io_display_dispcnt = (1u << 12) | (1u << 6); // OBJ enabled, one-dimensional mapping.
  top.io_oamScanReadValid = 1;
  top.io_vramScanReadValid = 1;
  top.io_paletteScanReadValid = 1;

  tick(top);
  expectEq("first object attr01 address", top.io_oamScanAddr, 0);

  top.io_oamScanReadData = (0x0007u << 16) | 0x0005u; // 8x8 4bpp OBJ at x=7, y=5.
  tick(top);
  tick(top);
  expectEq("first object attr2 address", top.io_oamScanAddr, 1);

  top.io_oamScanReadData = 0x2003u; // Tile 3, palette bank 2.
  tick(top);
  tick(top);
  tick(top);
  expectEq("first object tile address", top.io_vramScanAddr, 0x4018);

  top.io_vramScanReadData = 0x00000005u; // First 4bpp pixel has palette index 5.
  tick(top);
  tick(top);
  expectEq("first object palette address", top.io_paletteScanAddr, 0x92);

  top.io_paletteScanReadData = 0x7c00001fu;
  tick(top);
  tick(top);
  expectEq("first object pixel we", top.io_pixel_we, 1);
  expectEq("first object pixel x", top.io_pixel_x, 7);
  expectEq("first object pixel y", top.io_pixel_y, 5);
  expectEq("first object pixel data", top.io_pixel_data, expandRgb15(0x7c00));

  if (failures != 0) {
    std::cerr << failures << " OBJ renderer checks failed\n";
    return 1;
  }

  std::cout << "OBJ renderer checks passed\n";
  return 0;
}
