#ifndef GAUNTLET_H
#define GAUNTLET_H

// Minimal declarations for Gauntlet Legends (USA) mods. Game functions are named as in
// syms/gauntlet.syms.toml: libultra names where known, func_<segment>_<address> elsewhere.

typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;

typedef long Mtx_t[4][4];
typedef union { Mtx_t m; long long force_structure_alignment; } Mtx;

// libultra (gu)
void guPerspectiveF(float mf[4][4], u16* perspNorm, float fovy, float aspect, float near, float far, float scale);
void guPerspective(Mtx* m, u16* perspNorm, float fovy, float aspect, float near, float far, float scale);
void guMtxIdentF(float mf[4][4]);
void guMtxF2L(float mf[4][4], Mtx* m);

// Game runtime functions available to mods (RECOMP_IMPORT("*", ...))
#include "modding.h"
RECOMP_IMPORT("*", void* recomp_alloc(unsigned long size));
RECOMP_IMPORT("*", void recomp_free(void* ptr));
RECOMP_IMPORT("*", void recomp_print(const char* text));          // writes to the game log (log.txt)
RECOMP_IMPORT("*", void recomp_puts(const char* text, u32 length));

#endif
