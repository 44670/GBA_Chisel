#include "VThumbFormat0DecodeCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

uint16_t moveShifted(uint8_t shiftType, uint8_t amount, uint8_t rs, uint8_t rd) {
  return ((shiftType & 0x3) << 11) | ((amount & 0x1f) << 6) |
         ((rs & 0x7) << 3) | (rd & 0x7);
}

uint16_t addSub(bool immediate, bool subtract, uint8_t rmOrImm3, uint8_t rn, uint8_t rd) {
  return 0x1800u | (uint16_t{immediate} << 10) | (uint16_t{subtract} << 9) |
         ((rmOrImm3 & 0x7) << 6) | ((rn & 0x7) << 3) | (rd & 0x7);
}

uint32_t armDataProc(uint8_t opcode, bool immediate, uint8_t rn, uint8_t rd, uint16_t op2) {
  return (uint32_t{immediate} << 25) | ((uint32_t{opcode} & 0xf) << 21) |
         (1u << 20) | ((uint32_t{rn} & 0xf) << 16) |
         ((uint32_t{rd} & 0xf) << 12) | (op2 & 0xfff);
}

uint16_t shiftedOp2(uint8_t shiftType, uint8_t amount, uint8_t rs) {
  return ((amount & 0x1f) << 7) | ((shiftType & 0x3) << 5) | (rs & 0x7);
}

void check(VThumbFormat0DecodeCheck &top, const std::string &name, uint16_t instruction,
           uint32_t expectedArm) {
  top.io_instruction = instruction;
  top.eval();

  if (top.io_control_armInstruction != expectedArm) {
    std::cerr << name << " failed: arm=0x" << std::hex
              << top.io_control_armInstruction << " expected=0x" << expectedArm
              << std::dec << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VThumbFormat0DecodeCheck top{&context};

  check(top, "lsl immediate", moveShifted(0, 3, 2, 1), armDataProc(0xd, false, 0, 1, shiftedOp2(0, 3, 2)));
  check(top, "lsl immediate zero", moveShifted(0, 0, 2, 1), armDataProc(0xd, false, 0, 1, shiftedOp2(0, 0, 2)));
  check(top, "lsr immediate", moveShifted(1, 4, 3, 2), armDataProc(0xd, false, 0, 2, shiftedOp2(1, 4, 3)));
  check(top, "lsr immediate zero", moveShifted(1, 0, 3, 2), armDataProc(0xd, false, 0, 2, shiftedOp2(1, 0, 3)));
  check(top, "asr immediate", moveShifted(2, 5, 4, 3), armDataProc(0xd, false, 0, 3, shiftedOp2(2, 5, 4)));
  check(top, "asr immediate zero", moveShifted(2, 0, 4, 3), armDataProc(0xd, false, 0, 3, shiftedOp2(2, 0, 4)));
  check(top, "asr immediate max low register", moveShifted(2, 31, 7, 7), armDataProc(0xd, false, 0, 7, shiftedOp2(2, 31, 7)));
  check(top, "add register", addSub(false, false, 6, 5, 4), armDataProc(0x4, false, 5, 4, 6));
  check(top, "sub register", addSub(false, true, 6, 5, 4), armDataProc(0x2, false, 5, 4, 6));
  check(top, "add immediate3", addSub(true, false, 6, 5, 4), armDataProc(0x4, true, 5, 4, 6));
  check(top, "sub immediate3", addSub(true, true, 6, 5, 4), armDataProc(0x2, true, 5, 4, 6));

  if (failures != 0) {
    std::cerr << failures << " Thumb format0 decode checks failed\n";
    return 1;
  }

  std::cout << "Thumb format0 decode checks passed\n";
  return 0;
}
