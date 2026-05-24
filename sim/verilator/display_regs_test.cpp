#include "VDisplayRegsCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VDisplayRegsCheck &top) {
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

bool isWriteOnlyDisplayHalf(uint32_t index) {
  return (index >= 8 && index <= 35) || index == 38 || index == 42;
}

bool isWriteOnlyDisplayAccess(uint32_t addr, uint8_t access) {
  const uint32_t offset = addr & 0x7f;
  const uint32_t wordOffset = offset & ~3u;
  const uint32_t lowIndex = (wordOffset >> 1) & 0x3f;
  const uint32_t addressedIndex = (offset >> 1) & 0x3f;
  return isWriteOnlyDisplayHalf(addressedIndex) ||
         (access == 2 && isWriteOnlyDisplayHalf(lowIndex + 1));
}

void initialize(VDisplayRegsCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 0;
  top.io_gbOn = 1;
  top.io_lockspeed = 0;
  top.io_vramBlockMode = 0;
  top.io_newCycles = 0;
  top.io_newCyclesValid = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

uint32_t read(VDisplayRegsCheck &top, uint32_t addr, uint8_t access) {
  top.io_req_addr = addr;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("read done", top.io_resp_done, 1);
  const uint32_t value = top.io_resp_readData;
  top.io_req_enable = 0;
  top.eval();
  return value;
}

void write(VDisplayRegsCheck &top, uint32_t addr, uint32_t data, uint8_t access, uint8_t byteEnable) {
  top.io_req_addr = addr;
  top.io_req_writeData = data;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = byteEnable;
  top.eval();
  const bool writeOnlyAccess = isWriteOnlyDisplayAccess(addr, access);
  expectEq("write done", top.io_resp_done, writeOnlyAccess ? 0 : 1);
  expectEq("write unread", top.io_resp_unread, writeOnlyAccess ? 1 : 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
}

void expectWriteOnlyRead(VDisplayRegsCheck &top, const std::string &name,
                         uint32_t addr, uint8_t access) {
  top.io_req_addr = addr;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq(name + " not done", top.io_resp_done, 0);
  expectEq(name + " unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidRead(VDisplayRegsCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid display read not done", top.io_resp_done, 0);
  expectEq("invalid display read unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidWrite(VDisplayRegsCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0xffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid display write not done", top.io_resp_done, 0);
  expectEq("invalid display write unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void pulseCycles(VDisplayRegsCheck &top, uint8_t cycles = 1) {
  top.io_newCycles = cycles;
  top.io_newCyclesValid = 1;
  tick(top);
  top.io_newCyclesValid = 0;
  top.io_newCycles = 0;
  top.eval();
}

void idleTick(VDisplayRegsCheck &top) {
  top.io_newCyclesValid = 0;
  top.io_newCycles = 0;
  tick(top);
}

void advance(VDisplayRegsCheck &top, uint8_t cycles = 1) {
  pulseCycles(top, cycles);
  idleTick(top);
}

void pulseOnlyCycles(VDisplayRegsCheck &top, int cycles) {
  while (cycles > 0) {
    const uint8_t step = cycles > 255 ? 255 : cycles;
    pulseCycles(top, step);
    cycles -= step;
  }
}

void advanceCycles(VDisplayRegsCheck &top, int cycles) {
  while (cycles > 0) {
    const uint8_t step = cycles > 255 ? 255 : cycles;
    advance(top, step);
    cycles -= step;
  }
}

void advanceOneLine(VDisplayRegsCheck &top) {
  advanceCycles(top, 1008 + 224);
  idleTick(top);
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VDisplayRegsCheck top{&context};
  initialize(top);

  expectEq("dispcnt reset forced blank", read(top, 0x04000000, 1), 0x0080);
  write(top, 0x04000000, 0x00000003, 0, 0x1);
  expectEq("dispcnt low byte write", read(top, 0x04000000, 1), 0x0003);
  write(top, 0x04000001, 0x00000012, 0, 0x2);
  expectEq("dispcnt high byte write", read(top, 0x04000000, 1), 0x1203);
  write(top, 0x04000002, 0x0000a55a, 1, 0xc);
  expectEq("greenswap halfword read", read(top, 0x04000002, 1), 0xa55a);
  expectEq("dispcnt and greenswap word read", read(top, 0x04000000, 2), 0xa55a1203);
  write(top, 0x04000003, 0x0000003c, 0, 0x8);
  expectEq("greenswap high byte write", read(top, 0x04000002, 1), 0x3c5a);
  write(top, 0x04000020, 0x55661234, 2, 0xf);
  top.io_req_addr = 0x04000000;
  top.io_req_writeData = 0xffffffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 1;
  top.eval();
  tick(top);
  top.io_req_reset = 0;
  top.io_req_enable = 0;
  top.eval();
  expectEq("bus reset restores dispcnt default", read(top, 0x04000000, 1), 0x0080);
  expectEq("bus reset clears greenswap", read(top, 0x04000002, 1), 0x0000);
  expectEq("bus reset restores bg2pa default", top.io_state_bg2pa, 0x0100);
  expectEq("bus reset suppresses same-cycle dispcnt write", top.io_state_dispcnt, 0x0080);
  for (int i = 0; i < 64; ++i) {
    tick(top);
  }
  expectEq("vcount does not advance without cycle pulses", read(top, 0x04000006, 1), 0x0000);
  write(top, 0x04000006, 0x0000007b, 1, 0xc);
  expectEq("vcount ignores writes", read(top, 0x04000006, 1), 0x0000);
  top.io_vramBlockMode = 1;
  top.eval();
  expectEq("vram blocked during visible block window", top.io_state_vramBlocked, 1);
  top.io_vramBlockMode = 0;
  top.io_gbOn = 0;
  pulseOnlyCycles(top, 1232);
  idleTick(top);
  expectEq("gb_on low holds vcount", read(top, 0x04000006, 1), 0x0000);
  expectEq("gb_on low holds dot", top.io_state_dot, 0);
  top.io_gbOn = 1;
  top.io_lockspeed = 1;
  pulseOnlyCycles(top, 160);
  idleTick(top);
  expectEq("lockspeed pixelpos starts at first visible pixel", top.io_state_pixelpos, 0);
  pulseOnlyCycles(top, 2);
  idleTick(top);
  expectEq("lockspeed pixelpos follows visible cycles", top.io_state_pixelpos, 1);
  initialize(top);

  write(top, 0x04000004, 0x00000010, 1, 0x3);
  pulseOnlyCycles(top, 1008);
  expectEq("hblank waits for idle tick after cycle pulse", read(top, 0x04000004, 1) & 0x0002, 0);
  expectEq("hblank irq waits for idle tick after cycle pulse", top.io_irqFlags & 0x2, 0);
  idleTick(top);
  expectEq("hblank enters on idle tick after threshold", read(top, 0x04000004, 1) & 0x0002, 0x0002);
  expectEq("hblank irq enters on idle tick after threshold", top.io_irqFlags & 0x2, 0x2);
  initialize(top);

  write(top, 0x04000004, 0x00000018, 1, 0x3);
  advanceCycles(top, 1007);
  expectEq("pre-hblank vcount", read(top, 0x04000006, 1), 0x0000);
  expectEq("pre-hblank dispstat hblank clear", read(top, 0x04000004, 1) & 0x0002, 0);
  expectEq("pre-hblank dot", top.io_state_dot, 1007);
  advance(top);
  expectEq("hblank entry vcount unchanged", read(top, 0x04000006, 1), 0x0000);
  expectEq("hblank entry status bit", read(top, 0x04000004, 1) & 0x0002, 0x0002);
  expectEq("hblank entry irq pulse", top.io_irqFlags & 0x2, 0x2);
  expectEq("hblank entry visible trigger", top.io_state_hblankTrigger, 1);
  expectEq("hblank entry pixelpos clamps to 240", top.io_state_pixelpos, 240);
  expectEq("hblank entry dot", top.io_state_dot, 1008);
  write(top, 0x04000004, 0x00000018, 1, 0x3);
  expectEq("dispstat write preserves live hblank bit", read(top, 0x04000004, 1) & 0x0002, 0x0002);
  advanceCycles(top, 224);
  expectEq("next line vcount", read(top, 0x04000006, 1), 0x0001);
  expectEq("next line hblank clear", read(top, 0x04000004, 1) & 0x0002, 0);
  expectEq("next line visible trigger clears", top.io_state_hblankTrigger, 0);
  expectEq("next line trigger pulses", top.io_state_lineTrigger, 1);
  expectEq("next line dot reset", top.io_state_dot, 0);
  idleTick(top);
  expectEq("drawline follows line trigger in maxspeed mode", top.io_state_drawline, 1);
  expectEq("line trigger clears after drawline", top.io_state_lineTrigger, 0);

  advanceCycles(top, 1232 * 158 + 1008);
  expectEq("line 159 hblank vcount", read(top, 0x04000006, 1), 159);
  expectEq("line 159 hblank status", read(top, 0x04000004, 1) & 0x0002, 0x0002);
  expectEq("line 159 hblank visible trigger", top.io_state_hblankTrigger, 1);
  advanceCycles(top, 224);
  expectEq("vblank entry vcount", read(top, 0x04000006, 1), 160);
  expectEq("vblank entry status bit", read(top, 0x04000004, 1) & 0x0001, 0x0001);
  expectEq("vblank entry irq pulse", top.io_irqFlags & 0x1, 0x1);
  expectEq("vblank trigger pulses", top.io_state_vblankTrigger, 1);
  expectEq("refpoint update pulses on vblank entry", top.io_state_refpointUpdate, 1);
  advanceCycles(top, 1008);
  expectEq("vblank hblank status bit", read(top, 0x04000004, 1) & 0x0002, 0x0002);
  expectEq("vblank hblank suppresses visible trigger", top.io_state_hblankTrigger, 0);
  expectEq("vblank hblank emits invsync newline", top.io_state_newlineInvsync, 1);
  advanceCycles(top, 224);
  expectEq("vblank hblank advances to line 161", read(top, 0x04000006, 1), 161);
  expectEq("vblank line advance triggers drawer bookkeeping", top.io_state_lineTrigger, 1);
  advanceCycles(top, 1232 * 65);
  expectEq("last vblank-active line", read(top, 0x04000006, 1), 226);
  expectEq("line 226 vblank status", read(top, 0x04000004, 1) & 0x0001, 0x0001);
  advanceCycles(top, 1232);
  expectEq("line 227 vblank clear", read(top, 0x04000006, 1), 227);
  expectEq("line 227 vblank status clear", read(top, 0x04000004, 1) & 0x0001, 0);
  advanceCycles(top, 1232);
  expectEq("frame wrap vcount", read(top, 0x04000006, 1), 0);
  expectEq("frame wrap status clear", read(top, 0x04000004, 1) & 0x0003, 0);
  expectEq("frame wrap dot reset", top.io_state_dot, 0);
  initialize(top);

  advanceCycles(top, 1008);
  expectEq("video dma start suppressed on line 0 hblank", top.io_state_videoDmaStart, 0);
  advanceCycles(top, 224 + 1008);
  expectEq("video dma start suppressed on line 1 hblank", top.io_state_videoDmaStart, 0);
  advanceCycles(top, 224 + 1008);
  expectEq("video dma starts on line 2 hblank", top.io_state_videoDmaStart, 1);
  initialize(top);

  advanceCycles(top, 1232 * 160);
  expectEq("video dma vblank boundary vcount", read(top, 0x04000006, 1), 160);
  advanceCycles(top, 1008);
  expectEq("video dma starts on vblank line 160", top.io_state_videoDmaStart, 1);
  expectEq("video dma stop clear on vblank line 160", top.io_state_videoDmaStop, 0);
  advanceCycles(top, 224 + 1008);
  expectEq("video dma starts on vblank line 161", top.io_state_videoDmaStart, 1);
  expectEq("video dma stop clear on vblank line 161", top.io_state_videoDmaStop, 0);
  advanceCycles(top, 224 + 1008);
  expectEq("video dma start clear on vblank line 162", top.io_state_videoDmaStart, 0);
  expectEq("video dma stops on vblank line 162", top.io_state_videoDmaStop, 1);
  initialize(top);

  write(top, 0x04000004, 0x00000008, 1, 0x3);
  bool sawForcedBlankVblankIrq = false;
  for (int i = 0; i < 200000; ++i) {
    if (top.io_irqFlags & 0x1) {
      sawForcedBlankVblankIrq = true;
    }
    advance(top);
  }
  expectEq("forced blank still emits vblank irq", sawForcedBlankVblankIrq ? 1 : 0, 1);
  initialize(top);

  write(top, 0x04000004, 0x00000020, 1, 0x3);
  bool sawImmediateVcounterIrq = false;
  for (int i = 0; i < 32; ++i) {
    if (top.io_irqFlags & 0x4) {
      sawImmediateVcounterIrq = true;
    }
    advance(top);
  }
  expectEq("vcounter setting zero waits for line boundary", sawImmediateVcounterIrq ? 1 : 0, 0);
  bool sawWrapVcounterIrq = false;
  for (int i = 0; i < 281000; ++i) {
    if (top.io_irqFlags & 0x4) {
      sawWrapVcounterIrq = true;
    }
    advance(top);
  }
  expectEq("vcounter setting zero triggers at frame wrap", sawWrapVcounterIrq ? 1 : 0, 1);
  initialize(top);

  write(top, 0x04000004, 0x00000520, 1, 0x3);
  advanceCycles(top, 1232 * 4);
  expectEq("vcounter setting five before match line", read(top, 0x04000006, 1), 4);
  expectEq("vcounter setting five no early status", read(top, 0x04000004, 1) & 0x0004, 0);
  expectEq("vcounter setting five no early irq", top.io_irqFlags & 0x4, 0);
  advanceCycles(top, 1232);
  expectEq("vcounter setting five match line", read(top, 0x04000006, 1), 5);
  expectEq("vcounter setting five status bit", read(top, 0x04000004, 1) & 0x0004, 0x0004);
  expectEq("vcounter setting five irq pulse", top.io_irqFlags & 0x4, 0x4);
  advance(top);
  expectEq("vcounter setting five irq pulse clears", top.io_irqFlags & 0x4, 0);
  initialize(top);

  write(top, 0x04000000, 0x00000100, 1, 0x3);
  expectEq("dispcnt read", read(top, 0x04000000, 1), 0x0100);

  write(top, 0x04000008, 0x22221111, 2, 0xf);
  expectEq("bg0cnt state", top.io_state_bg0cnt, 0x1111);
  expectEq("bg1cnt state masks unused bit13", top.io_state_bg1cnt, 0x0222);
  expectEq("bg0cnt readback masks unused bit13", read(top, 0x04000008, 1), 0x1111);
  expectEq("bg1cnt readback masks unused bit13", read(top, 0x0400000a, 1), 0x0222);
  write(top, 0x04000008, 0x00002000, 1, 0x3);
  expectEq("bg0cnt halfword write masks unused bit13", top.io_state_bg0cnt, 0x0000);
  write(top, 0x04000008, 0x00000034, 0, 0x1);
  expectEq("bg0cnt low byte write", top.io_state_bg0cnt, 0x0034);
  write(top, 0x04000009, 0x00000020, 0, 0x2);
  expectEq("bg0cnt high byte write masks unused bit13", top.io_state_bg0cnt, 0x0034);
  write(top, 0x04000009, 0x00000012, 0, 0x2);
  expectEq("bg0cnt high byte write", top.io_state_bg0cnt, 0x1234);
  write(top, 0x0400000a, 0x00000078, 0, 0x4);
  expectEq("bg1cnt low byte write keeps bit13 masked", top.io_state_bg1cnt, 0x0278);
  write(top, 0x0400000b, 0x00000020, 0, 0x8);
  expectEq("bg1cnt high byte write masks unused bit13", top.io_state_bg1cnt, 0x0078);
  write(top, 0x0400000b, 0x00000056, 0, 0x8);
  expectEq("bg1cnt high byte write", top.io_state_bg1cnt, 0x5678);
  write(top, 0x0400000c, 0x44443333, 2, 0xf);
  expectEq("bg2cnt state", top.io_state_bg2cnt, 0x3333);
  expectEq("bg3cnt state", top.io_state_bg3cnt, 0x4444);
  write(top, 0x0400000c, 0x20002000, 2, 0xf);
  expectEq("bg2cnt preserves overflow bit13", read(top, 0x0400000c, 1), 0x2000);
  expectEq("bg3cnt preserves overflow bit13", read(top, 0x0400000e, 1), 0x2000);
  write(top, 0x04000010, 0x01ab00cd, 2, 0xf);
  expectEq("bg0hofs state", top.io_state_bg0hofs, 0x00cd);
  expectEq("bg0vofs state", top.io_state_bg0vofs, 0x01ab);
  write(top, 0x04000014, 0x0137012a, 2, 0xf);
  expectEq("bg1hofs state", top.io_state_bg1hofs, 0x012a);
  expectEq("bg1vofs state", top.io_state_bg1vofs, 0x0137);
  write(top, 0x04000018, 0x00ef01fe, 2, 0xf);
  expectEq("bg2hofs state", top.io_state_bg2hofs, 0x01fe);
  expectEq("bg2vofs state", top.io_state_bg2vofs, 0x00ef);
  write(top, 0x0400001c, 0x01ff0101, 2, 0xf);
  expectEq("bg3hofs state", top.io_state_bg3hofs, 0x0101);
  expectEq("bg3vofs state", top.io_state_bg3vofs, 0x01ff);
  write(top, 0x04000010, 0xffffeeee, 2, 0xf);
  expectEq("bg0hofs state masks to 9 bits", top.io_state_bg0hofs, 0x00ee);
  expectEq("bg0vofs state masks to 9 bits", top.io_state_bg0vofs, 0x01ff);
  write(top, 0x04000010, 0x00000034, 0, 0x1);
  expectEq("bg0hofs low byte write masks to 9 bits", top.io_state_bg0hofs, 0x0034);
  write(top, 0x04000011, 0x00000003, 0, 0x2);
  expectEq("bg0hofs high byte write masks to 9 bits", top.io_state_bg0hofs, 0x0134);
  write(top, 0x04000012, 0x00000078, 0, 0x4);
  expectEq("bg0vofs low byte write masks to 9 bits", top.io_state_bg0vofs, 0x0178);
  write(top, 0x04000013, 0x00000002, 0, 0x8);
  expectEq("bg0vofs high byte write masks to 9 bits", top.io_state_bg0vofs, 0x0078);

  write(top, 0x04000004, 0x00000238, 1, 0x3);
  expectEq("dispstat writable bits", read(top, 0x04000004, 1) & 0xfff8, 0x0238);
  write(top, 0x04000004, 0x0000ffff, 1, 0x3);
  expectEq("dispstat masks unused bits 6-7", read(top, 0x04000004, 1) & 0x00ff, 0x0038);
  expectEq("dispstat word read includes vcount upper half", read(top, 0x04000004, 2), 0x0000ff38);
  write(top, 0x04000004, 0x00000238, 1, 0x3);
  write(top, 0x04000005, 0x0000007c, 0, 0x2);
  expectEq("dispstat vcounter byte write", read(top, 0x04000004, 1) & 0xff00, 0x7c00);

  expectEq("bg2pa reset", top.io_state_bg2pa, 0x0100);
  expectEq("bg2pd reset", top.io_state_bg2pd, 0x0100);
  expectEq("bg3pa reset", top.io_state_bg3pa, 0x0100);
  expectEq("bg3pd reset", top.io_state_bg3pd, 0x0100);
  write(top, 0x04000020, 0x33441122, 2, 0xf);
  expectEq("bg2pa state", top.io_state_bg2pa, 0x1122);
  expectEq("bg2pb state", top.io_state_bg2pb, 0x3344);
  write(top, 0x04000024, 0x77885566, 2, 0xf);
  expectEq("bg2pc state", top.io_state_bg2pc, 0x5566);
  expectEq("bg2pd state", top.io_state_bg2pd, 0x7788);
  write(top, 0x04000028, 0xffffffff, 2, 0xf);
  expectWriteOnlyRead(top, "bg2x write-only read", 0x04000028, 2);
  expectEq("bg2x write waits for line-trigger reload", top.io_state_bg2x, 0x00000000);
  advanceOneLine(top);
  expectEq("bg2x reloads on line trigger", top.io_state_bg2x, 0x0fffffff);
  write(top, 0x0400002b, 0x000000ab, 0, 0x8);
  expectWriteOnlyRead(top, "bg2x high byte write-only read", 0x04000028, 2);
  expectEq("bg2x high byte write waits for reload", top.io_state_bg2x, 0x0fffffff);
  advanceOneLine(top);
  expectEq("bg2x high byte reload mask", top.io_state_bg2x, 0x0bffffff);
  write(top, 0x0400002c, 0xfedcba98, 2, 0xf);
  expectWriteOnlyRead(top, "bg2y write-only read", 0x0400002c, 2);
  expectEq("bg2y write waits for line-trigger reload", top.io_state_bg2y, 0x00000000);
  advanceOneLine(top);
  expectEq("bg2y reloads on line trigger", top.io_state_bg2y, 0x0edcba98);
  write(top, 0x0400002f, 0x000000cd, 0, 0x8);
  expectWriteOnlyRead(top, "bg2y high byte write-only read", 0x0400002c, 2);
  expectEq("bg2y high byte write waits for reload", top.io_state_bg2y, 0x0edcba98);
  advanceOneLine(top);
  expectEq("bg2y high byte reload mask", top.io_state_bg2y, 0x0ddcba98);
  write(top, 0x04000038, 0x89abcdef, 2, 0xf);
  expectWriteOnlyRead(top, "bg3x write-only read", 0x04000038, 2);
  expectEq("bg3x write waits for line-trigger reload", top.io_state_bg3x, 0x00000000);
  advanceOneLine(top);
  expectEq("bg3x reloads on line trigger", top.io_state_bg3x, 0x09abcdef);
  write(top, 0x0400003b, 0x000000ef, 0, 0x8);
  expectWriteOnlyRead(top, "bg3x high byte write-only read", 0x04000038, 2);
  expectEq("bg3x high byte write waits for reload", top.io_state_bg3x, 0x09abcdef);
  advanceOneLine(top);
  expectEq("bg3x high byte reload mask", top.io_state_bg3x, 0x0fabcdef);
  write(top, 0x0400003c, 0xf7654321, 2, 0xf);
  expectWriteOnlyRead(top, "bg3y write-only read", 0x0400003c, 2);
  expectEq("bg3y write waits for line-trigger reload", top.io_state_bg3y, 0x00000000);
  advanceOneLine(top);
  expectEq("bg3y reloads on line trigger", top.io_state_bg3y, 0x07654321);
  write(top, 0x0400003f, 0x00000089, 0, 0x8);
  expectWriteOnlyRead(top, "bg3y high byte write-only read", 0x0400003c, 2);
  expectEq("bg3y high byte write waits for reload", top.io_state_bg3y, 0x07654321);
  advanceOneLine(top);
  expectEq("bg3y high byte reload mask", top.io_state_bg3y, 0x09654321);

  initialize(top);
  write(top, 0x04000000, 0x00000c02, 1, 0x3);
  write(top, 0x04000020, 0x00020000, 2, 0xf);
  write(top, 0x04000024, 0x00030000, 2, 0xf);
  write(top, 0x04000030, 0xfffe0000, 2, 0xf);
  write(top, 0x04000034, 0xfffd0000, 2, 0xf);
  write(top, 0x0400004c, 0x00000010, 1, 0x3);
  write(top, 0x04000028, 0x00001000, 2, 0xf);
  write(top, 0x0400002c, 0x00002000, 2, 0xf);
  write(top, 0x04000038, 0x00003000, 2, 0xf);
  write(top, 0x0400003c, 0x00004000, 2, 0xf);
  advanceOneLine(top);
  expectEq("bg2x affine reload before hblank advance", top.io_state_bg2x, 0x00001000);
  expectEq("bg2y affine reload before hblank advance", top.io_state_bg2y, 0x00002000);
  expectEq("bg3x affine reload before hblank advance", top.io_state_bg3x, 0x00003000);
  expectEq("bg3y affine reload before hblank advance", top.io_state_bg3y, 0x00004000);
  expectEq("bg2x mosaic ref reloads with active ref", top.io_state_bg2MosaicX, 0x00001000);
  expectEq("bg2y mosaic ref reloads with active ref", top.io_state_bg2MosaicY, 0x00002000);
  advanceCycles(top, 1008);
  idleTick(top);
  expectEq("bg2x advances by PB on visible hblank", top.io_state_bg2x, 0x00001002);
  expectEq("bg2y advances by PD on visible hblank", top.io_state_bg2y, 0x00002003);
  expectEq("bg3x advances by PB on visible hblank", top.io_state_bg3x, 0x00002ffe);
  expectEq("bg3y advances by PD on visible hblank", top.io_state_bg3y, 0x00003ffd);
  expectEq("bg2x mosaic ref updates at vertical mosaic boundary", top.io_state_bg2MosaicX, 0x00001002);
  expectEq("bg2y mosaic ref updates at vertical mosaic boundary", top.io_state_bg2MosaicY, 0x00002003);
  advanceOneLine(top);
  expectEq("bg2x mosaic ref holds across repeat line", top.io_state_bg2MosaicX, 0x00001002);
  expectEq("bg2y mosaic ref holds across repeat line", top.io_state_bg2MosaicY, 0x00002003);
  write(top, 0x04000028, 0x00005000, 2, 0xf);
  expectEq("bg2x rewrite does not change active ref mid-line", top.io_state_bg2x, 0x00001004);
  advanceCycles(top, 224);
  idleTick(top);
  expectEq("bg2x rewrite reloads at next line trigger", top.io_state_bg2x, 0x00005000);
  expectEq("bg2x rewrite reloads mosaic ref at next line trigger", top.io_state_bg2MosaicX, 0x00005000);

  write(top, 0x04000004, 0x00000538, 1, 0x3);

  write(top, 0x04000040, 0x44332211, 2, 0xf);
  expectEq("win0h state", top.io_state_win0h, 0x2211);
  expectEq("win1h state", top.io_state_win1h, 0x4433);
  write(top, 0x04000044, 0x88776655, 2, 0xf);
  expectEq("win0v state", top.io_state_win0v, 0x6655);
  expectEq("win1v state", top.io_state_win1v, 0x8877);
  write(top, 0x04000048, 0xffffffff, 2, 0xf);
  expectEq("winin read mask", read(top, 0x04000048, 1), 0x3f3f);
  expectEq("winout read mask", read(top, 0x0400004a, 1), 0x3f3f);
  expectEq("winin state", top.io_state_winin, 0x3f3f);
  expectEq("winout state", top.io_state_winout, 0x3f3f);
  write(top, 0x04000048, 0x00000080, 0, 0x1);
  expectEq("winin low byte write mask", read(top, 0x04000048, 1), 0x3f00);
  expectEq("winin low byte state mask", top.io_state_winin, 0x3f00);
  write(top, 0x04000049, 0x000000aa, 0, 0x2);
  expectEq("winin high byte write mask", read(top, 0x04000048, 1), 0x2a00);
  expectEq("winin high byte state mask", top.io_state_winin, 0x2a00);
  write(top, 0x0400004a, 0x00000080, 0, 0x4);
  expectEq("winout low byte write mask", read(top, 0x0400004a, 1), 0x3f00);
  expectEq("winout low byte state mask", top.io_state_winout, 0x3f00);
  write(top, 0x0400004b, 0x000000aa, 0, 0x8);
  expectEq("winout high byte write mask", read(top, 0x0400004a, 1), 0x2a00);
  expectEq("winout high byte state mask", top.io_state_winout, 0x2a00);
  write(top, 0x0400004c, 0x0000abcd, 1, 0x3);
  expectEq("mosaic state", top.io_state_mosaic, 0xabcd);
  write(top, 0x0400004c, 0x00000012, 0, 0x1);
  expectEq("mosaic low byte write", top.io_state_mosaic, 0xab12);
  write(top, 0x0400004d, 0x00000034, 0, 0x2);
  expectEq("mosaic high byte write", top.io_state_mosaic, 0x3412);

  write(top, 0x04000050, 0x0000ffff, 1, 0x3);
  expectEq("bldcnt read mask", read(top, 0x04000050, 1), 0x3fff);
  expectEq("bldcnt state", top.io_state_bldcnt, 0x3fff);
  write(top, 0x04000050, 0x000000aa, 0, 0x1);
  expectEq("bldcnt low byte write", read(top, 0x04000050, 1), 0x3faa);
  write(top, 0x04000051, 0x00000080, 0, 0x2);
  expectEq("bldcnt high byte write mask", read(top, 0x04000050, 1), 0x00aa);
  write(top, 0x04000052, 0x0000ffff, 1, 0xc);
  expectEq("bldalpha read mask", read(top, 0x04000052, 1), 0x1f1f);
  expectEq("bldalpha state", top.io_state_bldalpha, 0x1f1f);
  write(top, 0x04000052, 0x000000aa, 0, 0x4);
  expectEq("bldalpha low byte write mask", read(top, 0x04000052, 1), 0x1f0a);
  write(top, 0x04000053, 0x000000e0, 0, 0x8);
  expectEq("bldalpha high byte write mask", read(top, 0x04000052, 1), 0x000a);
  expectEq("bldcnt bldalpha word read masks", read(top, 0x04000050, 2), 0x000a00aa);
  write(top, 0x04000054, 0x0000ffff, 1, 0x3);
  expectWriteOnlyRead(top, "bldy write-only read", 0x04000054, 1);
  expectEq("bldy state", top.io_state_bldy, 0x001f);
  write(top, 0x04000055, 0x000000e0, 0, 0x2);
  expectWriteOnlyRead(top, "bldy high byte write-only read", 0x04000054, 1);
  expectEq("bldy high byte write ignored by low 5-bit mask", top.io_state_bldy, 0x001f);
  expectInvalidWrite(top, 0x04000056);
  expectInvalidRead(top, 0x04000056);
  expectWriteOnlyRead(top, "bldy high half gap leaves write-only read", 0x04000054, 1);
  expectEq("bldy state unchanged by high half gap write", top.io_state_bldy, 0x001f);
  write(top, 0x04000054, 0x000000aa, 0, 0x1);
  expectWriteOnlyRead(top, "bldy low byte write-only read", 0x04000054, 1);
  expectEq("bldy low byte state mask", top.io_state_bldy, 0x000a);
  expectInvalidRead(top, 0x0400004e);
  expectInvalidWrite(top, 0x0400004e);
  expectInvalidRead(top, 0x04000058);
  expectInvalidWrite(top, 0x04000058);

  bool sawVisible = false;
  bool sawVblank = false;
  bool sawVblankIrq = false;
  bool sawHblankIrq = false;
  bool sawVcounterIrq = false;
  bool sawVideoDmaStart = false;
  bool sawVideoDmaStop = false;
  for (int i = 0; i < 230000; ++i) {
    const uint32_t vcount = read(top, 0x04000006, 1) & 0xffff;
    if (vcount <= 159) {
      sawVisible = true;
    }
    if (top.io_irqFlags & 0x1) {
      sawVblankIrq = true;
    }
    if (top.io_irqFlags & 0x2) {
      sawHblankIrq = true;
    }
    if (top.io_irqFlags & 0x4) {
      sawVcounterIrq = true;
    }
    if (top.io_state_videoDmaStart) {
      sawVideoDmaStart = true;
    }
    if (top.io_state_videoDmaStop) {
      sawVideoDmaStop = true;
    }
    if (vcount > 159) {
      sawVblank = true;
    }
    advance(top);
  }
  expectEq("visible lines observed", sawVisible ? 1 : 0, 1);
  expectEq("vblank line observed", sawVblank ? 1 : 0, 1);
  expectEq("vblank irq observed", sawVblankIrq ? 1 : 0, 1);
  expectEq("hblank irq observed", sawHblankIrq ? 1 : 0, 1);
  expectEq("vcounter irq observed", sawVcounterIrq ? 1 : 0, 1);
  expectEq("video dma start observed", sawVideoDmaStart ? 1 : 0, 1);
  expectEq("video dma stop observed", sawVideoDmaStop ? 1 : 0, 1);

  if (failures != 0) {
    std::cerr << failures << " display register checks failed\n";
    return 1;
  }

  std::cout << "Display register checks passed\n";
  return 0;
}
