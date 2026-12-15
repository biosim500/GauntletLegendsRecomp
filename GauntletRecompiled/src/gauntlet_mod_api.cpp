// Game functions that mods can call through RECOMP_IMPORT("*", ...), declared in mod-sdk/include/gauntlet.h.
#include <cstdio>

#include "recomp.h"
#include "librecomp/overlays.hpp"
#include "librecomp/helpers.hpp"
#include "gauntlet.h"

// void recomp_puts(const char* text, u32 length): writes text to the log.
extern "C" void recomp_puts(uint8_t* rdram, recomp_context* ctx) {
    PTR(char) text = _arg<0, PTR(char)>(rdram, ctx);
    u32 length = _arg<1, u32>(rdram, ctx);
    for (u32 i = 0; i < length; i++) fputc(MEM_B(i, (gpr)text), stdout);
    fflush(stdout);
}

// void recomp_print(const char* text): writes a zero-terminated text to the log.
extern "C" void recomp_print(uint8_t* rdram, recomp_context* ctx) {
    PTR(char) text = _arg<0, PTR(char)>(rdram, ctx);
    for (u32 i = 0; i < 4096; i++) {
        char c = MEM_B(i, (gpr)text);
        if (c == '\0') break;
        fputc(c, stdout);
    }
    fflush(stdout);
}

void gauntlet::register_mod_api() {
    recomp::overlays::register_base_export("recomp_puts", recomp_puts);
    recomp::overlays::register_base_export("recomp_print", recomp_print);
}
