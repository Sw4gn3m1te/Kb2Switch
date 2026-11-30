// Only for files in firmware/keymaps/
#ifndef KEYMAP_DEF_H_
#define KEYMAP_DEF_H_

#include "class/hid/hid.h"
#include "keymap.h"

#ifndef KEYMAP_ID
#error "KEYMAP_ID is set by CMake for files in firmware/keymaps/"
#endif

// Key names are HID_KEY_* without prefix (W, SPACE, SHIFT_LEFT, ARROW_UP, ...), see class/hid/hid.h
#define BTN(key, btn)    {HID_KEY_##key, ACT_BUTTON, PAD_BTN_##btn}
#define DPAD(key, dir)   {HID_KEY_##key, ACT_DPAD, PAD_DIR_##dir}
#define LSTICK(key, dir) {HID_KEY_##key, ACT_LSTICK, PAD_DIR_##dir}
#define LSTICK_DIAG(key, dir1, dir2) {HID_KEY_##key, ACT_LSTICK, PAD_DIR_##dir1 | PAD_DIR_##dir2}
#define LSTICK_REFLICK(key) {HID_KEY_##key, ACT_LSTICK_REFLICK, 0}
#define RSTICK(key, dir) {HID_KEY_##key, ACT_RSTICK, PAD_DIR_##dir}
#define TILT(key, percent) {HID_KEY_##key, ACT_HALF_TILT, ((percent) * 127 + 50) / 100}
#define HALF_TILT(key)   TILT(key, 50)
#define RSTICK_FOLLOW(key) {HID_KEY_##key, ACT_RSTICK_FOLLOW, 0}
// Tilt with the magnitude from .tilt1_pct / .tilt2_pct, editable at runtime in .editable keymaps
#define TILT1(key) {HID_KEY_##key, ACT_TILT_PARAM, 0}
#define TILT2(key) {HID_KEY_##key, ACT_TILT_PARAM, 1}

// Fixed-size table so the count needs no trailer macro; zeroed tail slots terminate it
// Optional keymap_t fields as designated initializers: KEYMAP("SSBU", .lstick_ramp_ms = 20)
#define KEYMAP(display_name, ...)                                                              \
    static const keymap_entry_t keymap_entries[KEYMAP_MAX_ENTRIES];                           \
    const keymap_t KEYMAP_ID = {.name = display_name, .entries = keymap_entries, __VA_ARGS__}; \
    static const keymap_entry_t keymap_entries[KEYMAP_MAX_ENTRIES] =

#endif
