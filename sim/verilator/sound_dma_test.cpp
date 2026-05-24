#include "VSoundDmaCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSoundDmaCheck &top) {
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

void initialize(VSoundDmaCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_fifoWriteData = 0;
  top.io_fifoWriteEnable = 0;
  top.io_fifoByteEnable = 0xf;
  top.io_coreReset = 0;
  top.io_settingsNew = 0;
  top.io_masterEnable = 0;
  top.io_enableRight = 0;
  top.io_enableLeft = 0;
  top.io_timerSelect = 0;
  top.io_resetFifo = 0;
  top.io_volumeHigh = 0;
  top.io_timer0Tick = 0;
  top.io_timer1Tick = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void writeFifo(VSoundDmaCheck &top, uint32_t value) {
  top.io_fifoWriteData = value;
  top.io_fifoByteEnable = 0xf;
  top.io_fifoWriteEnable = 1;
  tick(top);
  top.io_fifoWriteEnable = 0;
  top.eval();
}

void writeFifoMasked(VSoundDmaCheck &top, uint32_t value, uint8_t byteEnable) {
  top.io_fifoWriteData = value;
  top.io_fifoByteEnable = byteEnable;
  top.io_fifoWriteEnable = 1;
  tick(top);
  top.io_fifoWriteEnable = 0;
  top.eval();
}

void requestSample(VSoundDmaCheck &top) {
  top.io_timer0Tick = 1;
  tick(top);
  top.io_timer0Tick = 0;
  top.eval();
}

void serviceSample(VSoundDmaCheck &top) {
  tick(top);
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSoundDmaCheck top{&context};
  initialize(top);

  expectEq("fifo reset count", top.io_fifoCount, 0);
  expectEq("sound off reset", top.io_soundOn, 0);

  for (uint32_t i = 0; i < 7; ++i) {
    writeFifo(top, 0x11110000 + i);
  }
  expectEq("fifo accepts seven dwords", top.io_fifoCount, 7);
  writeFifo(top, 0xdeadbeef);
  expectEq("fifo ignores eighth dword", top.io_fifoCount, 7);

  top.io_resetFifo = 1;
  tick(top);
  top.io_resetFifo = 0;
  top.eval();
  expectEq("reset fifo ignored without settings pulse", top.io_fifoCount, 7);

  top.io_settingsNew = 1;
  top.io_resetFifo = 1;
  tick(top);
  top.io_settingsNew = 0;
  top.io_resetFifo = 0;
  top.eval();
  expectEq("settings reset fifo", top.io_fifoCount, 0);

  initialize(top);
  top.io_enableLeft = 1;
  writeFifo(top, 0x01020304);
  requestSample(top);
  expectEq("sample request pending before reset", top.io_newSample, 1);
  top.io_settingsNew = 1;
  top.io_resetFifo = 1;
  tick(top);
  top.io_settingsNew = 0;
  top.io_resetFifo = 0;
  top.eval();
  expectEq("settings reset services pending sample", top.io_newSample, 0);
  expectEq("settings reset clears pending fifo count", top.io_fifoCount, 0);
  expectEq("pending sample requests dma during settings reset", top.io_dmaReq, 1);
  serviceSample(top);
  expectEq("settings reset dma pulse clears", top.io_dmaReq, 0);

  initialize(top);
  top.io_enableLeft = 1;
  writeFifo(top, 0x01020304);
  requestSample(top);
  expectEq("sample request pending before fifo write", top.io_newSample, 1);
  writeFifo(top, 0x05060708);
  expectEq("fifo write holds pending sample request", top.io_newSample, 1);
  expectEq("fifo write while sample pending increments count", top.io_fifoCount, 2);
  expectEq("fifo write while sample pending does not request dma", top.io_dmaReq, 0);
  serviceSample(top);
  expectEq("pending sample serviced after fifo write", top.io_newSample, 0);

  initialize(top);
  top.io_enableLeft = 1;
  top.io_fifoWriteData = 0x01020304;
  top.io_fifoByteEnable = 0xf;
  top.io_fifoWriteEnable = 1;
  top.io_timer0Tick = 1;
  tick(top);
  top.io_fifoWriteEnable = 0;
  top.io_timer0Tick = 0;
  top.eval();
  expectEq("same-cycle timer write requests sample", top.io_newSample, 1);
  expectEq("same-cycle timer write enqueues fifo", top.io_fifoCount, 1);
  serviceSample(top);
  expectEq("same-cycle timer write sample service clears request", top.io_newSample, 0);

  initialize(top);
  top.io_enableLeft = 1;
  writeFifo(top, 0x01020304);
  requestSample(top);
  expectEq("pending sample before side disable", top.io_newSample, 1);
  top.io_enableLeft = 0;
  top.eval();
  expectEq("side disable mutes sound while sample pending", top.io_soundOn, 0);
  serviceSample(top);
  expectEq("pending sample survives side disable", top.io_newSample, 0);
  expectEq("pending sample after side disable requests dma", top.io_dmaReq, 1);

  initialize(top);
  top.io_enableLeft = 1;
  writeFifo(top, 0x01020304);
  requestSample(top);
  expectEq("core reset test sample pending", top.io_newSample, 1);
  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  top.eval();
  expectEq("core reset clears sound dma sample request", top.io_newSample, 0);
  expectEq("core reset clears sound dma fifo count", top.io_fifoCount, 0);
  expectEq("core reset clears sound dma output", top.io_soundOutLeft, 0);
  expectEq("core reset clears sound dma request pulse", top.io_dmaReq, 0);

  top.io_enableLeft = 1;
  top.io_enableRight = 1;
  writeFifo(top, 0x04fe0201);
  expectEq("side enable sound on", top.io_soundOn, 1);
  requestSample(top);
  serviceSample(top);
  expectEq("master disabled still requests dma", top.io_dmaReq, 1);

  initialize(top);
  top.io_masterEnable = 1;
  writeFifo(top, 0x01020304);
  requestSample(top);
  expectEq("timer tick ignored when both sides disabled", top.io_newSample, 0);
  serviceSample(top);
  expectEq("no dma request when both sides disabled", top.io_dmaReq, 0);

  initialize(top);
  top.io_enableLeft = 1;
  for (uint32_t i = 0; i < 4; ++i) {
    writeFifo(top, 0x01010101 + i);
  }
  expectEq("fifo count at dma threshold edge", top.io_fifoCount, 4);
  requestSample(top);
  serviceSample(top);
  expectEq("fifo count four does not request dma", top.io_dmaReq, 0);

  initialize(top);
  top.io_enableLeft = 1;
  for (int i = 0; i < 4; ++i) {
    requestSample(top);
    serviceSample(top);
  }
  expectEq("empty fifo byte-boundary sample requests dma", top.io_dmaReq, 1);
  expectEq("empty fifo byte-boundary keeps fifo count zero", top.io_fifoCount, 0);
  serviceSample(top);
  expectEq("empty fifo dma pulse clears", top.io_dmaReq, 0);

  initialize(top);
  top.io_enableLeft = 1;
  top.io_enableRight = 1;
  writeFifo(top, 0x04fe0201);
  top.io_masterEnable = 1;
  top.eval();
  expectEq("sound on when either side enabled", top.io_soundOn, 1);
  expectEq("fifo count before sample", top.io_fifoCount, 1);

  requestSample(top);
  expectEq("new sample request visible", top.io_newSample, 1);
  serviceSample(top);
  expectEq("dma requested at low fifo count", top.io_dmaReq, 1);
  requestSample(top);
  serviceSample(top);
  requestSample(top);
  serviceSample(top);
  requestSample(top);
  serviceSample(top);
  expectEq("fifo word consumed after four samples", top.io_fifoCount, 0);
  expectEq("registered output still holds previous byte after consume", top.io_soundOutLeft, 0x0000);
  expectEq("registered right output still holds previous byte after consume", top.io_soundOutRight, 0x0000);

  for (int i = 0; i < 4; ++i) {
    tick(top);
  }
  expectEq("registered sample byte0 left", top.io_soundOutLeft, 0x0002);
  top.io_enableRight = 0;
  top.eval();
  expectEq("right gate", top.io_soundOutRight, 0);

  top.io_volumeHigh = 1;
  requestSample(top);
  serviceSample(top);
  expectEq("registered sample byte0 high volume", top.io_soundOutLeft, 0x0004);
  requestSample(top);
  serviceSample(top);
  expectEq("registered sample byte1 high volume", top.io_soundOutLeft, 0x0008);
  requestSample(top);
  serviceSample(top);
  expectEq("signed byte2 high volume", top.io_soundOutLeft, 0xfff8);

  initialize(top);
  top.io_enableLeft = 1;
  writeFifo(top, 0x04fe0201);
  for (int i = 0; i < 4; ++i) {
    requestSample(top);
    serviceSample(top);
  }
  top.io_timer0Tick = 1;
  tick(top);
  top.io_timer0Tick = 0;
  top.eval();
  expectEq("timer request latches during fifo read-valid stage", top.io_newSample, 1);
  serviceSample(top);
  expectEq("read-valid latched request services after fifo data capture", top.io_newSample, 0);

  initialize(top);
  top.io_masterEnable = 1;
  top.io_enableRight = 1;
  writeFifo(top, 0x00000003);
  requestSample(top);
  serviceSample(top);
  requestSample(top);
  serviceSample(top);
  requestSample(top);
  serviceSample(top);
  requestSample(top);
  serviceSample(top);
  for (int i = 0; i < 4; ++i) {
    tick(top);
  }
  expectEq("right-only route outputs sample", top.io_soundOutRight, 0x0006);
  expectEq("right-only route keeps left muted", top.io_soundOutLeft, 0);

  initialize(top);
  top.io_masterEnable = 1;
  top.io_enableLeft = 1;
  top.io_timerSelect = 0;
  writeFifo(top, 0x00000008);
  top.io_timer1Tick = 1;
  tick(top);
  top.io_timer1Tick = 0;
  top.eval();
  expectEq("timer1 ignored when timer0 selected", top.io_newSample, 0);
  top.io_timer0Tick = 1;
  tick(top);
  top.io_timer0Tick = 0;
  top.eval();
  expectEq("timer0 selected requests sample", top.io_newSample, 1);

  initialize(top);
  top.io_masterEnable = 1;
  top.io_enableLeft = 1;
  writeFifo(top, 0x11223344);
  writeFifoMasked(top, 0x0000bbaa, 0x3);
  expectEq("masked fifo writes enqueue two dwords", top.io_fifoCount, 2);
  for (int i = 0; i < 8; ++i) {
    requestSample(top);
    serviceSample(top);
  }
  expectEq("masked fifo registered output trails with first word byte3", top.io_soundOutLeft, 0x0022);
  for (int i = 0; i < 4; ++i) {
    tick(top);
  }
  expectEq("masked fifo byte0 keeps merged low byte", top.io_soundOutLeft, 0xff54);
  requestSample(top);
  serviceSample(top);
  expectEq("masked fifo byte0 remains through first serviced request", top.io_soundOutLeft, 0xff54);
  requestSample(top);
  serviceSample(top);
  expectEq("masked fifo byte1 keeps merged second byte", top.io_soundOutLeft, 0xff76);
  requestSample(top);
  serviceSample(top);
  expectEq("masked fifo byte2 preserves previous latched byte", top.io_soundOutLeft, 0x0044);
  requestSample(top);
  serviceSample(top);
  expectEq("masked fifo byte3 preserves previous latched byte", top.io_soundOutLeft, 0x0022);

  initialize(top);
  top.io_masterEnable = 1;
  top.io_enableLeft = 1;
  top.io_timerSelect = 1;
  writeFifo(top, 0x00000008);
  top.io_timer0Tick = 1;
  tick(top);
  top.io_timer0Tick = 0;
  top.eval();
  expectEq("timer0 ignored when timer1 selected", top.io_newSample, 0);
  top.io_timer1Tick = 1;
  tick(top);
  top.io_timer1Tick = 0;
  top.eval();
  expectEq("timer1 selected requests sample", top.io_newSample, 1);

  if (failures != 0) {
    std::cerr << failures << " sound DMA checks failed\n";
    return 1;
  }

  std::cout << "Sound DMA checks passed\n";
  return 0;
}
