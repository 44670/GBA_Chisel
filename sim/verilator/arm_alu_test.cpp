#include "VArmAluCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

enum Op : uint8_t {
  kAnd = 0,
  kEor = 1,
  kSub = 2,
  kAdd = 3,
  kAdc = 4,
  kSbc = 5,
  kOrr = 6,
  kMov = 7,
  kBic = 8,
  kMvn = 9,
};

struct Expected {
  uint32_t value;
  bool zero;
  bool carry;
  bool negative;
  bool overflow;
};

int failures = 0;

Expected model(uint8_t op, uint32_t a, uint32_t b, bool carryIn, bool shifterCarry) {
  uint64_t wide = 0;
  uint32_t value = 0;
  bool carry = shifterCarry;
  bool overflow = false;

  switch (op) {
    case kAnd: value = a & b; break;
    case kEor: value = a ^ b; break;
    case kOrr: value = a | b; break;
    case kMov: value = b; break;
    case kBic: value = a & ~b; break;
    case kMvn: value = ~b; break;
    case kAdd:
    case kAdc:
      wide = uint64_t{a} + uint64_t{b} + ((op == kAdc && carryIn) ? 1 : 0);
      value = static_cast<uint32_t>(wide);
      carry = (wide >> 32) != 0;
      overflow = ((a ^ value) & (b ^ value) & 0x80000000u) != 0;
      break;
    case kSub:
    case kSbc: {
      const uint64_t borrow = (op == kSbc && !carryIn) ? 1 : 0;
      const uint64_t subtrahend = uint64_t{b} + borrow;
      value = static_cast<uint32_t>(uint64_t{a} - subtrahend);
      carry = uint64_t{a} >= subtrahend;
      overflow = ((a ^ b) & (a ^ value) & 0x80000000u) != 0;
      break;
    }
    default:
      value = b;
      break;
  }

  return Expected{value, value == 0, carry, (value >> 31) != 0, overflow};
}

void check(VArmAluCheck &top, const std::string &name, uint8_t op, uint32_t a,
           uint32_t b, bool carryIn, bool shifterCarry) {
  top.io_op = op;
  top.io_op1 = a;
  top.io_op2 = b;
  top.io_carryIn = carryIn;
  top.io_shifterCarry = shifterCarry;
  top.eval();

  const auto want = model(op, a, b, carryIn, shifterCarry);
  const bool ok = top.io_result_value == want.value &&
                  top.io_result_zero == want.zero &&
                  top.io_result_carry == want.carry &&
                  top.io_result_negative == want.negative &&
                  top.io_result_overflow == want.overflow;
  if (!ok) {
    std::cerr << name << " failed: value=0x" << std::hex << top.io_result_value
              << " expected=0x" << want.value << std::dec
              << " z/c/n/v=" << int(top.io_result_zero) << int(top.io_result_carry)
              << int(top.io_result_negative) << int(top.io_result_overflow)
              << " expected=" << want.zero << want.carry << want.negative
              << want.overflow << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VArmAluCheck top{&context};

  check(top, "and", kAnd, 0xF0F0000F, 0x0FF00FF0, false, true);
  check(top, "eor", kEor, 0xAAAAAAAA, 0x00FF00FF, false, false);
  check(top, "orr", kOrr, 0x10000000, 0x00000001, false, true);
  check(top, "mov zero", kMov, 0x12345678, 0x00000000, false, false);
  check(top, "bic", kBic, 0xFFFF00FF, 0x00FF000F, false, true);
  check(top, "mvn", kMvn, 0, 0x0000FFFF, false, false);
  check(top, "add carry", kAdd, 0xFFFFFFFF, 0x00000001, false, false);
  check(top, "add overflow", kAdd, 0x7FFFFFFF, 0x00000001, false, false);
  check(top, "adc with carry", kAdc, 0x00000001, 0x00000001, true, false);
  check(top, "adc carry out", kAdc, 0xFFFFFFFF, 0x00000000, true, false);
  check(top, "adc overflow", kAdc, 0x7FFFFFFF, 0x00000000, true, false);
  check(top, "sub no borrow", kSub, 0x00000003, 0x00000001, false, false);
  check(top, "sub equal zero carry", kSub, 0x12345678, 0x12345678, false, false);
  check(top, "sub borrow", kSub, 0x00000000, 0x00000001, false, false);
  check(top, "sub overflow", kSub, 0x80000000, 0x00000001, false, false);
  check(top, "sbc carry set", kSbc, 0x00000003, 0x00000001, true, false);
  check(top, "sbc carry clear", kSbc, 0x00000003, 0x00000001, false, false);
  check(top, "sbc borrow to zero", kSbc, 0x00000001, 0x00000000, false, false);
  check(top, "sbc borrow past word", kSbc, 0x00000001, 0xFFFFFFFF, false, false);
  check(top, "sbc overflow uses operand sign", kSbc, 0x80000000, 0x7FFFFFFF, false, false);

  if (failures != 0) {
    std::cerr << failures << " ARM ALU checks failed\n";
    return 1;
  }

  std::cout << "ARM ALU checks passed\n";
  return 0;
}
