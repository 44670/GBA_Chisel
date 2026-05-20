#include "VArmConditionCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

bool expected(uint8_t cond, bool z, bool c, bool n, bool v) {
  switch (cond) {
    case 0x0: return z;
    case 0x1: return !z;
    case 0x2: return c;
    case 0x3: return !c;
    case 0x4: return n;
    case 0x5: return !n;
    case 0x6: return v;
    case 0x7: return !v;
    case 0x8: return c && !z;
    case 0x9: return !c || z;
    case 0xA: return n == v;
    case 0xB: return n != v;
    case 0xC: return !z && n == v;
    case 0xD: return z || n != v;
    case 0xE: return true;
    default: return false;
  }
}

void check(VArmConditionCheck &top, uint8_t cond, bool z, bool c, bool n, bool v) {
  top.io_cond = cond;
  top.io_zero = z;
  top.io_carry = c;
  top.io_negative = n;
  top.io_overflow = v;
  top.eval();

  const bool actual = top.io_execute;
  const bool want = expected(cond, z, c, n, v);
  if (actual != want) {
    std::cerr << "cond=0x" << std::hex << static_cast<int>(cond) << std::dec
              << " z=" << z << " c=" << c << " n=" << n << " v=" << v
              << " expected " << want << " got " << actual << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VArmConditionCheck top{&context};

  for (uint8_t cond = 0; cond < 16; ++cond) {
    for (uint8_t flags = 0; flags < 16; ++flags) {
      check(top, cond, flags & 1, flags & 2, flags & 4, flags & 8);
    }
  }

  if (failures != 0) {
    std::cerr << failures << " ARM condition checks failed\n";
    return 1;
  }

  std::cout << "ARM condition checks passed\n";
  return 0;
}
