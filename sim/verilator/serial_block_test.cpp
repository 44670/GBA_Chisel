#include "VSerialBlockCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSerialBlockCheck &top) {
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

void initialize(VSerialBlockCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 0;
  top.io_newCycles = 0;
  top.io_newCyclesValid = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

uint32_t read(VSerialBlockCheck &top, uint32_t addr, uint8_t access) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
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

void write(VSerialBlockCheck &top, uint32_t addr, uint32_t data, uint8_t access, uint8_t byteEnable) {
  top.io_req_addr = addr;
  top.io_req_writeData = data;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = byteEnable;
  top.eval();
  expectEq("write done", top.io_resp_done, 1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidRead(VSerialBlockCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.eval();
  expectEq("invalid serial read not done", top.io_resp_done, 0);
  expectEq("invalid serial read unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidWrite(VSerialBlockCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0xffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0xc;
  top.eval();
  expectEq("invalid serial write not done", top.io_resp_done, 0);
  expectEq("invalid serial write unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void advance(VSerialBlockCheck &top, uint8_t cycles) {
  top.io_newCycles = cycles;
  top.io_newCyclesValid = 1;
  top.eval();
  tick(top);
  top.io_newCyclesValid = 0;
  top.io_newCycles = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSerialBlockCheck top{&context};
  initialize(top);

  write(top, 0x04000120, 0x11223344, 2, 0xf);
  expectEq("siodata32 word read", read(top, 0x04000120, 2), 0x11223344);
  expectEq("siomulti1 half read", read(top, 0x04000122, 1), 0x1122);
  write(top, 0x04000124, 0x55667788, 2, 0xf);
  expectEq("siomulti2 half read", read(top, 0x04000124, 1), 0x7788);
  expectEq("siomulti3 half read", read(top, 0x04000126, 1), 0x5566);
  write(top, 0x04000120, 0x000000aa, 0, 0x1);
  expectEq("siodata32 byte lane 0 write", read(top, 0x04000120, 2), 0x112233aa);
  write(top, 0x04000121, 0x000000bb, 0, 0x2);
  expectEq("siodata32 byte lane 1 write", read(top, 0x04000120, 2), 0x1122bbaa);
  write(top, 0x04000122, 0x000000cc, 0, 0x4);
  expectEq("siodata32 byte lane 2 write", read(top, 0x04000120, 2), 0x11ccbbaa);
  write(top, 0x04000123, 0x000000dd, 0, 0x8);
  expectEq("siodata32 byte lane 3 write", read(top, 0x04000120, 2), 0xddccbbaa);
  write(top, 0x0400012a, 0x0000cafe, 1, 0xc);
  expectEq("siomlt send half read", read(top, 0x0400012a, 1), 0xcafe);
  expectEq("siocnt and siomlt send word read", read(top, 0x04000128, 2), 0xcafe0000);
  write(top, 0x04000134, 0x12345678, 2, 0xf);
  expectEq("rcnt half read", read(top, 0x04000134, 1), 0x5678);
  expectEq("ir half read", read(top, 0x04000136, 1), 0x1234);
  write(top, 0x04000137, 0x000000ab, 0, 0x8);
  expectEq("ir high byte write", read(top, 0x04000136, 1), 0xab34);
  top.io_req_addr = 0x04000128;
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
  expectEq("bus reset clears siodata32", read(top, 0x04000120, 2), 0x00000000);
  expectEq("bus reset clears siocnt and siomlt send", read(top, 0x04000128, 2), 0x00000000);
  expectEq("bus reset clears rcnt and ir", read(top, 0x04000134, 2), 0x00000000);
  expectEq("bus reset suppresses same-cycle siocnt write", read(top, 0x04000128, 1), 0x0000);

  initialize(top);
  write(top, 0x04000129, 0x00000080, 0, 0x2);
  expectEq("siocnt high byte does not start immediately", read(top, 0x04000128, 1), 0x8000);
  tick(top);
  expectEq("siocnt high byte does not start after tick", read(top, 0x04000128, 1), 0x8000);

  initialize(top);
  write(top, 0x04000129, 0x00000050, 0, 0x2);
  write(top, 0x04000128, 0x00000002, 0, 0x1);
  expectEq("siocnt low byte non-start preserves high byte", read(top, 0x04000128, 1), 0x5002);
  tick(top);
  expectEq("siocnt low byte non-start remains idle", read(top, 0x04000128, 1), 0x5002);
  for (int i = 0; i < 8; ++i) {
    advance(top, 8);
    tick(top);
  }
  expectEq("siocnt low byte non-start no irq", top.io_irqFlags, 0);
  expectEq("siocnt low byte non-start still idle", read(top, 0x04000128, 1), 0x5002);

  initialize(top);
  write(top, 0x04000129, 0x00000040, 0, 0x2);
  write(top, 0x04000128, 0x00000082, 0, 0x1);
  expectEq("siocnt byte start delayed after write", read(top, 0x04000128, 1), 0x4002);
  tick(top);
  expectEq("siocnt byte start readback", read(top, 0x04000128, 1), 0x4082);

  initialize(top);
  write(top, 0x04000128, 0x00004082, 1, 0x3);
  expectEq("siocnt start delayed after write", read(top, 0x04000128, 1), 0x4002);
  tick(top);
  expectEq("siocnt start readback", read(top, 0x04000128, 1), 0x4082);
  for (int i = 0; i < 7; ++i) {
    advance(top, 8);
    expectEq("serial irq waits for idle cycle", top.io_irqFlags, 0);
    tick(top);
    expectEq("serial irq before final bit", top.io_irqFlags, 0);
  }
  advance(top, 8);
  expectEq("serial final valid cycle no irq", top.io_irqFlags, 0);
  tick(top);
  expectEq("serial irq pulse", top.io_irqFlags, 0x0080);
  expectEq("siocnt start clears", read(top, 0x04000128, 1), 0x4002);
  tick(top);
  expectEq("serial irq pulse clears", top.io_irqFlags, 0);

  write(top, 0x04000128, 0x00005080, 1, 0x3);
  expectEq("siocnt 32-bit start delayed after write", read(top, 0x04000128, 1), 0x5000);
  tick(top);
  expectEq("siocnt 32-bit slow start readback", read(top, 0x04000128, 1), 0x5080);
  for (int i = 0; i < 31; ++i) {
    advance(top, 64);
    expectEq("serial 32-bit final valid cycle waits", top.io_irqFlags, 0);
    tick(top);
    expectEq("serial 32-bit irq before final bit", top.io_irqFlags, 0);
  }
  advance(top, 64);
  expectEq("serial 32-bit final valid cycle no irq", top.io_irqFlags, 0);
  tick(top);
  expectEq("serial 32-bit irq pulse", top.io_irqFlags, 0x0080);
  expectEq("siocnt 32-bit start clears", read(top, 0x04000128, 1), 0x5000);
  tick(top);
  expectEq("serial 32-bit irq pulse clears", top.io_irqFlags, 0);

  write(top, 0x04000128, 0x00000082, 1, 0x3);
  tick(top);
  expectEq("siocnt irq-disabled start readback", read(top, 0x04000128, 1), 0x0082);
  for (int i = 0; i < 8; ++i) {
    advance(top, 8);
    tick(top);
  }
  expectEq("serial irq disabled no pulse", top.io_irqFlags, 0);
  expectEq("siocnt irq-disabled start clears", read(top, 0x04000128, 1), 0x0002);

  initialize(top);
  write(top, 0x04000128, 0x00004082, 1, 0x3);
  tick(top);
  for (int i = 0; i < 7; ++i) {
    advance(top, 8);
    tick(top);
  }
  advance(top, 3);
  advance(top, 5);
  expectEq("serial split final bit waits for idle", top.io_irqFlags, 0);
  tick(top);
  expectEq("serial split final bit irq pulse", top.io_irqFlags, 0x0080);

  initialize(top);
  write(top, 0x04000128, 0x00004082, 1, 0x3);
  tick(top);
  for (int i = 0; i < 7; ++i) {
    advance(top, 8);
    tick(top);
  }
  write(top, 0x04000128, 0x00004082, 1, 0x3);
  tick(top);
  expectEq("siocnt active restart keeps start set", read(top, 0x04000128, 1), 0x4082);
  advance(top, 8);
  tick(top);
  expectEq("siocnt active restart reset bit counter", top.io_irqFlags, 0);
  for (int i = 0; i < 6; ++i) {
    advance(top, 8);
    tick(top);
    expectEq("siocnt active restart waits for restarted final bit", top.io_irqFlags, 0);
  }
  advance(top, 8);
  expectEq("siocnt active restart final valid cycle waits", top.io_irqFlags, 0);
  tick(top);
  expectEq("siocnt active restart irq after full restarted transfer", top.io_irqFlags, 0x0080);

  initialize(top);
  write(top, 0x04000128, 0x00004082, 1, 0x3);
  tick(top);
  for (int i = 0; i < 7; ++i) {
    advance(top, 8);
    tick(top);
  }
  write(top, 0x04000129, 0x00000040, 0, 0x2);
  tick(top);
  expectEq("siocnt active high-byte rewrite keeps start set", read(top, 0x04000128, 1), 0x4082);
  advance(top, 8);
  tick(top);
  expectEq("siocnt active high-byte rewrite reset bit counter", top.io_irqFlags, 0);
  for (int i = 0; i < 6; ++i) {
    advance(top, 8);
    tick(top);
    expectEq("siocnt active high-byte rewrite waits for restarted final bit", top.io_irqFlags, 0);
  }
  advance(top, 8);
  expectEq("siocnt active high-byte rewrite final valid cycle waits", top.io_irqFlags, 0);
  tick(top);
  expectEq("siocnt active high-byte rewrite irq after full restarted transfer", top.io_irqFlags, 0x0080);

  write(top, 0x04000140, 0x000000a5, 0, 0x1);
  expectEq("joycnt low byte write", read(top, 0x04000140, 1), 0x00a5);
  write(top, 0x04000141, 0x00000040, 0, 0x2);
  expectEq("joycnt high byte merge", read(top, 0x04000140, 1), 0x40a5);

  write(top, 0x04000150, 0xaabbccdd, 2, 0xf);
  write(top, 0x04000154, 0x55667788, 2, 0xf);
  write(top, 0x04000158, 0x00000009, 1, 0x3);
  expectEq("joy recv read", read(top, 0x04000150, 2), 0xaabbccdd);
  expectEq("joy trans read", read(top, 0x04000154, 2), 0x55667788);
  expectEq("joystat read", read(top, 0x04000158, 1), 0x0009);
  write(top, 0x04000150, 0x00000012, 0, 0x1);
  expectEq("joy recv byte lane 0 write", read(top, 0x04000150, 2), 0xaabbcc12);
  write(top, 0x04000151, 0x00000034, 0, 0x2);
  expectEq("joy recv byte lane 1 write", read(top, 0x04000150, 2), 0xaabb3412);
  write(top, 0x04000152, 0x00000056, 0, 0x4);
  expectEq("joy recv byte lane 2 write", read(top, 0x04000150, 2), 0xaa563412);
  write(top, 0x04000153, 0x00000078, 0, 0x8);
  expectEq("joy recv byte lane 3 write", read(top, 0x04000150, 2), 0x78563412);
  write(top, 0x04000154, 0x00000021, 0, 0x1);
  expectEq("joy trans byte lane 0 write", read(top, 0x04000154, 2), 0x55667721);
  write(top, 0x04000155, 0x00000043, 0, 0x2);
  expectEq("joy trans byte lane 1 write", read(top, 0x04000154, 2), 0x55664321);
  write(top, 0x04000156, 0x00000065, 0, 0x4);
  expectEq("joy trans byte lane 2 write", read(top, 0x04000154, 2), 0x55654321);
  write(top, 0x04000157, 0x00000087, 0, 0x8);
  expectEq("joy trans byte lane 3 write", read(top, 0x04000154, 2), 0x87654321);
  write(top, 0x04000158, 0x000000ef, 0, 0x1);
  expectEq("joystat byte lane 0 write", read(top, 0x04000158, 1), 0x00ef);
  write(top, 0x04000159, 0x000000ab, 0, 0x2);
  expectEq("joystat byte lane 1 write", read(top, 0x04000158, 1), 0xabef);
  expectInvalidRead(top, 0x04000142);
  expectInvalidWrite(top, 0x0400015a);
  expectInvalidRead(top, 0x0400012c);
  expectInvalidRead(top, 0x04000138);
  expectEq("joycnt unchanged by invalid upper half", read(top, 0x04000140, 1), 0x40a5);
  expectEq("joystat unchanged by invalid upper half", read(top, 0x04000158, 1), 0xabef);

  if (failures != 0) {
    std::cerr << failures << " serial block checks failed\n";
    return 1;
  }

  std::cout << "Serial block checks passed\n";
  return 0;
}
