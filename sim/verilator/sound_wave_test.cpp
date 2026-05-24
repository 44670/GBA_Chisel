#include "VSoundWaveChannelCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSoundWaveChannelCheck &top) {
  top.clock = 0;
  top.eval();
  top.clock = 1;
  top.eval();
  top.clock = 0;
  top.eval();
}

void expectEq(const std::string &name, int32_t actual, int32_t expected) {
  if (actual != expected) {
    std::cerr << name << ": expected " << expected << ", got " << actual << "\n";
    ++failures;
  }
}

int16_t soundOut(VSoundWaveChannelCheck &top) {
  return static_cast<int16_t>(top.io_soundOut);
}

uint32_t debugWavePtr(VSoundWaveChannelCheck &top) {
  return static_cast<uint32_t>((top.io_debug >> 27) & 0x1f);
}

void initialize(VSoundWaveChannelCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_gbOn = 0;
  top.io_coreReset = 0;
  top.io_newCyclesValid = 0;
  top.io_waveRamDimension = 0;
  top.io_waveRamBank = 0;
  top.io_channelEnable = 0;
  top.io_soundLength = 0;
  top.io_soundVolume = 0;
  top.io_forceVolume = 0;
  top.io_sampleRate = 0;
  top.io_lengthEnable = 0;
  top.io_initial = 0;
  top.io_waveRamBankWritten = 0;
  top.io_channelEnableWritten = 0;
  top.io_soundLengthWritten = 0;
  top.io_soundVolumeWritten = 0;
  top.io_sampleRateWritten = 0;
  top.io_waveRam0 = 0;
  top.io_waveRam1 = 0;
  top.io_waveRam2 = 0;
  top.io_waveRam3 = 0;
  top.io_waveRam0Written = 0;
  top.io_waveRam1Written = 0;
  top.io_waveRam2Written = 0;
  top.io_waveRam3Written = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void pulseCpuCycle(VSoundWaveChannelCheck &top) {
  top.io_newCyclesValid = 1;
  tick(top);
  top.io_newCyclesValid = 0;
  tick(top);
}

void pulseCpuCycles(VSoundWaveChannelCheck &top, int cycles) {
  for (int i = 0; i < cycles; ++i) {
    pulseCpuCycle(top);
  }
}

void writeWaveRam0(VSoundWaveChannelCheck &top, uint32_t value) {
  top.io_waveRam0 = value;
  top.io_waveRam0Written = 1;
  tick(top);
  top.io_waveRam0Written = 0;
}

void setWaveBank(VSoundWaveChannelCheck &top, int bank) {
  top.io_waveRamBank = bank;
  top.io_waveRamBankWritten = 1;
  tick(top);
  top.io_waveRamBankWritten = 0;
}

void trigger(VSoundWaveChannelCheck &top, int sampleRate = 2047) {
  setWaveBank(top, 1);

  top.io_channelEnable = 1;
  top.io_channelEnableWritten = 1;
  tick(top);
  top.io_channelEnableWritten = 0;

  top.io_soundVolume = 1;
  top.io_soundVolumeWritten = 1;
  tick(top);
  top.io_soundVolumeWritten = 0;

  top.io_sampleRate = sampleRate;
  top.io_initial = 1;
  top.io_sampleRateWritten = 1;
  tick(top);
  top.io_sampleRateWritten = 0;
  top.io_initial = 0;
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSoundWaveChannelCheck top{&context};
  initialize(top);

  top.io_gbOn = 1;
  writeWaveRam0(top, 0x000000ff);
  trigger(top);
  for (int i = 0; i < 6; ++i) {
    tick(top);
  }
  expectEq("wave channel starts", top.io_soundOn, 1);
  expectEq("wave first sample reaches output", soundOut(top), 14);

  top.io_forceVolume = 1;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  expectEq("wave forced three-quarter volume output", soundOut(top), 10);
  top.io_forceVolume = 0;

  top.io_soundVolume = 2;
  top.io_soundVolumeWritten = 1;
  tick(top);
  top.io_soundVolumeWritten = 0;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  expectEq("wave half volume output", soundOut(top), 7);

  top.io_soundVolume = 3;
  top.io_soundVolumeWritten = 1;
  tick(top);
  top.io_soundVolumeWritten = 0;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  expectEq("wave quarter volume output", soundOut(top), 3);

  top.io_soundVolume = 0;
  top.io_soundVolumeWritten = 1;
  tick(top);
  top.io_soundVolumeWritten = 0;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  expectEq("wave zero volume mutes output", soundOut(top), 0);

  top.io_channelEnable = 0;
  top.io_channelEnableWritten = 1;
  tick(top);
  top.io_channelEnableWritten = 0;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  expectEq("wave output enable clears outward status", top.io_soundOn, 0);
  expectEq("wave output enable mutes output", soundOut(top), 0);

  top.io_channelEnable = 1;
  top.io_channelEnableWritten = 1;
  tick(top);
  top.io_channelEnableWritten = 0;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  expectEq("wave output enable resumes status without retrigger", top.io_soundOn, 1);

  top.io_gbOn = 0;
  tick(top);
  expectEq("gb off clears wave sound on", top.io_soundOn, 0);
  expectEq("gb off clears wave output", soundOut(top), 0);
  top.io_gbOn = 1;
  trigger(top);
  for (int i = 0; i < 6; ++i) {
    tick(top);
  }
  expectEq("gb off preserves wave ram contents", soundOut(top), 14);

  initialize(top);
  top.io_gbOn = 1;
  writeWaveRam0(top, 0xffffffff);
  trigger(top);
  expectEq("wave valid-threshold test starts at sample zero", debugWavePtr(top), 0);
  top.io_newCyclesValid = 1;
  tick(top);
  top.io_newCyclesValid = 0;
  expectEq("wave threshold check runs during valid cycle", debugWavePtr(top), 1);
  for (int i = 0; i < 5; ++i) {
    tick(top);
  }
  expectEq("wave valid-output test reaches full volume", soundOut(top), 14);
  top.io_forceVolume = 1;
  top.io_newCyclesValid = 1;
  for (int i = 0; i < 3; ++i) {
    tick(top);
  }
  top.io_newCyclesValid = 0;
  expectEq("wave output pipeline updates during valid cycles", soundOut(top), 10);
  top.io_forceVolume = 0;

  initialize(top);
  top.io_gbOn = 1;
  writeWaveRam0(top, 0x000000ff);
  trigger(top, 2046);
  expectEq("wave slower sample rate starts at sample zero", debugWavePtr(top), 0);
  pulseCpuCycles(top, 1);
  expectEq("wave slower sample rate applies initial freq check", debugWavePtr(top), 1);
  pulseCpuCycles(top, 3);
  expectEq("wave slower sample rate holds before threshold", debugWavePtr(top), 1);
  pulseCpuCycles(top, 1);
  expectEq("wave slower sample rate advances at threshold", debugWavePtr(top), 2);

  initialize(top);
  top.io_gbOn = 1;
  writeWaveRam0(top, 0x000000ff);
  trigger(top);
  for (int i = 0; i < 6; ++i) {
    tick(top);
  }
  expectEq("wave core reset test starts", top.io_soundOn, 1);
  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  expectEq("core reset clears wave sound on", top.io_soundOn, 0);
  expectEq("core reset clears wave output", soundOut(top), 0);

  initialize(top);
  top.io_gbOn = 1;
  top.io_soundLength = 255;
  top.io_soundLengthWritten = 1;
  tick(top);
  top.io_soundLengthWritten = 0;
  top.io_lengthEnable = 1;
  trigger(top);
  tick(top);
  expectEq("wave length test starts", top.io_soundOn, 1);
  pulseCpuCycles(top, 16384);
  tick(top);
  expectEq("wave length counter disables channel", top.io_soundOn, 0);

  initialize(top);
  top.io_gbOn = 1;
  writeWaveRam0(top, 0x000000ff);
  top.io_soundLength = 255;
  top.io_soundLengthWritten = 1;
  tick(top);
  top.io_soundLengthWritten = 0;
  top.io_lengthEnable = 0;
  trigger(top);
  tick(top);
  expectEq("wave length latch test starts", top.io_soundOn, 1);
  top.io_lengthEnable = 1;
  pulseCpuCycles(top, 16384);
  tick(top);
  expectEq("wave length flag write alone is not latched", top.io_soundOn, 1);
  top.io_sampleRate = 2047;
  top.io_sampleRateWritten = 1;
  tick(top);
  top.io_sampleRateWritten = 0;
  pulseCpuCycles(top, 16384);
  tick(top);
  expectEq("wave sample-rate write without trigger latches length flag", top.io_soundOn, 0);

  initialize(top);
  top.io_gbOn = 1;
  writeWaveRam0(top, 0xffffffff);
  setWaveBank(top, 1);
  writeWaveRam0(top, 0x00000000);
  top.io_waveRamDimension = 1;
  trigger(top);
  for (int i = 0; i < 6; ++i) {
    tick(top);
  }
  expectEq("wave dimension test starts from selected bank", soundOut(top), 14);
  pulseCpuCycles(top, 70);
  for (int i = 0; i < 4; ++i) {
    tick(top);
  }
  expectEq("wave dimension flips playback bank", soundOut(top), -16);

  initialize(top);
  top.io_gbOn = 1;
  writeWaveRam0(top, 0xffffffff);
  setWaveBank(top, 1);
  writeWaveRam0(top, 0x00000000);
  top.io_waveRamDimension = 1;
  trigger(top);
  int guard = 0;
  while (debugWavePtr(top) != 31 && guard < 200) {
    pulseCpuCycle(top);
    ++guard;
  }
  expectEq("wave bank-write suppression reaches last sample", debugWavePtr(top), 31);
  top.io_waveRamBank = 1;
  top.io_waveRamBankWritten = 1;
  guard = 0;
  while (debugWavePtr(top) == 31 && guard < 20) {
    pulseCpuCycle(top);
    ++guard;
  }
  top.io_waveRamBankWritten = 0;
  for (int i = 0; i < 6; ++i) {
    tick(top);
  }
  expectEq("wave explicit bank write suppresses dimension flip", soundOut(top), 14);

  if (failures != 0) {
    std::cerr << failures << " sound wave checks failed\n";
    return 1;
  }

  std::cout << "Sound wave checks passed\n";
  return 0;
}
