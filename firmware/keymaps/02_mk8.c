#include "keymap_def.h"

KEYMAP("MK8") {
    LSTICK(W, UP),
    LSTICK(A, LEFT),
    LSTICK(S, DOWN),
    LSTICK(D, RIGHT),

    BTN(J, A),
    BTN(K, B),
    BTN(SEMICOLON, L), // DE layout: ö
    BTN(SHIFT_LEFT, L),
    BTN(SHIFT_RIGHT, L),
    BTN(SPACE, ZR),
    BTN(CAPS_LOCK, ZR),
    BTN(L, X),
    BTN(T, ZL),

    BTN(BACKSPACE, PLUS),
    BTN(ESCAPE, MINUS),
};
