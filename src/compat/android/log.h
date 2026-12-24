#pragma once
#include <cstdio>
#define ANDROID_LOG_INFO 4
#define ANDROID_LOG_ERROR 6
inline int __android_log_write(int, const char *, const char *m) { std::fputs(m, stderr); std::fputc('\n', stderr); return 0; }
#define __android_log_print(l, t, ...) std::fprintf(stderr, __VA_ARGS__)
