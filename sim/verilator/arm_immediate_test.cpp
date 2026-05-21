#include "VArmImmediateCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

struct Expected {
  uint32_t value;
  bool carry;
  bool useOldCarry;
};

int failures = 0;

uint32_t ror(uint32_t value, uint8_t amount) {
  return (value >> amount) | (value << (32 - amount));
}

Expected model(uint16_t op2) {
  const uint8_t rotateAmount = static_cast<uint8_t>(((op2 >> 8) & 0xf) * 2);
  const uint32_t base = op2 & 0xff;
  if (rotateAmount == 0) {
    return Expected{base, false, true};
  }
  return Expected{ror(base, rotateAmount), ((base >> (rotateAmount - 1)) & 1) != 0, false};
}

void check(VArmImmediateCheck &top, const std::string &name, uint16_t op2) {
  top.io_op2 = op2;
  top.eval();

  const auto want = model(op2);
  const bool ok = top.io_result_value == want.value &&
                  top.io_result_carry == want.carry &&
                  top.io_result_useOldCarry == want.useOldCarry;
  if (!ok) {
    std::cerr << name << " failed: value=0x" << std::hex << top.io_result_value
              << " expected=0x" << want.value << std::dec
              << " carry=" << int(top.io_result_carry)
              << " expected=" << want.carry
              << " useOldCarry=" << int(top.io_result_useOldCarry)
              << " expected=" << want.useOldCarry << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VArmImmediateCheck top{&context};

  check(top, "zero rotate zero", 0x000);
  check(top, "zero rotate value", 0x0ab);
  check(top, "rotate two no carry", 0x180);
  check(top, "rotate two with carry", 0x102);
  check(top, "rotate eight", 0x401);
  check(top, "rotate sixteen", 0x880);
  check(top, "rotate twenty four to 512", 0xc02);
  check(top, "rotate thirty", 0xf02);

  if (failures != 0) {
    std::cerr << failures << " ARM immediate checks failed\n";
    return 1;
  }

  std::cout << "ARM immediate checks passed\n";
  return 0;
}
