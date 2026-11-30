#include "keymap_def.h"

// Same as 03_ssbu.c, but the values below can be tuned live: Ctrl+Shift+Enter toggles edit mode (see ARCHITECTURE.md)
KEYMAP("SSBU_custom", .editable = true,
       .lstick_ramp_ms = 15, .lstick_ramp_start_pct = 20, .input_buffer_ms = 5,
       .tilt1_pct = 65,  // "Jab Tilt%" on the display
       .tilt2_pct = 65)  // "Tilt Mod%"
{
    LSTICK(W, UP),
    LSTICK(A, LEFT),
    LSTICK(S, DOWN),
    LSTICK(D, RIGHT),
    LSTICK_DIAG(Q, UP, LEFT),
    LSTICK_DIAG(E, UP, RIGHT),
    LSTICK_DIAG(C, DOWN, RIGHT),
    LSTICK_DIAG(Z, DOWN, LEFT), // DE layout: Y

    // Same key twice: A press with tilted left stick = tilt attack
    BTN(J, A),
    TILT1(J),
    TILT2(EUROPE_2), // NUBS, DE layout: <

    BTN(K, B),
    BTN(I, X),
    BTN(O, Y),
    BTN(SPACE, Y),
    BTN(H, L),
    BTN(P, ZR),
    BTN(CAPS_LOCK, ZR),

    BTN(SHIFT_LEFT, ZL),
    BTN(SHIFT_RIGHT, ZL),
    BTN(SEMICOLON, ZL), // DE layout: ö
    LSTICK_REFLICK(SHIFT_LEFT),
    LSTICK_REFLICK(SHIFT_RIGHT),
    LSTICK_REFLICK(SEMICOLON),

    RSTICK_FOLLOW(L),

    BTN(ESCAPE, PLUS),
    BTN(BACKSPACE, MINUS),
};
