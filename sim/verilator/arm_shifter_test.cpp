#include "VArmShifterCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

enum ShiftType : uint8_t {
  kLsl = 0,
  kLsr = 1,
  kAsr = 2,
  kRor = 3,
};

struct Expected {
  uint32_t value;
  bool carry;
};

int failures = 0;

uint32_t ror(uint32_t value, uint8_t amount) {
  return (value >> amount) | (value << (32 - amount));
}

Expected model(uint32_t value, uint8_t shiftType, uint8_t rawAmount, bool registerShift, bool carryIn) {
  const bool immZero = !registerShift && ((rawAmount & 0x1f) == 0);
  const bool rrx = immZero && shiftType == kRor;
  const bool immLongShift = immZero && (shiftType == kLsr || shiftType == kAsr);
  const bool rorRegisterWrap = registerShift && shiftType == kRor && rawAmount > 32;
  const uint8_t amount = immLongShift ? 32 : (rorRegisterWrap ? (rawAmount & 0x1f) : rawAmount);

  if (rrx) {
    return Expected{(uint32_t{carryIn} << 31) | (value >> 1), (value & 1) != 0};
  }

  switch (shiftType) {
    case kLsl:
      if (amount >= 32) {
        return Expected{0, amount == 32 && (value & 1) != 0};
      }
      if (amount > 0) {
        return Expected{value << amount, ((value >> (32 - amount)) & 1) != 0};
      }
      return Expected{value, carryIn};
    case kLsr:
      if (amount >= 32) {
        return Expected{0, amount == 32 && ((value >> 31) & 1) != 0};
      }
      if (amount > 0) {
        return Expected{value >> amount, ((value >> (amount - 1)) & 1) != 0};
      }
      return Expected{value, carryIn};
    case kAsr:
      if (amount >= 32) {
        return Expected{(value & 0x80000000u) ? 0xffffffffu : 0, ((value >> 31) & 1) != 0};
      }
      if (amount > 0) {
        return Expected{static_cast<uint32_t>(static_cast<int32_t>(value) >> amount),
                        ((value >> (amount - 1)) & 1) != 0};
      }
      return Expected{value, carryIn};
    case kRor:
      if (registerShift && rawAmount != 0 && (rawAmount & 0x1f) == 0) {
        return Expected{value, ((value >> 31) & 1) != 0};
      }
      if (amount >= 32) {
        return Expected{value, ((value >> 31) & 1) != 0};
      }
      if (amount > 0) {
        return Expected{ror(value, amount), ((value >> (amount - 1)) & 1) != 0};
      }
      return Expected{value, carryIn};
    default:
      return Expected{value, carryIn};
  }
}

void check(VArmShifterCheck &top, const std::string &name, uint32_t value,
           uint8_t shiftType, uint8_t rawAmount, bool registerShift, bool carryIn) {
  top.io_value = value;
  top.io_shiftType = shiftType;
  top.io_rawAmount = rawAmount;
  top.io_registerShift = registerShift;
  top.io_carryIn = carryIn;
  top.eval();

  const auto want = model(value, shiftType, rawAmount, registerShift, carryIn);
  const bool ok = top.io_result_value == want.value && top.io_result_carry == want.carry;
  if (!ok) {
    std::cerr << name << " failed: value=0x" << std::hex << top.io_result_value
              << " expected=0x" << want.value << std::dec
              << " carry=" << int(top.io_result_carry)
              << " expected=" << want.carry << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VArmShifterCheck top{&context};

  check(top, "lsl zero", 0x80000001, kLsl, 0, false, true);
  check(top, "lsl one", 0x80000001, kLsl, 1, false, false);
  check(top, "lsl thirty two", 0x80000001, kLsl, 32, true, false);
  check(top, "lsl over thirty two", 0x80000001, kLsl, 33, true, true);
  check(top, "lsr immediate zero means thirty two", 0x80000000, kLsr, 0, false, false);
  check(top, "lsr register zero", 0x80000000, kLsr, 0, true, true);
  check(top, "lsr register thirty two", 0x80000001, kLsr, 32, true, false);
  check(top, "lsr register over thirty two", 0x80000000, kLsr, 33, true, true);
  check(top, "asr immediate zero means thirty two", 0x80000000, kAsr, 0, false, false);
  check(top, "asr normal", 0xf0000000, kAsr, 4, false, false);
  check(top, "asr positive thirty two", 0x70000000, kAsr, 32, true, true);
  check(top, "asr negative thirty two", 0x80000000, kAsr, 32, true, false);
  check(top, "asr positive over thirty two", 0x70000000, kAsr, 33, true, true);
  check(top, "asr negative over thirty two", 0x80000000, kAsr, 33, true, false);
  check(top, "ror immediate zero is rrx", 0x00000003, kRor, 0, false, true);
  check(top, "ror immediate zero rrx carry clear", 0x80000001, kRor, 0, false, false);
  check(top, "ror normal", 0x80000001, kRor, 4, false, false);
  check(top, "ror thirty two", 0x80000001, kRor, 32, true, false);
  check(top, "ror register wraps over thirty two", 0x80000001, kRor, 33, true, false);
  check(top, "ror register wraps max amount", 0x80000001, kRor, 255, true, false);
  check(top, "ror register wrap zero", 0x80000001, kRor, 64, true, false);
  check(top, "ror register wrap zero large", 0x7fffffff, kRor, 96, true, true);

  if (failures != 0) {
    std::cerr << failures << " ARM shifter checks failed\n";
    return 1;
  }

  std::cout << "ARM shifter checks passed\n";
  return 0;
}
