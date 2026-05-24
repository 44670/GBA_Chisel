#include "VDmaControllerCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VDmaControllerCheck &top) {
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

uint32_t dmaDebug(uint32_t idle, uint32_t dmaSwitch, uint32_t dmaOn,
                  uint32_t allowOn, uint32_t isIdle) {
  return (idle & 1u) | ((dmaSwitch & 0x3u) << 1) | ((dmaOn & 0xfu) << 3) |
         ((allowOn & 0xfu) << 8) | ((isIdle & 0xfu) << 12);
}

void initialize(VDmaControllerCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_cpuReq_addr = 0;
  top.io_cpuReq_writeData = 0;
  top.io_cpuLastRead = 0;
  top.io_cpuBusBusy = 0;
  top.io_cpuNewCycles = 0;
  top.io_cpuNewCyclesValid = 0;
  top.io_cpuReq_readNotWrite = 1;
  top.io_cpuReq_enable = 0;
  top.io_cpuReq_access = 2;
  top.io_cpuReq_byteEnable = 0xf;
  top.io_cpuReq_reset = 0;
  top.io_soundDmaReq = 0;
  top.io_displayHblank = 0;
  top.io_displayVblank = 0;
  top.io_videoDmaStart = 0;
  top.io_videoDmaStop = 0;
  top.io_busResp_readData = 0;
  top.io_busResp_done = 0;
  top.io_busResp_unread = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void advanceDmaWaitToInit(VDmaControllerCheck &top) {
  top.io_cpuReq_enable = 0;
  top.io_cpuNewCycles = 0;
  top.io_cpuNewCyclesValid = 0;
  tick(top);
  top.io_cpuNewCycles = 3;
  top.io_cpuNewCyclesValid = 1;
  tick(top);
  top.io_cpuNewCycles = 0;
  top.io_cpuNewCyclesValid = 0;
  top.eval();
}

void advanceDmaWaitToActive(VDmaControllerCheck &top) {
  advanceDmaWaitToInit(top);
  tick(top);
  top.eval();
}

void expectImmediateDmaPending(VDmaControllerCheck &top,
                               const std::string &name) {
  tick(top);
  top.eval();
  expectEq(name + " arms soon", top.io_soon, 1);
  expectEq(name + " waits before active start", top.io_active, 0);
  expectEq(name + " has no bus request before wait", top.io_busReq_enable, 0);
}

void advanceImmediateDmaToInit(VDmaControllerCheck &top) {
  top.io_cpuReq_enable = 0;
  top.io_cpuNewCycles = 0;
  top.io_cpuNewCyclesValid = 0;
  tick(top);
  top.io_cpuNewCycles = 3;
  top.io_cpuNewCyclesValid = 1;
  tick(top);
  top.io_cpuNewCycles = 0;
  top.io_cpuNewCyclesValid = 0;
  top.eval();
}

void advanceImmediateDmaToActive(VDmaControllerCheck &top) {
  advanceImmediateDmaToInit(top);
  tick(top);
  top.eval();
}

void writeReg(VDmaControllerCheck &top, uint32_t addr, uint32_t data,
              uint8_t byteEnable = 0xf) {
  top.io_cpuReq_addr = addr;
  top.io_cpuReq_writeData = data;
  top.io_cpuReq_readNotWrite = 0;
  top.io_cpuReq_enable = 1;
  top.io_cpuReq_access = 2;
  top.io_cpuReq_byteEnable = byteEnable;
  tick(top);
  top.io_cpuReq_enable = 0;
  top.io_cpuReq_readNotWrite = 1;
  top.io_cpuReq_writeData = 0;
  top.eval();
}

void resetWhileWritingReg(VDmaControllerCheck &top, uint32_t addr,
                          uint32_t data, uint8_t byteEnable = 0xf) {
  top.io_cpuReq_addr = addr;
  top.io_cpuReq_writeData = data;
  top.io_cpuReq_readNotWrite = 0;
  top.io_cpuReq_enable = 1;
  top.io_cpuReq_access = 2;
  top.io_cpuReq_byteEnable = byteEnable;
  top.io_cpuReq_reset = 1;
  tick(top);
  top.io_cpuReq_enable = 0;
  top.io_cpuReq_readNotWrite = 1;
  top.io_cpuReq_writeData = 0;
  top.io_cpuReq_reset = 0;
  top.eval();
}

void expectWriteResponse(VDmaControllerCheck &top, const std::string &name,
                         uint32_t addr, uint32_t data, uint8_t byteEnable,
                         uint32_t expectedDone, uint32_t expectedUnread) {
  top.io_cpuReq_addr = addr;
  top.io_cpuReq_writeData = data;
  top.io_cpuReq_readNotWrite = 0;
  top.io_cpuReq_enable = 1;
  top.io_cpuReq_access = 2;
  top.io_cpuReq_byteEnable = byteEnable;
  top.eval();
  expectEq(name + " done", top.io_cpuResp_done, expectedDone);
  expectEq(name + " unread", top.io_cpuResp_unread, expectedUnread);
  tick(top);
  top.io_cpuReq_enable = 0;
  top.io_cpuReq_readNotWrite = 1;
  top.io_cpuReq_writeData = 0;
  top.eval();
}

uint32_t readReg(VDmaControllerCheck &top, uint32_t addr, uint8_t access) {
  top.io_cpuReq_addr = addr;
  top.io_cpuReq_writeData = 0;
  top.io_cpuReq_readNotWrite = 1;
  top.io_cpuReq_enable = 1;
  top.io_cpuReq_access = access;
  top.io_cpuReq_byteEnable = 0xf;
  top.eval();
  return top.io_cpuResp_readData;
}

void triggerSoundDma(VDmaControllerCheck &top, uint8_t requestMask) {
  top.io_cpuReq_enable = 0;
  top.io_busResp_done = 0;
  top.io_soundDmaReq = requestMask;
  tick(top);
  top.io_soundDmaReq = 0;
  advanceDmaWaitToActive(top);
}

void triggerVblank(VDmaControllerCheck &top) {
  top.io_cpuReq_enable = 0;
  top.io_busResp_done = 0;
  top.io_displayVblank = 1;
  tick(top);
  top.io_displayVblank = 0;
  advanceDmaWaitToActive(top);
}

void triggerHblank(VDmaControllerCheck &top) {
  top.io_cpuReq_enable = 0;
  top.io_busResp_done = 0;
  top.io_displayHblank = 1;
  tick(top);
  top.io_displayHblank = 0;
  advanceDmaWaitToActive(top);
}

void triggerVideoDmaStart(VDmaControllerCheck &top) {
  top.io_cpuReq_enable = 0;
  top.io_busResp_done = 0;
  top.io_videoDmaStart = 1;
  tick(top);
  top.io_videoDmaStart = 0;
  advanceDmaWaitToActive(top);
}

void triggerVideoDmaStop(VDmaControllerCheck &top) {
  top.io_cpuReq_enable = 0;
  top.io_busResp_done = 0;
  top.io_videoDmaStop = 1;
  tick(top);
  top.io_videoDmaStop = 0;
}

void serviceFourWordDma(VDmaControllerCheck &top, uint32_t src, uint32_t dst,
                        uint32_t dataBase) {
  top.io_busResp_done = 1;
  for (uint32_t i = 0; i < 4; ++i) {
    top.io_busResp_readData = dataBase | i;
    top.eval();
    expectEq("sound dma read request", top.io_busReq_readNotWrite, 1);
    expectEq("sound dma read address", top.io_busReq_addr, src + i * 4);
    expectEq("sound dma word access", top.io_busReq_access, 2);
    tick(top);
    top.io_busResp_readData = 0;
    top.eval();
    expectEq("sound dma write request", top.io_busReq_readNotWrite, 0);
    expectEq("sound dma fixed fifo address", top.io_busReq_addr, dst);
    expectEq("sound dma write data", top.io_busReq_writeData, dataBase | i);
    tick(top);
    if (i + 1 < 4) {
      top.eval();
      expectEq("sound dma inter-transfer stays active", top.io_active, 1);
      expectEq("sound dma inter-transfer holds bus request", top.io_busReq_enable, 0);
      expectEq("sound dma inter-transfer metadata idle", top.io_dmaNewCycles, 0);
      tick(top);
    }
  }
  top.io_busResp_done = 0;
  top.eval();
}

void expectInterTransferWait(VDmaControllerCheck &top,
                             const std::string &name) {
  top.eval();
  expectEq(name + " stays active", top.io_active, 1);
  expectEq(name + " releases bus ownership", top.io_busActive, 0);
  expectEq(name + " holds bus request", top.io_busReq_enable, 0);
  expectEq(name + " metadata idle", top.io_dmaNewCycles, 0);
  expectEq(name + " first-cycle idle", top.io_dmaFirstCycles, 0);
}

void advanceInterTransferWait(VDmaControllerCheck &top,
                              const std::string &name) {
  expectInterTransferWait(top, name);
  tick(top);
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VDmaControllerCheck top{&context};
  initialize(top);

  writeReg(top, 0x040000b0, 0x0a000000);
  writeReg(top, 0x040000b4, 0x0b000000);
  top.io_cpuReq_addr = 0x040000b8;
  top.io_cpuReq_writeData = 0xc4000001;
  top.io_cpuReq_readNotWrite = 0;
  top.io_cpuReq_enable = 1;
  top.io_cpuReq_access = 2;
  top.io_cpuReq_byteEnable = 0xf;
  top.eval();
  tick(top);
  top.io_cpuReq_enable = 0;
  top.io_cpuReq_readNotWrite = 1;
  top.io_cpuReq_writeData = 0;
  top.eval();
  expectImmediateDmaPending(top, "dma immediate enable");
  advanceImmediateDmaToInit(top);
  expectEq("dma init cycle pulse", top.io_dmaInitCycles, 1);
  tick(top);
  top.eval();

  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x11223344;
  top.eval();
  expectEq("dma active after enable", top.io_active, 1);
  expectEq("first bus request is read", top.io_busReq_readNotWrite, 1);
  expectEq("read source address", top.io_busReq_addr, 0x02000000);
  expectEq("word access", top.io_busReq_access, 2);
  expectEq("first dma cycle pulse", top.io_dmaNewCycles, 1);
  expectEq("first dma cycle flag", top.io_dmaFirstCycles, 1);
  expectEq("first dma cycle word flag", top.io_dmaDwordCycles, 1);
  expectEq("first dma cycle source region", top.io_dmaCyclesAddrUp, 2);
  tick(top);

  top.io_busResp_readData = 0;
  top.eval();
  expectEq("second bus request is write", top.io_busReq_readNotWrite, 0);
  expectEq("write destination address", top.io_busReq_addr, 0x03000000);
  expectEq("write data latched", top.io_busReq_writeData, 0x11223344);
  expectEq("dma last-read output tracks valid source", top.io_lastRead, 0x11223344);
  expectEq("write dma cycle pulse", top.io_dmaNewCycles, 1);
  expectEq("write dma cycle not first", top.io_dmaFirstCycles, 0);
  expectEq("write dma cycle target region", top.io_dmaCyclesAddrUp, 3);
  expectEq("dma0 irq pulse on final beat", top.io_irqFlags, 0x0100);
  tick(top);

  top.io_busResp_done = 0;
  top.eval();
  expectEq("dma inactive after one word", top.io_active, 0);
  expectEq("irq pulse clears", top.io_irqFlags, 0x0000);

  writeReg(top, 0x040010b0, 0x02000000);
  writeReg(top, 0x040010b4, 0x03000000);
  writeReg(top, 0x040010b8, 0x84000001);
  expectEq("high dma register mirror does not start", top.io_active, 0);
  expectEq("high dma register mirror write ignored", readReg(top, 0x040000ba, 1), 0x4400);

  (void)readReg(top, 0x040000b0, 2);
  expectEq("source register does not complete reads", top.io_cpuResp_done, 0);
  expectEq("source register read is unread", top.io_cpuResp_unread, 1);
  (void)readReg(top, 0x040000b4, 2);
  expectEq("destination register does not complete reads", top.io_cpuResp_done, 0);
  expectEq("destination register read is unread", top.io_cpuResp_unread, 1);
  expectEq("control halfword read completes", readReg(top, 0x040000ba, 1), 0x4400);
  expectEq("control read done", top.io_cpuResp_done, 1);
  expectEq("control read is mapped", top.io_cpuResp_unread, 0);
  top.io_cpuLastRead = 0xa5b6c7d8;
  expectEq("count/control word read returns control plus open bus count", readReg(top, 0x040000b8, 2), 0x4400c7d8);
  expectEq("count/control word read done", top.io_cpuResp_done, 1);
  expectEq("count/control word read is mapped", top.io_cpuResp_unread, 0);
  expectEq("dma0 count low halfword reads open bus", readReg(top, 0x040000b8, 1), 0xc7d8);
  expectEq("dma0 count low halfword read done", top.io_cpuResp_done, 1);
  expectEq("dma0 count low halfword read is mapped", top.io_cpuResp_unread, 0);
  expectEq("dma0 count low byte reads open bus lane 0", readReg(top, 0x040000b8, 0), 0x00d8);
  expectEq("dma0 count high byte reads open bus lane 1", readReg(top, 0x040000b9, 0), 0x00c7);
  expectEq("dma0 control low byte still mapped", readReg(top, 0x040000ba, 0), 0x0000);
  expectEq("dma0 control high byte still mapped", readReg(top, 0x040000bb, 0), 0x0044);
  top.io_cpuLastRead = 0;

  expectEq("dma3 eeprom count is idle before dma start", top.io_eepromCount, 0);
  writeReg(top, 0x040000dc, 0x00000040);
  expectEq("dma3 eeprom count ignores count write before start", top.io_eepromCount, 0);
  expectEq("dma3 count low halfword reads zero", readReg(top, 0x040000dc, 1), 0x0000);
  expectEq("dma3 count low halfword read done", top.io_cpuResp_done, 1);
  expectEq("dma3 count low halfword read is mapped", top.io_cpuResp_unread, 0);
  writeReg(top, 0x040000dc, 0x00000000);
  expectEq("dma3 eeprom count stays idle after zero count write", top.io_eepromCount, 0);
  writeReg(top, 0x040000dc, 0x00000034, 0x1);
  expectEq("dma3 eeprom count ignores low byte write before start", top.io_eepromCount, 0);
  writeReg(top, 0x040000dc, 0x00001200, 0x2);
  expectEq("dma3 eeprom count ignores high byte write before start", top.io_eepromCount, 0);
  writeReg(top, 0x040000dc, 0x000000ab, 0x1);
  expectEq("dma3 eeprom count ignores merged count before start", top.io_eepromCount, 0);
  writeReg(top, 0x040000de, 0x00e00000, 0x4);
  expectEq("dma3 control low byte write", readReg(top, 0x040000de, 1), 0x00e0);
  writeReg(top, 0x040000de, 0x40000000, 0x8);
  expectEq("dma3 control high byte merge", readReg(top, 0x040000de, 1), 0x40e0);
  expectEq("dma3 control low byte read", readReg(top, 0x040000de, 0), 0x00e0);
  expectEq("dma3 control high byte read", readReg(top, 0x040000df, 0), 0x0040);

  writeReg(top, 0x040000ba, 0x08000000, 0x8);
  expectEq("dma0 game pak drq bit masked from readback", readReg(top, 0x040000ba, 1), 0x0000);
  writeReg(top, 0x040000de, 0x08000000, 0x8);
  expectEq("dma3 game pak drq bit is register visible", readReg(top, 0x040000de, 1), 0x08e0);
  expectEq("dma3 game pak drq bit alone does not start", top.io_active, 0);
  writeReg(top, 0x040000d4, 0x02000000);
  writeReg(top, 0x040000d8, 0x03000000);
  writeReg(top, 0x040000dc, 0x80000011);
  expectImmediateDmaPending(top, "dma3 immediate eeprom count");
  expectEq("dma3 eeprom count latches full count on start", top.io_eepromCount, 0x11);
  writeReg(top, 0x040000de, 0x00000000);
  expectEq("dma3 eeprom count holds last started count after disable", top.io_eepromCount, 0x11);
  writeReg(top, 0x040000dc, 0x90000022);
  top.io_displayVblank = 1;
  tick(top);
  top.io_displayVblank = 0;
  top.eval();
  expectEq("dma3 eeprom count latches when delayed trigger arms soon", top.io_eepromCount, 0x22);
  expectEq("dma3 delayed trigger is waiting before active start", top.io_soon, 1);
  expectEq("dma3 delayed trigger has not started bus activity", top.io_active, 0);
  writeReg(top, 0x040000de, 0x00000000);
  expectEq("dma3 eeprom count holds delayed trigger count after disable", top.io_eepromCount, 0x22);

  writeReg(top, 0x040000b0, 0x02002000);
  writeReg(top, 0x040000b4, 0x03002000);
  writeReg(top, 0x040000b8, 0x84000002);
  advanceImmediateDmaToActive(top);
  expectEq("dma active before disable write", top.io_active, 1);
  writeReg(top, 0x040000ba, 0x00000000);
  expectEq("dma inactive after disable write", top.io_active, 0);
  expectEq("dma bus disabled after disable write", top.io_busReq_enable, 0);

  writeReg(top, 0x040000b0, 0x01000000);
  writeReg(top, 0x040000b4, 0x03000010);
  writeReg(top, 0x040000b8, 0x84000001);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_unread = 0;
  top.io_busResp_readData = 0xdeadbeef;
  top.eval();
  expectEq("invalid dma source read phase", top.io_busReq_readNotWrite, 1);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("invalid dma source reuses last dma value", top.io_busReq_writeData, 0x11223344);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();

  writeReg(top, 0x040000b0, 0x02004000);
  writeReg(top, 0x040000b4, 0x03000014);
  writeReg(top, 0x040000b8, 0x84000001);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_unread = 1;
  top.io_busResp_readData = 0x55667788;
  top.eval();
  expectEq("unread dma source read phase", top.io_busReq_readNotWrite, 1);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("unread dma source reuses last dma value", top.io_busReq_writeData, 0x11223344);
  tick(top);
  top.io_busResp_done = 0;
  top.io_busResp_unread = 0;
  top.eval();

  writeReg(top, 0x040000b0, 0x02001200);
  writeReg(top, 0x040000b4, 0x03001200);
  writeReg(top, 0x040000b8, 0x84000000);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x01010101;
  top.eval();
  expectEq("dma0 zero count starts read", top.io_busReq_addr, 0x02001200);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("dma0 zero count first write", top.io_busReq_addr, 0x03001200);
  expectEq("dma0 zero count first data", top.io_busReq_writeData, 0x01010101);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("dma0 zero count remains active after one beat", top.io_active, 1);
  writeReg(top, 0x040000ba, 0x00000000);
  expectEq("dma0 zero count disable stops transfer", top.io_active, 0);

  initialize(top);
  writeReg(top, 0x040000b0, 0x02001800);
  writeReg(top, 0x040000b4, 0x03001800);
  writeReg(top, 0x040000b8, 0x84008001);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x1234abcd;
  top.eval();
  expectEq("dma0 high count bits ignored read", top.io_busReq_addr, 0x02001800);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("dma0 high count bits ignored write", top.io_busReq_addr, 0x03001800);
  expectEq("dma0 high count bits ignored data", top.io_busReq_writeData, 0x1234abcd);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("dma0 high count bits ignored completes", top.io_active, 0);
  expectEq("dma0 high count bits ignored clears enable", readReg(top, 0x040000ba, 1), 0x0400);

  writeReg(top, 0x040000bc, 0x0a000100);
  writeReg(top, 0x040000c0, 0x0b000100);
  writeReg(top, 0x040000c4, 0x84000001);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x31415926;
  top.eval();
  expectEq("dma1 source keeps high address bit", top.io_busReq_addr, 0x0a000100);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("dma1 destination masks high address bit", top.io_busReq_addr, 0x03000100);
  expectEq("dma1 destination mask data", top.io_busReq_writeData, 0x31415926);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("dma1 destination mask completes", top.io_active, 0);

  writeReg(top, 0x040000bc, 0x02001c00);
  writeReg(top, 0x040000c0, 0x03001c00);
  writeReg(top, 0x040000c4, 0x8400c001);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x55667788;
  top.eval();
  expectEq("dma1 high count bits ignored read", top.io_busReq_addr, 0x02001c00);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("dma1 high count bits ignored write", top.io_busReq_addr, 0x03001c00);
  expectEq("dma1 high count bits ignored data", top.io_busReq_writeData, 0x55667788);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("dma1 high count bits ignored completes", top.io_active, 0);
  expectEq("dma1 high count bits ignored clears enable", readReg(top, 0x040000c6, 1), 0x0400);

  writeReg(top, 0x040000c8, 0x02002000);
  writeReg(top, 0x040000cc, 0x03002000);
  writeReg(top, 0x040000d0, 0x84004001);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x99aabbcc;
  top.eval();
  expectEq("dma2 high count bits ignored read", top.io_busReq_addr, 0x02002000);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("dma2 high count bits ignored write", top.io_busReq_addr, 0x03002000);
  expectEq("dma2 high count bits ignored data", top.io_busReq_writeData, 0x99aabbcc);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("dma2 high count bits ignored completes", top.io_active, 0);
  expectEq("dma2 high count bits ignored clears enable", readReg(top, 0x040000d2, 1), 0x0400);

  initialize(top);
  writeReg(top, 0x040000b0, 0x02000000);
  writeReg(top, 0x040000b0, 0x00005600, 0x2);
  writeReg(top, 0x040000b4, 0x03000000);
  writeReg(top, 0x040000b4, 0x00000078, 0x1);
  writeReg(top, 0x040000b8, 0x84000001);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x2468ace0;
  top.eval();
  expectEq("dma source byte write affects read address", top.io_busReq_addr, 0x02005600);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("dma destination byte write affects write address", top.io_busReq_addr, 0x03000078);
  expectEq("dma address byte write transfer data", top.io_busReq_writeData, 0x2468ace0);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();

  writeReg(top, 0x040000b0, 0x0a000002);
  writeReg(top, 0x040000b4, 0x0b000006);
  writeReg(top, 0x040000b8, 0x84000001);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x01020304;
  top.eval();
  expectEq("word dma read aligns address", top.io_busReq_addr, 0x02000000);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("word dma write aligns address", top.io_busReq_addr, 0x03000004);
  expectEq("word dma aligned write byte enable", top.io_busReq_byteEnable, 0xf);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();

  writeReg(top, 0x040000b0, 0x02005001);
  writeReg(top, 0x040000b4, 0x03005003);
  writeReg(top, 0x040000b8, 0x80000002);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  for (uint32_t i = 0; i < 2; ++i) {
    top.io_busResp_readData = 0x0000e000 | i;
    top.eval();
    expectEq("halfword dma read aligns address", top.io_busReq_addr, 0x02005000 + i * 2);
    expectEq("halfword dma read access", top.io_busReq_access, 1);
    expectEq("halfword dma read cycle pulse", top.io_dmaNewCycles, 1);
    expectEq("halfword dma read first-cycle flag", top.io_dmaFirstCycles, i == 0 ? 1 : 0);
    expectEq("halfword dma read not dword", top.io_dmaDwordCycles, 0);
    expectEq("halfword dma read source region", top.io_dmaCyclesAddrUp, 2);
    tick(top);
    top.io_busResp_readData = 0;
    top.eval();
    const uint32_t halfwordDst = 0x03005002 + i * 2;
    expectEq("halfword dma write aligns address", top.io_busReq_addr, halfwordDst);
    expectEq("halfword dma write access", top.io_busReq_access, 1);
    expectEq("halfword dma write byte enable", top.io_busReq_byteEnable,
             (halfwordDst & 2) ? 0xc : 0x3);
    expectEq("halfword dma write data", top.io_busReq_writeData, 0x0000e000 | i);
    expectEq("halfword dma write cycle pulse", top.io_dmaNewCycles, 1);
    expectEq("halfword dma write not first", top.io_dmaFirstCycles, 0);
    expectEq("halfword dma write not dword", top.io_dmaDwordCycles, 0);
    expectEq("halfword dma write target region", top.io_dmaCyclesAddrUp, 3);
    tick(top);
    if (i + 1 < 2) {
      advanceInterTransferWait(top, "halfword dma inter-transfer wait");
    }
  }
  top.io_busResp_done = 0;
  top.eval();
  expectEq("halfword dma completes", top.io_active, 0);

  writeReg(top, 0x040000d4, 0x0200d000);
  writeReg(top, 0x040000d8, 0x08000000);
  writeReg(top, 0x040000dc, 0x84000001);
  advanceImmediateDmaToActive(top);
  top.eval();
  expectEq("dma to rom metadata flag", top.io_dmaToRom, 1);
  expectEq("dma to rom read address", top.io_busReq_addr, 0x0200d000);
  expectEq("dma to rom read dword metadata pulse", top.io_dmaDwordCycles, 1);
  expectEq("dma to rom read source region", top.io_dmaCyclesAddrUp, 2);
  tick(top);
  top.eval();
  expectEq("dma metadata waits low without bus request", top.io_dmaNewCycles, 0);
  expectEq("dma dword metadata waits low without bus request", top.io_dmaDwordCycles, 0);
  expectEq("dma to-rom metadata waits low without bus request", top.io_dmaToRom, 0);
  expectEq("dma address-region metadata waits low without bus request", top.io_dmaCyclesAddrUp, 0);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x13579bdf;
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("dma to rom write address", top.io_busReq_addr, 0x08000000);
  expectEq("dma to rom write data", top.io_busReq_writeData, 0x13579bdf);
  expectEq("dma to rom write metadata flag is read-only pulse", top.io_dmaToRom, 0);
  expectEq("dma to rom write dword metadata pulse", top.io_dmaDwordCycles, 1);
  expectEq("dma to rom write destination region", top.io_dmaCyclesAddrUp, 8);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("dma to rom completes", top.io_active, 0);

  writeReg(top, 0x040000b0, 0x02009004);
  writeReg(top, 0x040000b4, 0x03009004);
  writeReg(top, 0x040000b8, 0x84a00002);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  for (uint32_t i = 0; i < 2; ++i) {
    top.io_busResp_readData = 0x0d000000 | i;
    top.eval();
    expectEq("decrement dma read address", top.io_busReq_addr, 0x02009004 - i * 4);
    tick(top);
    top.io_busResp_readData = 0;
    top.eval();
    expectEq("decrement dma write address", top.io_busReq_addr, 0x03009004 - i * 4);
    expectEq("decrement dma write data", top.io_busReq_writeData, 0x0d000000 | i);
    tick(top);
    if (i + 1 < 2) {
      advanceInterTransferWait(top, "decrement dma inter-transfer wait");
    }
  }
  top.io_busResp_done = 0;
  top.eval();
  expectEq("decrement dma completes", top.io_active, 0);

  writeReg(top, 0x040000b0, 0x02009400);
  writeReg(top, 0x040000b4, 0x03009400);
  writeReg(top, 0x040000b8, 0x84400002);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  for (uint32_t i = 0; i < 2; ++i) {
    top.io_busResp_readData = 0x0e000000 | i;
    top.eval();
    expectEq("fixed destination dma read increments", top.io_busReq_addr, 0x02009400 + i * 4);
    tick(top);
    top.io_busResp_readData = 0;
    top.eval();
    expectEq("fixed destination dma write address", top.io_busReq_addr, 0x03009400);
    expectEq("fixed destination dma write data", top.io_busReq_writeData, 0x0e000000 | i);
    tick(top);
    if (i + 1 < 2) {
      advanceInterTransferWait(top, "fixed destination dma inter-transfer wait");
    }
  }
  top.io_busResp_done = 0;
  top.eval();
  expectEq("fixed destination dma completes", top.io_active, 0);

  writeReg(top, 0x040000b0, 0x02009800);
  writeReg(top, 0x040000b4, 0x03009800);
  writeReg(top, 0x040000b8, 0x85000002);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  for (uint32_t i = 0; i < 2; ++i) {
    top.io_busResp_readData = 0x0f000000 | i;
    top.eval();
    expectEq("fixed source dma read address", top.io_busReq_addr, 0x02009800);
    tick(top);
    top.io_busResp_readData = 0;
    top.eval();
    expectEq("fixed source dma write increments", top.io_busReq_addr, 0x03009800 + i * 4);
    expectEq("fixed source dma write data", top.io_busReq_writeData, 0x0f000000 | i);
    tick(top);
    if (i + 1 < 2) {
      advanceInterTransferWait(top, "fixed source dma inter-transfer wait");
    }
  }
  top.io_busResp_done = 0;
  top.eval();
  expectEq("fixed source dma completes", top.io_active, 0);

  writeReg(top, 0x040000b0, 0x02009e00);
  writeReg(top, 0x040000b4, 0x03009e00);
  writeReg(top, 0x040000b8, 0x85800002);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  for (uint32_t i = 0; i < 2; ++i) {
    top.io_busResp_readData = 0x0f800000 | i;
    top.eval();
    expectEq("prohibited source control dma read increments", top.io_busReq_addr, 0x02009e00 + i * 4);
    tick(top);
    top.io_busResp_readData = 0;
    top.eval();
    expectEq("prohibited source control dma write increments", top.io_busReq_addr, 0x03009e00 + i * 4);
    expectEq("prohibited source control dma write data", top.io_busReq_writeData, 0x0f800000 | i);
    tick(top);
    if (i + 1 < 2) {
      advanceInterTransferWait(top, "prohibited source dma inter-transfer wait");
    }
  }
  top.io_busResp_done = 0;
  top.eval();
  expectEq("prohibited source control dma completes", top.io_active, 0);

  writeReg(top, 0x040000b0, 0x02009c00);
  writeReg(top, 0x040000b4, 0x03009c00);
  writeReg(top, 0x040000b8, 0xb4000001);
  expectEq("dma0 special timing remains armed", readReg(top, 0x040000ba, 1), 0xb400);
  expectEq("dma0 special timing does not start immediately", top.io_active, 0);
  triggerSoundDma(top, 1);
  expectEq("dma0 special timing ignores sound request", top.io_active, 0);
  triggerVideoDmaStart(top);
  expectEq("dma0 special timing ignores video request", top.io_active, 0);
  triggerVblank(top);
  expectEq("dma0 special timing ignores vblank", top.io_active, 0);
  triggerHblank(top);
  expectEq("dma0 special timing ignores hblank", top.io_active, 0);
  writeReg(top, 0x040000ba, 0x00000000);
  expectEq("dma0 special timing clears enable", readReg(top, 0x040000ba, 1), 0x0000);

  initialize(top);
  writeReg(top, 0x040000bc, 0x02006000);
  writeReg(top, 0x040000c0, 0x03006000);
  writeReg(top, 0x040000c4, 0x84000001);
  advanceImmediateDmaToActive(top);
  expectEq("dma1 active before pending dma0", top.io_active, 1);
  writeReg(top, 0x040000b0, 0x02007000);
  writeReg(top, 0x040000b4, 0x03007000);
  writeReg(top, 0x040000b8, 0x84000001);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x11112222;
  top.eval();
  expectEq("pending priority first services dma1", top.io_busReq_addr, 0x02006000);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("pending priority writes dma1", top.io_busReq_addr, 0x03006000);
  tick(top);
  top.io_busResp_done = 0;
  advanceDmaWaitToActive(top);
  top.eval();
  expectEq("pending priority then starts dma0", top.io_active, 1);
  expectEq("pending priority dma0 read address", top.io_busReq_addr, 0x02007000);

  initialize(top);
  writeReg(top, 0x040000bc, 0x02011000);
  writeReg(top, 0x040000c0, 0x03011000);
  writeReg(top, 0x040000c4, 0x84000001);
  top.io_cpuBusBusy = 1;
  advanceImmediateDmaToActive(top);
  expectEq("arbiter lock dma1 pending while cpu busy", top.io_active, 1);
  expectEq("arbiter lock dma1 does not own bus while cpu busy", top.io_busActive, 0);
  expectEq("arbiter lock dma1 debug switch", top.io_debug,
           dmaDebug(0, 1, 0x2, 0x0, 0xf));
  writeReg(top, 0x040000b0, 0x02010000);
  writeReg(top, 0x040000b4, 0x03010000);
  writeReg(top, 0x040000b8, 0x84000001);
  advanceImmediateDmaToActive(top);
  expectEq("arbiter lock keeps dma1 selected with later dma0 pending", top.io_debug,
           dmaDebug(0, 1, 0x3, 0x0, 0xf));
  top.io_cpuBusBusy = 0;
  tick(top);
  top.eval();
  expectEq("arbiter lock does not preempt selected dma1", top.io_busReq_addr, 0x02011000);
  expectEq("arbiter lock allows only dma1", top.io_debug,
           dmaDebug(0, 1, 0x3, 0x2, 0xd));
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x11110000;
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("arbiter lock writes selected dma1", top.io_busReq_addr, 0x03011000);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  tick(top);
  top.eval();
  expectEq("arbiter reselects pending dma0 after dma1 write", top.io_busReq_addr, 0x02010000);

  initialize(top);
  writeReg(top, 0x040000b0, 0x02007400);
  writeReg(top, 0x040000b4, 0x03007400);
  writeReg(top, 0x040000b8, 0x94000001);
  writeReg(top, 0x040000bc, 0x02006400);
  writeReg(top, 0x040000c0, 0x03006400);
  writeReg(top, 0x040000c4, 0x84000002);
  advanceImmediateDmaToActive(top);
  top.io_displayVblank = 1;
  tick(top);
  top.io_displayVblank = 0;
  top.io_cpuNewCycles = 3;
  top.io_cpuNewCyclesValid = 1;
  tick(top);
  top.io_cpuNewCycles = 0;
  top.io_cpuNewCyclesValid = 0;
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x22220000;
  top.eval();
  expectEq("interleaved priority dma1 first read", top.io_busReq_addr, 0x02006400);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("interleaved priority dma1 first write", top.io_busReq_addr, 0x03006400);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("interleaved priority pauses dma1 after first beat", top.io_active, 1);
  expectEq("interleaved priority pauses bus request", top.io_busReq_enable, 0);
  top.io_cpuBusBusy = 1;
  tick(top);
  top.eval();
  expectEq("interleaved priority waits while cpu bus busy", top.io_active, 1);
  expectEq("interleaved priority releases bus while cpu busy", top.io_busActive, 0);
  expectEq("interleaved priority holds request while cpu busy", top.io_busReq_enable, 0);
  top.io_cpuBusBusy = 0;
  tick(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x11110000;
  top.eval();
  expectEq("interleaved priority services ready dma0 after cpu release", top.io_busReq_addr, 0x02007400);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("interleaved priority writes dma0", top.io_busReq_addr, 0x03007400);
  tick(top);
  top.io_busResp_done = 0;
  tick(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x22220001;
  top.eval();
  expectEq("interleaved priority resumes dma1 second read", top.io_busReq_addr, 0x02006404);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("interleaved priority resumes dma1 second write", top.io_busReq_addr, 0x03006404);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("interleaved priority completes both channels", top.io_active, 0);
  top.io_cpuBusBusy = 0;

  initialize(top);
  writeReg(top, 0x040000b0, 0x02001000);
  writeReg(top, 0x040000b4, 0x03001000);
  writeReg(top, 0x040000b8, 0x94000001);
  expectEq("vblank dma waits for blank trigger", top.io_active, 0);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x55667788;
  top.eval();
  expectEq("vblank dma starts on trigger", top.io_active, 1);
  expectEq("vblank dma read address", top.io_busReq_addr, 0x02001000);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("vblank dma write address", top.io_busReq_addr, 0x03001000);
  expectEq("vblank dma write data", top.io_busReq_writeData, 0x55667788);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("vblank dma clears enable without repeat", readReg(top, 0x040000ba, 1), 0x1400);

  writeReg(top, 0x040000b0, 0x0200a000);
  writeReg(top, 0x040000b4, 0x0300a000);
  writeReg(top, 0x040000b8, 0x94000001);
  writeReg(top, 0x040000b0, 0x0200b000);
  writeReg(top, 0x040000b4, 0x0300b000);
  writeReg(top, 0x040000b8, 0x94000002);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xaabbccdd;
  top.eval();
  expectEq("vblank dma latches source on enable", top.io_busReq_addr, 0x0200a000);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("vblank dma latches destination on enable", top.io_busReq_addr, 0x0300a000);
  expectEq("vblank dma latched count completes after one beat", top.io_irqFlags, 0x0000);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("vblank dma latched count leaves inactive", top.io_active, 0);

  writeReg(top, 0x040000b0, 0x02003000);
  writeReg(top, 0x040000b4, 0x03003000);
  writeReg(top, 0x040000b8, 0x96600001);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xd0000000;
  top.eval();
  expectEq("vblank repeat first read source", top.io_busReq_addr, 0x02003000);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("vblank repeat first write reload destination", top.io_busReq_addr, 0x03003000);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("vblank repeat keeps enable", readReg(top, 0x040000ba, 1), 0x9660);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xd0000001;
  top.eval();
  expectEq("vblank repeat second read source continues", top.io_busReq_addr, 0x02003004);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("vblank repeat second write destination reloads", top.io_busReq_addr, 0x03003000);
  expectEq("vblank repeat second write data", top.io_busReq_writeData, 0xd0000001);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();

  initialize(top);
  writeReg(top, 0x040000b0, 0x02003800);
  writeReg(top, 0x040000b4, 0x03003800);
  writeReg(top, 0x040000b8, 0x96000001);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xd5000000;
  top.eval();
  expectEq("vblank repeat register-preserve first read", top.io_busReq_addr, 0x02003800);
  tick(top);
  top.io_busResp_done = 0;
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("vblank repeat register-preserve first write", top.io_busReq_addr, 0x03003800);
  writeReg(top, 0x040000b0, 0x02003900);
  writeReg(top, 0x040000b4, 0x03003900);
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  writeReg(top, 0x040000ba, 0x00000000);
  writeReg(top, 0x040000b8, 0x96000001);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xd5000001;
  top.eval();
  expectEq("vblank repeat re-enable uses cpu-written source", top.io_busReq_addr, 0x02003900);
  tick(top);
  top.io_busResp_done = 0;
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("vblank repeat re-enable uses cpu-written destination", top.io_busReq_addr, 0x03003900);
  top.io_busResp_done = 1;
  tick(top);
  top.io_busResp_done = 0;
  top.eval();

  initialize(top);
  writeReg(top, 0x040000b0, 0x02003400);
  writeReg(top, 0x040000b4, 0x03003400);
  writeReg(top, 0x040000b8, 0x96000001);
  top.io_displayVblank = 1;
  tick(top);
  advanceDmaWaitToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xe0000000;
  top.eval();
  expectEq("vblank held-high repeat first read", top.io_busReq_addr, 0x02003400);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("vblank held-high repeat first write", top.io_busReq_addr, 0x03003400);
  tick(top);
  top.io_busResp_done = 0;
  tick(top);
  top.eval();
  expectEq("vblank held-high does not retrigger repeat", top.io_active, 0);
  top.io_displayVblank = 0;
  tick(top);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xe0000001;
  top.eval();
  expectEq("vblank next rising edge retriggers repeat", top.io_busReq_addr, 0x02003404);
  tick(top);
  top.io_busResp_done = 0;
  top.io_displayVblank = 0;
  top.eval();

  initialize(top);
  writeReg(top, 0x040000b0, 0x02003c00);
  writeReg(top, 0x040000b4, 0x03003c00);
  writeReg(top, 0x040000b8, 0x96000001);
  triggerVblank(top);
  top.io_displayVblank = 1;
  tick(top);
  top.io_displayVblank = 0;
  top.eval();
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xe1000000;
  top.eval();
  expectEq("vblank active trigger first read", top.io_busReq_addr, 0x02003c00);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("vblank active trigger first write", top.io_busReq_addr, 0x03003c00);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("vblank active trigger leaves repeat waiting", top.io_active, 0);
  expectEq("vblank active trigger does not queue soon immediately", top.io_soon, 0);
  tick(top);
  top.eval();
  expectEq("vblank active trigger ignored after idle tick", top.io_soon, 0);
  expectEq("vblank active trigger does not restart without new edge", top.io_active, 0);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xe1000001;
  top.eval();
  expectEq("vblank new edge retriggers after active trigger ignored", top.io_busReq_addr, 0x02003c04);
  tick(top);
  top.io_busResp_done = 0;
  top.io_busResp_readData = 0;
  top.eval();

  initialize(top);
  writeReg(top, 0x040000d4, 0x02002000);
  writeReg(top, 0x040000d8, 0x03002000);
  writeReg(top, 0x040000dc, 0xa4000001);
  expectEq("hblank dma waits for blank trigger", top.io_active, 0);
  triggerHblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x99aabbcc;
  top.eval();
  expectEq("hblank dma starts on trigger", top.io_active, 1);
  expectEq("hblank dma read address", top.io_busReq_addr, 0x02002000);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("hblank dma write address", top.io_busReq_addr, 0x03002000);
  expectEq("hblank dma write data", top.io_busReq_writeData, 0x99aabbcc);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("hblank dma clears enable without repeat", readReg(top, 0x040000de, 1), 0x2400);

  initialize(top);
  writeReg(top, 0x040000b0, 0x0200c000);
  writeReg(top, 0x040000b4, 0x0300c000);
  writeReg(top, 0x040000b8, 0x94000001);
  top.io_cpuBusBusy = 1;
  triggerVblank(top);
  expectEq("vblank dma asserts dma_on while cpu bus busy", top.io_active, 1);
  expectEq("vblank dma does not own bus while cpu busy", top.io_busActive, 0);
  expectEq("vblank dma bus request held while cpu busy", top.io_busReq_enable, 0);
  expectEq("vblank dma debug locks channel0 while cpu busy", top.io_debug,
           dmaDebug(0, 0, 0x1, 0x0, 0xf));
  top.io_cpuBusBusy = 0;
  tick(top);
  top.eval();
  expectEq("vblank dma starts after cpu bus releases", top.io_active, 1);
  expectEq("vblank dma pending read address", top.io_busReq_addr, 0x0200c000);
  expectEq("vblank dma debug allows channel0 after cpu release", top.io_debug,
           dmaDebug(0, 0, 0x1, 0x1, 0xe));
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xc0decafe;
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("vblank dma pending write address", top.io_busReq_addr, 0x0300c000);
  expectEq("vblank dma pending write data", top.io_busReq_writeData, 0xc0decafe);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("vblank dma pending completes", top.io_active, 0);

  top.io_cpuReq_enable = 0;
  top.io_busResp_done = 0;
  writeReg(top, 0x040000bc, 0x02000100);
  writeReg(top, 0x040000c0, 0x0c0000a0);
  writeReg(top, 0x040000c4, 0xb4000000);
  expectEq("sound dma waits for request", top.io_active, 0);
  top.io_cpuReq_enable = 0;
  top.io_busResp_done = 0;
  top.io_soundDmaReq = 1;
  tick(top);
  top.io_soundDmaReq = 0;
  advanceDmaWaitToInit(top);
  expectEq("sound dma init cycle pulse", top.io_dmaInitCycles, 1);
  tick(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xa0000000;
  top.eval();
  expectEq("sound dma first read cycle flag", top.io_dmaFirstCycles, 1);
  top.io_busResp_done = 0;
  top.io_busResp_readData = 0;
  serviceFourWordDma(top, 0x02000100, 0x040000a0, 0xa0000000);
  expectEq("sound dma clears enable without repeat", readReg(top, 0x040000c6, 1), 0x3400);

  writeReg(top, 0x040000c8, 0x02000200);
  writeReg(top, 0x040000cc, 0x0c0000a4);
  writeReg(top, 0x040000d0, 0xb6000000);
  top.io_cpuReq_enable = 0;
  top.io_busResp_done = 0;
  top.io_soundDmaReq = 2;
  tick(top);
  top.io_soundDmaReq = 0;
  advanceDmaWaitToInit(top);
  expectEq("sound dma2 init cycle pulse", top.io_dmaInitCycles, 1);
  tick(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xb0000000;
  top.eval();
  expectEq("sound dma2 first read cycle flag", top.io_dmaFirstCycles, 1);
  top.io_busResp_done = 0;
  top.io_busResp_readData = 0;
  serviceFourWordDma(top, 0x02000200, 0x040000a4, 0xb0000000);
  expectEq("sound dma repeat keeps enable", readReg(top, 0x040000d2, 1), 0xb600);
  triggerSoundDma(top, 2);
  serviceFourWordDma(top, 0x02000210, 0x040000a4, 0xb1000000);

  initialize(top);
  writeReg(top, 0x040000bc, 0x02000400);
  writeReg(top, 0x040000c0, 0x0c0000a0);
  writeReg(top, 0x040000c4, 0xb6000000);
  triggerSoundDma(top, 1);
  top.io_soundDmaReq = 1;
  tick(top);
  top.io_soundDmaReq = 0;
  top.eval();
  serviceFourWordDma(top, 0x02000400, 0x040000a0, 0xb2000000);
  expectEq("sound active request leaves repeat waiting", top.io_active, 0);
  expectEq("sound active request does not queue soon immediately", top.io_soon, 0);
  tick(top);
  top.eval();
  expectEq("sound active request ignored after idle tick", top.io_soon, 0);
  expectEq("sound active request does not restart without new request", top.io_active, 0);
  triggerSoundDma(top, 1);
  serviceFourWordDma(top, 0x02000410, 0x040000a0, 0xb3000000);

  initialize(top);
  writeReg(top, 0x040000bc, 0x02001000);
  writeReg(top, 0x040000c0, 0x0c0000a0);
  writeReg(top, 0x040000c4, 0xb6000000);
  writeReg(top, 0x040000c8, 0x02002000);
  writeReg(top, 0x040000cc, 0x0c0000a4);
  writeReg(top, 0x040000d0, 0xb6000000);
  top.io_cpuReq_enable = 0;
  top.io_busResp_done = 0;
  top.io_soundDmaReq = 3;
  tick(top);
  top.io_soundDmaReq = 0;
  advanceDmaWaitToInit(top);
  expectEq("simultaneous sound lower pending suppresses dma1 init", top.io_dmaInitCycles, 0);
  tick(top);
  serviceFourWordDma(top, 0x02001000, 0x040000a0, 0xc1000000);
  top.eval();
  expectEq("simultaneous sound pending dma2 init", top.io_dmaInitCycles, 1);
  tick(top);
  top.eval();
  expectEq("simultaneous sound request starts pending dma2", top.io_active, 1);
  expectEq("simultaneous sound pending dma2 read address", top.io_busReq_addr, 0x02002000);
  serviceFourWordDma(top, 0x02002000, 0x040000a4, 0xc2000000);

  initialize(top);
  writeReg(top, 0x040000bc, 0x02003000);
  writeReg(top, 0x040000c0, 0x0c0000a0);
  writeReg(top, 0x040000c4, 0xb6000000);
  top.io_cpuBusBusy = 1;
  triggerSoundDma(top, 1);
  expectEq("sound dma request asserts dma_on while cpu busy", top.io_active, 1);
  expectEq("sound dma does not own bus while cpu busy", top.io_busActive, 0);
  expectEq("sound dma request held while cpu busy", top.io_busReq_enable, 0);
  top.io_cpuBusBusy = 0;
  tick(top);
  top.eval();
  expectEq("sound dma starts after cpu bus releases", top.io_active, 1);
  expectEq("sound dma pending after busy read address", top.io_busReq_addr, 0x02003000);
  serviceFourWordDma(top, 0x02003000, 0x040000a0, 0xc3000000);

  writeReg(top, 0x040000d4, 0x08000000);
  writeReg(top, 0x040000d8, 0x03000020);
  writeReg(top, 0x040000dc, 0x85000002);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  for (uint32_t i = 0; i < 2; ++i) {
    top.io_busResp_readData = 0xc0000000 | i;
    top.eval();
    expectEq("rom fixed-source dma read increments", top.io_busReq_addr, 0x08000000 + i * 4);
    expectEq("rom fixed-source dma read phase", top.io_busReq_readNotWrite, 1);
    tick(top);
    top.io_busResp_readData = 0;
    top.eval();
    expectEq("rom fixed-source dma write address", top.io_busReq_addr, 0x03000020 + i * 4);
    expectEq("rom fixed-source dma write data", top.io_busReq_writeData, 0xc0000000 | i);
    tick(top);
    if (i + 1 < 2) {
      advanceInterTransferWait(top, "rom fixed-source dma inter-transfer wait");
    }
  }
  top.io_busResp_done = 0;
  top.eval();
  expectEq("rom fixed-source dma completes", top.io_active, 0);

  initialize(top);
  writeReg(top, 0x040000d4, 0x02008000);
  writeReg(top, 0x040000d8, 0x03008000);
  writeReg(top, 0x040000dc, 0xb4000001);
  expectEq("video dma3 waits for video start", top.io_active, 0);
  triggerSoundDma(top, 1);
  expectEq("video dma3 ignores sound request", top.io_active, 0);
  triggerVideoDmaStart(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x12345678;
  top.eval();
  expectEq("video dma3 starts on video trigger", top.io_active, 1);
  expectEq("video dma3 read address", top.io_busReq_addr, 0x02008000);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("video dma3 write address", top.io_busReq_addr, 0x03008000);
  expectEq("video dma3 write data", top.io_busReq_writeData, 0x12345678);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("video dma3 clears enable without repeat", readReg(top, 0x040000de, 1), 0x3400);

  writeReg(top, 0x040000d4, 0x02008800);
  writeReg(top, 0x040000d8, 0x03008800);
  writeReg(top, 0x040000dc, 0xb4600002);
  triggerVideoDmaStart(top);
  top.io_busResp_done = 1;
  for (uint32_t i = 0; i < 2; ++i) {
    top.io_busResp_readData = 0x76540000 | i;
    top.eval();
    expectEq("video dma3 reload read address", top.io_busReq_addr, 0x02008800 + i * 4);
    tick(top);
    top.io_busResp_readData = 0;
    top.eval();
    expectEq("video dma3 reload keeps destination fixed", top.io_busReq_addr, 0x03008800);
    expectEq("video dma3 reload write data", top.io_busReq_writeData, 0x76540000 | i);
    tick(top);
    if (i + 1 < 2) {
      advanceInterTransferWait(top, "video dma3 reload inter-transfer wait");
    }
  }
  top.io_busResp_done = 0;
  top.eval();

  writeReg(top, 0x040000d4, 0x02008a00);
  writeReg(top, 0x040000d8, 0x03008a00);
  writeReg(top, 0x040000dc, 0xb6000001);
  triggerVideoDmaStart(top);
  top.io_videoDmaStart = 1;
  tick(top);
  top.io_videoDmaStart = 0;
  top.eval();
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x76550000;
  top.eval();
  expectEq("video active trigger first read", top.io_busReq_addr, 0x02008a00);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("video active trigger first write", top.io_busReq_addr, 0x03008a00);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("video active trigger leaves repeat waiting", top.io_active, 0);
  expectEq("video active trigger does not queue soon immediately", top.io_soon, 0);
  tick(top);
  top.eval();
  expectEq("video active trigger ignored after idle tick", top.io_soon, 0);
  expectEq("video active trigger does not restart without new edge", top.io_active, 0);
  triggerVideoDmaStart(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0x76550001;
  top.eval();
  expectEq("video new edge retriggers after active trigger ignored", top.io_busReq_addr, 0x02008a04);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("video new edge retrigger write", top.io_busReq_addr, 0x03008a04);
  tick(top);
  top.io_busResp_done = 0;
  top.io_busResp_readData = 0;
  top.eval();

  writeReg(top, 0x040000d4, 0x02008c00);
  writeReg(top, 0x040000d8, 0x03008c00);
  writeReg(top, 0x040000dc, 0xb4000001);
  top.io_cpuBusBusy = 1;
  top.io_videoDmaStart = 1;
  tick(top);
  top.io_videoDmaStart = 0;
  advanceDmaWaitToInit(top);
  expectEq("video dma3 pending start asserts dma_on while cpu busy", top.io_active, 1);
  expectEq("video dma3 does not own bus while cpu busy", top.io_busActive, 0);
  writeReg(top, 0x040000de, 0x00000000);
  top.io_cpuBusBusy = 0;
  writeReg(top, 0x040000dc, 0xb4000001);
  advanceDmaWaitToActive(top);
  expectEq("video dma3 disable clears pending video start", top.io_active, 0);
  expectEq("video dma3 disable clears pending bus request", top.io_busReq_enable, 0);

  writeReg(top, 0x040000d4, 0x02009000);
  writeReg(top, 0x040000d8, 0x03009000);
  writeReg(top, 0x040000dc, 0xb6000001);
  triggerVideoDmaStop(top);
  expectEq("video dma3 stop clears waiting enable", readReg(top, 0x040000de, 1), 0x3600);
  triggerVideoDmaStart(top);
  expectEq("video dma3 does not restart after stop", top.io_active, 0);

  initialize(top);
  writeReg(top, 0x040000b0, 0x0200e000);
  writeReg(top, 0x040000b4, 0x0300e000);
  writeReg(top, 0x040000b8, 0x92000001);
  writeReg(top, 0x040000ba, 0x90000000);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xd1000000;
  top.eval();
  expectEq("latched repeat rewrite first read", top.io_busReq_addr, 0x0200e000);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("latched repeat rewrite first write", top.io_busReq_addr, 0x0300e000);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("latched repeat rewrite keeps enabled", readReg(top, 0x040000ba, 1), 0x9000);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xd1000001;
  top.eval();
  expectEq("latched repeat rewrite second read continues", top.io_busReq_addr, 0x0200e002);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("latched repeat rewrite second write continues", top.io_busReq_addr, 0x0300e002);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();

  initialize(top);
  writeReg(top, 0x040000b0, 0x0200e100);
  writeReg(top, 0x040000b4, 0x0300e100);
  writeReg(top, 0x040000b8, 0x90000001);
  writeReg(top, 0x040000ba, 0xa0000000);
  triggerHblank(top);
  expectEq("latched vblank ignores later hblank control", top.io_active, 0);
  triggerVblank(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xd2000000;
  top.eval();
  expectEq("latched vblank starts on original trigger", top.io_busReq_addr, 0x0200e100);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("latched vblank original write", top.io_busReq_addr, 0x0300e100);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();

  initialize(top);
  writeReg(top, 0x040000bc, 0x0200e200);
  writeReg(top, 0x040000c0, 0x0c0000a0);
  writeReg(top, 0x040000c4, 0xb6000000);
  writeReg(top, 0x040000c6, 0x96000000);
  triggerSoundDma(top, 1);
  expectEq("latched sound timing starts after control rewrite", top.io_active, 1);
  serviceFourWordDma(top, 0x0200e200, 0x040000a0, 0xd3000000);

  initialize(top);
  writeReg(top, 0x040000d4, 0x0200e280);
  writeReg(top, 0x040000d8, 0x0300e280);
  writeReg(top, 0x040000dc, 0xb4000001);
  writeReg(top, 0x040000de, 0xa4000000);
  triggerVideoDmaStart(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xd4000000;
  top.eval();
  expectEq("latched video timing starts after control rewrite", top.io_busReq_addr, 0x0200e280);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("latched video timing write after control rewrite", top.io_busReq_addr, 0x0300e280);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();

  initialize(top);
  writeReg(top, 0x040000d4, 0x0200e300);
  writeReg(top, 0x040000d8, 0x0300e300);
  writeReg(top, 0x040000dc, 0xb6000001);
  writeReg(top, 0x040000de, 0xa6000000);
  triggerVideoDmaStop(top);
  expectEq("latched video stop clears after control rewrite", readReg(top, 0x040000de, 1), 0x2600);
  triggerVideoDmaStart(top);
  expectEq("latched video stop prevents restart after rewrite", top.io_active, 0);

  initialize(top);
  writeReg(top, 0x040000b0, 0x02006000);
  writeReg(top, 0x040000b4, 0x03006000);
  resetWhileWritingReg(top, 0x040000b8, 0x84000001);
  expectEq("proc reset suppresses same-cycle dma enable", top.io_soon, 0);
  expectEq("proc reset keeps dma inactive", top.io_active, 0);
  expectEq("proc reset clears dma0 control", readReg(top, 0x040000ba, 1), 0x0000);
  expectEq("proc reset clears dma0 count", readReg(top, 0x040000b8, 1), 0x0000);
  writeReg(top, 0x040000b8, 0x84000001);
  advanceImmediateDmaToActive(top);
  top.io_busResp_done = 1;
  top.io_busResp_readData = 0xa5a55a5a;
  top.eval();
  expectEq("proc reset clears dma0 source storage", top.io_busReq_addr, 0x00000000);
  tick(top);
  top.io_busResp_readData = 0;
  top.eval();
  expectEq("proc reset clears dma0 destination storage", top.io_busReq_addr, 0x00000000);
  tick(top);
  top.io_busResp_done = 0;
  top.eval();
  expectEq("proc reset transfer completes", top.io_active, 0);

  initialize(top);
  expectWriteResponse(top, "source register write-only write", 0x040000b0, 0x02000000, 0xf, 0, 0);
  expectWriteResponse(top, "destination register write-only write", 0x040000b4, 0x03000000, 0xf, 0, 0);
  expectWriteResponse(top, "count/control write completes through count register", 0x040000b8, 0x00000001, 0x3, 1, 0);
  expectWriteResponse(top, "control write completes through count register", 0x040000ba, 0x00008000, 0xc, 1, 0);

  if (failures != 0) {
    std::cerr << failures << " DMA controller checks failed\n";
    return 1;
  }

  std::cout << "DMA controller checks passed\n";
  return 0;
}
