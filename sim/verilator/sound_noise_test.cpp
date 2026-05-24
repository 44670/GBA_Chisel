#include "VSoundNoiseChannelCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSoundNoiseChannelCheck &top) {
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

int16_t soundOut(VSoundNoiseChannelCheck &top) {
  return static_cast<int16_t>(top.io_soundOut);
}

uint16_t debugLfsr(VSoundNoiseChannelCheck &top) {
  return static_cast<uint16_t>((top.io_debug >> 5) & 0x7fff);
}

void initialize(VSoundNoiseChannelCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_gbOn = 0;
  top.io_coreReset = 0;
  top.io_newCyclesValid = 0;
  top.io_soundLength = 0;
  top.io_envelopeStepTime = 0;
  top.io_envelopeIncrease = 0;
  top.io_initialVolume = 0;
  top.io_dividingRatio = 0;
  top.io_counterStepWidth = 0;
  top.io_shiftClockFrequency = 0;
  top.io_lengthEnable = 0;
  top.io_initial = 0;
  top.io_soundLengthWritten = 0;
  top.io_initialVolumeWritten = 0;
  top.io_dividingRatioWritten = 0;
  top.io_initialWritten = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void pulseCpuCycle(VSoundNoiseChannelCheck &top) {
  top.io_newCyclesValid = 1;
  tick(top);
  top.io_newCyclesValid = 0;
  tick(top);
}

void pulseCpuCycles(VSoundNoiseChannelCheck &top, int cycles) {
  for (int i = 0; i < cycles; ++i) {
    pulseCpuCycle(top);
  }
}

void trigger(VSoundNoiseChannelCheck &top, int volume) {
  top.io_gbOn = 1;
  top.io_initialVolume = volume;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;

  top.io_dividingRatio = 0;
  top.io_counterStepWidth = 0;
  top.io_shiftClockFrequency = 0;
  top.io_dividingRatioWritten = 1;
  tick(top);
  top.io_dividingRatioWritten = 0;

  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSoundNoiseChannelCheck top{&context};
  initialize(top);

  trigger(top, 3);
  expectEq("noise channel starts", top.io_soundOn, 1);
  expectEq("noise initial positive phase", soundOut(top), 3);
  tick(top);
  expectEq("noise lfsr low bit drives negative phase", soundOut(top), -3);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 4;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  top.io_newCyclesValid = 1;
  tick(top);
  expectEq("noise immediate valid cycle still uses trigger phase", soundOut(top), 4);
  top.io_newCyclesValid = 0;
  tick(top);
  expectEq("noise polarity refresh is not delayed by valid cycle", soundOut(top), -4);

  initialize(top);
  trigger(top, 2);
  expectEq("noise fifteen bit trigger seeds lfsr", debugLfsr(top), 0x7fff);
  pulseCpuCycles(top, 8);
  tick(top);
  expectEq("noise fifteen bit lfsr feedback step", debugLfsr(top), 0x3fff);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_dividingRatio = 1;
  top.io_shiftClockFrequency = 0;
  top.io_dividingRatioWritten = 1;
  tick(top);
  top.io_dividingRatioWritten = 0;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  pulseCpuCycles(top, 15);
  tick(top);
  expectEq("noise ratio one holds before threshold", debugLfsr(top), 0x7fff);
  pulseCpuCycles(top, 1);
  tick(top);
  expectEq("noise ratio one steps at threshold", debugLfsr(top), 0x3fff);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_dividingRatio = 7;
  top.io_shiftClockFrequency = 0;
  top.io_dividingRatioWritten = 1;
  tick(top);
  top.io_dividingRatioWritten = 0;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  pulseCpuCycles(top, 111);
  tick(top);
  expectEq("noise ratio seven holds before threshold", debugLfsr(top), 0x7fff);
  pulseCpuCycles(top, 1);
  tick(top);
  expectEq("noise ratio seven steps at threshold", debugLfsr(top), 0x3fff);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_dividingRatio = 2;
  top.io_shiftClockFrequency = 1;
  top.io_dividingRatioWritten = 1;
  tick(top);
  top.io_dividingRatioWritten = 0;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  expectEq("noise shifted divider seeds lfsr", debugLfsr(top), 0x7fff);
  pulseCpuCycles(top, 63);
  tick(top);
  expectEq("noise shifted divider holds before threshold", debugLfsr(top), 0x7fff);
  pulseCpuCycles(top, 1);
  tick(top);
  expectEq("noise shifted divider steps at threshold", debugLfsr(top), 0x3fff);

  top.io_gbOn = 0;
  tick(top);
  expectEq("gb off clears noise sound on", top.io_soundOn, 0);
  expectEq("gb off clears noise output", soundOut(top), 0);

  initialize(top);
  trigger(top, 3);
  expectEq("noise core reset test starts", top.io_soundOn, 1);
  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  expectEq("core reset clears noise sound on", top.io_soundOn, 0);
  expectEq("core reset clears noise output", soundOut(top), 0);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_soundLength = 63;
  top.io_soundLengthWritten = 1;
  tick(top);
  top.io_soundLengthWritten = 0;
  top.io_lengthEnable = 1;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
  expectEq("noise length test starts", top.io_soundOn, 1);
  pulseCpuCycles(top, 16384);
  tick(top);
  expectEq("noise length counter disables channel", top.io_soundOn, 0);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_soundLength = 63;
  top.io_soundLengthWritten = 1;
  tick(top);
  top.io_soundLengthWritten = 0;
  top.io_lengthEnable = 0;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
  expectEq("noise length latch test starts", top.io_soundOn, 1);
  top.io_lengthEnable = 1;
  pulseCpuCycles(top, 16384);
  expectEq("noise length flag write alone is not latched", top.io_soundOn, 1);
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  pulseCpuCycles(top, 16384);
  tick(top);
  expectEq("noise initial write without trigger latches length flag", top.io_soundOn, 0);

  initialize(top);
  top.io_gbOn = 1;
  top.io_counterStepWidth = 1;
  top.io_dividingRatioWritten = 1;
  tick(top);
  top.io_dividingRatioWritten = 0;
  expectEq("noise seven bit mode latched in debug", (top.io_debug >> 31) & 1, 1);

  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  expectEq("noise seven bit trigger seeds lfsr", debugLfsr(top), 0x007f);
  pulseCpuCycles(top, 8);
  tick(top);
  expectEq("noise seven bit lfsr feedback step", debugLfsr(top), 0x003f);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_envelopeStepTime = 1;
  top.io_envelopeIncrease = 1;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("noise envelope increases volume", (top.io_debug >> 27) & 0xf, 3);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 5;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_envelopeStepTime = 0;
  top.io_envelopeIncrease = 1;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("noise envelope step zero holds volume", (top.io_debug >> 27) & 0xf, 5);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 14;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_envelopeStepTime = 1;
  top.io_envelopeIncrease = 1;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("noise envelope increase reaches max", (top.io_debug >> 27) & 0xf, 15);
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("noise envelope increase saturates at max", (top.io_debug >> 27) & 0xf, 15);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 1;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_envelopeStepTime = 1;
  top.io_envelopeIncrease = 0;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("noise envelope decreases volume", (top.io_debug >> 27) & 0xf, 0);
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("noise envelope decrease saturates at zero", (top.io_debug >> 27) & 0xf, 0);

  if (failures != 0) {
    std::cerr << failures << " sound noise checks failed\n";
    return 1;
  }

  std::cout << "Sound noise checks passed\n";
  return 0;
}
