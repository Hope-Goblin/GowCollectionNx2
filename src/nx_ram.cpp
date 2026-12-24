#include "nx_ram.h"
#include "nx.h"
#include "spike.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <unistd.h>
namespace nxp::ram {
namespace {
constexpr size_t kBlock = 512u << 10, kLargest = 1600u << 20;
struct Archive {
    int fd = -1; // its own: the game's keep their positions
    int64_t size = 0;
    size_t blocks = 0;
    uint8_t *p = nullptr;
    std::unique_ptr<std::atomic<uint8_t>[]> state; // 0 not read, 1 being read, 2 here
    std::atomic<size_t> next{0};                   // where the game read last: what follows comes first
    std::atomic<int> waiting{0};                   // the game wants something now
    std::mutex m, card;
    std::condition_variable cv;
    std::atomic<uint64_t> hits{0}, misses{0};

    bool load(size_t b) { // true when it is here
        {
            std::unique_lock<std::mutex> l(m);
            cv.wait(l, [&] { return state[b] != 1; });
            if (state[b] == 2) return true;
            state[b] = 1;
        }
        const int64_t at = (int64_t)(b * kBlock);
        const size_t want = (size_t)std::min<int64_t>(kBlock, size - at);
        size_t got = 0;
        {
            // whole pages of a block nobody else touches yet: the file system may take them while it reads
            const std::lock_guard<std::mutex> c(card);
            if (::lseek(fd, (off_t)at, SEEK_SET) == (off_t)at)
                while (got < want) {
                    const ssize_t r = ::read(fd, p + at + got, want - got);
                    if (r <= 0) break;
                    got += (size_t)r;
                }
        }
        {
            const std::lock_guard<std::mutex> l(m);
            state[b].store(got == want ? 2 : 0, std::memory_order_release);
        }
        cv.notify_all();
        return got == want;
    }
    void ahead() {
        const auto t0 = std::chrono::steady_clock::now();
        size_t from = 0, near = SIZE_MAX, run = 0;
        for (;;) {
            while (waiting) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            const size_t n = next;
            if (n != near) near = n, run = 0;
            size_t b = SIZE_MAX;
            while (run < 48 && near + run < blocks) { // up to 24 MB after the last read
                const size_t k = near + run++;
                if (!state[k]) { b = k; break; }
            }
            if (b == SIZE_MAX) {
                while (from < blocks && state[from]) from++;
                if (from == blocks) break;
                b = from;
            }
            if (!load(b)) { vt::logf("ram: a block could not be read ahead (%zu)", b); return; }
        }
        vt::logf("ram: the whole archive is in memory (%lld MB) after %.1f s; %llu reads were already here, %llu waited", (long long)(size >> 20),
                 std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), (unsigned long long)hits, (unsigned long long)misses);
    }
};
std::mutex g_m;
std::map<std::string, std::unique_ptr<Archive>> g_all;
std::atomic<Archive *> g_by_fd[1024];
Archive *of(int fd) { return fd >= 0 && fd < 1024 ? g_by_fd[fd].load(std::memory_order_acquire) : nullptr; }
}
void attach(int fd, const std::string &path) {
    // a gigabyte is the game's own memory and the GPU's images take up to another: only with plenty beyond that
    static const bool off = std::getenv("NO_RAM") || memory_mb() < 5000;
    if (off || fd < 0 || fd >= 1024 || path.size() < 6 || path.compare(path.size() - 6, 6, ".psarc")) return;
    const std::lock_guard<std::mutex> l(g_m);
    auto &a = g_all[path];
    if (!a) {
        a = std::make_unique<Archive>();
        const int own = ::open(path.c_str(), O_RDONLY);
        const int64_t size = own >= 0 ? (int64_t)::lseek(own, 0, SEEK_END) : -1;
        void *mem = size > 0 && size <= (int64_t)kLargest ? std::malloc((size_t)size + kBlock + 0x1000) : nullptr;
        if (!mem) {
            if (own >= 0) ::close(own);
            vt::logf("ram: %s stays on the card (%lld bytes)", path.c_str(), (long long)size);
            return;
        }
        a->fd = own, a->size = size, a->blocks = (size_t)((size + (int64_t)kBlock - 1) / (int64_t)kBlock);
        a->p = reinterpret_cast<uint8_t *>(((uintptr_t)mem + 0xFFF) & ~(uintptr_t)0xFFF);
        a->state = std::make_unique<std::atomic<uint8_t>[]>(a->blocks);
        vt::spawn_detached([x = a.get()] { x->ahead(); }, "read ahead");
    }
    if (a->p) g_by_fd[fd].store(a.get(), std::memory_order_release);
}
void detach(int fd) { if (fd >= 0 && fd < 1024) g_by_fd[fd] = nullptr; }
bool has(int fd) { return of(fd) != nullptr; }
ssize_t read(int fd, void *to, size_t n, int64_t off) {
    Archive *a = of(fd);
    if (!a || off < 0) return -1;
    if (off >= a->size) return 0;
    n = (size_t)std::min<int64_t>((int64_t)n, a->size - off);
    const size_t first = (size_t)off / kBlock, last = n ? ((size_t)off + n - 1) / kBlock : first;
    bool waited = false;
    for (size_t b = first; b <= last; b++)
        if (a->state[b].load(std::memory_order_acquire) != 2) {
            waited = true;
            a->waiting++;
            const bool ok = a->load(b);
            a->waiting--;
            if (!ok) return -1;
        }
    (waited ? a->misses : a->hits)++;
    a->next.store(last + 1, std::memory_order_relaxed);
    std::memcpy(to, a->p + off, n);
    return (ssize_t)n;
}
}
