#include "VWorkRamCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VWorkRamCheck &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
  top.clock = 0;
  top.eval();
}

void initialize(VWorkRamCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0;
  top.io_req_reset = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void waitIdle(VWorkRamCheck &top) {
  top.io_req_enable = 0;
  for (int i = 0; i < 6 && top.io_resp_done; ++i) {
    tick(top);
  }
}

void waitDone(VWorkRamCheck &top) {
  tick(top);
  for (int i = 0; i < 8 && !top.io_resp_done; ++i) {
    tick(top);
  }
}

void write(VWorkRamCheck &top, uint32_t addr, uint32_t data, uint8_t access) {
  waitIdle(top);
  top.io_req_addr = addr;
  top.io_req_writeData = data;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = 0;
  waitDone(top);
  top.io_req_enable = 0;
  tick(top);
}

uint32_t read(VWorkRamCheck &top, uint32_t addr, uint8_t access) {
  waitIdle(top);
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = access;
  waitDone(top);
  top.io_req_enable = 0;
  tick(top);
  return top.io_resp_readData;
}

void expectEq(const std::string &name, uint32_t actual, uint32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected 0x" << std::hex << expected
              << ", got 0x" << actual << std::dec << "\n";
    ++failures;
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VWorkRamCheck top{&context};
  initialize(top);

  write(top, 0x02000000, 0x11223344, 2);
  expectEq("ewram word read", read(top, 0x02000000, 2), 0x11223344);
  expectEq("ewram byte lane 2", read(top, 0x02000002, 0), 0x00000022);
  expectEq("ewram half lane 0", read(top, 0x02000000, 1), 0x00003344);
  expectEq("ewram word rotate lane 1", read(top, 0x02000001, 2), 0x44112233);
  expectEq("ewram word rotate lane 2", read(top, 0x02000002, 2), 0x33441122);
  expectEq("ewram word rotate lane 3", read(top, 0x02000003, 2), 0x22334411);
  expectEq("ewram half odd lane 1", read(top, 0x02000001, 1), 0x44000033);
  expectEq("ewram half lane 2", read(top, 0x02000002, 1), 0x00001122);
  expectEq("ewram half odd lane 3", read(top, 0x02000003, 1), 0x22000011);

  write(top, 0x02000000, 0x00000099, 0);
  expectEq("ewram byte write lane 0", read(top, 0x02000000, 2), 0x11223399);
  write(top, 0x02000001, 0x000000aa, 0);
  expectEq("ewram byte write lane 1", read(top, 0x02000000, 2), 0x1122aa99);
  write(top, 0x02000002, 0x000000bb, 0);
  expectEq("ewram byte write lane 2", read(top, 0x02000000, 2), 0x11bbaa99);
  write(top, 0x02000003, 0x000000cc, 0);
  expectEq("ewram byte write lane 3", read(top, 0x02000000, 2), 0xccbbaa99);
  write(top, 0x02000000, 0x00000f0e, 1);
  expectEq("ewram low half write", read(top, 0x02000000, 2), 0xccbb0f0e);
  write(top, 0x02000002, 0x0000bbcc, 1);
  expectEq("ewram high half write", read(top, 0x02000000, 2), 0xbbcc0f0e);
  expectEq("ewram mirror", read(top, 0x02040000, 2), 0xbbcc0f0e);

  write(top, 0x03000000, 0x55667788, 2);
  expectEq("iwram word read", read(top, 0x03000000, 2), 0x55667788);
  expectEq("iwram byte lane 0", read(top, 0x03000000, 0), 0x00000088);
  expectEq("iwram byte lane 1", read(top, 0x03000001, 0), 0x00000077);
  expectEq("iwram byte lane 2", read(top, 0x03000002, 0), 0x00000066);
  expectEq("iwram byte lane 3", read(top, 0x03000003, 0), 0x00000055);
  expectEq("iwram half lane 0", read(top, 0x03000000, 1), 0x00007788);
  expectEq("iwram half odd lane 1", read(top, 0x03000001, 1), 0x88000077);
  expectEq("iwram half lane 2", read(top, 0x03000002, 1), 0x00005566);
  expectEq("iwram half odd lane 3", read(top, 0x03000003, 1), 0x66000055);
  expectEq("iwram word rotate lane 1", read(top, 0x03000001, 2), 0x88556677);
  expectEq("iwram word rotate lane 2", read(top, 0x03000002, 2), 0x77885566);
  expectEq("iwram word rotate lane 3", read(top, 0x03000003, 2), 0x66778855);
  write(top, 0x03000000, 0x00000099, 0);
  expectEq("iwram byte write lane 0", read(top, 0x03000000, 2), 0x55667799);
  write(top, 0x03000001, 0x000000aa, 0);
  expectEq("iwram byte write lane 1", read(top, 0x03000000, 2), 0x5566aa99);
  write(top, 0x03000002, 0x000000bb, 0);
  expectEq("iwram byte write lane 2", read(top, 0x03000000, 2), 0x55bbaa99);
  write(top, 0x03000003, 0x000000cc, 0);
  expectEq("iwram byte write lane 3", read(top, 0x03000000, 2), 0xccbbaa99);
  write(top, 0x03000000, 0x00000d0c, 1);
  expectEq("iwram low half write", read(top, 0x03000000, 2), 0xccbb0d0c);
  write(top, 0x03000002, 0x0000bbcc, 1);
  expectEq("iwram high half write", read(top, 0x03000000, 2), 0xbbcc0d0c);
  expectEq("ewram independent", read(top, 0x02000000, 2), 0xbbcc0f0e);
  expectEq("iwram mirror", read(top, 0x03008000, 2), 0xbbcc0d0c);

  write(top, 0x03007ef4, 0x00000258, 2);
  for (uint32_t addr = 0x03000000; addr < 0x03007e00; addr += 4) {
    write(top, addr, 0, 2);
  }
  expectEq("iwram stack word survives BIOS clear", read(top, 0x03007ef4, 2), 0x00000258);

  top.io_req_addr = 0x04000000;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.eval();
  expectEq("non-workram unread", top.io_resp_unread, 1);
  expectEq("non-workram done", top.io_resp_done, 0);
  top.io_req_writeData = 0xa5a5a5a5;
  top.io_req_readNotWrite = 0;
  top.eval();
  expectEq("non-workram write unread", top.io_resp_unread, 1);
  expectEq("non-workram write done", top.io_resp_done, 0);

  if (failures != 0) {
    std::cerr << failures << " WorkRam checks failed\n";
    return 1;
  }

  std::cout << "WorkRam checks passed\n";
  return 0;
}
