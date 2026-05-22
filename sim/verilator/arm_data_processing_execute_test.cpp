#include "VArmDataProcessingExecuteCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

constexpr uint8_t kAnd = 0;
constexpr uint8_t kEor = 1;
constexpr uint8_t kSub = 2;
constexpr uint8_t kRsb = 3;
constexpr uint8_t kAdd = 4;
constexpr uint8_t kAdc = 5;
constexpr uint8_t kSbc = 6;
constexpr uint8_t kRsc = 7;
constexpr uint8_t kTst = 8;
constexpr uint8_t kTeq = 9;
constexpr uint8_t kCmp = 10;
constexpr uint8_t kCmn = 11;
constexpr uint8_t kOrr = 12;
constexpr uint8_t kMov = 13;
constexpr uint8_t kBic = 14;
constexpr uint8_t kMvn = 15;

struct Expected {
  uint8_t rd;
  uint32_t value;
  bool writeBack;
  bool updateFlags;
  bool zero;
  bool carry;
  bool negative;
  bool overflow;
};

int failures = 0;

uint32_t dataProc(uint8_t opcode, bool setFlags, bool immediate, uint8_t rn, uint8_t rd,
                  uint16_t op2) {
  return (uint32_t{immediate} << 25) | ((uint32_t{opcode} & 0xf) << 21) |
         (uint32_t{setFlags} << 20) | ((uint32_t{rn} & 0xf) << 16) |
         ((uint32_t{rd} & 0xf) << 12) | (op2 & 0xfff);
}

uint16_t shiftedRegister(uint8_t rm, uint8_t shiftType, uint8_t amount) {
  return ((uint16_t{amount} & 0x1f) << 7) | ((uint16_t{shiftType} & 0x3) << 5) | (rm & 0xf);
}

void check(VArmDataProcessingExecuteCheck &top, const std::string &name, uint32_t instruction,
           uint32_t rnValue, uint32_t rmValue, uint32_t rsValue, bool carryIn,
           const Expected &want) {
  top.io_instruction = instruction;
  top.io_rnValue = rnValue;
  top.io_rmValue = rmValue;
  top.io_rsValue = rsValue;
  top.io_carryIn = carryIn;
  top.eval();

  const bool ok = top.io_result_rd == want.rd &&
                  top.io_result_value == want.value &&
                  top.io_result_writeBack == want.writeBack &&
                  top.io_result_updateFlags == want.updateFlags &&
                  top.io_result_zero == want.zero &&
                  top.io_result_carry == want.carry &&
                  top.io_result_negative == want.negative &&
                  top.io_result_overflow == want.overflow;
  if (!ok) {
    std::cerr << name << " failed: rd=" << int(top.io_result_rd)
              << " value=0x" << std::hex << top.io_result_value << std::dec
              << " wb=" << int(top.io_result_writeBack)
              << " flags=" << int(top.io_result_updateFlags)
              << " z/c/n/v=" << int(top.io_result_zero) << int(top.io_result_carry)
              << int(top.io_result_negative) << int(top.io_result_overflow) << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VArmDataProcessingExecuteCheck top{&context};

  check(top, "add register",
        dataProc(kAdd, false, false, 1, 2, shiftedRegister(3, 0, 0)),
        0x00000010, 0x00000020, 0, false,
        Expected{2, 0x00000030, true, false, false, false, false, false});

  check(top, "and register writeback",
        dataProc(kAnd, true, false, 1, 2, shiftedRegister(3, 0, 0)),
        0xf0f00000, 0xff000000, 0, true,
        Expected{2, 0xf0000000, true, true, false, true, true, false});

  check(top, "eor immediate writeback",
        dataProc(kEor, true, true, 1, 2, 0x0ff),
        0x000000ff, 0, 0, false,
        Expected{2, 0x00000000, true, true, true, false, false, false});

  check(top, "add shifted register",
        dataProc(kAdd, true, false, 1, 2, shiftedRegister(3, 0, 2)),
        0x00000001, 0x40000000, 0, false,
        Expected{2, 0x00000001, true, true, false, false, false, false});

  check(top, "add signed overflow",
        dataProc(kAdd, true, true, 1, 2, 0x001),
        0x7fffffff, 0, 0, false,
        Expected{2, 0x80000000, true, true, false, false, true, true});

  check(top, "rsb immediate",
        dataProc(kRsb, true, true, 1, 4, 0x005),
        0x00000002, 0, 0, false,
        Expected{4, 0x00000003, true, true, false, true, false, false});

  check(top, "rsb borrow",
        dataProc(kRsb, true, true, 1, 4, 0x001),
        0x00000005, 0, 0, false,
        Expected{4, 0xfffffffc, true, true, false, false, true, false});

  check(top, "sub borrow",
        dataProc(kSub, true, true, 1, 4, 0x001),
        0x00000000, 0, 0, false,
        Expected{4, 0xffffffff, true, true, false, false, true, false});

  check(top, "sub signed overflow",
        dataProc(kSub, true, true, 1, 4, 0x001),
        0x80000000, 0, 0, false,
        Expected{4, 0x7fffffff, true, true, false, true, false, true});

  check(top, "adc carry in",
        dataProc(kAdc, true, true, 1, 4, 0x001),
        0xffffffff, 0, 0, true,
        Expected{4, 0x00000001, true, true, false, true, false, false});

  check(top, "adc signed overflow",
        dataProc(kAdc, true, true, 1, 4, 0x000),
        0x7fffffff, 0, 0, true,
        Expected{4, 0x80000000, true, true, false, false, true, true});

  check(top, "sbc borrow in",
        dataProc(kSbc, true, true, 1, 4, 0x003),
        0x00000005, 0, 0, false,
        Expected{4, 0x00000001, true, true, false, true, false, false});

  check(top, "rsc switches operands",
        dataProc(kRsc, true, true, 1, 4, 0x005),
        0x00000003, 0, 0, true,
        Expected{4, 0x00000002, true, true, false, true, false, false});

  check(top, "rsc borrow in",
        dataProc(kRsc, true, true, 1, 4, 0x003),
        0x00000005, 0, 0, false,
        Expected{4, 0xfffffffd, true, true, false, false, true, false});

  check(top, "rsc signed overflow",
        dataProc(kRsc, true, false, 1, 4, shiftedRegister(3, 0, 0)),
        0xffffffff, 0x7fffffff, 0, true,
        Expected{4, 0x80000000, true, true, false, false, true, true});

  check(top, "movs immediate keeps old carry",
        dataProc(kMov, true, true, 0, 5, 0x000),
        0, 0, 0, true,
        Expected{5, 0x00000000, true, true, true, true, false, false});

  check(top, "movs shifted register uses shifter carry",
        dataProc(kMov, true, false, 0, 5, shiftedRegister(3, 1, 1)),
        0, 0x00000003, 0, false,
        Expected{5, 0x00000001, true, true, false, true, false, false});

  check(top, "tst no writeback",
        dataProc(kTst, true, false, 1, 7, shiftedRegister(3, 0, 0)),
        0x0f0f0000, 0x00ff0000, 0, false,
        Expected{7, 0x000f0000, false, true, false, false, false, false});

  check(top, "teq no writeback",
        dataProc(kTeq, true, true, 1, 7, 0x00f),
        0x0000ff00, 0, 0, true,
        Expected{7, 0x0000ff0f, false, true, false, true, false, false});

  check(top, "cmp no writeback",
        dataProc(kCmp, true, true, 1, 7, 0x001),
        0x00000000, 0, 0, false,
        Expected{7, 0xffffffff, false, true, false, false, true, false});

  check(top, "cmn no writeback",
        dataProc(kCmn, true, true, 1, 7, 0x001),
        0xffffffff, 0, 0, false,
        Expected{7, 0x00000000, false, true, true, true, false, false});

  check(top, "orr immediate",
        dataProc(kOrr, false, true, 1, 4, 0x0f0),
        0x00000f00, 0, 0, false,
        Expected{4, 0x00000ff0, true, false, false, false, false, false});

  check(top, "orr shifted register carry",
        dataProc(kOrr, true, false, 1, 4, shiftedRegister(3, 1, 1)),
        0x00000000, 0x00000003, 0, false,
        Expected{4, 0x00000001, true, true, false, true, false, false});

  check(top, "bic immediate clears high byte",
        dataProc(kBic, false, true, 2, 4, 0x4ff),
        0x01001f80, 0, 0, false,
        Expected{4, 0x00001f80, true, false, false, true, false, false});

  check(top, "bic immediate keeps cpu set count",
        dataProc(kBic, false, true, 4, 4, 0x60e),
        0x00001f80, 0, 0, false,
        Expected{4, 0x00001f80, true, false, false, false, false, false});

  check(top, "mvn immediate",
        dataProc(kMvn, true, true, 0, 4, 0x0f0),
        0, 0, 0, false,
        Expected{4, 0xffffff0f, true, true, false, false, true, false});

  if (failures != 0) {
    std::cerr << failures << " ARM data-processing execute checks failed\n";
    return 1;
  }

  std::cout << "ARM data-processing execute checks passed\n";
  return 0;
}
