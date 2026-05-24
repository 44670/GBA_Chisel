#include "VSoundRegsCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSoundRegsCheck &top) {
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

void initialize(VSoundRegsCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_req_addr = 0;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 0;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 0;
  top.io_ch1SoundOn = 0;
  top.io_ch2SoundOn = 0;
  top.io_ch3SoundOn = 0;
  top.io_ch4SoundOn = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

uint32_t read(VSoundRegsCheck &top, uint32_t addr, uint8_t access) {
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

void write(VSoundRegsCheck &top, uint32_t addr, uint32_t data, uint8_t access, uint8_t byteEnable) {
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

void expectInvalidRead(VSoundRegsCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = 1;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid sound read not done", top.io_resp_done, 0);
  expectEq("invalid sound read unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectInvalidWrite(VSoundRegsCheck &top, uint32_t addr) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0xffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("invalid sound write not done", top.io_resp_done, 0);
  expectEq("invalid sound write unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

void expectUnreadAccess(VSoundRegsCheck &top, const std::string &name,
                        uint32_t addr, bool readNotWrite) {
  top.io_req_addr = addr;
  top.io_req_writeData = 0;
  top.io_req_readNotWrite = readNotWrite;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq(name + " not done", top.io_resp_done, 0);
  expectEq(name + " unread", top.io_resp_unread, 1);
  top.io_req_enable = 0;
  top.eval();
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSoundRegsCheck top{&context};
  initialize(top);

  expectEq("soundbias reset", read(top, 0x04000088, 1), 0x0200);
  write(top, 0x04000088, 0x00000055, 0, 0x1);
  expectEq("soundbias low byte write", read(top, 0x04000088, 1), 0x0255);
  write(top, 0x04000089, 0x000000c1, 0, 0x2);
  expectEq("soundbias high byte write mask", read(top, 0x04000088, 1), 0xc155);
  write(top, 0x04000088, 0xffffffff, 2, 0xf);
  expectEq("soundbias write mask", read(top, 0x04000088, 1), 0xc3ff);

  write(top, 0x04000080, 0xffffffff, 2, 0xf);
  write(top, 0x04000084, 0x00000080, 0, 0x1);
  write(top, 0x04000090, 0x11223344, 2, 0xf);
  top.io_req_addr = 0x040000a0;
  top.io_req_writeData = 0xa5a55a5a;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.io_req_reset = 1;
  top.eval();
  expectEq("bus reset suppresses fifo a write pulse", top.io_fifoAWriteEnable, 0);
  expectEq("bus reset suppresses soundcnt h write pulse", top.io_soundCntHWritten, 0);
  expectEq("bus reset suppresses dma a reset pulse", top.io_dmaAResetFifo, 0);
  expectEq("bus reset suppresses dma b reset pulse", top.io_dmaBResetFifo, 0);
  tick(top);
  top.io_req_reset = 0;
  top.io_req_enable = 0;
  top.eval();
  expectEq("bus reset restores soundbias default", read(top, 0x04000088, 1), 0x0200);
  expectEq("bus reset clears soundcnt", read(top, 0x04000080, 2), 0x00000000);
  expectEq("bus reset clears soundcnt_x master", read(top, 0x04000084, 1), 0x0000);
  expectEq("bus reset clears wave ram", read(top, 0x04000090, 2), 0x00000000);
  expectEq("bus reset clears psg right master volume", top.io_psgVolumeRight, 0);
  expectEq("bus reset clears psg left master volume", top.io_psgVolumeLeft, 0);
  expectEq("bus reset clears master output", top.io_masterEnable, 0);

  write(top, 0x04000060, 0xffffffff, 2, 0xf);
  expectEq("sound1 read mask", read(top, 0x04000060, 2), 0xffc0007f);

  write(top, 0x04000060, 0xcda1005b, 2, 0xf);
  expectEq("sound1 sweep shift output", top.io_ch1SweepShift, 3);
  expectEq("sound1 sweep decrease output", top.io_ch1SweepDecrease, 1);
  expectEq("sound1 sweep time output", top.io_ch1SweepTime, 5);
  expectEq("sound1 length output", top.io_ch1SoundLength, 0x21);
  expectEq("sound1 duty output", top.io_ch1WaveDuty, 2);
  expectEq("sound1 envelope step output", top.io_ch1EnvelopeStepTime, 5);
  expectEq("sound1 envelope increase output", top.io_ch1EnvelopeIncrease, 1);
  expectEq("sound1 initial volume output", top.io_ch1InitialVolume, 12);

  top.io_req_addr = 0x04000062;
  top.io_req_writeData = 0x000000a5;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x4;
  top.eval();
  expectEq("sound1 length byte write pulse", top.io_ch1SoundLengthWritten, 1);
  expectEq("sound1 duty byte write pulse", top.io_ch1WaveDutyWritten, 1);
  expectEq("sound1 length byte does not pulse initial volume", top.io_ch1InitialVolumeWritten, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x04000063;
  top.io_req_writeData = 0x000000f0;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x8;
  top.eval();
  expectEq("sound1 initial volume byte write pulse", top.io_ch1InitialVolumeWritten, 1);
  expectEq("sound1 initial volume byte does not pulse length", top.io_ch1SoundLengthWritten, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  write(top, 0x04000064, 0x0000ffff, 1, 0x3);
  expectEq("sound1 frequency read mask", read(top, 0x04000064, 1), 0x4000);

  top.io_req_addr = 0x04000064;
  top.io_req_writeData = 0x0000c471;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.eval();
  expectEq("sound1 frequency low write pulse", top.io_ch1FrequencyLowWritten, 1);
  expectEq("sound1 frequency high write pulse", top.io_ch1FrequencyHighWritten, 1);
  expectEq("sound1 initial write pulse", top.io_ch1InitialWritten, 1);
  expectEq("sound1 live frequency output", top.io_ch1Frequency, 0x471);
  expectEq("sound1 live length enable", top.io_ch1LengthEnable, 1);
  expectEq("sound1 live initial", top.io_ch1Initial, 1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectEq("sound1 stored frequency output", top.io_ch1Frequency, 0x471);
  expectEq("sound1 stored length enable", top.io_ch1LengthEnable, 1);
  expectEq("sound1 stored initial", top.io_ch1Initial, 1);

  write(top, 0x04000068, 0x0000cda1, 1, 0x3);
  expectEq("sound2 read mask", read(top, 0x04000068, 1), 0xcd80);
  expectEq("sound2 length output", top.io_ch2SoundLength, 0x21);
  expectEq("sound2 duty output", top.io_ch2WaveDuty, 2);
  expectEq("sound2 envelope step output", top.io_ch2EnvelopeStepTime, 5);
  expectEq("sound2 envelope increase output", top.io_ch2EnvelopeIncrease, 1);
  expectEq("sound2 initial volume output", top.io_ch2InitialVolume, 12);

  top.io_req_addr = 0x04000068;
  top.io_req_writeData = 0x000000a5;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.eval();
  expectEq("sound2 length byte write pulse", top.io_ch2SoundLengthWritten, 1);
  expectEq("sound2 duty byte write pulse", top.io_ch2WaveDutyWritten, 1);
  expectEq("sound2 length byte does not pulse initial volume", top.io_ch2InitialVolumeWritten, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x04000069;
  top.io_req_writeData = 0x000000f0;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x2;
  top.eval();
  expectEq("sound2 initial volume byte write pulse", top.io_ch2InitialVolumeWritten, 1);
  expectEq("sound2 initial volume byte does not pulse length", top.io_ch2SoundLengthWritten, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x0400006c;
  top.io_req_writeData = 0x0000c471;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.eval();
  expectEq("sound2 frequency low write pulse", top.io_ch2FrequencyLowWritten, 1);
  expectEq("sound2 frequency high write pulse", top.io_ch2FrequencyHighWritten, 1);
  expectEq("sound2 initial write pulse", top.io_ch2InitialWritten, 1);
  expectEq("sound2 live frequency output", top.io_ch2Frequency, 0x471);
  expectEq("sound2 live length enable", top.io_ch2LengthEnable, 1);
  expectEq("sound2 live initial", top.io_ch2Initial, 1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectEq("sound2 stored frequency output", top.io_ch2Frequency, 0x471);
  expectEq("sound2 stored length enable", top.io_ch2LengthEnable, 1);
  expectEq("sound2 stored initial", top.io_ch2Initial, 1);

  write(top, 0x04000070, 0xe0a000e0, 2, 0xf);
  expectEq("sound3 read mask", read(top, 0x04000070, 2), 0xe00000e0);
  expectEq("sound3 wave ram dimension output", top.io_ch3WaveRamDimension, 1);
  expectEq("sound3 wave ram bank output", top.io_ch3WaveRamBank, 1);
  expectEq("sound3 enable output", top.io_ch3Enable, 1);
  expectEq("sound3 length output", top.io_ch3SoundLength, 0xa0);
  expectEq("sound3 volume output", top.io_ch3SoundVolume, 3);
  expectEq("sound3 force volume output", top.io_ch3ForceVolume, 1);

  top.io_req_addr = 0x04000070;
  top.io_req_writeData = 0x000000e0;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.eval();
  expectEq("sound3 bank byte write pulse", top.io_ch3WaveRamBankWritten, 1);
  expectEq("sound3 enable byte write pulse", top.io_ch3EnableWritten, 1);
  expectEq("sound3 bank byte does not pulse length", top.io_ch3SoundLengthWritten, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x04000072;
  top.io_req_writeData = 0x0000007f;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x4;
  top.eval();
  expectEq("sound3 length byte write pulse", top.io_ch3SoundLengthWritten, 1);
  expectEq("sound3 length byte does not pulse volume", top.io_ch3SoundVolumeWritten, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x04000073;
  top.io_req_writeData = 0x000000e0;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x8;
  top.eval();
  expectEq("sound3 volume byte write pulse", top.io_ch3SoundVolumeWritten, 1);
  expectEq("sound3 volume byte does not pulse length", top.io_ch3SoundLengthWritten, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x04000074;
  top.io_req_writeData = 0x0000c471;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.eval();
  expectEq("sound3 sample rate write pulse", top.io_ch3SampleRateWritten, 1);
  expectEq("sound3 initial write pulse", top.io_ch3InitialWritten, 1);
  expectEq("sound3 live sample rate output", top.io_ch3SampleRate, 0x471);
  expectEq("sound3 live length enable", top.io_ch3LengthEnable, 1);
  expectEq("sound3 live initial", top.io_ch3Initial, 1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectEq("sound3 stored sample rate output", top.io_ch3SampleRate, 0x471);
  expectEq("sound3 stored length enable", top.io_ch3LengthEnable, 1);
  expectEq("sound3 stored initial", top.io_ch3Initial, 1);

  write(top, 0x04000078, 0x0000cda1, 1, 0x3);
  expectEq("sound4 read mask", read(top, 0x04000078, 1), 0xcd00);
  expectEq("sound4 length output", top.io_ch4SoundLength, 0x21);
  expectEq("sound4 envelope step output", top.io_ch4EnvelopeStepTime, 5);
  expectEq("sound4 envelope increase output", top.io_ch4EnvelopeIncrease, 1);
  expectEq("sound4 initial volume output", top.io_ch4InitialVolume, 12);

  top.io_req_addr = 0x04000078;
  top.io_req_writeData = 0x0000003f;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.eval();
  expectEq("sound4 length byte write pulse", top.io_ch4SoundLengthWritten, 1);
  expectEq("sound4 length byte does not pulse initial volume", top.io_ch4InitialVolumeWritten, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x04000079;
  top.io_req_writeData = 0x000000f0;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x2;
  top.eval();
  expectEq("sound4 initial volume byte write pulse", top.io_ch4InitialVolumeWritten, 1);
  expectEq("sound4 initial volume byte does not pulse length", top.io_ch4SoundLengthWritten, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x0400007c;
  top.io_req_writeData = 0x0000c0db;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.eval();
  expectEq("sound4 dividing ratio write pulse", top.io_ch4DividingRatioWritten, 1);
  expectEq("sound4 initial write pulse", top.io_ch4InitialWritten, 1);
  expectEq("sound4 dividing ratio output", top.io_ch4DividingRatio, 3);
  expectEq("sound4 counter step width output", top.io_ch4CounterStepWidth, 1);
  expectEq("sound4 shift clock output", top.io_ch4ShiftClockFrequency, 13);
  expectEq("sound4 length enable output", top.io_ch4LengthEnable, 1);
  expectEq("sound4 initial output", top.io_ch4Initial, 1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectEq("sound4 stored dividing ratio output", top.io_ch4DividingRatio, 3);
  expectEq("sound4 stored counter step width output", top.io_ch4CounterStepWidth, 1);
  expectEq("sound4 stored shift clock output", top.io_ch4ShiftClockFrequency, 13);
  expectEq("sound4 stored length enable output", top.io_ch4LengthEnable, 1);
  expectEq("sound4 stored initial output", top.io_ch4Initial, 1);

  top.io_req_addr = 0x04000080;
  top.io_req_writeData = 0xffffffff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("soundcnt_h write pulse", top.io_soundCntHWritten, 1);
  expectEq("dma a reset fifo write pulse", top.io_dmaAResetFifo, 1);
  expectEq("dma b reset fifo write pulse", top.io_dmaBResetFifo, 1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectEq("dma a reset fifo clears after write", top.io_dmaAResetFifo, 0);
  expectEq("dma b reset fifo clears after write", top.io_dmaBResetFifo, 0);
  expectEq("soundcnt read mask", read(top, 0x04000080, 2), 0x770fffff);
  expectEq("psg right master volume", top.io_psgVolumeRight, 7);
  expectEq("psg left master volume", top.io_psgVolumeLeft, 7);
  expectEq("psg ch1 right enable", top.io_psgCh1EnableRight, 1);
  expectEq("psg ch1 left enable", top.io_psgCh1EnableLeft, 1);
  expectEq("psg ch2 right enable", top.io_psgCh2EnableRight, 1);
  expectEq("psg ch2 left enable", top.io_psgCh2EnableLeft, 1);
  expectEq("psg ch3 right enable", top.io_psgCh3EnableRight, 1);
  expectEq("psg ch3 left enable", top.io_psgCh3EnableLeft, 1);
  expectEq("psg ch4 right enable", top.io_psgCh4EnableRight, 1);
  expectEq("psg ch4 left enable", top.io_psgCh4EnableLeft, 1);
  expectEq("psg mix volume", top.io_psgMixVolume, 3);
  expectEq("dma a volume high", top.io_dmaAVolumeHigh, 1);
  expectEq("dma b volume high", top.io_dmaBVolumeHigh, 1);
  expectEq("dma a right enable", top.io_dmaAEnableRight, 1);
  expectEq("dma a left enable", top.io_dmaAEnableLeft, 1);
  expectEq("dma a timer select", top.io_dmaATimerSelect, 1);
  expectEq("dma b right enable", top.io_dmaBEnableRight, 1);
  expectEq("dma b left enable", top.io_dmaBEnableLeft, 1);
  expectEq("dma b timer select", top.io_dmaBTimerSelect, 1);

  top.io_req_addr = 0x04000082;
  top.io_req_writeData = 0x00000002;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x4;
  top.eval();
  expectEq("soundcnt_h lower byte does not pulse dma settings", top.io_soundCntHWritten, 0);
  expectEq("soundcnt_h lower byte live psg mix volume", top.io_psgMixVolume, 2);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x04000083;
  top.io_req_writeData = 0x00000011;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x8;
  top.eval();
  expectEq("soundcnt_h upper byte pulses dma settings", top.io_soundCntHWritten, 1);
  expectEq("soundcnt_h upper byte without reset does not pulse dma a reset", top.io_dmaAResetFifo, 0);
  expectEq("soundcnt_h upper byte without reset does not pulse dma b reset", top.io_dmaBResetFifo, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x04000083;
  top.io_req_writeData = 0x00000008;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x8;
  top.eval();
  expectEq("soundcnt_h upper byte pulses only dma a reset", top.io_dmaAResetFifo, 1);
  expectEq("soundcnt_h upper byte does not pulse dma b reset", top.io_dmaBResetFifo, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x04000083;
  top.io_req_writeData = 0x00000080;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x8;
  top.eval();
  expectEq("soundcnt_h upper byte does not pulse dma a reset", top.io_dmaAResetFifo, 0);
  expectEq("soundcnt_h upper byte pulses only dma b reset", top.io_dmaBResetFifo, 1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  write(top, 0x04000084, 0x000000ff, 1, 0x3);
  expectEq("soundcnt_x master enable", read(top, 0x04000084, 1), 0x0080);
  expectEq("soundcnt_x master output", top.io_masterEnable, 1);
  top.io_ch1SoundOn = 1;
  top.io_ch2SoundOn = 1;
  top.io_ch3SoundOn = 1;
  top.io_ch4SoundOn = 1;
  top.eval();
  expectEq("soundcnt_x channel status readback", read(top, 0x04000084, 1), 0x008f);
  write(top, 0x04000080, 0x00000000, 1, 0x3);
  expectEq("soundcnt_x status gated by route disable", read(top, 0x04000084, 1), 0x0080);
  write(top, 0x04000080, 0x00000100, 1, 0x3);
  expectEq("soundcnt_x status gated by route enable", read(top, 0x04000084, 1), 0x0081);
  top.io_ch2SoundOn = 0;
  top.io_ch4SoundOn = 0;
  top.eval();
  write(top, 0x04000080, 0x00005500, 1, 0x3);
  expectEq("soundcnt_x live channel status readback", read(top, 0x04000084, 1), 0x0085);
  write(top, 0x04000084, 0x00000000, 1, 0x3);
  expectEq("soundcnt_x status is not register-block master gated", read(top, 0x04000084, 1), 0x0005);
  expectEq("soundcnt_x master disabled output", top.io_masterEnable, 0);
  write(top, 0x04000084, 0x00000080, 0, 0x1);
  expectEq("soundcnt_x master byte write restores routed status", read(top, 0x04000084, 1), 0x0085);
  expectEq("soundcnt_x master byte output", top.io_masterEnable, 1);
  write(top, 0x04000085, 0x000000ff, 0, 0x2);
  expectEq("soundcnt_x high byte write ignored", read(top, 0x04000084, 1), 0x0085);
  expectEq("soundcnt_x high byte write leaves master enabled", top.io_masterEnable, 1);

  write(top, 0x04000088, 0x0000ffff, 1, 0x3);
  expectEq("soundbias read mask", read(top, 0x04000088, 1), 0xc3ff);
  expectInvalidRead(top, 0x0400008c);
  expectInvalidWrite(top, 0x0400008c);
  expectInvalidRead(top, 0x0400008e);
  expectInvalidWrite(top, 0x0400008e);
  expectInvalidRead(top, 0x040000a8);
  expectInvalidWrite(top, 0x040000a8);
  expectInvalidRead(top, 0x040000ac);
  expectInvalidWrite(top, 0x040000ac);

  write(top, 0x04000090, 0x11223344, 2, 0xf);
  expectEq("wave ram readback", read(top, 0x04000090, 2), 0x11223344);
  expectEq("wave ram live output", top.io_waveRam0, 0x11223344);
  top.io_req_addr = 0x04000090;
  top.io_req_writeData = 0xa5a55a5a;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("wave ram write pulse", top.io_waveRam0Written, 1);
  expectEq("wave ram write pulse live output", top.io_waveRam0, 0xa5a55a5a);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectEq("wave ram write pulse clears", top.io_waveRam0Written, 0);
  expectEq("wave ram write pulse stored output", top.io_waveRam0, 0xa5a55a5a);
  top.io_req_addr = 0x04000091;
  top.io_req_writeData = 0x000000aa;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x2;
  top.eval();
  expectEq("wave ram byte write pulse", top.io_waveRam0Written, 1);
  expectEq("wave ram byte write does not pulse ram 1", top.io_waveRam1Written, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectEq("wave ram byte write readback", read(top, 0x04000090, 2), 0xa5a5aa5a);
  expectEq("wave ram byte write live output", top.io_waveRam0, 0xa5a5aa5a);
  top.io_req_addr = 0x04000094;
  top.io_req_writeData = 0x55667788;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("wave ram 1 write pulse", top.io_waveRam1Written, 1);
  expectEq("wave ram 1 write does not pulse ram 0", top.io_waveRam0Written, 0);
  expectEq("wave ram 1 write pulse live output", top.io_waveRam1, 0x55667788);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectEq("wave ram 1 write pulse clears", top.io_waveRam1Written, 0);
  expectEq("wave ram 1 readback", read(top, 0x04000094, 2), 0x55667788);
  expectEq("wave ram 1 live output", top.io_waveRam1, 0x55667788);
  top.io_req_addr = 0x04000098;
  top.io_req_writeData = 0x99aabbcc;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("wave ram 2 write pulse", top.io_waveRam2Written, 1);
  expectEq("wave ram 2 write does not pulse ram 1", top.io_waveRam1Written, 0);
  expectEq("wave ram 2 write pulse live output", top.io_waveRam2, 0x99aabbcc);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectEq("wave ram 2 write pulse clears", top.io_waveRam2Written, 0);
  expectEq("wave ram 2 readback", read(top, 0x04000098, 2), 0x99aabbcc);
  expectEq("wave ram 2 live output", top.io_waveRam2, 0x99aabbcc);
  top.io_req_addr = 0x0400009c;
  top.io_req_writeData = 0xddeeff00;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("wave ram 3 write pulse", top.io_waveRam3Written, 1);
  expectEq("wave ram 3 write does not pulse ram 2", top.io_waveRam2Written, 0);
  expectEq("wave ram 3 write pulse live output", top.io_waveRam3, 0xddeeff00);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectEq("wave ram 3 write pulse clears", top.io_waveRam3Written, 0);
  expectEq("wave ram 3 readback", read(top, 0x0400009c, 2), 0xddeeff00);
  expectEq("wave ram 3 live output", top.io_waveRam3, 0xddeeff00);

  top.io_req_addr = 0x040000a0;
  top.io_req_writeData = 0x55667788;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 2;
  top.io_req_byteEnable = 0xf;
  top.eval();
  expectEq("fifo a write pulse", top.io_fifoAWriteEnable, 1);
  expectEq("fifo a write data", top.io_fifoAWriteData, 0x55667788);
  expectEq("fifo a byte enable", top.io_fifoAByteEnable, 0xf);
  expectEq("fifo b idle during fifo a write", top.io_fifoBWriteEnable, 0);
  expectEq("fifo a write-only write not done", top.io_resp_done, 0);
  expectEq("fifo a write-only write unread", top.io_resp_unread, 1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectUnreadAccess(top, "fifo a write-only read", 0x040000a0, true);

  top.io_req_addr = 0x040000a0;
  top.io_req_writeData = 0x000000aa;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.eval();
  expectEq("fifo a byte lane 0 write data aligns", top.io_fifoAWriteData, 0x000000aa);
  expectEq("fifo a byte lane 0 enable", top.io_fifoAByteEnable, 0x1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x040000a1;
  top.io_req_writeData = 0x000000cc;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x2;
  top.eval();
  expectEq("fifo a byte write pulse", top.io_fifoAWriteEnable, 1);
  expectEq("fifo a byte write data aligns", top.io_fifoAWriteData, 0x0000cc00);
  expectEq("fifo a byte write enable", top.io_fifoAByteEnable, 0x2);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x040000a2;
  top.io_req_writeData = 0x000000dd;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x4;
  top.eval();
  expectEq("fifo a byte lane 2 write data aligns", top.io_fifoAWriteData, 0x00dd0000);
  expectEq("fifo a byte lane 2 enable", top.io_fifoAByteEnable, 0x4);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x040000a3;
  top.io_req_writeData = 0x000000ee;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x8;
  top.eval();
  expectEq("fifo a byte lane 3 write data aligns", top.io_fifoAWriteData, 0xee000000);
  expectEq("fifo a byte lane 3 enable", top.io_fifoAByteEnable, 0x8);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x040000a4;
  top.io_req_writeData = 0x0000aa55;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 1;
  top.io_req_byteEnable = 0x3;
  top.eval();
  expectEq("fifo b write pulse", top.io_fifoBWriteEnable, 1);
  expectEq("fifo b write data", top.io_fifoBWriteData, 0x0000aa55);
  expectEq("fifo b byte enable", top.io_fifoBByteEnable, 0x3);
  expectEq("fifo b write-only write not done", top.io_resp_done, 0);
  expectEq("fifo b write-only write unread", top.io_resp_unread, 1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();
  expectUnreadAccess(top, "fifo b write-only read", 0x040000a4, true);

  top.io_req_addr = 0x040000a4;
  top.io_req_writeData = 0x000000aa;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x1;
  top.eval();
  expectEq("fifo b byte lane 0 write data aligns", top.io_fifoBWriteData, 0x000000aa);
  expectEq("fifo b byte lane 0 enable", top.io_fifoBByteEnable, 0x1);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x040000a5;
  top.io_req_writeData = 0x000000dd;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x2;
  top.eval();
  expectEq("fifo b byte write pulse", top.io_fifoBWriteEnable, 1);
  expectEq("fifo b byte write data aligns", top.io_fifoBWriteData, 0x0000dd00);
  expectEq("fifo b byte write enable", top.io_fifoBByteEnable, 0x2);
  expectEq("fifo a idle during fifo b byte write", top.io_fifoAWriteEnable, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x040000a6;
  top.io_req_writeData = 0x000000ee;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x4;
  top.eval();
  expectEq("fifo b byte lane 2 write data aligns", top.io_fifoBWriteData, 0x00ee0000);
  expectEq("fifo b byte lane 2 enable", top.io_fifoBByteEnable, 0x4);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  top.io_req_addr = 0x040000a7;
  top.io_req_writeData = 0x000000ff;
  top.io_req_readNotWrite = 0;
  top.io_req_enable = 1;
  top.io_req_access = 0;
  top.io_req_byteEnable = 0x8;
  top.eval();
  expectEq("fifo b byte lane 3 write data aligns", top.io_fifoBWriteData, 0xff000000);
  expectEq("fifo b byte lane 3 enable", top.io_fifoBByteEnable, 0x8);
  expectEq("fifo a idle during fifo b byte lane 3 write", top.io_fifoAWriteEnable, 0);
  tick(top);
  top.io_req_enable = 0;
  top.eval();

  if (failures != 0) {
    std::cerr << failures << " sound register checks failed\n";
    return 1;
  }

  std::cout << "Sound register checks passed\n";
  return 0;
}
