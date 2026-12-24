// Forced into every runtime file of the Switch 2 build, after plat.h.
#pragma once
#include <switch.h>
#include <cmath>
#include <functional>
#include <unistd.h>
#ifndef PRIO_PROCESS
#define PRIO_PROCESS 0
#endif
inline int setpriority(int, int, int) { return 0; }
// 31.25 MHz system tick: cntpct_el0 (kaiHEN ends the program on a cntvct_el0 read)
inline unsigned long long vt_now_ns() { return armTicksToNs(armGetSystemTick()); }
namespace nxp { [[noreturn]] void hard_exit(int code); }
[[noreturn]] inline void nx_exit_(int c) { nxp::hard_exit(c); }
#define _exit nx_exit_
extern "C" ssize_t pread(int fd, void *buf, size_t n, off_t off);
extern "C" ssize_t pwrite(int fd, const void *buf, size_t n, off_t off);
#include <ctime>
inline time_t nx_timegm(struct tm *tm) { // newlib has none: days since 1970 by the civil calendar
    int y = tm->tm_year + 1900, m = tm->tm_mon + 1;
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400), doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + tm->tm_mday - 1;
    return (time_t)(era * 146097 + (long)(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468) * 86400 + tm->tm_hour * 3600 + tm->tm_min * 60 + tm->tm_sec;
}
#define timegm nx_timegm
