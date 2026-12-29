#pragma once
#include "arc_host.h"
namespace nxp {
struct ThumbHost {
    uint8_t *mem;                                     // the game's memory
    arc_func (*find)(uint32_t addr);                  // the translated function at an address, or null
    bool (*import)(arc_ctx *, uint32_t stub);         // a call to the system; false when there is no such stub
    void (*stop)(arc_ctx *, uint32_t pc, const char *why); // does not return
};
void thumb_setup(const ThumbHost &);
void thumb_run(arc_ctx *, uint32_t addr); // one function of the game, until it returns
}
