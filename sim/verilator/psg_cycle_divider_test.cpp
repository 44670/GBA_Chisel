#include "VPsgCycleDividerCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VPsgCycleDividerCheck &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
  top.clock = 0;
  top.eval();
}

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

void initialize(VPsgCycleDividerCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_newCycles = 0;
  top.io_newCyclesValid = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void driveCycles(VPsgCycleDividerCheck &top, uint8_t cycles) {
  top.io_newCycles = cycles;
  top.io_newCyclesValid = 1;
  tick(top);
  top.io_newCycles = 0;
  top.io_newCyclesValid = 0;
  top.eval();
}

void idle(VPsgCycleDividerCheck &top) {
  top.io_newCycles = 0;
  top.io_newCyclesValid = 0;
  tick(top);
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VPsgCycleDividerCheck top{&context};
  initialize(top);

  expectEq("reset tick", top.io_tick, 0);
  expectEq("reset cycle sum", top.io_debugCycleSum, 0);

  driveCycles(top, 3);
  expectEq("three cycles do not tick", top.io_tick, 0);
  expectEq("three cycles accumulate", top.io_debugCycleSum, 3);
  idle(top);
  expectEq("idle below threshold does not tick", top.io_tick, 0);
  expectEq("idle below threshold preserves sum", top.io_debugCycleSum, 3);

  driveCycles(top, 1);
  expectEq("valid threshold cycle does not tick", top.io_tick, 0);
  expectEq("valid threshold cycle accumulates to four", top.io_debugCycleSum, 4);
  idle(top);
  expectEq("first idle after threshold ticks", top.io_tick, 1);
  expectEq("first idle after threshold subtracts four", top.io_debugCycleSum, 0);
  idle(top);
  expectEq("second idle after threshold clears tick", top.io_tick, 0);

  driveCycles(top, 8);
  expectEq("eight valid cycles do not tick immediately", top.io_tick, 0);
  expectEq("eight valid cycles accumulate", top.io_debugCycleSum, 8);
  driveCycles(top, 4);
  expectEq("backlogged valid cycle still does not tick", top.io_tick, 0);
  expectEq("backlogged valid cycle only accumulates", top.io_debugCycleSum, 12);
  idle(top);
  expectEq("backlog first idle tick", top.io_tick, 1);
  expectEq("backlog first idle subtracts", top.io_debugCycleSum, 8);
  idle(top);
  expectEq("backlog second idle tick", top.io_tick, 1);
  expectEq("backlog second idle subtracts", top.io_debugCycleSum, 4);
  idle(top);
  expectEq("backlog third idle tick", top.io_tick, 1);
  expectEq("backlog third idle subtracts", top.io_debugCycleSum, 0);

  driveCycles(top, 250);
  driveCycles(top, 10);
  expectEq("cycle sum wraps at eight bits", top.io_debugCycleSum, 4);
  expectEq("wrapped valid cycle does not tick", top.io_tick, 0);
  idle(top);
  expectEq("wrapped threshold drains on idle", top.io_tick, 1);
  expectEq("wrapped threshold subtracts to zero", top.io_debugCycleSum, 0);

  if (failures != 0) {
    std::cerr << failures << " failures\n";
    return 1;
  }
  return 0;
}
