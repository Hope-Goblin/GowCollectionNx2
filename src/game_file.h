// gameN.bin: the game's own code, made on each player's PC from their own copy. The port's program holds none of it.
// File: gf_file, the image (it starts with a gf_head), and the places in it that hold an address, as 32-bit offsets.
#pragma once
#include "arc_host.h"
#define GF_ABI 1 // goes up whenever the port and a game file made before no longer fit together
struct gf_mod {
    const char *name;
    arc_func **tab;
    const uint32_t *lo, *n;
    const arc_func_entry *(*get_table)(unsigned *);
    const arc_segment *(*get_segments)(unsigned *);
    const arc_module_info *(*get_module)(void);
};
struct gf_head {
    uint8_t **mem;
    const arc_host_api **host;
    struct gf_mod mod[3];
};
struct gf_file {
    char magic[8]; // GOWGAME\0
    uint32_t abi, game;
    uint64_t size, relocs, sum, zero[3];
};
