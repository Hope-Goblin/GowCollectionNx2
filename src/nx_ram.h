// The game's archive in memory. The console leaves this program some 8 GB, and the archive is well under one: a thread reads
// it ahead while the menus are up, and whatever the game asks for before that is read first. Nothing waits for the card later.
#pragma once
#include <cstdint>
#include <string>
#include <sys/types.h>
namespace nxp::ram {
void attach(int fd, const std::string &path); // after opening it: does nothing for files that are not archives
void detach(int fd);                          // before closing it
bool has(int fd);
ssize_t read(int fd, void *to, size_t n, int64_t off); // only when has(fd); -1: read the file itself
}
