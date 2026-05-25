#include "VDrawerMergeCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

constexpr uint16_t bldBgFirst(unsigned layer) {
  return static_cast<uint16_t>(1u << layer);
}

constexpr uint16_t bldBgSecond(unsigned layer) {
  return static_cast<uint16_t>(1u << (8 + layer));
}

constexpr uint16_t bldObjFirst = 1u << 4;
constexpr uint16_t bldBackdropFirst = 1u << 5;
constexpr uint16_t bldBackdropSecond = 1u << 13;
constexpr uint16_t bldModeAlpha = 1u << 6;
constexpr uint16_t bldModeBright = 2u << 6;
constexpr uint16_t bldModeDark = 3u << 6;
constexpr uint16_t dispcntAllLayers = (1u << 8) | (1u << 9) | (1u << 10) | (1u << 11) | (1u << 12);

void tick(VDrawerMergeCheck &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
  top.clock = 0;
  top.eval();
}

void evalLatched(VDrawerMergeCheck &top) {
  top.io_hblank = 1;
  tick(top);
  top.io_hblank = 0;
  top.eval();
}

void drainPipeline(VDrawerMergeCheck &top) {
  top.io_enable = 0;
  top.io_hblank = 0;
  for (int i = 0; i < 5; ++i) {
    tick(top);
  }
  top.eval();
}

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

uint16_t blendRef(uint16_t first, uint16_t second, uint16_t bldalpha) {
  const uint32_t eva = (bldalpha & 0x1f) > 16 ? 16 : (bldalpha & 0x1f);
  const uint32_t evb = ((bldalpha >> 8) & 0x1f) > 16 ? 16 : ((bldalpha >> 8) & 0x1f);
  uint16_t out = 0;
  for (int shift : {0, 5, 10}) {
    const uint32_t a = (first >> shift) & 0x1f;
    const uint32_t b = (second >> shift) & 0x1f;
    const uint32_t mixed = (a * eva + b * evb) >> 4;
    out |= static_cast<uint16_t>((mixed > 31 ? 31 : mixed) << shift);
  }
  return out;
}

uint16_t brightenRef(uint16_t color, uint8_t coeff) {
  const uint32_t evy = coeff > 16 ? 16 : coeff;
  uint16_t out = 0;
  for (int shift : {0, 5, 10}) {
    const uint32_t channel = (color >> shift) & 0x1f;
    const uint32_t delta = ((31 - channel) * evy) >> 4;
    const uint32_t bright = channel + delta;
    out |= static_cast<uint16_t>((bright > 31 ? 31 : bright) << shift);
  }
  return out;
}

uint16_t darkenRef(uint16_t color, uint8_t coeff) {
  const uint32_t evy = coeff > 16 ? 16 : coeff;
  uint16_t out = 0;
  for (int shift : {0, 5, 10}) {
    const uint32_t channel = (color >> shift) & 0x1f;
    const uint32_t delta = (channel * evy) >> 4;
    out |= static_cast<uint16_t>((channel > delta ? channel - delta : 0) << shift);
  }
  return out;
}

uint32_t rgb18Ref(uint16_t color) {
  const uint32_t r = color & 0x1f;
  const uint32_t g = (color >> 5) & 0x1f;
  const uint32_t b = (color >> 10) & 0x1f;
  return ((r << 1 | (r >> 4)) << 12) | ((g << 1 | (g >> 4)) << 6) | (b << 1 | (b >> 4));
}

void setDefaults(VDrawerMergeCheck &top) {
  top.io_bgValid = 0;
  top.io_bgColor = 0;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_bgSemiTransparent = 0;
  top.io_bg1Valid = 0;
  top.io_bg1Color = 0;
  top.io_bg1Priority = 0;
  top.io_bg2Valid = 0;
  top.io_bg2Color = 0;
  top.io_bg2Priority = 0;
  top.io_bg3Valid = 0;
  top.io_bg3Color = 0;
  top.io_bg3Priority = 0;
  top.io_bgPriorityOverrideValid = 0;
  top.io_bgPriorityOverride_0 = 0;
  top.io_bgPriorityOverride_1 = 0;
  top.io_bgPriorityOverride_2 = 0;
  top.io_bgPriorityOverride_3 = 0;
  top.io_objValid = 0;
  top.io_objColor = 0;
  top.io_objPriority = 0;
  top.io_objSemiTransparent = 0;
  top.io_backdrop = 0x001f;
  top.io_bldcnt = 0;
  top.io_bldalpha = 0;
  top.io_bldy = 0;
  top.io_hblank = 1;
  top.io_enable = 1;
  top.io_x = 0;
  top.io_y = 0;
  top.io_addr = 0;
  top.io_forcedBlank = 0;
  top.io_dispcnt = dispcntAllLayers;
  top.io_win0h = 0;
  top.io_win1h = 0;
  top.io_win0v = 0;
  top.io_win1v = 0;
  top.io_winin = 0;
  top.io_winout = 0;
  top.io_objWindow = 0;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VDrawerMergeCheck top{&context};
  top.clock = 0;
  top.reset = 1;
  tick(top);
  top.reset = 0;

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgPriority = 2;
  evalLatched(top);
  expectEq("bg-only layer", top.io_outLayer, 0);
  expectEq("bg-only color", top.io_outColor, 0x03e0);
  expectEq("bg-only rgb18 expansion", top.io_outRgb18, rgb18Ref(0x03e0));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgPriority = 2;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 1;
  evalLatched(top);
  expectEq("obj lower priority number wins layer", top.io_outLayer, 4);
  expectEq("obj lower priority number wins color", top.io_outColor, 0x7c00);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgPriority = 1;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 3;
  evalLatched(top);
  expectEq("bg lower priority number wins layer", top.io_outLayer, 0);
  expectEq("bg lower priority number wins color", top.io_outColor, 0x03e0);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgPriority = 1;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 1;
  evalLatched(top);
  expectEq("obj wins equal priority", top.io_outLayer, 4);
  expectEq("obj wins equal priority color", top.io_outColor, 0x7c00);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgLayer = 0;
  top.io_bgPriority = 2;
  top.io_bg1Valid = 1;
  top.io_bg1Color = 0x03e0;
  top.io_bg1Priority = 1;
  top.io_bg2Valid = 1;
  top.io_bg2Color = 0x7c00;
  top.io_bg2Priority = 3;
  evalLatched(top);
  expectEq("multi-bg lower priority number wins layer", top.io_outLayer, 1);
  expectEq("multi-bg lower priority number wins color", top.io_outColor, 0x03e0);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgLayer = 0;
  top.io_bgPriority = 1;
  top.io_bg1Valid = 1;
  top.io_bg1Color = 0x03e0;
  top.io_bg1Priority = 1;
  top.io_bg2Valid = 1;
  top.io_bg2Color = 0x7c00;
  top.io_bg2Priority = 1;
  evalLatched(top);
  expectEq("multi-bg equal priority lower bg index wins color", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_bg1Valid = 1;
  top.io_bg1Color = 0x03e0;
  top.io_bg1Priority = 1;
  evalLatched(top);
  top.io_bgPriority = 3;
  top.io_bg1Priority = 0;
  top.io_hblank = 0;
  top.eval();
  expectEq("bg priority holds outside hblank color", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgLayer = 0;
  top.io_bgPriority = 3;
  top.io_bg1Valid = 1;
  top.io_bg1Color = 0x03e0;
  top.io_bg1Priority = 0;
  top.io_bgPriorityOverrideValid = 1;
  top.io_bgPriorityOverride_0 = 0;
  top.io_bgPriorityOverride_1 = 1;
  evalLatched(top);
  expectEq("hblank-latched bg register priority beats pixel priority", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_bg1Valid = 1;
  top.io_bg1Color = 0x03e0;
  top.io_bg1Priority = 1;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 1;
  evalLatched(top);
  expectEq("multi-bg higher-priority bg masks obj despite obj-bg tie", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_bg1Valid = 1;
  top.io_bg1Color = 0x03e0;
  top.io_bg1Priority = 1;
  top.io_dispcnt = dispcntAllLayers & ~(1u << 8);
  evalLatched(top);
  expectEq("dispcnt disabled bg0 reveals bg1", top.io_outColor, 0x03e0);

  setDefaults(top);
  top.io_bg1Valid = 1;
  top.io_bg1Color = 0x03e0;
  top.io_bg1Priority = 0;
  top.io_dispcnt = dispcntAllLayers & ~(1u << 9);
  evalLatched(top);
  expectEq("dispcnt disabled bg1 falls to backdrop", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_bg2Valid = 1;
  top.io_bg2Color = 0x7c00;
  top.io_bg2Priority = 0;
  top.io_bg3Valid = 1;
  top.io_bg3Color = 0x4210;
  top.io_bg3Priority = 1;
  top.io_dispcnt = dispcntAllLayers & ~(1u << 10);
  evalLatched(top);
  expectEq("dispcnt disabled bg2 reveals bg3", top.io_outColor, 0x4210);

  setDefaults(top);
  top.io_bg3Valid = 1;
  top.io_bg3Color = 0x4210;
  top.io_bg3Priority = 0;
  top.io_dispcnt = dispcntAllLayers & ~(1u << 11);
  evalLatched(top);
  expectEq("dispcnt disabled bg3 falls to backdrop", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgPriority = 1;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 0;
  top.io_dispcnt = dispcntAllLayers & ~(1u << 12);
  evalLatched(top);
  expectEq("dispcnt disabled obj reveals bg", top.io_outColor, 0x03e0);

  setDefaults(top);
  evalLatched(top);
  expectEq("backdrop fallback layer", top.io_outLayer, 5);
  expectEq("backdrop fallback color", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_backdrop = 0x4210;
  top.io_bldcnt = 0x00a0;
  top.io_bldy = 8;
  evalLatched(top);
  expectEq("backdrop brightness first target", top.io_outColor, brightenRef(0x4210, 8));

  setDefaults(top);
  top.io_backdrop = 0x4210;
  top.io_bldcnt = 0x00e0;
  top.io_bldy = 8;
  evalLatched(top);
  expectEq("backdrop darkness first target", top.io_outColor, darkenRef(0x4210, 8));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgPriority = 2;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 0;
  top.io_bldcnt = bldModeAlpha | bldObjFirst | bldBgSecond(0);
  top.io_bldalpha = 0x0808;
  evalLatched(top);
  expectEq("alpha blend selected", top.io_outColor, blendRef(0x7c00, 0x001f, 0x0808));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x0100;
  top.io_bgPriority = 2;
  top.io_objValid = 1;
  top.io_objColor = 0x0008;
  top.io_objPriority = 0;
  top.io_bldcnt = bldModeAlpha | bldObjFirst | bldBgSecond(0);
  top.io_bldalpha = 0x1f1f;
  evalLatched(top);
  expectEq("alpha blend clamps coefficients", top.io_outColor, blendRef(0x0008, 0x0100, 0x1f1f));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgPriority = 0;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 1;
  top.io_backdrop = 0x001f;
  top.io_bldcnt = bldModeAlpha | bldBgFirst(0) | bldBackdropSecond;
  top.io_bldalpha = 0x0808;
  evalLatched(top);
  expectEq("alpha stops at non-target obj", top.io_outColor, 0x03e0);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgPriority = 2;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 0;
  top.io_objSemiTransparent = 1;
  top.io_bldcnt = bldBgSecond(0);
  top.io_bldalpha = 0x0808;
  evalLatched(top);
  expectEq("semi-transparent obj forces alpha", top.io_outColor, blendRef(0x7c00, 0x001f, 0x0808));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgPriority = 2;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 0;
  top.io_objSemiTransparent = 1;
  top.io_backdrop = 0x001f;
  top.io_bldcnt = bldBackdropSecond;
  top.io_bldalpha = 0x0808;
  evalLatched(top);
  expectEq("semi-transparent obj stops at non-target bg", top.io_outColor, 0x7c00);

  setDefaults(top);
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 0;
  top.io_objSemiTransparent = 1;
  top.io_backdrop = 0x001f;
  top.io_bldcnt = bldBackdropSecond;
  top.io_bldalpha = 0x0808;
  evalLatched(top);
  expectEq("semi-transparent obj blends with backdrop second target", top.io_outColor, blendRef(0x7c00, 0x001f, 0x0808));

  setDefaults(top);
  top.io_backdrop = 0x001f;
  top.io_bldcnt = bldModeAlpha | bldBackdropFirst | bldBackdropSecond;
  top.io_bldalpha = 0x0808;
  evalLatched(top);
  expectEq("backdrop first target has no second layer", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_backdrop = 0x001f;
  top.io_bldcnt = bldModeAlpha | bldBackdropFirst | bldBackdropSecond;
  top.io_bldalpha = 0x0404;
  evalLatched(top);
  expectEq("backdrop first target can alpha blend with backdrop fallback", top.io_outColor, blendRef(0x001f, 0x001f, 0x0404));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgPriority = 0;
  top.io_backdrop = 0x001f;
  top.io_bldcnt = bldModeAlpha | bldBgFirst(0) | bldBackdropSecond;
  top.io_bldalpha = 0x0808;
  evalLatched(top);
  expectEq("bg alpha blends with backdrop second target", top.io_outColor, blendRef(0x03e0, 0x001f, 0x0808));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_bg1Valid = 1;
  top.io_bg1Color = 0x03e0;
  top.io_bg1Priority = 1;
  top.io_bg2Valid = 1;
  top.io_bg2Color = 0x7c00;
  top.io_bg2Priority = 2;
  top.io_bldcnt = bldModeAlpha | bldBgFirst(0) | bldBgSecond(1) | bldBgSecond(2);
  top.io_bldalpha = 0x0808;
  evalLatched(top);
  expectEq("multi-bg alpha uses next priority bg second target", top.io_outColor, blendRef(0x001f, 0x03e0, 0x0808));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_bg1Valid = 1;
  top.io_bg1Color = 0x03e0;
  top.io_bg1Priority = 1;
  top.io_bg2Valid = 1;
  top.io_bg2Color = 0x7c00;
  top.io_bg2Priority = 2;
  top.io_bldcnt = bldModeAlpha | bldBgFirst(0) | bldBgSecond(2);
  top.io_bldalpha = 0x0808;
  evalLatched(top);
  expectEq("multi-bg alpha stops when next priority bg is not second target", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x4210;
  top.io_bgPriority = 0;
  top.io_bldcnt = bldModeBright | bldBgFirst(0);
  top.io_bldy = 16;
  evalLatched(top);
  expectEq("brightness selected", top.io_outColor, brightenRef(0x4210, 16));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x4210;
  top.io_bgPriority = 0;
  top.io_bldcnt = bldModeDark | bldBgFirst(0);
  top.io_bldy = 8;
  evalLatched(top);
  expectEq("darkness selected", top.io_outColor, darkenRef(0x4210, 8));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgLayer = 1;
  top.io_bgPriority = 0;
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_winin = 0x003d;
  top.io_x = 4;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win0 disables selected bg layer", top.io_outLayer, 5);
  expectEq("win0 disabled bg falls to backdrop", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 0;
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_winin = 0x002f;
  top.io_x = 4;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win0 disables obj layer", top.io_outLayer, 5);
  expectEq("win0 disabled obj falls to backdrop", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgLayer = 0;
  top.io_bgPriority = 2;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 0;
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_winin = 0x002f;
  top.io_x = 4;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win0 masked obj reveals bg layer", top.io_outLayer, 0);
  expectEq("win0 masked obj reveals bg color", top.io_outColor, 0x03e0);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 1;
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_winin = 0x003e;
  top.io_x = 4;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win0 masked bg reveals obj layer", top.io_outLayer, 4);
  expectEq("win0 masked bg reveals obj color", top.io_outColor, 0x7c00);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_bg1Valid = 1;
  top.io_bg1Color = 0x03e0;
  top.io_bg1Priority = 1;
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_winin = 0x003e;
  top.io_x = 4;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win0 masked top bg reveals lower bg layer", top.io_outLayer, 1);
  expectEq("win0 masked top bg reveals lower bg color", top.io_outColor, 0x03e0);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgLayer = 1;
  top.io_bgPriority = 0;
  top.io_dispcnt = dispcntAllLayers | (1u << 14);
  top.io_win1h = 0xfa05;
  top.io_win1v = 0x000a;
  top.io_winin = 0x3d00;
  top.io_x = 252;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win1 wrapped window disables selected bg layer", top.io_outLayer, 5);
  expectEq("win1 wrapped disabled bg falls to backdrop", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_winout = 0x3000;
  top.io_objWindow = 1;
  top.io_x = 20;
  top.io_y = 4;
  evalLatched(top);
  expectEq("obj window mask selected when another window is enabled", top.io_outLayer, 5);
  expectEq("obj window mask selected without obj-window display bit", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_winin = 0x003f;
  top.io_winout = 0x3000;
  top.io_objWindow = 1;
  top.io_x = 4;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win0 takes priority over obj window layer", top.io_outLayer, 0);
  expectEq("win0 takes priority over obj window color", top.io_outColor, 0x03e0);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x4210;
  top.io_bgPriority = 0;
  top.io_bldcnt = bldModeBright | bldBgFirst(0);
  top.io_bldy = 16;
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_winout = 0x000f;
  top.io_x = 20;
  top.io_y = 4;
  evalLatched(top);
  expectEq("winout disables special effects", top.io_outColor, 0x4210);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x4210;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_bldcnt = bldModeBright | bldBgFirst(0);
  top.io_bldy = 16;
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_winin = 0x0001;
  top.io_x = 4;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win0 disables special effects", top.io_outColor, 0x4210);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x001f;
  top.io_bgPriority = 2;
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 0;
  top.io_objSemiTransparent = 1;
  top.io_bldalpha = 0x0808;
  top.io_bldcnt = bldBgSecond(0);
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_winout = 0x001f;
  top.io_x = 20;
  top.io_y = 4;
  evalLatched(top);
  expectEq("winout keeps semi-transparent obj alpha when effects bit is clear", top.io_outColor, blendRef(0x7c00, 0x001f, 0x0808));

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_dispcnt = dispcntAllLayers | (1u << 15);
  top.io_winout = 0x3000;
  top.io_objWindow = 1;
  evalLatched(top);
  expectEq("obj window uses obj-window enables", top.io_outLayer, 5);
  expectEq("obj window disables bg layer", top.io_outColor, 0x001f);

  setDefaults(top);
  top.io_objValid = 1;
  top.io_objColor = 0x7c00;
  top.io_objPriority = 0;
  top.io_dispcnt = dispcntAllLayers | (1u << 15);
  top.io_winout = 0x1000;
  top.io_objWindow = 1;
  evalLatched(top);
  expectEq("obj window enables obj layer", top.io_outLayer, 4);
  expectEq("obj window obj color", top.io_outColor, 0x7c00);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_dispcnt = dispcntAllLayers | (1u << 13);
  top.io_win0h = 0xe60a;
  top.io_win0v = 0x000a;
  top.io_winin = 0x003e;
  top.io_winout = 0x003f;
  top.io_x = 235;
  top.io_y = 4;
  evalLatched(top);
  expectEq("wrapped win0 disables bg at high x", top.io_outLayer, 5);
  expectEq("wrapped win0 high x backdrop", top.io_outColor, 0x001f);

  top.io_x = 20;
  evalLatched(top);
  expectEq("wrapped win0 outside uses winout layer", top.io_outLayer, 0);
  expectEq("wrapped win0 outside uses winout color", top.io_outColor, 0x03e0);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_dispcnt = dispcntAllLayers | (1u << 13) | (1u << 14);
  top.io_win0h = 0x000a;
  top.io_win0v = 0x000a;
  top.io_win1h = 0x000f;
  top.io_win1v = 0x000f;
  top.io_winin = 0x3f3e;
  top.io_x = 4;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win0 has priority over overlapping win1 layer", top.io_outLayer, 5);
  expectEq("win0 has priority over overlapping win1 color", top.io_outColor, 0x001f);

  top.io_x = 12;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win1 applies outside win0 layer", top.io_outLayer, 0);
  expectEq("win1 applies outside win0 color", top.io_outColor, 0x03e0);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x4210;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_bldcnt = bldModeBright | bldBgFirst(0);
  top.io_bldy = 16;
  top.io_dispcnt = dispcntAllLayers | (1u << 14);
  top.io_win1h = 0x000a;
  top.io_win1v = 0x000a;
  top.io_winin = 0x0100;
  top.io_x = 4;
  top.io_y = 4;
  evalLatched(top);
  expectEq("win1 disables special effects", top.io_outColor, 0x4210);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x4210;
  top.io_bgLayer = 0;
  top.io_bgPriority = 0;
  top.io_bldcnt = bldModeBright | bldBgFirst(0);
  top.io_bldy = 16;
  top.io_dispcnt = dispcntAllLayers | (1u << 15);
  top.io_winout = 0x0100;
  top.io_objWindow = 1;
  evalLatched(top);
  expectEq("obj window disables special effects", top.io_outColor, 0x4210);

  top.io_winout = 0x2100;
  evalLatched(top);
  expectEq("obj window enables special effects", top.io_outColor, brightenRef(0x4210, 16));

  top.io_bldcnt = 0;
  top.io_bldy = 0;
  top.io_hblank = 0;
  top.eval();
  expectEq("blend target controls hold outside hblank", top.io_outColor, brightenRef(0x4210, 16));

  drainPipeline(top);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x4210;
  top.io_bgPriority = 0;
  top.io_enable = 0;
  evalLatched(top);
  top.io_bldcnt = bldModeBright | bldBgFirst(0);
  top.io_bldy = 16;
  top.io_hblank = 1;
  top.io_enable = 1;
  top.io_x = 7;
  top.io_y = 8;
  top.io_addr = 7 + 8 * 240;
  tick(top);
  top.io_hblank = 0;
  top.io_enable = 0;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  expectEq("same-edge hblank pixel waits full merge latency", top.io_pixelWe, 0);
  tick(top);
  expectEq("same-edge hblank pixel uses previous controls", top.io_pixelColor, 0x4210);
  expectEq("same-edge hblank pixel x", top.io_pixelX, 7);
  drainPipeline(top);
  top.io_enable = 1;
  top.io_x = 8;
  top.io_y = 8;
  top.io_addr = 8 + 8 * 240;
  tick(top);
  top.io_enable = 0;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  tick(top);
  expectEq("post-hblank pixel uses new controls", top.io_pixelColor, brightenRef(0x4210, 16));

  drainPipeline(top);
  expectEq("pipeline drained write enable", top.io_pixelWe, 0);

  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgPriority = 0;
  top.io_x = 12;
  top.io_y = 34;
  top.io_addr = 12 + 34 * 240;
  top.io_enable = 0;
  evalLatched(top);
  top.io_enable = 1;
  tick(top);
  top.io_enable = 0;
  top.io_hblank = 0;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  expectEq("pipeline write enable remains low before VHDL latency", top.io_pixelWe, 0);
  tick(top);
  expectEq("pipeline write enable after merge latency", top.io_pixelWe, 1);
  expectEq("pipeline x after merge latency", top.io_pixelX, 12);
  expectEq("pipeline y after merge latency", top.io_pixelY, 34);
  expectEq("pipeline addr after merge latency", top.io_pixelAddr, 12 + 34 * 240);
  expectEq("pipeline color after merge latency", top.io_pixelColor, 0x03e0);
  expectEq("pipeline rgb after merge latency", top.io_pixelRgb18, rgb18Ref(0x03e0));
  expectEq("pipeline layer after merge latency", top.io_pixelLayer, 0);
  tick(top);
  expectEq("pipeline write enable clears after one pixel", top.io_pixelWe, 0);
  top.io_bgColor = 0x7c00;
  top.io_x = 44;
  top.io_y = 55;
  top.io_addr = 44 + 55 * 240;
  top.io_enable = 0;
  for (int i = 0; i < 5; ++i) {
    tick(top);
  }
  expectEq("pipeline color holds while write enable is low", top.io_pixelColor, 0x03e0);
  expectEq("pipeline rgb holds while write enable is low", top.io_pixelRgb18, rgb18Ref(0x03e0));
  expectEq("pipeline x holds while write enable is low", top.io_pixelX, 12);
  expectEq("pipeline addr holds while write enable is low", top.io_pixelAddr, 12 + 34 * 240);

  drainPipeline(top);
  setDefaults(top);
  top.io_bgValid = 1;
  top.io_bgColor = 0x03e0;
  top.io_bgPriority = 0;
  top.io_forcedBlank = 1;
  top.io_x = 5;
  top.io_y = 6;
  top.io_addr = 5 + 6 * 240;
  top.io_enable = 0;
  evalLatched(top);
  top.io_enable = 1;
  tick(top);
  top.io_enable = 0;
  top.io_forcedBlank = 0;
  top.io_hblank = 0;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  expectEq("forced blank pipeline waits full merge latency", top.io_pixelWe, 0);
  tick(top);
  expectEq("pipeline forced blank color is white", top.io_pixelColor, 0x7fff);
  expectEq("pipeline forced blank rgb is white", top.io_pixelRgb18, 0x3ffff);
  expectEq("pipeline forced blank preserves address", top.io_pixelAddr, 5 + 6 * 240);

  if (failures != 0) {
    std::cerr << failures << " drawer merge checks failed\n";
    return 1;
  }

  std::cout << "Drawer merge checks passed\n";
  return 0;
}
