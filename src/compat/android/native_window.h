#pragma once
#include <cstdint>
struct ANativeWindow { int w, h; };
inline int ANativeWindow_getWidth(ANativeWindow *a) { return a->w; }
inline int ANativeWindow_getHeight(ANativeWindow *a) { return a->h; }
inline void ANativeWindow_release(ANativeWindow *) {}
inline void ANativeWindow_acquire(ANativeWindow *) {}
