#include "VTimerBlockCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VTimerBlockCheck &top) {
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

void initialize(VTimerBlockCheck &top) {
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
  top.io_newCycles = 0;
  top.io_newCyclesValid = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

uint32_t read(VTimerBlockCheck &top, uint32_t addr, uint8_t access) {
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

void write(VTimerBlockCheck &top, uint32_t addr, uint32_t data, uint8_t access, uint8_t byteEnable) {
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

void expectInvalidRead(VTimerBlockCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.eval();
  expectEq("invalid timer read not done", top.io_resp_done, 0);
  expectEq("invalid timer read unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidWrite(VTimerBlockCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0xffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.eval();
  expectEq("invalid timer write not done", top.io_resp_done, 0);
  expectEq("invalid timer write unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void advance(VTimerBlockCheck &top, uint8_t cycles) {
  top.io_newCycles = cycles;
  top.io_newCyclesValid = 1;
  top.eval();
}

void finishAdvance(VTimerBlockCheck &top) {
  tick(top);
  top.io_newCyclesValid = 0;
  top.io_newCycles = 0;
  top.eval();
}

void tickContinuousCycles(VTimerBlockCheck &top, uint8_t cycles) {
  top.io_newCycles = cycles;
  top.io_newCyclesValid = 1;
  tick(top);
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VTimerBlockCheck top{&context};
  initialize(top);

  write(top, 0x04000100, 0x0000fffe, 1, 0x3);
  write(top, 0x04000102, 0x000000c0, 1, 0xc);
  expectEq("timer0 reload readback is registered", read(top, 0x04000100, 1), 0x0000);
  tick(top);
  expectEq("timer0 reload on start", read(top, 0x04000100, 1), 0xfffe);
  expectEq("timer0 control read", read(top, 0x04000102, 1), 0x00c0);
  expectEq("timer0 counter low byte read", read(top, 0x04000100, 0), 0x00fe);
  expectEq("timer0 counter high byte read", read(top, 0x04000101, 0), 0x00ff);
  expectEq("timer0 control low byte read", read(top, 0x04000102, 0), 0x00c0);
  expectEq("timer0 control upper byte reads zero", read(top, 0x04000103, 0), 0x0000);

  advance(top, 1);
  expectEq("timer0 no irq before overflow", top.io_irqFlags, 0);
  finishAdvance(top);
  expectEq("timer0 start delay consumes first single cycle", read(top, 0x04000100, 1), 0xfffe);

  advance(top, 1);
  expectEq("timer0 no irq before overflow", top.io_irqFlags, 0);
  finishAdvance(top);
  expectEq("timer0 increment readback is delayed", read(top, 0x04000100, 1), 0xfffe);
  tick(top);
  expectEq("timer0 increment after start delay", read(top, 0x04000100, 1), 0xffff);

  advance(top, 1);
  expectEq("timer0 no combinational irq on overflow", top.io_irqFlags, 0);
  expectEq("timer0 no combinational tick on overflow", top.io_timer0Tick, 0);
  finishAdvance(top);
  expectEq("timer0 overflow readback is delayed", read(top, 0x04000100, 1), 0xffff);
  tick(top);
  expectEq("timer0 irq pulse", top.io_irqFlags, 0x0008);
  expectEq("timer0 tick pulse", top.io_timer0Tick, 1);
  expectEq("timer0 overflow pending before reload", read(top, 0x04000100, 1), 0x0000);
  tick(top);
  expectEq("timer0 tick pulse clears", top.io_timer0Tick, 0);
  expectEq("timer0 reload after overflow", read(top, 0x04000100, 1), 0xfffe);

  write(top, 0x04000102, 0x00000000, 1, 0xc);
  write(top, 0x04000104, 0x00001234, 1, 0x3);
  write(top, 0x04000106, 0x00000084, 1, 0xc);
  advance(top, 2);
  expectEq("timer1 count-up ignores direct cycles", top.io_irqFlags, 0);
  finishAdvance(top);
  expectEq("timer1 waits for registered timer0 tick", read(top, 0x04000104, 1), 0x1234);
  write(top, 0x04000102, 0x00000000, 1, 0xc);
  write(top, 0x04000100, 0x0000ffff, 1, 0x3);
  write(top, 0x04000102, 0x000000c0, 1, 0xc);
  advance(top, 1);
  finishAdvance(top);
  expectEq("timer0 cascade start delay", top.io_timer0Tick, 0);
  advance(top, 1);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 tick before count-up cascade", top.io_timer0Tick, 1);
  expectEq("timer1 still waits during timer0 tick edge", read(top, 0x04000104, 1), 0x1234);
  tick(top);
  expectEq("timer1 increment readback is delayed", read(top, 0x04000104, 1), 0x1234);
  tick(top);
  expectEq("timer1 increments from registered timer0 tick", read(top, 0x04000104, 1), 0x1235);

  initialize(top);
  write(top, 0x04000100, 0x00000000, 1, 0x3);
  write(top, 0x04000102, 0x00000084, 1, 0xc);
  expectEq("timer0 count-up bit remains readable", read(top, 0x04000102, 1), 0x0084);
  advance(top, 2);
  finishAdvance(top);
  advance(top, 3);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 count-up bit still counts direct cycles", read(top, 0x04000100, 1), 0x0003);

  write(top, 0x04000102, 0x00000000, 1, 0xc);
  advance(top, 1);
  finishAdvance(top);
  write(top, 0x04000100, 0x00000000, 1, 0x3);
  write(top, 0x04000102, 0x00000081, 1, 0xc);
  advance(top, 63);
  expectEq("timer0 prescale waits", top.io_irqFlags, 0);
  finishAdvance(top);
  expectEq("timer0 prescale before border", read(top, 0x04000100, 1), 0x0000);
  advance(top, 3);
  expectEq("timer0 prescale border no irq", top.io_irqFlags, 0);
  finishAdvance(top);
  expectEq("timer0 prescale border pending", read(top, 0x04000100, 1), 0x0000);
  tick(top);
  expectEq("timer0 prescale increment readback is delayed", read(top, 0x04000100, 1), 0x0000);
  tick(top);
  expectEq("timer0 prescale increment", read(top, 0x04000100, 1), 0x0001);

  initialize(top);
  write(top, 0x04000100, 0x00000000, 1, 0x3);
  write(top, 0x04000102, 0x00000082, 1, 0xc);
  advance(top, 255);
  finishAdvance(top);
  expectEq("timer0 prescale 256 before border", read(top, 0x04000100, 1), 0x0000);
  advance(top, 3);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 prescale 256 increment readback delayed", read(top, 0x04000100, 1), 0x0000);
  tick(top);
  expectEq("timer0 prescale 256 increment", read(top, 0x04000100, 1), 0x0001);

  initialize(top);
  write(top, 0x04000100, 0x00000000, 1, 0x3);
  write(top, 0x04000102, 0x00000083, 1, 0xc);
  advance(top, 255);
  finishAdvance(top);
  advance(top, 255);
  finishAdvance(top);
  advance(top, 255);
  finishAdvance(top);
  advance(top, 255);
  finishAdvance(top);
  expectEq("timer0 prescale 1024 before border", read(top, 0x04000100, 1), 0x0000);
  advance(top, 8);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 prescale 1024 increment readback delayed", read(top, 0x04000100, 1), 0x0000);
  tick(top);
  expectEq("timer0 prescale 1024 increment", read(top, 0x04000100, 1), 0x0001);

  initialize(top);
  write(top, 0x04000100, 0x00000000, 1, 0x3);
  write(top, 0x04000102, 0x00000082, 1, 0xc);
  advance(top, 102);
  finishAdvance(top);
  expectEq("timer0 prescale 256 accumulates before rewrite", read(top, 0x04000100, 1), 0x0000);
  write(top, 0x04000102, 0x00000081, 1, 0xc);
  tick(top);
  expectEq("timer0 running prescale rewrite keeps old border first", read(top, 0x04000100, 1), 0x0000);
  tick(top);
  expectEq("timer0 running prescale rewrite has delayed readback", read(top, 0x04000100, 1), 0x0000);
  tick(top);
  expectEq("timer0 running prescale rewrite then uses new border", read(top, 0x04000100, 1), 0x0001);

  initialize(top);
  write(top, 0x04000100, 0x0000ffff, 1, 0x3);
  write(top, 0x04000102, 0x00000080, 1, 0xc);
  advance(top, 1);
  finishAdvance(top);
  advance(top, 1);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 tick still pulses with irq disabled", top.io_timer0Tick, 1);
  expectEq("timer0 irq gate suppresses overflow irq", top.io_irqFlags, 0);
  tick(top);
  expectEq("timer0 disabled irq tick clears", top.io_timer0Tick, 0);

  initialize(top);
  write(top, 0x04000104, 0x0000ffff, 1, 0x3);
  write(top, 0x04000106, 0x000000c0, 1, 0xc);
  write(top, 0x04000108, 0x0000ffff, 1, 0x3);
  write(top, 0x0400010a, 0x000000c4, 1, 0xc);
  advance(top, 1);
  finishAdvance(top);
  advance(top, 1);
  finishAdvance(top);
  tick(top);
  expectEq("timer1 overflow pulse before timer2 cascade", top.io_irqFlags, 0x0010);
  expectEq("timer1 tick pulses on overflow", top.io_timer1Tick, 1);
  tick(top);
  expectEq("timer2 cascade increment is delayed", top.io_irqFlags, 0);
  expectEq("timer1 tick pulse clears", top.io_timer1Tick, 0);
  tick(top);
  expectEq("timer2 cascade irq bit mapping", top.io_irqFlags, 0x0020);

  initialize(top);
  write(top, 0x04000108, 0x0000ffff, 1, 0x3);
  write(top, 0x0400010a, 0x000000c0, 1, 0xc);
  write(top, 0x0400010c, 0x0000ffff, 1, 0x3);
  write(top, 0x0400010e, 0x000000c4, 1, 0xc);
  advance(top, 1);
  finishAdvance(top);
  advance(top, 1);
  finishAdvance(top);
  tick(top);
  expectEq("timer2 overflow pulse before timer3 cascade", top.io_irqFlags, 0x0020);
  tick(top);
  expectEq("timer3 cascade increment is delayed", top.io_irqFlags, 0);
  tick(top);
  expectEq("timer3 cascade irq bit mapping", top.io_irqFlags, 0x0040);

  initialize(top);
  write(top, 0x0400010e, 0x0000ffff, 1, 0xc);
  expectEq("timer3 control masks unused bits", read(top, 0x0400010e, 1), 0x00c7);

  initialize(top);
  write(top, 0x04000102, 0x00000047, 1, 0xc);
  expectEq("timer0 control before bus reset", read(top, 0x04000102, 1), 0x0047);
  top.io_req_addr = 0x04000102;
  top.io_req_writeData = 0x000000c7;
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
  expectEq("bus reset clears timer0 control", read(top, 0x04000102, 1), 0x0000);
  expectEq("bus reset suppresses same-cycle timer0 control write", read(top, 0x04000102, 1), 0x0000);

  initialize(top);
  write(top, 0x04000104, 0x00801111, 2, 0xf);
  write(top, 0x04000108, 0x00802222, 2, 0xf);
  write(top, 0x0400010c, 0x00803333, 2, 0xf);
  tick(top);
  expectEq("timer1 register map reload/control", read(top, 0x04000104, 2), 0x00801111);
  expectEq("timer2 register map reload/control", read(top, 0x04000108, 2), 0x00802222);
  expectEq("timer3 register map reload/control", read(top, 0x0400010c, 2), 0x00803333);
  expectEq("timer1 control byte lane", read(top, 0x04000106, 0), 0x0080);
  expectEq("timer2 counter high byte lane", read(top, 0x04000109, 0), 0x0022);
  expectEq("timer3 control upper byte lane", read(top, 0x0400010f, 0), 0x0000);

  initialize(top);
  write(top, 0x04000100, 0x00000000, 1, 0x3);
  write(top, 0x04000102, 0x00000080, 1, 0xc);
  advance(top, 2);
  finishAdvance(top);
  advance(top, 3);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 advanced before stop", read(top, 0x04000100, 1), 0x0003);
  write(top, 0x04000100, 0x0000ff00, 1, 0x3);
  expectEq("timer0 running reload write leaves counter", read(top, 0x04000100, 1), 0x0003);
  write(top, 0x04000102, 0x00000000, 1, 0xc);
  advance(top, 8);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 stop prevents further counting", read(top, 0x04000100, 1), 0x0003);
  write(top, 0x04000102, 0x000000c0, 1, 0xc);
  expectEq("timer0 restart readback is registered", read(top, 0x04000100, 1), 0x0003);
  tick(top);
  expectEq("timer0 restart uses updated reload", read(top, 0x04000100, 1), 0xff00);

  initialize(top);
  write(top, 0x04000100, 0x00000000, 1, 0x3);
  write(top, 0x04000102, 0x00000080, 1, 0xc);
  advance(top, 2);
  finishAdvance(top);
  advance(top, 3);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 running before same-word rewrite", read(top, 0x04000100, 1), 0x0003);
  write(top, 0x04000100, 0x00805555, 2, 0xf);
  expectEq("timer0 running same-word rewrite does not reload", read(top, 0x04000100, 1), 0x0003);
  advance(top, 1);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 running same-word rewrite keeps counting", read(top, 0x04000100, 1), 0x0004);
  write(top, 0x04000102, 0x00000000, 1, 0xc);
  advance(top, 1);
  finishAdvance(top);
  write(top, 0x04000102, 0x00000080, 1, 0xc);
  tick(top);
  expectEq("timer0 restart after same-word rewrite uses new reload", read(top, 0x04000100, 1), 0x5555);

  initialize(top);
  write(top, 0x04000100, 0x00000034, 0, 0x1);
  write(top, 0x04000101, 0x00000012, 0, 0x2);
  write(top, 0x04000102, 0x000000ff, 0, 0x4);
  expectEq("timer0 control byte write masks unused bits", read(top, 0x04000102, 1), 0x00c7);
  write(top, 0x04000103, 0x000000ff, 0, 0x8);
  expectEq("timer0 control high byte write ignored", read(top, 0x04000102, 1), 0x00c7);
  tick(top);
  expectEq("timer0 reload byte writes merge on start", read(top, 0x04000100, 1), 0x1234);

  initialize(top);
  write(top, 0x04000100, 0x00801234, 2, 0x7);
  expectEq("timer0 same-word start readback is registered", read(top, 0x04000100, 1), 0x0000);
  tick(top);
  expectEq("timer0 same-word start uses new reload", read(top, 0x04000100, 1), 0x1234);

  initialize(top);
  write(top, 0x04000100, 0x0000fffe, 1, 0x3);
  write(top, 0x04000102, 0x000000c0, 1, 0xc);
  tickContinuousCycles(top, 1);
  tickContinuousCycles(top, 1);
  tickContinuousCycles(top, 1);
  expectEq("timer0 continuous cycles no combinational overflow", top.io_timer0Tick, 0);
  tickContinuousCycles(top, 1);
  expectEq("timer0 continuous cycles overflow tick", top.io_timer0Tick, 1);
  expectEq("timer0 continuous cycles overflow irq", top.io_irqFlags, 0x0008);
  top.io_newCyclesValid = 0;
  top.io_newCycles = 0;
  tick(top);
  expectEq("timer0 continuous cycles tick clears", top.io_timer0Tick, 0);

  expectInvalidRead(top, 0x04000110);
  expectInvalidWrite(top, 0x04000110);

  initialize(top);
  top.io_gbOn = 0;
  write(top, 0x04000100, 0x0000ff00, 1, 0x3);
  write(top, 0x04000102, 0x000000c0, 1, 0xc);
  advance(top, 8);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 gb_off stores reload without starting", read(top, 0x04000100, 1), 0x0000);
  expectEq("timer0 gb_off stores readable control", read(top, 0x04000102, 1), 0x00c0);
  expectEq("timer0 gb_off suppresses tick", top.io_timer0Tick, 0);
  expectEq("timer0 gb_off suppresses irq", top.io_irqFlags, 0);
  top.io_gbOn = 1;
  advance(top, 8);
  finishAdvance(top);
  tick(top);
  expectEq("timer0 gb_on return does not replay off start write", read(top, 0x04000100, 1), 0x0000);
  write(top, 0x04000102, 0x000000c0, 1, 0xc);
  tick(top);
  expectEq("timer0 starts after gb_on rewrite", read(top, 0x04000100, 1), 0xff00);

  if (failures != 0) {
    std::cerr << failures << " timer block checks failed\n";
    return 1;
  }

  std::cout << "Timer block checks passed\n";
  return 0;
}
