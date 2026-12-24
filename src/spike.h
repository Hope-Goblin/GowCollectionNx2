// What happened during the current picture, for the "hitch" lines of the log: time by cause, the longest single one, and
// the processor time of the three busy threads. Cheap enough to be always on.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
namespace vt::spike {
enum Kind { file, decode, save, queue, shader, image, resize, kinds };
void add(Kind k, uint64_t ns);
void thread(const char *name); // called by the thread itself when it starts
std::string text();            // since the last next()
void next();
struct Timer {
    Kind k;
    uint64_t t0;
    explicit Timer(Kind k);
    ~Timer();
};
}
