// Switch 2 (kaiHEN, libounce) platform layer of the runtime.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
extern "C" {
#include "arc_abi.h"
}
namespace vt {
void logf(const char *fmt, ...);
void log_flush();
void spawn_detached(std::function<void()> fn, const char *name);
}
namespace nxp {
void boot_mark(const char *what); // boot.txt: written and closed at once, so a killed process still leaves it
const std::string &root();        // /switch/gow-nx-sw2
unsigned memory_mb();              // what the console gives this program
uint8_t *guest_window();          // base such that base + 0x80000000..0xBFFFFFFF is memory
[[noreturn]] void hard_exit(int code);
bool closing_fault();              // something broke while the program was already closing: does not return then. False otherwise
struct StaticModule {
    const char *name;
    int (*bind)(const void *api, uint8_t *guest_mem);
    const arc_func_entry *(*get_table)(unsigned *count);
    const arc_segment *(*get_segments)(unsigned *count);
    const arc_module_info *(*get_module)(void);
};
const StaticModule *find_module(const char *name);
bool shader_info(uint64_t gxp_hash, uint32_t &sampled); // shaders.pak (gxm_dk.cpp)
}
