#include "VProcRegCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VProcRegCheck &top) {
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

void initialize(VProcRegCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 0;
  top.io_readonlyValue = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void evalRead(VProcRegCheck &top, uint32_t addr, uint8_t access) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = 0xf;
  top.eval();
}

void evalWrite(VProcRegCheck &top, uint32_t addr, uint32_t data, uint8_t access, uint8_t byteEnable) {
  top.io_req_addr = addr;
  top.io_req_writeData = data;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = access;
  top.io_req_byteEnable = byteEnable;
  top.eval();
}

void idle(VProcRegCheck &top) {
  top.io_req_enable = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_writeData = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VProcRegCheck top{&context};
  initialize(top);

  evalRead(top, 0x04000100, 1);
  expectEq("readwrite reset read data", top.io_lowResp_readData, 0x1234);
  expectEq("readwrite lower-zero completes", top.io_lowResp_done, 1);
  idle(top);

  evalWrite(top, 0x04000101, 0x000000ab, 0, 0x2);
  expectEq("readwrite byte write pulse", top.io_lowWritten, 1);
  expectEq("readwrite byte-enable pulse", top.io_lowByteEnableWritten, 0x2);
  tick(top);
  idle(top);
  expectEq("readwrite byte merge value", top.io_lowValue, 0xab34);
  expectEq("readwrite write pulse clears", top.io_lowWritten, 0);
  evalWrite(top, 0x04000100, 0x000000cd, 0, 0x1);
  expectEq("readwrite low byte write pulse", top.io_lowWritten, 1);
  expectEq("readwrite low byte-enable pulse", top.io_lowByteEnableWritten, 0x1);
  tick(top);
  idle(top);
  expectEq("readwrite low byte merge value", top.io_lowValue, 0xabcd);

  evalWrite(top, 0x04000105, 0x0000003c, 0, 0x2);
  expectEq("writeonly high field pulse", top.io_highWriteOnlyWritten, 1);
  expectEq("writeonly high field does not complete", top.io_highWriteOnlyResp_done, 0);
  tick(top);
  idle(top);
  expectEq("writeonly high field stores byte", top.io_highWriteOnlyValue, 0x3c);
  evalRead(top, 0x04000104, 1);
  expectEq("writeonly read stays zero", top.io_highWriteOnlyResp_readData, 0);
  expectEq("writeonly read does not complete", top.io_highWriteOnlyResp_done, 0);
  idle(top);

  top.io_readonlyValue = 0xa5;
  evalRead(top, 0x04000108, 0);
  expectEq("readonly read data", top.io_readonlyResp_readData, 0xa5);
  expectEq("readonly completes", top.io_readonlyResp_done, 1);
  idle(top);
  evalWrite(top, 0x04000108, 0x0000005a, 0, 0x1);
  expectEq("readonly ignores write pulse", top.io_readonlyWritten, 0);
  expectEq("readonly byte-enable pulse stays clear", top.io_readonlyByteEnableWritten, 0);
  tick(top);
  idle(top);
  expectEq("readonly storage remains default", top.io_readonlyValueStored, 0);
  top.io_readonlyValue = 0xa5;
  evalRead(top, 0x04000108, 0);
  expectEq("readonly ignores write data", top.io_readonlyResp_readData, 0xa5);
  idle(top);

  evalWrite(top, 0x0400010c, 0x00000077, 0, 0x1);
  expectEq("writeDone write pulse", top.io_writeDoneWritten, 1);
  expectEq("writeDone byte-enable pulse", top.io_writeDoneByteEnableWritten, 0x1);
  expectEq("writeDone completes", top.io_writeDoneResp_done, 1);
  tick(top);
  idle(top);
  expectEq("writeDone stores value", top.io_writeDoneValue, 0x77);
  evalRead(top, 0x0400010c, 0);
  expectEq("writeDone read completes", top.io_writeDoneResp_done, 1);
  expectEq("writeDone has no read driver", top.io_writeDoneResp_readData, 0);
  idle(top);

  evalRead(top, 0x04000110, 1);
  expectEq("miss marks unread", top.io_lowResp_unread, 1);
  expectEq("miss does not complete", top.io_lowResp_done, 0);
  idle(top);

  evalWrite(top, 0x04000110, 0x000000ef, 0, 0x1);
  expectEq("miss write marks unread", top.io_lowResp_unread, 1);
  expectEq("miss write does not complete", top.io_lowResp_done, 0);
  expectEq("miss write does not pulse readwrite", top.io_lowWritten, 0);
  expectEq("miss write does not pulse writeDone", top.io_writeDoneWritten, 0);
  tick(top);
  idle(top);

  evalWrite(top, 0x04000100, 0x00000011, 0, 0x1);
  tick(top);
  idle(top);
  expectEq("pre-reset value changed", top.io_lowValue, 0xab11);
  top.io_req_addr = 0x04000100;
  top.io_req_writeData = 0x00000022;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.io_req_reset = 1;
  top.eval();
  expectEq("bus reset suppresses readwrite pulse", top.io_lowWritten, 0);
  expectEq("bus reset suppresses writeDone pulse", top.io_writeDoneWritten, 0);
  tick(top);
  top.io_req_reset = 0;
  idle(top);
  expectEq("bus reset restores readwrite default", top.io_lowValue, 0x1234);
  expectEq("bus reset restores writeonly default", top.io_highWriteOnlyValue, 0x5a);
  expectEq("bus reset restores writeDone default", top.io_writeDoneValue, 0x00);

  if (failures != 0) {
    std::cerr << failures << " proc register checks failed\n";
    return 1;
  }

  std::cout << "Proc register checks passed\n";
  return 0;
}
