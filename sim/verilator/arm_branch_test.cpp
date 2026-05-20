#include "VArmBranchCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

struct Expected {
  uint32_t target;
  uint32_t linkValue;
  bool writeLink;
  bool thumb;
};

int failures = 0;

uint32_t branchInstr(bool link, uint32_t imm24) {
  return 0x0a000000u | (uint32_t{link} << 24) | (imm24 & 0x00ffffffu);
}

void check(VArmBranchCheck &top, const std::string &name, uint32_t instruction, uint32_t pc,
           bool thumbMode, bool useRegister, uint32_t registerValue, bool setThumbMode,
           const Expected &want) {
  top.io_instruction = instruction;
  top.io_pc = pc;
  top.io_thumbMode = thumbMode;
  top.io_useRegister = useRegister;
  top.io_registerValue = registerValue;
  top.io_setThumbMode = setThumbMode;
  top.eval();

  const bool ok = top.io_result_target == want.target &&
                  top.io_result_linkValue == want.linkValue &&
                  top.io_result_writeLink == want.writeLink &&
                  top.io_result_thumb == want.thumb;
  if (!ok) {
    std::cerr << name << " failed: target=0x" << std::hex << top.io_result_target
              << " expected=0x" << want.target
              << " link=0x" << top.io_result_linkValue
              << " expected=0x" << want.linkValue << std::dec
              << " writeLink=" << int(top.io_result_writeLink)
              << " expected=" << want.writeLink
              << " thumb=" << int(top.io_result_thumb)
              << " expected=" << want.thumb << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VArmBranchCheck top{&context};

  check(top, "arm branch forward", branchInstr(false, 2), 0x08000008, false, false, 0, false,
        Expected{0x08000010, 0x08000008, false, false});
  check(top, "arm branch back", branchInstr(false, 0x00ffffff), 0x08000008, false, false, 0, false,
        Expected{0x08000004, 0x08000008, false, false});
  check(top, "arm branch link", branchInstr(true, 0), 0x08000008, false, false, 0, false,
        Expected{0x08000008, 0x08000008, true, false});
  check(top, "thumb branch sign extend", branchInstr(false, 0x00ffffff), 0x08000008, true, false, 0, false,
        Expected{0x08000006, 0x08000008, false, true});
  check(top, "bx to thumb aligns halfword", branchInstr(false, 0), 0x08000008, false, true, 0x08000103, true,
        Expected{0x08000102, 0x08000008, false, true});
  check(top, "bx to arm aligns word", branchInstr(false, 0), 0x08000008, true, true, 0x08000100, true,
        Expected{0x08000100, 0x08000008, false, false});

  if (failures != 0) {
    std::cerr << failures << " ARM branch checks failed\n";
    return 1;
  }

  std::cout << "ARM branch checks passed\n";
  return 0;
}
