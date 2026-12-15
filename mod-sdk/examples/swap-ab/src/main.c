// Example mod: swaps the A and B buttons on every controller.
//
// The main loop (func_game_E0002B14_2714) reads the controllers with osContGetReadData into a global
// array of OSContPad and right after calls func_game_E000A0F0_9CF0, which turns the buttons into game input.
// A hook on that function runs before it, so changing the array there changes what the game sees.
#include "gauntlet.h"

typedef struct {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 error;
} OSContPad;

#define CONT_PADS ((volatile OSContPad*)0xE00EA070)   // 4 entries, 6 bytes each
#define A_BUTTON 0x8000
#define B_BUTTON 0x4000

RECOMP_HOOK("func_game_E000A0F0_9CF0") void swap_a_b(void) {
    for (int i = 0; i < 4; i++) {
        u16 b = CONT_PADS[i].button;
        u16 swapped = b & ~(A_BUTTON | B_BUTTON);
        if (b & A_BUTTON) swapped |= B_BUTTON;
        if (b & B_BUTTON) swapped |= A_BUTTON;
        CONT_PADS[i].button = swapped;
    }
}
