#include "VArmDataProcessingDecodeCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

enum AluOp : uint8_t {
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
  uint8_t aluOp;
  bool updateFlags;
  bool writeBack;
  bool switchOperands;
  bool useImmediate;
  bool useShift;
};

int failures = 0;

uint32_t instr(uint8_t opcode, bool setFlags, bool immediate) {
  return (uint32_t{immediate} << 25) | ((uint32_t{opcode} & 0xf) << 21) |
         (uint32_t{setFlags} << 20);
}

Expected model(uint8_t opcode, bool setFlags, bool immediate) {
  uint8_t aluOp = kAnd;
  switch (opcode) {
    case 0x0: aluOp = kAnd; break;
    case 0x1: aluOp = kEor; break;
    case 0x2: aluOp = kSub; break;
    case 0x3: aluOp = kSub; break;
    case 0x4: aluOp = kAdd; break;
    case 0x5: aluOp = kAdc; break;
    case 0x6: aluOp = kSbc; break;
    case 0x7: aluOp = kSbc; break;
    case 0x8: aluOp = kAnd; break;
    case 0x9: aluOp = kEor; break;
    case 0xa: aluOp = kSub; break;
    case 0xb: aluOp = kAdd; break;
    case 0xc: aluOp = kOrr; break;
    case 0xd: aluOp = kMov; break;
    case 0xe: aluOp = kBic; break;
    case 0xf: aluOp = kMvn; break;
  }
  return Expected{
      aluOp,
      setFlags,
      opcode < 8 || opcode >= 12,
      opcode == 0x3 || opcode == 0x7,
      immediate,
      !immediate,
  };
}

void check(VArmDataProcessingDecodeCheck &top, const std::string &name, uint8_t opcode,
           bool setFlags, bool immediate) {
  top.io_instruction = instr(opcode, setFlags, immediate);
  top.eval();

  const auto want = model(opcode, setFlags, immediate);
  const bool ok = top.io_control_aluOp == want.aluOp &&
                  top.io_control_updateFlags == want.updateFlags &&
                  top.io_control_writeBack == want.writeBack &&
                  top.io_control_switchOperands == want.switchOperands &&
                  top.io_control_useImmediate == want.useImmediate &&
                  top.io_control_useShift == want.useShift;
  if (!ok) {
    std::cerr << name << " failed: aluOp=" << int(top.io_control_aluOp)
              << " expected=" << int(want.aluOp)
              << " flags=" << int(top.io_control_updateFlags)
              << " writeBack=" << int(top.io_control_writeBack)
              << " switch=" << int(top.io_control_switchOperands)
              << " imm=" << int(top.io_control_useImmediate)
              << " shift=" << int(top.io_control_useShift) << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VArmDataProcessingDecodeCheck top{&context};

  for (uint8_t opcode = 0; opcode < 16; ++opcode) {
    for (uint8_t flags = 0; flags < 2; ++flags) {
      for (uint8_t imm = 0; imm < 2; ++imm) {
        const bool setFlags = flags != 0;
        const bool immediate = imm != 0;
        check(top, "opcode " + std::to_string(opcode) +
                       " flags " + std::to_string(setFlags) +
                       " immediate " + std::to_string(immediate),
              opcode, setFlags, immediate);
      }
    }
  }

  if (failures != 0) {
    std::cerr << failures << " ARM data-processing decode checks failed\n";
    return 1;
  }

  std::cout << "ARM data-processing decode checks passed\n";
  return 0;
}
