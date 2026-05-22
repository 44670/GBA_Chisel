#include "VThumbImmediateDecodeCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

uint16_t thumbImm(uint8_t opcode, uint8_t rd, uint8_t imm8) {
  return 0x2000u | ((opcode & 0x3) << 11) | ((rd & 0x7) << 8) | imm8;
}

uint32_t armDataProcImm(uint8_t opcode, uint8_t rd, uint8_t imm8) {
  return (1u << 25) | ((uint32_t{opcode} & 0xf) << 21) | (1u << 20) |
         ((uint32_t{rd} & 0x7) << 16) | ((uint32_t{rd} & 0x7) << 12) | imm8;
}

void check(VThumbImmediateDecodeCheck &top, const std::string &name, uint8_t opcode,
           uint8_t rd, uint8_t imm8, uint32_t expectedArm) {
  top.io_instruction = thumbImm(opcode, rd, imm8);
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
  VThumbImmediateDecodeCheck top{&context};

  check(top, "mov immediate", 0, 2, 0x34, armDataProcImm(0xd, 2, 0x34));
  check(top, "cmp immediate", 1, 3, 0x80, armDataProcImm(0xa, 3, 0x80));
  check(top, "add immediate", 2, 4, 0x7f, armDataProcImm(0x4, 4, 0x7f));
  check(top, "sub immediate", 3, 5, 0x01, armDataProcImm(0x2, 5, 0x01));
  check(top, "sub immediate max low register", 3, 7, 0xff, armDataProcImm(0x2, 7, 0xff));

  if (failures != 0) {
    std::cerr << failures << " Thumb immediate decode checks failed\n";
    return 1;
  }

  std::cout << "Thumb immediate decode checks passed\n";
  return 0;
}
