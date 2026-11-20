#include "keymap.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "class/hid/hid.h"
#include "pico/time.h"
#include "settings.h"

#define STICK_FULL 127
#define REFLICK_NEUTRAL_US 20000 // > 1 game frame (16.7 ms) so the game samples the neutral at least once

extern const keymap_t *const keymaps[];
extern const uint8_t keymap_count;

static uint8_t active;
static uint8_t selected_slot; // 1-based, 0 = no selection since last keymap_take_selected()

static void log_active(void) {
    printf("keymap: %u %s\n", active + 1, keymaps[active]->name);
}

void keymap_init(void) {
    uint8_t idx = settings_load_keymap();
    active = idx < keymap_count ? idx : 0;
    log_active();
}

static void select_keymap(uint8_t idx) {
    if (idx >= keymap_count) return;
    selected_slot = idx + 1;
    if (idx == active) return;
    active = idx;
    log_active();
    settings_save_keymap(idx);
}

uint8_t keymap_take_selected(void) {
    uint8_t slot = selected_slot;
    selected_slot = 0;
    return slot;
}

// Neutral only while a digit is part of the chord, so Ctrl/Shift stay usable as game keys
static bool handle_hotkey(const keyset_t *keys) {
    static uint16_t prev_digits;
    uint16_t digits = 0;
    for (uint8_t i = 0; i < KEYMAP_SLOTS; i++) {
        if (keyset_has(keys, HID_KEY_1 + i)) digits |= 1u << i; // HID_KEY_1..9 then HID_KEY_0
    }
    uint16_t pressed = digits & ~prev_digits;
    prev_digits = digits;

    bool ctrl = keyset_has(keys, HID_KEY_CONTROL_LEFT) || keyset_has(keys, HID_KEY_CONTROL_RIGHT);
    bool shift = keyset_has(keys, HID_KEY_SHIFT_LEFT) || keyset_has(keys, HID_KEY_SHIFT_RIGHT);
    if (!(ctrl && shift && digits)) return false;
    for (uint8_t i = 0; i < KEYMAP_SLOTS; i++) {
        if (pressed & (1u << i)) select_keymap(i);
    }
    return true;
}

static uint8_t cancel_opposites(uint8_t dir) {
    if ((dir & PAD_DIR_UP) && (dir & PAD_DIR_DOWN)) dir &= (uint8_t)~(PAD_DIR_UP | PAD_DIR_DOWN);
    if ((dir & PAD_DIR_LEFT) && (dir & PAD_DIR_RIGHT)) dir &= (uint8_t)~(PAD_DIR_LEFT | PAD_DIR_RIGHT);
    return dir;
}

typedef struct {
    int x, y;
} vec_t;

// Every pressed key adds one unit vector, so cardinal + adjacent diagonal key lands halfway between (16 directions)
static void add_dir(vec_t *v, uint8_t dir) {
    int dx = ((dir & PAD_DIR_RIGHT) ? 1 : 0) - ((dir & PAD_DIR_LEFT) ? 1 : 0);
    int dy = ((dir & PAD_DIR_UP) ? 1 : 0) - ((dir & PAD_DIR_DOWN) ? 1 : 0);
    int unit = (dx && dy) ? 181 : 256; // 256/sqrt(2)
    v->x += dx * unit;
    v->y += dy * unit;
}

static void vec_to_stick(vec_t v, int mag, int8_t *x, int8_t *y) {
    if (!v.x && !v.y) {
        *x = *y = 0;
        return;
    }
    float len = sqrtf((float)v.x * v.x + (float)v.y * v.y);
    *x = (int8_t)(v.x * mag / len);
    *y = (int8_t)(v.y * mag / len);
}

typedef struct {
    int8_t sign;
    uint64_t since;
} ramp_t;

static int8_t ramp_axis(ramp_t *r, int8_t v, uint64_t now, uint32_t ramp_us, int32_t start_pct) {
    int8_t sign = (int8_t)((v > 0) - (v < 0));
    if (sign != r->sign) {
        r->sign = sign;
        r->since = now;
    }
    uint64_t t = now - r->since;
    if (!sign || t >= ramp_us) return v;
    int32_t pct = start_pct + (100 - start_pct) * (int32_t)t / (int32_t)ramp_us;
    return (int8_t)(v * pct / 100);
}

// First key change opens a window; everything changing inside it is applied together, so chord order doesn't matter
static const keyset_t *buffer_keys(const keyset_t *keys) {
    static keyset_t applied;
    static bool pending;
    static uint64_t deadline;
    uint32_t buffer_us = keymaps[active]->input_buffer_ms * 1000u;
    uint64_t now = time_us_64();
    if (!buffer_us) {
        applied = *keys;
        pending = false;
    } else if (pending) {
        if (now >= deadline) {
            applied = *keys;
            pending = false;
        }
    } else if (memcmp(keys, &applied, sizeof applied) != 0) {
        pending = true;
        deadline = now + buffer_us;
    }
    return &applied;
}

void keymap_apply(const keyset_t *raw_keys, pad_state_t *pad) {
    const keyset_t *keys = buffer_keys(raw_keys);
    if (handle_hotkey(keys)) {
        *pad = (pad_state_t){0};
        return;
    }

    uint16_t buttons = 0;
    uint8_t dpad = 0;
    vec_t lvec = {0}, rvec = {0};
    uint8_t tilt = 0;
    bool follow = false, reflick = false;

    const keymap_entry_t *e = keymaps[active]->entries;
    for (const keymap_entry_t *end = e + KEYMAP_MAX_ENTRIES; e < end && e->usage; e++) {
        if (!keyset_has(keys, e->usage)) continue;
        switch (e->action) {
            case ACT_BUTTON: buttons |= e->arg; break;
            case ACT_DPAD: dpad |= (uint8_t)e->arg; break;
            case ACT_LSTICK: add_dir(&lvec, (uint8_t)e->arg); break;
            case ACT_RSTICK: add_dir(&rvec, (uint8_t)e->arg); break;
            case ACT_HALF_TILT: if (e->arg > tilt) tilt = (uint8_t)e->arg; break;
            case ACT_RSTICK_FOLLOW: follow = true; break;
            case ACT_LSTICK_REFLICK: reflick = true; break;
        }
    }
    // Left stick released while following: a held run direction plus C-stick would read as a dash attack in SSBU
    if (follow) {
        rvec.x += lvec.x;
        rvec.y += lvec.y;
        lvec = (vec_t){0};
    }

    // SSBU rolls / spot dodge need a fresh sideways / down flick inside the shield; a direction held from before would just stop
    uint64_t now = time_us_64();
    static bool prev_reflick;
    static uint64_t reflick_until;
    if (reflick && !prev_reflick && (lvec.x || lvec.y < 0)) reflick_until = now + REFLICK_NEUTRAL_US;
    prev_reflick = reflick;
    if (now < reflick_until) lvec = (vec_t){0};

    pad->buttons = buttons;
    pad->dpad = cancel_opposites(dpad);
    vec_to_stick(lvec, tilt ? tilt : STICK_FULL, &pad->lx, &pad->ly);
    vec_to_stick(rvec, STICK_FULL, &pad->rx, &pad->ry);

    static ramp_t ramp_x, ramp_y;
    uint32_t ramp_us = keymaps[active]->lstick_ramp_ms * 1000u;
    if (ramp_us) {
        int32_t start = keymaps[active]->lstick_ramp_start_pct;
        pad->lx = ramp_axis(&ramp_x, pad->lx, now, ramp_us, start);
        pad->ly = ramp_axis(&ramp_y, pad->ly, now, ramp_us, start);
    }
}
