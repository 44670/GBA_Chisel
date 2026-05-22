#include "VThumbAluDecodeCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

uint16_t thumbAlu(uint8_t opcode, uint8_t rs, uint8_t rd) {
  return 0x4000u | ((opcode & 0xf) << 6) | ((rs & 0x7) << 3) | (rd & 0x7);
}

uint32_t armDataProc(uint8_t opcode, uint8_t rn, uint8_t rd, uint16_t op2, bool immediate = false) {
  return (uint32_t{immediate} << 25) | ((uint32_t{opcode} & 0xf) << 21) |
         (1u << 20) | ((uint32_t{rn} & 0xf) << 16) |
         ((uint32_t{rd} & 0xf) << 12) | (op2 & 0xfff);
}

uint16_t regOp2(uint8_t rs) {
  return rs & 0x7;
}

uint16_t regShiftOp2(uint8_t rs, uint8_t shiftType, uint8_t rd) {
  return ((rs & 0x7) << 8) | ((shiftType & 0x3) << 5) | (1u << 4) | (rd & 0x7);
}

void check(VThumbAluDecodeCheck &top, const std::string &name, uint8_t opcode,
           uint8_t rs, uint8_t rd, uint32_t expectedArm, bool expectedMultiply) {
  top.io_instruction = thumbAlu(opcode, rs, rd);
  top.eval();

  const bool ok = top.io_control_armInstruction == expectedArm &&
                  top.io_control_isMultiply == expectedMultiply;
  if (!ok) {
    std::cerr << name << " failed: arm=0x" << std::hex
              << top.io_control_armInstruction << " expected=0x" << expectedArm
              << std::dec << " mul=" << int(top.io_control_isMultiply)
              << " expected=" << expectedMultiply << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VThumbAluDecodeCheck top{&context};

  check(top, "and", 0x0, 3, 2, armDataProc(0x0, 2, 2, regOp2(3)), false);
  check(top, "and max low registers", 0x0, 7, 7, armDataProc(0x0, 7, 7, regOp2(7)), false);
  check(top, "eor", 0x1, 3, 2, armDataProc(0x1, 2, 2, regOp2(3)), false);
  check(top, "lsl register", 0x2, 3, 2, armDataProc(0xd, 2, 2, regShiftOp2(3, 0, 2)), false);
  check(top, "lsr register", 0x3, 3, 2, armDataProc(0xd, 2, 2, regShiftOp2(3, 1, 2)), false);
  check(top, "asr register", 0x4, 3, 2, armDataProc(0xd, 2, 2, regShiftOp2(3, 2, 2)), false);
  check(top, "adc", 0x5, 3, 2, armDataProc(0x5, 2, 2, regOp2(3)), false);
  check(top, "sbc", 0x6, 3, 2, armDataProc(0x6, 2, 2, regOp2(3)), false);
  check(top, "ror register", 0x7, 3, 2, armDataProc(0xd, 2, 2, regShiftOp2(3, 3, 2)), false);
  check(top, "tst", 0x8, 3, 2, armDataProc(0x8, 2, 2, regOp2(3)), false);
  check(top, "neg", 0x9, 3, 2, armDataProc(0x3, 3, 2, 0, true), false);
  check(top, "cmp", 0xa, 3, 2, armDataProc(0xa, 2, 2, regOp2(3)), false);
  check(top, "cmn", 0xb, 3, 2, armDataProc(0xb, 2, 2, regOp2(3)), false);
  check(top, "orr", 0xc, 3, 2, armDataProc(0xc, 2, 2, regOp2(3)), false);
  check(top, "mul flag", 0xd, 3, 2, 0x00120392, true);
  check(top, "mul max low registers", 0xd, 7, 7, 0x00170797, true);
  check(top, "bic", 0xe, 3, 2, armDataProc(0xe, 2, 2, regOp2(3)), false);
  check(top, "mvn", 0xf, 3, 2, armDataProc(0xf, 2, 2, regOp2(3)), false);

  if (failures != 0) {
    std::cerr << failures << " Thumb ALU decode checks failed\n";
    return 1;
  }

  std::cout << "Thumb ALU decode checks passed\n";
  return 0;
}
