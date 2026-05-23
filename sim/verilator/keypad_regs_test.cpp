#include "VKeypadRegsCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VKeypadRegsCheck &top) {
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

void initialize(VKeypadRegsCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 0;
  top.io_keypad = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

uint32_t read(VKeypadRegsCheck &top, uint32_t addr, uint8_t access) {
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

void write(VKeypadRegsCheck &top, uint32_t addr, uint32_t data, uint8_t access, uint8_t byteEnable) {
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

void expectInvalidRead(VKeypadRegsCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid keypad read not done", top.io_resp_done, 0);
  expectEq("invalid keypad read unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidWrite(VKeypadRegsCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0xffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid keypad write not done", top.io_resp_done, 0);
  expectEq("invalid keypad write unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VKeypadRegsCheck top{&context};
  initialize(top);

  top.io_keypad = 0x000;
  expectEq("keyinput no buttons", read(top, 0x04000130, 1), 0xffff);
  top.io_keypad = 0x003;
  tick(top);
  expectEq("keyinput a b pressed", read(top, 0x04000130, 1), 0xfffc);
  expectEq("keyinput low byte read", read(top, 0x04000130, 0), 0x00fc);
  expectEq("keyinput high byte read", read(top, 0x04000131, 0), 0x00ff);
  write(top, 0x04000130, 0x00000000, 1, 0x3);
  expectEq("keyinput low half ignores writes", read(top, 0x04000130, 1), 0xfffc);
  expectEq("keycnt unaffected by keyinput write", read(top, 0x04000132, 1), 0x0000);
  write(top, 0x04000130, 0x800a1234, 2, 0xf);
  expectEq("keyinput word write still leaves input read-only", read(top, 0x04000130, 1), 0xfffc);
  expectEq("keyinput word write updates keycnt high half", read(top, 0x04000132, 1), 0x800a);
  top.io_req_addr = 0x04000132;
  top.io_req_writeData = 0xffffffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0xc;
  top.io_req_reset = 1;
  top.eval();
  tick(top);
  top.io_req_reset = 0;
  top.io_req_enable = 0;
  top.eval();
  expectEq("bus reset clears keycnt", read(top, 0x04000132, 1), 0x0000);
  expectEq("bus reset suppresses same-cycle keycnt write", read(top, 0x04000130, 2), 0x0000fffc);
  expectInvalidRead(top, 0x04000134);
  expectInvalidWrite(top, 0x04000134);

  write(top, 0x04000132, 0x00004003, 1, 0xc);
  expectEq("keycnt read", read(top, 0x04000132, 1), 0x4003);
  write(top, 0x04000132, 0x00000005, 0, 0x4);
  expectEq("keycnt low byte write", read(top, 0x04000132, 1), 0x4005);
  write(top, 0x04000133, 0x00000080, 0, 0x8);
  expectEq("keycnt high byte write", read(top, 0x04000132, 1), 0x8005);
  write(top, 0x04000133, 0x00000040, 0, 0x8);
  expectEq("keycnt high byte merge", read(top, 0x04000132, 1), 0x4005);
  expectEq("keycnt low byte read", read(top, 0x04000132, 0), 0x0005);
  expectEq("keycnt high byte read", read(top, 0x04000133, 0), 0x0040);
  expectEq("keyinput keycnt word read", read(top, 0x04000130, 2), 0x4005fffc);
  write(top, 0x04000132, 0x00007c00, 1, 0xc);
  expectEq("keycnt unused bits readwrite", read(top, 0x04000132, 1), 0x7c00);
  top.io_keypad = 0x3ff;
  tick(top);
  tick(top);
  expectEq("keycnt unused bits ignored by irq match", top.io_irqFlags, 0);
  write(top, 0x04000132, 0x00004003, 1, 0xc);

  top.io_keypad = 0x000;
  tick(top);
  top.io_keypad = 0x001;
  tick(top);
  expectEq("keypad irq or waits for sampled key", top.io_irqFlags, 0);
  tick(top);
  expectEq("keypad irq or pulse", top.io_irqFlags, 0x1000);
  tick(top);
  expectEq("keypad irq pulse clears", top.io_irqFlags, 0);

  write(top, 0x04000132, 0x0000c003, 1, 0xc);
  top.io_keypad = 0x000;
  tick(top);
  top.io_keypad = 0x001;
  tick(top);
  tick(top);
  expectEq("keypad irq and waits for all", top.io_irqFlags, 0);
  tick(top);
  top.io_keypad = 0x003;
  tick(top);
  expectEq("keypad irq and waits for sampled all", top.io_irqFlags, 0);
  tick(top);
  expectEq("keypad irq and pulse", top.io_irqFlags, 0x1000);

  write(top, 0x04000132, 0x0000c003, 1, 0xc);
  top.io_keypad = 0x000;
  tick(top);
  top.io_keypad = 0x007;
  tick(top);
  tick(top);
  expectEq("keypad irq and requires exact selected mask", top.io_irqFlags, 0);
  top.io_keypad = 0x003;
  tick(top);
  expectEq("keypad irq and exact mask waits for sampled keys", top.io_irqFlags, 0);
  tick(top);
  expectEq("keypad irq and exact selected mask pulse", top.io_irqFlags, 0x1000);

  write(top, 0x04000132, 0x0000c000, 1, 0xc);
  top.io_keypad = 0x000;
  tick(top);
  expectEq("keypad irq and zero mask waits for sampled keys", top.io_irqFlags, 0);
  tick(top);
  expectEq("keypad irq and zero mask exact match", top.io_irqFlags, 0x1000);

  write(top, 0x04000132, 0x00004000, 1, 0xc);
  top.io_keypad = 0x3ff;
  tick(top);
  tick(top);
  expectEq("keypad irq or zero mask does not pulse", top.io_irqFlags, 0);

  initialize(top);
  top.io_keypad = 0x001;
  tick(top);
  write(top, 0x04000132, 0x00004001, 1, 0xc);
  expectEq("keypad irq waits after keycnt enable write", top.io_irqFlags, 0);
  tick(top);
  expectEq("keypad irq on keycnt condition update", top.io_irqFlags, 0x1000);

  if (failures != 0) {
    std::cerr << failures << " keypad register checks failed\n";
    return 1;
  }

  std::cout << "Keypad register checks passed\n";
  return 0;
}
