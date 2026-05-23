#include "VSystemRegsCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSystemRegsCheck &top) {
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

void initialize(VSystemRegsCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 0;
  top.io_irqLineFlags = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

uint32_t read(VSystemRegsCheck &top, uint32_t addr, uint8_t access) {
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

void write(VSystemRegsCheck &top, uint32_t addr, uint32_t data, uint8_t access, uint8_t byteEnable) {
  top.io_req_addr = addr;
  top.io_req_writeData = data;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = byteEnable;
  top.eval();
  const bool haltCntByteAccess = access == 0 && addr == 0x04000301;
  expectEq("write done", top.io_resp_done, haltCntByteAccess ? 0 : 1);
  expectEq("write unread", top.io_resp_unread, haltCntByteAccess ? 1 : 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
}

void expectUnreadAccess(VSystemRegsCheck &top, const std::string &name,
                        uint32_t addr, uint8_t access, bool readNotWrite) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = readNotWrite;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq(name + " not done", top.io_resp_done, 0);
  expectEq(name + " unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidRead(VSystemRegsCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid system read not done", top.io_resp_done, 0);
  expectEq("invalid system read unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidWrite(VSystemRegsCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0xffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid system write not done", top.io_resp_done, 0);
  expectEq("invalid system write unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSystemRegsCheck top{&context};
  initialize(top);

  write(top, 0x04000200, 0x00000005, 1, 0x3); // IE = VBlank | Timer0
  expectEq("ie read", read(top, 0x04000200, 1), 0x00000005);
  expectEq("irq enable output", top.io_irqEnable, 0x0005);
  expectEq("waitcnt reset", top.io_waitCnt, 0);
  write(top, 0x04000204, 0x00004317, 1, 0x3);
  write(top, 0x04000208, 0x12345679, 2, 0xf);
  write(top, 0x04000300, 0x000000a5, 0, 0x1);
  write(top, 0x04000800, 0x11223344, 2, 0xf);
  top.io_req_addr = 0x04000204;
  top.io_req_writeData = 0xffffffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.io_req_reset = 1;
  top.eval();
  expectEq("bus reset suppresses waitcnt write pulse", top.io_waitCntWritten, 0);
  expectEq("bus reset suppresses halt pulse", top.io_halt, 0);
  tick(top);
  top.io_req_reset = 0;
  top.io_req_enable = 0;
  top.eval();
  expectEq("bus reset clears ie", read(top, 0x04000200, 1), 0x0000);
  expectEq("bus reset clears waitcnt", read(top, 0x04000204, 1), 0x0000);
  expectEq("bus reset clears ime", read(top, 0x04000208, 2), 0x00000000);
  expectEq("bus reset clears postflg", read(top, 0x04000300, 0), 0x0000);
  expectEq("bus reset clears memctrl", read(top, 0x04000800, 2), 0x00000000);
  write(top, 0x04000200, 0x00000005, 1, 0x3);
  write(top, 0x04000200, 0x00000012, 0, 0x1);
  expectEq("ie byte lane 0 write", read(top, 0x04000200, 1), 0x0012);
  expectEq("ie byte lane 0 output", top.io_irqEnable, 0x0012);
  write(top, 0x04000201, 0x00000034, 0, 0x2);
  expectEq("ie byte lane 1 write", read(top, 0x04000200, 1), 0x3412);
  expectEq("ie byte lane 1 output", top.io_irqEnable, 0x3412);
  write(top, 0x04000200, 0x00000005, 1, 0x3);

  top.io_irqLineFlags = 0x0001;
  tick(top);
  expectEq("if latched", read(top, 0x04000202, 1), 0x00000001);
  expectEq("irq flags output", top.io_irqFlags, 0x0001);
  expectEq("irq wake ignores ime", top.io_irqWake, 1);
  expectEq("irq disabled by ime", top.io_irqPending, 0);
  write(top, 0x04000200, 0x00000004, 0, 0x1);
  expectEq("ie byte write preserves latched if", read(top, 0x04000202, 1), 0x0001);
  expectEq("ie byte write updates wake mask", top.io_irqWake, 0);
  write(top, 0x04000200, 0x00000005, 1, 0x3);

  top.io_irqLineFlags = 0;
  write(top, 0x04000202, 0x00000001, 1, 0xc); // IF halfword write-one-to-clear at +2.
  tick(top);
  expectEq("if cleared by high halfword write", read(top, 0x04000202, 1), 0);
  expectEq("irq wake clears with if", top.io_irqWake, 0);

  top.io_irqLineFlags = 0x0003;
  tick(top);
  expectEq("if latches before combined ie-if write", read(top, 0x04000202, 1), 0x0003);
  top.io_irqLineFlags = 0;
  write(top, 0x04000200, 0x00010002, 2, 0xf);
  expectEq("combined ie-if word write readback", read(top, 0x04000200, 2), 0x00020002);
  expectEq("combined ie-if word write updates ie", top.io_irqEnable, 0x0002);
  write(top, 0x04000202, 0x00000002, 1, 0xc);
  tick(top);
  expectEq("combined ie-if leftover flag clears", read(top, 0x04000202, 1), 0);
  write(top, 0x04000200, 0x00000005, 1, 0x3);

  write(top, 0x04000208, 0x00000001, 1, 0x3); // IME = 1
  expectEq("ime read", read(top, 0x04000208, 1), 1);
  expectEq("irq pending after cleared IF", top.io_irqPending, 0);

  write(top, 0x04000208, 0x12345679, 2, 0xf);
  expectEq("ime full readback", read(top, 0x04000208, 2), 0x12345679);
  expectEq("ime bit0 drives master enable", top.io_irqMasterEnable, 1);
  write(top, 0x04000208, 0x000000ab, 0, 0x1);
  expectEq("ime byte lane 0 write", read(top, 0x04000208, 2), 0x123456ab);
  expectEq("ime byte lane 0 drives master enable", top.io_irqMasterEnable, 1);
  write(top, 0x04000209, 0x000000cd, 0, 0x2);
  expectEq("ime byte lane 1 write", read(top, 0x04000208, 2), 0x1234cdab);
  write(top, 0x0400020a, 0x000000ef, 0, 0x4);
  expectEq("ime byte lane 2 write", read(top, 0x04000208, 2), 0x12efcdab);
  write(top, 0x0400020b, 0x00000089, 0, 0x8);
  expectEq("ime byte lane 3 write", read(top, 0x04000208, 2), 0x89efcdab);

  write(top, 0x04000208, 0x12345678, 2, 0xf);
  expectEq("ime high bits read back without master enable", read(top, 0x04000208, 2), 0x12345678);
  expectEq("ime bit0 clear disables master enable", top.io_irqMasterEnable, 0);
  top.io_irqLineFlags = 0x0001;
  tick(top);
  expectEq("irq wake ignores high ime bits", top.io_irqWake, 1);
  expectEq("irq pending ignores high ime bits", top.io_irqPending, 0);
  write(top, 0x04000208, 0x12345679, 2, 0xf);
  expectEq("ime bit0 set re-enables pending irq", top.io_irqPending, 1);

  top.io_irqLineFlags = 0x0001;
  tick(top);
  expectEq("irq wake", top.io_irqWake, 1);
  expectEq("irq pending", top.io_irqPending, 1);

  top.io_irqLineFlags = 0;
  write(top, 0x04000202, 0x00010000, 2, 0xf); // IF write-one-to-clear bit 0.
  tick(top);
  expectEq("if cleared", read(top, 0x04000202, 1), 0);
  expectEq("irq wake no longer active", top.io_irqWake, 0);
  expectEq("irq no longer pending", top.io_irqPending, 0);

  top.io_irqLineFlags = 0x0008;
  tick(top);
  expectEq("if timer0 latched", read(top, 0x04000202, 1), 0x0008);
  write(top, 0x04000202, 0x00080000, 2, 0xf); // Clear while the line is still asserted.
  top.io_irqLineFlags = 0;
  tick(top);
  expectEq("if clear loses to same-cycle irq", read(top, 0x04000202, 1), 0x0008);
  write(top, 0x04000202, 0x00080000, 2, 0xf);
  tick(top);
  expectEq("if clears after irq line drops", read(top, 0x04000202, 1), 0);
  top.io_irqLineFlags = 0x0001;
  tick(top);
  expectEq("if vblank latched for byte clear", read(top, 0x04000202, 1), 0x0001);
  top.io_irqLineFlags = 0;
  write(top, 0x04000202, 0x00000001, 0, 0x4);
  tick(top);
  expectEq("if byte write-one-to-clear", read(top, 0x04000202, 1), 0);
  top.io_irqLineFlags = 0x0100;
  tick(top);
  expectEq("if high byte latched for byte clear", read(top, 0x04000202, 1), 0x0100);
  top.io_irqLineFlags = 0;
  write(top, 0x04000203, 0x00000001, 0, 0x8);
  tick(top);
  expectEq("if high byte write-one-to-clear", read(top, 0x04000202, 1), 0);

  write(top, 0x04000204, 0x00004317, 1, 0x3);
  expectEq("waitcnt read", read(top, 0x04000204, 1), 0x4317);
  expectEq("waitcnt output", top.io_waitCnt, 0x4317 & 0x7fff);
  expectEq("waitcnt write pulse", top.io_waitCntWritten, 1);
  tick(top);
  expectEq("waitcnt write pulse clears", top.io_waitCntWritten, 0);
  write(top, 0x04000204, 0x0000ffff, 1, 0x3);
  expectEq("waitcnt bit15 is not stored", read(top, 0x04000204, 1), 0x7fff);
  expectEq("waitcnt output masks iscgb", top.io_waitCnt, 0x7fff);
  write(top, 0x04000205, 0x00000012, 0, 0x2);
  expectEq("waitcnt high byte write readback", read(top, 0x04000204, 1), 0x12ff);
  expectEq("waitcnt high byte write pulse", top.io_waitCntWritten, 1);
  tick(top);
  expectEq("waitcnt high byte write pulse clears", top.io_waitCntWritten, 0);
  write(top, 0x04000204, 0x00000034, 0, 0x1);
  expectEq("waitcnt low byte write readback", read(top, 0x04000204, 1), 0x1234);
  expectEq("waitcnt low byte write pulse", top.io_waitCntWritten, 1);
  tick(top);
  expectEq("waitcnt low byte write pulse clears", top.io_waitCntWritten, 0);
  write(top, 0x04000204, 0x56780000, 2, 0xc);
  expectEq("waitcnt upper half masked write readback", read(top, 0x04000204, 2), 0x00001234);
  expectEq("waitcnt upper half masked write no pulse", top.io_waitCntWritten, 0);

  write(top, 0x04000300, 0x000000a5, 2, 0xf);
  expectEq("postflg full byte read", read(top, 0x04000300, 0), 0xa5);
  expectEq("halt pulse", top.io_halt, 1);
  tick(top);
  expectEq("halt pulse clears", top.io_halt, 0);

  write(top, 0x04000301, 0x00000000, 0, 0x2);
  expectEq("halt byte write pulse", top.io_halt, 1);
  expectUnreadAccess(top, "haltcnt write-only byte read", 0x04000301, 0, true);
  tick(top);
  expectEq("halt byte write pulse clears", top.io_halt, 0);

  write(top, 0x04000300, 0x0000803c, 2, 0xf);
  expectEq("postflg updates without halt", read(top, 0x04000300, 0), 0x3c);
  expectEq("stop write does not halt", top.io_halt, 0);

  write(top, 0x04000301, 0x00000080, 0, 0x2);
  expectEq("stop byte write does not halt", top.io_halt, 0);

  write(top, 0x04000800, 0x11223344, 2, 0xf);
  expectEq("memctrl word readback", read(top, 0x04000800, 2), 0x11223344);
  write(top, 0x04000801, 0x000000aa, 0, 0x2);
  expectEq("memctrl byte merge readback", read(top, 0x04000800, 2), 0x1122aa44);
  expectEq("memctrl 64k mirror readback", read(top, 0x04010800, 2), 0x1122aa44);
  write(top, 0x04020802, 0x000000bb, 0, 0x4);
  expectEq("memctrl 64k mirror byte write", read(top, 0x04000800, 2), 0x11bbaa44);
  write(top, 0x04030800, 0x000000cc, 0, 0x1);
  expectEq("memctrl mirror byte lane 0 write", read(top, 0x04000800, 2), 0x11bbaacc);
  write(top, 0x04000803, 0x000000dd, 0, 0x8);
  expectEq("memctrl byte lane 3 write", read(top, 0x04010800, 2), 0xddbbaacc);
  expectInvalidRead(top, 0x0400020c);
  expectInvalidWrite(top, 0x0400020c);
  expectInvalidRead(top, 0x04000206);
  expectInvalidWrite(top, 0x04000206);
  expectInvalidRead(top, 0x04000302);
  expectInvalidWrite(top, 0x04000302);
  expectInvalidRead(top, 0x04000410);
  expectInvalidWrite(top, 0x04000410);

  if (failures != 0) {
    std::cerr << failures << " system register checks failed\n";
    return 1;
  }

  std::cout << "System register checks passed\n";
  return 0;
}
