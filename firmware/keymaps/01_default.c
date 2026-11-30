#include "keymap_def.h"

// Key names are US HID positions; comments give the DE layout label where it differs
KEYMAP("Default") {
    LSTICK(W, UP),
    LSTICK(A, LEFT),
    LSTICK(S, DOWN),
    LSTICK(D, RIGHT),

    RSTICK(ARROW_UP, UP),
    RSTICK(ARROW_LEFT, LEFT),
    RSTICK(ARROW_DOWN, DOWN),
    RSTICK(ARROW_RIGHT, RIGHT),

    BTN(L, A),
    BTN(K, B),
    BTN(I, X),
    BTN(J, Y),
    BTN(U, L),
    BTN(O, R),
    BTN(Y, ZL), // DE layout: Z
    BTN(P, ZR),
    BTN(BRACKET_RIGHT, PLUS), // DE layout: +
    BTN(SLASH, MINUS),        // DE layout: -
    BTN(X, LSTICK),
    BTN(COMMA, RSTICK),
    BTN(ESCAPE, HOME),
};
