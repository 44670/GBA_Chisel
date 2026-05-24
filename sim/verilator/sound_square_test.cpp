#include "VSoundSquareChannelCheck.h"
#include "verilated.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void tick(VSoundSquareChannelCheck &top) {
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

int16_t soundOut(VSoundSquareChannelCheck &top) {
  return static_cast<int16_t>(top.io_soundOut);
}

uint16_t debugFreqCount(VSoundSquareChannelCheck &top) {
  return static_cast<uint16_t>((top.io_debug >> 6) & 0xfff);
}

void initialize(VSoundSquareChannelCheck &top);

void configureTriggeredTone(VSoundSquareChannelCheck &top, uint8_t duty, uint8_t volume) {
  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = volume;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;

  top.io_frequency = 2047;
  top.io_frequencyLowWritten = 1;
  top.io_frequencyHighWritten = 1;
  tick(top);
  top.io_frequencyLowWritten = 0;
  top.io_frequencyHighWritten = 0;

  top.io_waveDuty = duty;
  top.io_waveDutyWritten = 1;
  tick(top);
  top.io_waveDutyWritten = 0;

  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
}

void initialize(VSoundSquareChannelCheck &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_gbOn = 0;
  top.io_coreReset = 0;
  top.io_newCyclesValid = 0;
  top.io_sweepShift = 0;
  top.io_sweepDecrease = 0;
  top.io_sweepTime = 0;
  top.io_soundLength = 0;
  top.io_waveDuty = 0;
  top.io_envelopeStepTime = 0;
  top.io_envelopeIncrease = 0;
  top.io_initialVolume = 0;
  top.io_frequency = 0;
  top.io_lengthEnable = 0;
  top.io_initial = 0;
  top.io_soundLengthWritten = 0;
  top.io_waveDutyWritten = 0;
  top.io_initialVolumeWritten = 0;
  top.io_frequencyLowWritten = 0;
  top.io_frequencyHighWritten = 0;
  top.io_initialWritten = 0;
  tick(top);
  top.reset = 0;
  tick(top);
}

void pulseCpuCycle(VSoundSquareChannelCheck &top) {
  top.io_newCyclesValid = 1;
  tick(top);
  top.io_newCyclesValid = 0;
  tick(top);
}

void pulseCpuCycles(VSoundSquareChannelCheck &top, int cycles) {
  for (int i = 0; i < cycles; ++i) {
    pulseCpuCycle(top);
  }
}

}  // namespace

int main(int argc, char **argv) {
  VerilatedContext context;
  context.commandArgs(argc, argv);
  VSoundSquareChannelCheck top{&context};
  initialize(top);

  top.io_gbOn = 1;
  top.io_initialVolume = 3;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;

  top.io_frequency = 2047;
  top.io_frequencyLowWritten = 1;
  tick(top);
  top.io_frequencyLowWritten = 0;
  top.io_frequencyHighWritten = 1;
  tick(top);
  top.io_frequencyHighWritten = 0;

  top.io_waveDuty = 0;
  top.io_waveDutyWritten = 1;
  tick(top);
  top.io_waveDutyWritten = 0;

  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
  expectEq("square channel starts", top.io_soundOn, 1);
  expectEq("duty0 initial low phase", soundOut(top), -3);

  for (int i = 0; i < 28; ++i) {
    pulseCpuCycle(top);
  }
  tick(top);
  expectEq("duty0 registered wave phase delays high", soundOut(top), -3);
  tick(top);
  expectEq("duty0 high phase after registered delay", soundOut(top), 3);

  configureTriggeredTone(top, 1, 3);
  expectEq("duty1 initial phase uses previous registered wave", soundOut(top), -3);
  pulseCpuCycles(top, 4);
  tick(top);
  expectEq("duty1 high phase after one registered step", soundOut(top), 3);

  configureTriggeredTone(top, 2, 3);
  expectEq("duty2 initial phase uses previous registered wave", soundOut(top), -3);
  pulseCpuCycles(top, 4);
  tick(top);
  expectEq("duty2 high phase after one registered step", soundOut(top), 3);

  configureTriggeredTone(top, 3, 3);
  expectEq("duty3 initial low phase", soundOut(top), -3);
  pulseCpuCycles(top, 4);
  tick(top);
  expectEq("duty3 registered wave phase delays high", soundOut(top), -3);
  tick(top);
  expectEq("duty3 high phase after registered delay", soundOut(top), 3);

  top.io_gbOn = 0;
  tick(top);
  expectEq("gb off clears sound on", top.io_soundOn, 0);
  expectEq("gb off clears output", soundOut(top), 0);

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
  tick(top);
  expectEq("core reset test starts", top.io_soundOn, 1);
  top.io_coreReset = 1;
  tick(top);
  top.io_coreReset = 0;
  expectEq("core reset clears sound on", top.io_soundOn, 0);
  expectEq("core reset clears output", soundOut(top), 0);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_frequency = 2047;
  top.io_frequencyLowWritten = 1;
  top.io_frequencyHighWritten = 1;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_frequencyLowWritten = 0;
  top.io_frequencyHighWritten = 0;
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
  expectEq("same-cycle frequency trigger starts", top.io_soundOn, 1);
  expectEq("same-cycle frequency trigger uses old divider", debugFreqCount(top), 0);
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
  expectEq("later trigger uses written divider", debugFreqCount(top), 2047);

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
  expectEq("length test starts", top.io_soundOn, 1);
  pulseCpuCycles(top, 16384);
  tick(top);
  expectEq("length counter disables channel", top.io_soundOn, 0);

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
  expectEq("live length gate test starts", top.io_soundOn, 1);
  top.io_lengthEnable = 1;
  pulseCpuCycles(top, 16384);
  tick(top);
  expectEq("square length flag follows live register", top.io_soundOn, 0);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_envelopeIncrease = 1;
  top.io_envelopeStepTime = 1;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("envelope increments volume", (top.io_debug >> 25) & 0xf, 3);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 5;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_envelopeIncrease = 1;
  top.io_envelopeStepTime = 0;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("envelope step zero holds volume", (top.io_debug >> 25) & 0xf, 5);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 14;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_envelopeIncrease = 1;
  top.io_envelopeStepTime = 1;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("envelope increase reaches max", (top.io_debug >> 25) & 0xf, 15);
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("envelope increase saturates at max", (top.io_debug >> 25) & 0xf, 15);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 1;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_envelopeIncrease = 0;
  top.io_envelopeStepTime = 1;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("envelope decrements volume", (top.io_debug >> 25) & 0xf, 0);
  pulseCpuCycles(top, 65536);
  tick(top);
  tick(top);
  expectEq("envelope decrease saturates at zero", (top.io_debug >> 25) & 0xf, 0);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_frequency = 2040;
  top.io_frequencyLowWritten = 1;
  tick(top);
  top.io_frequencyLowWritten = 0;
  top.io_frequencyHighWritten = 1;
  tick(top);
  top.io_frequencyHighWritten = 0;
  top.io_sweepShift = 3;
  top.io_sweepTime = 1;
  top.io_sweepDecrease = 0;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
  expectEq("sweep overflow test starts", top.io_soundOn, 1);
  expectEq("no-sweep mirror starts", top.noSweepSoundOn, 1);
  pulseCpuCycles(top, 32768);
  tick(top);
  tick(top);
  expectEq("sweep overflow disables channel", top.io_soundOn, 0);
  expectEq("no-sweep channel ignores sweep overflow", top.noSweepSoundOn, 1);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_frequency = 1024;
  top.io_frequencyLowWritten = 1;
  top.io_frequencyHighWritten = 1;
  tick(top);
  top.io_frequencyLowWritten = 0;
  top.io_frequencyHighWritten = 0;
  top.io_sweepShift = 0;
  top.io_sweepTime = 1;
  top.io_sweepDecrease = 0;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
  pulseCpuCycles(top, 32768);
  tick(top);
  top.io_sweepShift = 2;
  tick(top);
  expectEq("sweep uses registered previous delta", top.io_soundOn, 0);

  configureTriggeredTone(top, 0, 3);
  for (int i = 0; i < 28; ++i) {
    top.io_newCyclesValid = 1;
    tick(top);
  }
  top.io_newCyclesValid = 0;
  tick(top);
  expectEq("square continuous valid holds freq drain", soundOut(top), -3);
  for (int i = 0; i < 8; ++i) {
    tick(top);
  }
  expectEq("square idle drain advances accumulated cycles", soundOut(top), 3);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_frequency = 1024;
  top.io_frequencyLowWritten = 1;
  top.io_frequencyHighWritten = 1;
  tick(top);
  top.io_frequencyLowWritten = 0;
  top.io_frequencyHighWritten = 0;
  top.io_sweepShift = 0;
  top.io_sweepTime = 1;
  top.io_sweepDecrease = 1;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
  pulseCpuCycles(top, 32768);
  top.io_sweepTime = 0;
  top.io_frequency = 1;
  top.io_frequencyLowWritten = 1;
  top.io_frequencyHighWritten = 1;
  tick(top);
  top.io_frequencyLowWritten = 0;
  top.io_frequencyHighWritten = 0;
  top.io_sweepTime = 1;
  tick(top);
  tick(top);
  expectEq("sweep decrease underflow disables channel", top.io_soundOn, 0);

  initialize(top);
  top.io_gbOn = 1;
  top.io_initialVolume = 2;
  top.io_initialVolumeWritten = 1;
  tick(top);
  top.io_initialVolumeWritten = 0;
  top.io_frequency = 1024;
  top.io_frequencyLowWritten = 1;
  top.io_frequencyHighWritten = 1;
  tick(top);
  top.io_frequencyLowWritten = 0;
  top.io_frequencyHighWritten = 0;
  top.io_sweepShift = 0;
  top.io_sweepTime = 1;
  top.io_sweepDecrease = 1;
  top.io_initial = 1;
  top.io_initialWritten = 1;
  tick(top);
  top.io_initialWritten = 0;
  top.io_initial = 0;
  tick(top);
  pulseCpuCycles(top, 32768);
  top.io_sweepTime = 0;
  top.io_frequency = 1;
  top.io_frequencyLowWritten = 1;
  top.io_frequencyHighWritten = 1;
  top.io_waveDutyWritten = 1;
  tick(top);
  top.io_frequencyLowWritten = 0;
  top.io_frequencyHighWritten = 0;
  top.io_waveDutyWritten = 0;
  top.io_sweepTime = 1;
  tick(top);
  tick(top);
  expectEq("wave duty write resets sweep counter", top.io_soundOn, 1);

  if (failures != 0) {
    std::cerr << failures << " sound square checks failed\n";
    return 1;
  }

  std::cout << "Sound square checks passed\n";
  return 0;
}
