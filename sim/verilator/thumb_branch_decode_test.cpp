#include "VThumbBranchDecodeCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

uint16_t conditional(uint8_t condition, uint8_t imm8) {
  return 0xd000u | ((condition & 0xf) << 8) | imm8;
}

uint16_t unconditional(uint16_t imm11) {
  return 0xe000u | (imm11 & 0x7ff);
}

uint16_t longBranch(uint16_t imm11, bool high) {
  return 0xf000u | (uint16_t{high} << 11) | (imm11 & 0x7ff);
}

uint32_t branchArm(uint32_t imm24) {
  return 0x0a000000u | (imm24 & 0x00ffffffu);
}

void check(VThumbBranchDecodeCheck &top, const std::string &name, uint16_t instruction,
           uint32_t expectedArm, uint8_t expectedCondition, bool expectedSwi, bool expectedLong) {
  top.io_instruction = instruction;
  top.eval();

  const bool ok = top.io_control_armInstruction == expectedArm &&
                  top.io_control_condition == expectedCondition &&
                  top.io_control_softwareInterrupt == expectedSwi &&
                  top.io_control_longBranchWithLink == expectedLong;
  if (!ok) {
    std::cerr << name << " failed: arm=0x" << std::hex
              << top.io_control_armInstruction << " expected=0x" << expectedArm
              << std::dec << " cond=" << int(top.io_control_condition)
              << " expected=" << int(expectedCondition)
              << " swi=" << int(top.io_control_softwareInterrupt)
              << " expected=" << expectedSwi
              << " long=" << int(top.io_control_longBranchWithLink)
              << " expected=" << expectedLong << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VThumbBranchDecodeCheck top{&context};

  check(top, "conditional forward", conditional(0x1, 0x04), branchArm(0x000004), 0x1, false, false);
  check(top, "conditional max positive", conditional(0x2, 0x7f), branchArm(0x00007f), 0x2, false, false);
  check(top, "conditional negative", conditional(0x0, 0xfc), branchArm(0xfffffc), 0x0, false, false);
  check(top, "conditional always", conditional(0xe, 0x04), branchArm(0x000004), 0xe, false, false);
  check(top, "software interrupt", conditional(0xf, 0x22), branchArm(0x000022), 0xf, true, false);
  check(top, "unconditional forward", unconditional(0x004), branchArm(0x000004), 0xe, false, false);
  check(top, "unconditional max positive", unconditional(0x3ff), branchArm(0x0003ff), 0xe, false, false);
  check(top, "unconditional negative", unconditional(0x7fc), branchArm(0xfffffc), 0xe, false, false);
  check(top, "long branch low", longBranch(0x123, false), branchArm(0x000123), 0xe, false, true);
  check(top, "long branch high", longBranch(0x123, true), branchArm(0x000123), 0xe, false, true);
  check(top, "long branch sign extension", longBranch(0x7ff, true), branchArm(0xffffff), 0xe, false, true);

  if (failures != 0) {
    std::cerr << failures << " Thumb branch decode checks failed\n";
    return 1;
  }

  std::cout << "Thumb branch decode checks passed\n";
  return 0;
}
