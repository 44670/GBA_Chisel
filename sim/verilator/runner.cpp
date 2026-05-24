#include "VGbaTop.h"
#include "verilated.h"

#include <png.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr int kWidth = 240;
constexpr int kHeight = 160;
constexpr uint64_t kMaxTicksPerRequestedFrame = 2500000;
constexpr size_t kSaveMemoryBytes = 128 * 1024;

struct Options {
  std::string rom;
  std::string bios;
  std::string screenshot;
  std::string state;
  std::string trace;
  std::string vblankLog;
  uint64_t frames = 0;
  uint64_t cycles = 0;
  uint64_t traceStart = 0;
  uint64_t traceLimit = 0;
  uint64_t watchWriteAddr = UINT64_MAX;
  uint64_t watchWriteSize = 4;
  uint64_t watchReadAddr = UINT64_MAX;
  uint64_t watchReadSize = 4;
  uint64_t watchPcAddr = UINT64_MAX;
  uint64_t watchPcSize = 4;
  uint64_t watchIwramPhysAddr = UINT64_MAX;
  uint64_t watchIwramPhysSize = 4;
  uint64_t watchStart = 0;
};

void usage(const char *argv0) {
  std::cerr << "usage: " << argv0
            << " --rom samples/goodBoyAdv.gba --frames 180"
            << " --screenshot out/goodboy.png --state out/goodboy.json"
            << " [--bios gba_bios.bin] [--trace out/goodboy_trace.csv]"
            << " [--vblank-log out/vblank.csv]"
            << " [--trace-start N] [--trace-limit N] [--cycles N]"
            << " [--watch-write-addr N] [--watch-write-size N]"
            << " [--watch-read-addr N] [--watch-read-size N]"
            << " [--watch-pc-addr N] [--watch-pc-size N] [--watch-start N]"
            << " [--watch-iwram-phys-addr N] [--watch-iwram-phys-size N]\n";
}

bool parseUint64(const std::string &text, uint64_t *out) {
  char *end = nullptr;
  const int base = text.rfind("0x", 0) == 0 || text.rfind("0X", 0) == 0 ? 16 : 10;
  const auto value = std::strtoull(text.c_str(), &end, base);
  if (end == text.c_str() || *end != '\0') {
    return false;
  }
  *out = value;
  return true;
}

bool parseArgs(int argc, char **argv, Options *opts) {
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    auto needValue = [&](std::string *out) -> bool {
      if (i + 1 >= argc) {
        std::cerr << "missing value for " << arg << "\n";
        return false;
      }
      *out = argv[++i];
      return true;
    };

    if (arg == "--rom") {
      if (!needValue(&opts->rom)) return false;
    } else if (arg == "--bios") {
      if (!needValue(&opts->bios)) return false;
    } else if (arg == "--screenshot") {
      if (!needValue(&opts->screenshot)) return false;
    } else if (arg == "--state") {
      if (!needValue(&opts->state)) return false;
    } else if (arg == "--trace") {
      if (!needValue(&opts->trace)) return false;
    } else if (arg == "--vblank-log") {
      if (!needValue(&opts->vblankLog)) return false;
    } else if (arg == "--frames") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->frames)) return false;
    } else if (arg == "--cycles") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->cycles)) return false;
    } else if (arg == "--trace-start") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->traceStart)) return false;
    } else if (arg == "--trace-limit") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->traceLimit)) return false;
    } else if (arg == "--watch-write-addr") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->watchWriteAddr)) return false;
    } else if (arg == "--watch-write-size") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->watchWriteSize)) return false;
    } else if (arg == "--watch-read-addr") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->watchReadAddr)) return false;
    } else if (arg == "--watch-read-size") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->watchReadSize)) return false;
    } else if (arg == "--watch-pc-addr") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->watchPcAddr)) return false;
    } else if (arg == "--watch-pc-size") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->watchPcSize)) return false;
    } else if (arg == "--watch-iwram-phys-addr") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->watchIwramPhysAddr)) return false;
    } else if (arg == "--watch-iwram-phys-size") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->watchIwramPhysSize)) return false;
    } else if (arg == "--watch-start") {
      std::string value;
      if (!needValue(&value) || !parseUint64(value, &opts->watchStart)) return false;
    } else {
      std::cerr << "unknown argument: " << arg << "\n";
      return false;
    }
  }

  if (opts->rom.empty()) {
    std::cerr << "--rom is required\n";
    return false;
  }
  if (opts->frames == 0 && opts->cycles == 0) {
    std::cerr << "--frames or --cycles is required\n";
    return false;
  }
  if (opts->state.empty()) {
    std::cerr << "--state is required\n";
    return false;
  }
  return true;
}

uint32_t cpuReg(const VGbaTop &top, int index) {
  switch (index) {
    case 0: return top.io_debug_cpu_regs_0;
    case 1: return top.io_debug_cpu_regs_1;
    case 2: return top.io_debug_cpu_regs_2;
    case 3: return top.io_debug_cpu_regs_3;
    case 4: return top.io_debug_cpu_regs_4;
    case 5: return top.io_debug_cpu_regs_5;
    case 6: return top.io_debug_cpu_regs_6;
    case 7: return top.io_debug_cpu_regs_7;
    case 8: return top.io_debug_cpu_regs_8;
    case 9: return top.io_debug_cpu_regs_9;
    case 10: return top.io_debug_cpu_regs_10;
    case 11: return top.io_debug_cpu_regs_11;
    case 12: return top.io_debug_cpu_regs_12;
    case 13: return top.io_debug_cpu_regs_13;
    case 14: return top.io_debug_cpu_regs_14;
    default: return 0;
  }
}

std::vector<uint8_t> loadFile(const std::string &path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw std::runtime_error("failed to open ROM: " + path);
  }
  return std::vector<uint8_t>(std::istreambuf_iterator<char>(file), {});
}

bool fileExists(const std::string &path) {
  std::ifstream file(path, std::ios::binary);
  return static_cast<bool>(file);
}

uint8_t expand6(uint32_t value) {
  value &= 0x3f;
  return static_cast<uint8_t>((value << 2) | (value >> 4));
}

uint32_t rgb18ToRgb888(uint32_t rgb18) {
  const uint8_t r = expand6(rgb18 >> 12);
  const uint8_t g = expand6(rgb18 >> 6);
  const uint8_t b = expand6(rgb18);
  return (uint32_t{r} << 16) | (uint32_t{g} << 8) | uint32_t{b};
}

uint32_t readLe32(const std::vector<uint8_t> &data, uint32_t addr) {
  uint32_t value = 0;
  for (int i = 0; i < 4; ++i) {
    const uint32_t index = addr + static_cast<uint32_t>(i);
    if (index < data.size()) {
      value |= uint32_t{data[index]} << (8 * i);
    }
  }
  return value;
}

void driveRomPort(VGbaTop &top, const std::vector<uint8_t> &rom) {
  top.io_rom_readDone = 0;
  top.io_rom_readData = 0;
  top.io_rom_secondDword = 0;

  if (!top.io_rom_readEna) {
    return;
  }

  const uint32_t addr = static_cast<uint32_t>(top.io_rom_readAddr);
  const uint32_t pairedAddr = (addr & 4u) ? addr - 4u : addr + 4u;
  top.io_rom_readData = readLe32(rom, addr);
  top.io_rom_secondDword = readLe32(rom, pairedAddr);
  top.io_rom_readDone = 1;
}

void driveExternalMemory(VGbaTop &top, std::array<uint8_t, kSaveMemoryBytes> &saveMemory) {
  top.io_externalMem_done = 0;
  top.io_externalMem_writeData = 0;

  if (!top.io_externalMem_enable) {
    return;
  }

  const size_t addr = static_cast<size_t>(top.io_externalMem_addr) % saveMemory.size();
  if (top.io_externalMem_readNotWrite) {
    top.io_externalMem_writeData = saveMemory[addr];
  } else {
    saveMemory[addr] = static_cast<uint8_t>(top.io_externalMem_readData);
  }
  top.io_externalMem_done = 1;
}

bool writePng(const std::string &path, const std::array<uint32_t, kWidth * kHeight> &fb) {
  FILE *fp = std::fopen(path.c_str(), "wb");
  if (!fp) return false;

  png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  if (!png) {
    std::fclose(fp);
    return false;
  }
  png_infop info = png_create_info_struct(png);
  if (!info) {
    png_destroy_write_struct(&png, nullptr);
    std::fclose(fp);
    return false;
  }
  if (setjmp(png_jmpbuf(png))) {
    png_destroy_write_struct(&png, &info);
    std::fclose(fp);
    return false;
  }

  png_init_io(png, fp);
  png_set_IHDR(png, info, kWidth, kHeight, 8, PNG_COLOR_TYPE_RGB,
               PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT,
               PNG_FILTER_TYPE_DEFAULT);
  png_write_info(png, info);

  std::array<uint8_t, kWidth * 3> row{};
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const uint32_t pixel = fb[y * kWidth + x];
      row[x * 3 + 0] = static_cast<uint8_t>(pixel >> 16);
      row[x * 3 + 1] = static_cast<uint8_t>(pixel >> 8);
      row[x * 3 + 2] = static_cast<uint8_t>(pixel);
    }
    png_write_row(png, row.data());
  }
  png_write_end(png, nullptr);
  png_destroy_write_struct(&png, &info);
  std::fclose(fp);
  return true;
}

void initializeInputs(VGbaTop &top) {
  top.clock = 0;
  top.reset = 1;
  top.io_resetN = 0;
  top.io_gbaOn = 0;
  top.io_cartFlash1m = 0;
  top.io_cartSaveEnable = 1;
  top.io_cartMaxAddr = 0;
  top.io_memoryRemap = 0;
  top.io_rom_readDone = 0;
  top.io_rom_readData = 0;
  top.io_rom_secondDword = 0;
  top.io_externalMem_writeData = 0;
  top.io_externalMem_done = 0;
  top.io_biosWrite_addr = 0;
  top.io_biosWrite_data = 0;
  top.io_biosWrite_write = 0;
  top.io_keypad = 0;
  top.io_analogTiltX = 0;
  top.io_analogTiltY = 0;
  top.io_cartGpioEnable = 0;
  top.io_solarIn = 0;
  top.io_tiltEnable = 0;
  top.io_rtc_timestampNew = 0;
  top.io_rtc_timestampIn = 0;
  top.io_rtc_timestampSaved = 0;
  top.io_rtc_savedTimeIn = 0;
  top.io_rtc_saveLoaded = 0;
  top.io_debugBus_addr = 0;
  top.io_debugBus_readNotWrite = 1;
  top.io_debugBus_access = 0;
  top.io_debugBus_writeData = 0;
  top.io_debugBus_written = 0;
}

void tick(VGbaTop &top, uint64_t *time) {
  top.clock = 0;
  top.eval();
  ++*time;
  top.clock = 1;
  top.eval();
  ++*time;
}

void loadBios(VGbaTop &top, const std::vector<uint8_t> &bios, uint64_t *time) {
  const size_t words = (bios.size() + 3) / 4;
  for (size_t i = 0; i < words && i < 4096; ++i) {
    top.io_biosWrite_addr = static_cast<uint16_t>(i);
    top.io_biosWrite_data = readLe32(bios, static_cast<uint32_t>(i * 4));
    top.io_biosWrite_write = 1;
    tick(top, time);
  }
  top.io_biosWrite_write = 0;
  top.io_biosWrite_addr = 0;
  top.io_biosWrite_data = 0;
  tick(top, time);
}

}  // namespace

int main(int argc, char **argv) {
  Options opts;
  if (!parseArgs(argc, argv, &opts)) {
    usage(argv[0]);
    return 2;
  }

  std::vector<uint8_t> rom;
  try {
    rom = loadFile(opts.rom);
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }

  std::vector<uint8_t> bios;
  if (opts.bios.empty()) {
    const char *defaultBiosPaths[] = {
        "samples/gba_bios.bin",
        "../gpsp/bios/open_gba_bios.bin",
    };
    for (const char *path : defaultBiosPaths) {
      if (fileExists(path)) {
        opts.bios = path;
        break;
      }
    }
  }
  if (!opts.bios.empty()) {
    try {
      bios = loadFile(opts.bios);
    } catch (const std::exception &e) {
      std::cerr << e.what() << "\n";
      return 1;
    }
    if (bios.size() > 16 * 1024) {
      std::cerr << "BIOS is larger than 16 KiB: " << opts.bios << "\n";
      return 1;
    }
  } else {
    std::cerr << "no BIOS provided and no default BIOS found; pass --bios gba_bios.bin\n";
    return 1;
  }

  // When both are provided, --cycles is a safety cap and --frames remains the
  // requested stopping condition.
  const uint64_t cycleLimit =
      opts.cycles != 0 ? opts.cycles : opts.frames * kMaxTicksPerRequestedFrame;
  const uint64_t targetFrames = opts.frames;

  VerilatedContext context;
  VGbaTop top{&context};
  initializeInputs(top);
  top.io_cartMaxAddr = static_cast<uint32_t>((rom.size() + 3) / 4);

  std::array<uint32_t, kWidth * kHeight> framebuffer{};
  std::array<uint8_t, kSaveMemoryBytes> saveMemory{};
  bool sawPixel = false;
  bool prevVblank = false;
  uint64_t pixelWriteCount = 0;
  uint64_t whitePixelWriteCount = 0;
  uint64_t nonWhitePixelWriteCount = 0;
  uint64_t lastPixelCycle = 0;
  uint64_t lastPixelFrame = 0;
  uint64_t lastNonWhitePixelCycle = 0;
  uint64_t lastNonWhitePixelFrame = 0;
  uint64_t bitmapDebugWriteCount = 0;
  uint64_t lastBitmapDebugWriteCycle = 0;
  uint64_t lastBitmapDebugWriteFrame = 0;
  uint64_t framesObserved = 0;
  uint64_t cyclesExecuted = 0;
  uint64_t simTime = 0;

  for (int i = 0; i < 8; ++i) tick(top, &simTime);
  if (!bios.empty()) {
    loadBios(top, bios, &simTime);
  }
  top.reset = 0;
  top.io_resetN = 1;
  top.io_gbaOn = 1;

  std::ofstream trace;
  uint64_t traceRows = 0;
  const bool traceEnabled = !opts.trace.empty();
  if (traceEnabled) {
    trace.open(opts.trace);
    trace << "cycle,valid,pc,instr,mixed,r0,r1,r2,r3,r4,r5,r6,r7,"
             "r8,r9,r10,r11,r12,r13,r14\n";
  }
  std::ofstream vblankLog;
  if (!opts.vblankLog.empty()) {
    vblankLog.open(opts.vblankLog);
    vblankLog << "cycle,frame,display,bitmap,pc,r1,r2,r3,r4,r7,r12,r13,r14,mem_state\n";
  }

  for (uint64_t cycle = 0; cycle < cycleLimit && !context.gotFinish(); ++cycle) {
    driveRomPort(top, rom);
    driveExternalMemory(top, saveMemory);
    tick(top, &simTime);
    cyclesExecuted = cycle + 1;

    const bool vblank = (top.io_debug_display & 0x1) != 0;
    if (vblank && !prevVblank) {
      ++framesObserved;
      if (vblankLog) {
        vblankLog << cycle << "," << framesObserved << ",0x" << std::hex
                  << top.io_debug_display << ",0x" << top.io_debug_bitmap
                  << ",0x" << top.io_debug_cpu_pc
                  << ",0x" << cpuReg(top, 1) << ",0x" << cpuReg(top, 2)
                  << ",0x" << cpuReg(top, 3) << ",0x" << cpuReg(top, 4)
                  << ",0x" << cpuReg(top, 7) << ",0x" << cpuReg(top, 12)
                  << ",0x" << cpuReg(top, 13) << ",0x" << cpuReg(top, 14)
                  << ",0x" << top.io_debug_mem << std::dec << "\n";
      }
    }
    prevVblank = vblank;

    if ((top.io_debug_bitmap & 0x1) != 0) {
      ++bitmapDebugWriteCount;
      lastBitmapDebugWriteCycle = cycle;
      lastBitmapDebugWriteFrame = framesObserved;
    }

    if (top.io_pixel_out_we) {
      const auto x = static_cast<unsigned>(top.io_pixel_out_x);
      const auto y = static_cast<unsigned>(top.io_pixel_out_y);
      if (x < kWidth && y < kHeight) {
        const auto rgb = rgb18ToRgb888(top.io_pixel_out_data);
        framebuffer[y * kWidth + x] = rgb;
        sawPixel = true;
        ++pixelWriteCount;
        lastPixelCycle = cycle;
        lastPixelFrame = framesObserved;
        if (rgb == 0xffffffu) {
          ++whitePixelWriteCount;
        } else {
          ++nonWhitePixelWriteCount;
          lastNonWhitePixelCycle = cycle;
          lastNonWhitePixelFrame = framesObserved;
        }
      }
    }

    if (traceEnabled && trace && top.io_trace_valid && cycle >= opts.traceStart &&
        (opts.traceLimit == 0 || traceRows < opts.traceLimit)) {
      trace << cycle << ",1,0x" << std::hex << top.io_trace_pc << ",0x"
            << top.io_trace_instr << ",0x" << top.io_trace_mixed << ",0x"
            << cpuReg(top, 0) << ",0x" << cpuReg(top, 1) << ",0x"
            << cpuReg(top, 2) << ",0x" << cpuReg(top, 3) << ",0x"
            << cpuReg(top, 4) << ",0x" << cpuReg(top, 5) << ",0x"
            << cpuReg(top, 6) << ",0x" << cpuReg(top, 7) << ",0x"
            << cpuReg(top, 8) << ",0x" << cpuReg(top, 9) << ",0x"
            << cpuReg(top, 10) << ",0x" << cpuReg(top, 11) << ",0x"
            << cpuReg(top, 12) << ",0x" << cpuReg(top, 13) << ",0x"
            << cpuReg(top, 14) << std::dec << "\n";
      ++traceRows;
    }
    if (opts.watchWriteAddr != UINT64_MAX && top.io_debug_bus_write &&
        cycle >= opts.watchStart &&
        top.io_debug_bus_addr >= opts.watchWriteAddr &&
        top.io_debug_bus_addr < opts.watchWriteAddr + opts.watchWriteSize) {
      std::cerr << "watch_write cycle=" << cycle << " addr=0x" << std::hex
                << top.io_debug_bus_addr << " data=0x" << top.io_debug_bus_writeData
                << " access=" << std::dec << static_cast<unsigned>(top.io_debug_bus_access)
                << " be=0x" << std::hex << static_cast<unsigned>(top.io_debug_bus_byteEnable)
                << " cpu_pc=0x" << top.io_debug_cpu_pc << " r1=0x" << cpuReg(top, 1)
                << " r2=0x" << cpuReg(top, 2)
                << " r3=0x" << cpuReg(top, 3)
                << " r4=0x" << cpuReg(top, 4)
                << " r7=0x" << cpuReg(top, 7)
                << " r12=0x" << cpuReg(top, 12)
                << " r13=0x" << cpuReg(top, 13)
                << " r14=0x" << cpuReg(top, 14)
                << " pc=0x" << top.io_trace_pc << " instr=0x" << top.io_trace_instr
                << " mixed=0x" << top.io_trace_mixed << std::dec << "\n";
    }
    if (opts.watchIwramPhysAddr != UINT64_MAX && top.io_debug_bus_write &&
        cycle >= opts.watchStart &&
        (top.io_debug_bus_addr >> 24) == 0x03) {
      const uint64_t phys = top.io_debug_bus_addr & 0x7fff;
      if (phys >= opts.watchIwramPhysAddr &&
          phys < opts.watchIwramPhysAddr + opts.watchIwramPhysSize) {
        std::cerr << "watch_iwram_phys_write cycle=" << cycle << " addr=0x"
                  << std::hex << top.io_debug_bus_addr << " phys=0x" << phys
                  << " data=0x" << top.io_debug_bus_writeData << " access="
                  << std::dec << static_cast<unsigned>(top.io_debug_bus_access)
                  << " be=0x" << std::hex << static_cast<unsigned>(top.io_debug_bus_byteEnable)
                  << " cpu_pc=0x" << top.io_debug_cpu_pc
                  << " r13=0x" << cpuReg(top, 13)
                  << " r14=0x" << cpuReg(top, 14) << std::dec << "\n";
      }
    }
    if (opts.watchReadAddr != UINT64_MAX && !top.io_debug_bus_write &&
        top.io_debug_bus_done && cycle >= opts.watchStart &&
        top.io_debug_bus_addr >= opts.watchReadAddr &&
        top.io_debug_bus_addr < opts.watchReadAddr + opts.watchReadSize) {
      std::cerr << "watch_read cycle=" << cycle << " addr=0x" << std::hex
                << top.io_debug_bus_addr << " data=0x" << top.io_debug_bus_readData
                << " access=" << std::dec << static_cast<unsigned>(top.io_debug_bus_access)
                << " be=0x" << std::hex << static_cast<unsigned>(top.io_debug_bus_byteEnable)
                << " cpu_pc=0x" << top.io_debug_cpu_pc << " r1=0x" << cpuReg(top, 1)
                << " r2=0x" << cpuReg(top, 2)
                << " r3=0x" << cpuReg(top, 3)
                << " r4=0x" << cpuReg(top, 4)
                << " r7=0x" << cpuReg(top, 7)
                << " r12=0x" << cpuReg(top, 12)
                << " r13=0x" << cpuReg(top, 13)
                << " r14=0x" << cpuReg(top, 14)
                << " pc=0x" << top.io_trace_pc << " instr=0x" << top.io_trace_instr
                << " mixed=0x" << top.io_trace_mixed << std::dec << "\n";
    }
    if (opts.watchPcAddr != UINT64_MAX && cycle >= opts.watchStart &&
        top.io_debug_cpu_pc >= opts.watchPcAddr &&
        top.io_debug_cpu_pc < opts.watchPcAddr + opts.watchPcSize) {
      std::cerr << "watch_pc cycle=" << cycle << " cpu_pc=0x" << std::hex
                << top.io_debug_cpu_pc << " r1=0x" << cpuReg(top, 1)
                << " r2=0x" << cpuReg(top, 2)
                << " r3=0x" << cpuReg(top, 3)
                << " r4=0x" << cpuReg(top, 4)
                << " r7=0x" << cpuReg(top, 7)
                << " r12=0x" << cpuReg(top, 12)
                << " r13=0x" << cpuReg(top, 13)
                << " r14=0x" << cpuReg(top, 14) << " bus_addr=0x"
                << top.io_debug_bus_addr << " bus_write=" << std::dec
                << static_cast<int>(top.io_debug_bus_write) << std::hex
                << " bus_data=0x" << top.io_debug_bus_writeData
                << " mem_state=0x" << top.io_debug_mem << std::dec << "\n";
    }

    if (targetFrames != 0 && framesObserved >= targetFrames) {
      break;
    }
  }

  if (!opts.screenshot.empty()) {
    if (!sawPixel) {
      std::cerr << "not writing screenshot: no pixel_out_we events observed\n";
    } else if (!writePng(opts.screenshot, framebuffer)) {
      std::cerr << "failed to write PNG: " << opts.screenshot << "\n";
      return 1;
    }
  }

  std::ofstream state(opts.state);
  if (!state) {
    std::cerr << "failed to write state: " << opts.state << "\n";
    return 1;
  }
  state << "{\n"
        << "  \"rom\": \"" << opts.rom << "\",\n"
        << "  \"bios\": \"" << opts.bios << "\",\n"
        << "  \"rom_bytes\": " << rom.size() << ",\n"
        << "  \"bios_bytes\": " << bios.size() << ",\n"
        << "  \"cycles_requested\": " << cycleLimit << ",\n"
        << "  \"cycles_executed\": " << cyclesExecuted << ",\n"
        << "  \"frames_requested\": " << opts.frames << ",\n"
        << "  \"frames_observed\": " << framesObserved << ",\n"
        << "  \"trace_start\": " << opts.traceStart << ",\n"
        << "  \"trace_rows\": " << traceRows << ",\n"
        << "  \"pixels_observed\": " << (sawPixel ? "true" : "false") << ",\n"
        << "  \"pixel_write_count\": " << pixelWriteCount << ",\n"
        << "  \"white_pixel_write_count\": " << whitePixelWriteCount << ",\n"
        << "  \"nonwhite_pixel_write_count\": " << nonWhitePixelWriteCount << ",\n"
        << "  \"last_pixel_cycle\": " << lastPixelCycle << ",\n"
        << "  \"last_pixel_frame\": " << lastPixelFrame << ",\n"
        << "  \"last_nonwhite_pixel_cycle\": " << lastNonWhitePixelCycle << ",\n"
        << "  \"last_nonwhite_pixel_frame\": " << lastNonWhitePixelFrame << ",\n"
        << "  \"bitmap_debug_write_count\": " << bitmapDebugWriteCount << ",\n"
        << "  \"last_bitmap_debug_write_cycle\": " << lastBitmapDebugWriteCycle << ",\n"
        << "  \"last_bitmap_debug_write_frame\": " << lastBitmapDebugWriteFrame << ",\n"
        << "  \"rom_read_enable\": " << (top.io_rom_readEna ? "true" : "false") << ",\n"
        << "  \"rom_read_addr\": " << top.io_rom_readAddr << ",\n"
        << "  \"debug_irq\": " << top.io_debug_irq << ",\n"
        << "  \"debug_system\": " << top.io_debug_system << ",\n"
        << "  \"debug_dma\": " << top.io_debug_dma << ",\n"
        << "  \"debug_display\": " << top.io_debug_display << ",\n"
        << "  \"debug_bitmap\": " << top.io_debug_bitmap << ",\n"
        << "  \"debug_obj\": " << top.io_debug_obj << ",\n"
        << "  \"debug_mem\": " << top.io_debug_mem << ",\n"
        << "  \"debug_cpu_pc\": " << top.io_debug_cpu_pc << ",\n"
        << "  \"debug_cpu_r0\": " << cpuReg(top, 0) << ",\n"
        << "  \"debug_cpu_r1\": " << cpuReg(top, 1) << ",\n"
        << "  \"debug_cpu_r2\": " << cpuReg(top, 2) << ",\n"
        << "  \"debug_cpu_r3\": " << cpuReg(top, 3) << ",\n"
        << "  \"debug_cpu_r4\": " << cpuReg(top, 4) << ",\n"
        << "  \"debug_cpu_r5\": " << cpuReg(top, 5) << ",\n"
        << "  \"debug_cpu_r6\": " << cpuReg(top, 6) << ",\n"
        << "  \"debug_cpu_r7\": " << cpuReg(top, 7) << ",\n"
        << "  \"debug_cpu_r8\": " << cpuReg(top, 8) << ",\n"
        << "  \"debug_cpu_r9\": " << cpuReg(top, 9) << ",\n"
        << "  \"debug_cpu_r10\": " << cpuReg(top, 10) << ",\n"
        << "  \"debug_cpu_r11\": " << cpuReg(top, 11) << ",\n"
        << "  \"debug_cpu_r12\": " << cpuReg(top, 12) << ",\n"
        << "  \"debug_cpu_r13\": " << cpuReg(top, 13) << ",\n"
        << "  \"debug_cpu_r14\": " << cpuReg(top, 14) << ",\n"
        << "  \"debug_cpu_mixed\": " << top.io_trace_mixed << ",\n"
        << "  \"trace_pc\": " << top.io_trace_pc << ",\n"
        << "  \"trace_instr\": " << top.io_trace_instr << "\n"
        << "}\n";

  if (targetFrames != 0 && framesObserved < targetFrames) {
    std::cerr << "requested " << targetFrames << " frame(s), observed "
              << framesObserved << " before cycle limit " << cycleLimit << "\n";
    return 4;
  }

  return sawPixel || opts.screenshot.empty() ? 0 : 3;
}
