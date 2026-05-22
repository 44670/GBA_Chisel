#include "VColorEffectsCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>

namespace {

int failures = 0;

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

void expectBlend(VColorEffectsCheck &top, const char *name, uint16_t first, uint16_t second, uint16_t bldalpha) {
  top.io_first = first;
  top.io_second = second;
  top.io_bldalpha = bldalpha;
  top.eval();
  const uint16_t want = blendRef(first, second, bldalpha);
  if (top.io_blended != want) {
    std::cerr << name << ": got 0x" << std::hex << top.io_blended << " want 0x" << want << std::dec << "\n";
    ++failures;
  }
}

void expectBrightness(
    VColorEffectsCheck &top,
    const char *name,
    uint16_t color,
    uint16_t bldcnt,
    uint8_t bldy,
    bool firstTarget,
    uint16_t expected) {
  top.io_color = color;
  top.io_bldcnt = bldcnt;
  top.io_bldy = bldy;
  top.io_firstTarget = firstTarget;
  top.eval();
  if (top.io_brightness != expected) {
    std::cerr << name << ": got 0x" << std::hex << top.io_brightness << " want 0x" << expected << std::dec << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VColorEffectsCheck top{&context};

  expectBlend(top, "half red plus half blue", 0x7c00, 0x001f, 0x0808);
  expectBlend(top, "full green plus none", 0x03e0, 0x7c1f, 0x0010);
  expectBlend(top, "coefficient clamp", 0x001f, 0x7c00, 0x1f1f);
  expectBlend(top, "alpha ignores unused high bits", 0x7c00, 0x001f, 0xe808);
  expectBlend(top, "saturating white", 0x7fff, 0x7fff, 0x1010);
  expectBlend(top, "mixed channels", 0x4210, 0x1ce7, 0x0c04);
  expectBlend(top, "zero coefficients produce black", 0x7fff, 0x7fff, 0x0000);
  expectBrightness(top, "brightness increase", 0x4210, 2u << 6, 8, true, brightenRef(0x4210, 8));
  expectBrightness(top, "brightness decrease", 0x4210, 3u << 6, 8, true, darkenRef(0x4210, 8));
  expectBrightness(top, "brightness coefficient clamp", 0x001f, 2u << 6, 31, true, brightenRef(0x001f, 16));
  expectBrightness(top, "darkness coefficient clamp", 0x7c1f, 3u << 6, 31, true, darkenRef(0x7c1f, 16));
  expectBrightness(top, "brightness mode none leaves target unchanged", 0x4210, 0u << 6, 8, true, 0x4210);
  expectBrightness(top, "brightness mode alpha leaves target unchanged", 0x4210, 1u << 6, 8, true, 0x4210);
  expectBrightness(top, "brightness ignores non-target", 0x4210, 2u << 6, 8, false, 0x4210);

  if (failures != 0) {
    return 1;
  }
  return 0;
}
