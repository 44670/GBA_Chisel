#include "VObjOverlayBufferCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>

namespace {

int failures = 0;

void tick(VObjOverlayBufferCheck &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
}

void expectEq(const char *name, uint64_t got, uint64_t want) {
  if (got != want) {
    std::cerr << name << ": got 0x" << std::hex << got << " want 0x"
              << want << std::dec << "\n";
    ++failures;
  }
}

void setDefaults(VObjOverlayBufferCheck &top) {
  top.io_vblankEnter = 0;
  top.io_readAddr = 0;
  top.io_readEnable = 0;
  top.io_writeAddr = 0;
  top.io_writeColor = 0;
  top.io_writePriority = 0;
  top.io_writeSemiTransparent = 0;
  top.io_writeObjWindow = 0;
  top.io_writeWe = 0;
}

void initialize(VObjOverlayBufferCheck &top) {
  top.clock = 0;
  top.reset = 1;
  setDefaults(top);
  tick(top);
  top.reset = 0;
  tick(top);
  for (int i = 0; i < 64 && top.io_initClearing; ++i) {
    tick(top);
  }
  expectEq("overlay init clear completes", top.io_initClearing, 0);
}

void writePixel(VObjOverlayBufferCheck &top, uint32_t addr, uint32_t color,
                uint32_t priority, bool semi = false, bool objWindow = false) {
  top.io_writeAddr = addr;
  top.io_writeColor = color;
  top.io_writePriority = priority;
  top.io_writeSemiTransparent = semi ? 1 : 0;
  top.io_writeObjWindow = objWindow ? 1 : 0;
  top.io_writeWe = 1;
  tick(top);
  top.io_writeWe = 0;
  tick(top);
  tick(top);
}

void swapFrame(VObjOverlayBufferCheck &top) {
  top.io_vblankEnter = 1;
  tick(top);
  top.io_vblankEnter = 0;
  tick(top);
}

void readAddr(VObjOverlayBufferCheck &top, uint32_t addr) {
  top.io_readAddr = addr;
  top.io_readEnable = 1;
  tick(top);
  top.io_readEnable = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VObjOverlayBufferCheck top{&context};
  initialize(top);

  writePixel(top, 3, 0x001f, 2);
  readAddr(top, 3);
  expectEq("current write bank is hidden before frame swap", top.io_objValid, 0);

  swapFrame(top);
  readAddr(top, 3);
  expectEq("swapped OBJ valid", top.io_objValid, 1);
  expectEq("swapped OBJ color", top.io_objColor, 0x001f);
  expectEq("swapped OBJ priority", top.io_objPriority, 2);

  swapFrame(top);
  readAddr(top, 3);
  expectEq("unwritten next bank has no stale OBJ", top.io_objValid, 0);

  writePixel(top, 4, 0x001f, 2);
  writePixel(top, 4, 0x03e0, 2);
  writePixel(top, 4, 0x7c00, 1, true);
  swapFrame(top);
  readAddr(top, 4);
  expectEq("lower priority number replaces existing OBJ", top.io_objValid, 1);
  expectEq("lower priority number color", top.io_objColor, 0x7c00);
  expectEq("lower priority number priority", top.io_objPriority, 1);
  expectEq("semi-transparent metadata preserved", top.io_objSemiTransparent, 1);

  swapFrame(top);
  writePixel(top, 5, 0x001f, 0, false, true);
  swapFrame(top);
  readAddr(top, 5);
  expectEq("OBJ-window mark does not create color OBJ", top.io_objValid, 0);
  expectEq("OBJ-window mark survives frame swap", top.io_objWindow, 1);

  if (failures != 0) {
    std::cerr << failures << " OBJ overlay buffer checks failed\n";
    return 1;
  }
  std::cout << "OBJ overlay buffer checks passed\n";
  return 0;
}
