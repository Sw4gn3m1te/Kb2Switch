#include "keymap.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "class/hid/hid.h"
#include "pico/time.h"
#include "settings.h"

#define STICK_FULL 127
#define REFLICK_NEUTRAL_US 20000 // > 1 game frame (16.7 ms) so the game samples the neutral at least once
#define REPEAT_DELAY_US 400000   // edit mode: holding up/down repeats after this...
#define REPEAT_RATE_US 50000     // ...at this interval

const tuning_param_t tuning_params[TUNING_PARAM_COUNT] = {
    {"LS Ramp MS", offsetof(keymap_tuning_t, lstick_ramp_ms), 0, 255},
    {"LS RmpMin%", offsetof(keymap_tuning_t, lstick_ramp_start_pct), 0, 100},
    {"Buffer MS", offsetof(keymap_tuning_t, input_buffer_ms), 0, 255},
    {"Jab Tilt%", offsetof(keymap_tuning_t, tilt1_pct), 1, 100},
    {"Tilt Mod%", offsetof(keymap_tuning_t, tilt2_pct), 1, 100},
};

extern const keymap_t *const keymaps[];
extern const uint8_t keymap_count;

static uint8_t active;
static uint8_t selected_slot;   // 1-based, 0 = no selection since last keymap_take_selected()
static settings_t saved;        // what is in flash
static keymap_tuning_t tuning;  // in use for the active keymap
static bool editing;
static uint8_t edit_param;
static keymap_tuning_t edit_start; // tuning when edit mode was entered

static void log_active(void) {
    printf("keymap: %u %s\n", active + 1, keymaps[active]->name);
}

static void clamp_tuning(keymap_tuning_t *t) {
    for (uint8_t i = 0; i < TUNING_PARAM_COUNT; i++) {
        uint8_t *v = tuning_value(t, i);
        if (*v < tuning_params[i].min) *v = tuning_params[i].min;
        if (*v > tuning_params[i].max) *v = tuning_params[i].max;
    }
}

// Saved tuning only applies while the keymap file still has the defaults it was tuned from
static void load_tuning(void) {
    const keymap_t *km = keymaps[active];
    tuning = km->tuning;
    if (!km->editable) return;
    if (saved.tuning_slot == active && memcmp(&saved.tuning_base, &km->tuning, sizeof tuning) == 0) {
        tuning = saved.tuning;
    }
    clamp_tuning(&tuning);
}

static void save(void) {
    settings_t s = saved;
    s.keymap = active;
    const keymap_t *km = keymaps[active];
    if (km->editable) {
        if (memcmp(&tuning, &km->tuning, sizeof tuning) == 0) {
            // Back at the defaults: store nothing, so the record matches a never-edited one
            s.tuning_slot = SETTINGS_NO_TUNING;
            memset(&s.tuning, 0, sizeof s.tuning);
            memset(&s.tuning_base, 0, sizeof s.tuning_base);
        } else {
            s.tuning_slot = active;
            s.tuning = tuning;
            s.tuning_base = km->tuning;
        }
    }
    settings_save(&s);
    saved = s;
}

void keymap_init(void) {
    settings_load(&saved);
    active = saved.keymap < keymap_count ? saved.keymap : 0;
    load_tuning();
    log_active();
}

static void select_keymap(uint8_t idx) {
    if (idx >= keymap_count) return;
    selected_slot = idx + 1;
    if (idx == active) return;
    active = idx;
    load_tuning();
    log_active();
    save();
}

uint8_t keymap_take_selected(void) {
    uint8_t slot = selected_slot;
    selected_slot = 0;
    return slot;
}

// Changes apply live; flash is written once on leaving, and only if the values differ from what is stored
static void toggle_edit(void) {
    editing = !editing;
    if (editing) {
        edit_start = tuning;
    } else {
        save();
    }
    printf("keymap: edit mode %s\n", editing ? "on" : "off");
}

// Returns true while the pad must stay neutral
static bool handle_hotkeys(const keyset_t *keys) {
    static uint16_t prev_digits;
    static bool prev_enter;
    uint16_t digits = 0;
    for (uint8_t i = 0; i < KEYMAP_SLOTS; i++) {
        if (keyset_has(keys, HID_KEY_1 + i)) digits |= 1u << i; // HID_KEY_1..9 then HID_KEY_0
    }
    uint16_t pressed = digits & ~prev_digits;
    prev_digits = digits;
    bool enter = keyset_has(keys, HID_KEY_ENTER);
    bool enter_pressed = enter && !prev_enter;
    prev_enter = enter;

    bool ctrl = keyset_has(keys, HID_KEY_CONTROL_LEFT) || keyset_has(keys, HID_KEY_CONTROL_RIGHT);
    bool shift = keyset_has(keys, HID_KEY_SHIFT_LEFT) || keyset_has(keys, HID_KEY_SHIFT_RIGHT);
    bool editable = keymaps[active]->editable;

    if (ctrl && shift && editable && enter_pressed) toggle_edit();
    if (ctrl && shift && digits && !editing) {
        for (uint8_t i = 0; i < KEYMAP_SLOTS; i++) {
            if (pressed & (1u << i)) select_keymap(i);
        }
    }
    // Editable keymaps don't use Ctrl: neutral while held, so a hotkey started with Ctrl leaks no Shift (= shield)
    if (editable && ctrl) return true;
    // Other keymaps: neutral only while a digit is part of the chord, so Ctrl/Shift stay usable as game keys
    return ctrl && shift && digits;
}

static void edit_step(int dir) {
    uint8_t *v = tuning_value(&tuning, edit_param);
    int n = *v + dir;
    if (n < tuning_params[edit_param].min) n = tuning_params[edit_param].min;
    if (n > tuning_params[edit_param].max) n = tuning_params[edit_param].max;
    *v = (uint8_t)n;
}

// Left/right: previous/next value (wraps). Up/down: +-1, clamped, repeats while held
static void handle_edit_keys(const keyset_t *keys) {
    static bool prev_left, prev_right;
    static int repeat_dir;
    static uint64_t repeat_at;
    bool left = keyset_has(keys, HID_KEY_ARROW_LEFT);
    bool right = keyset_has(keys, HID_KEY_ARROW_RIGHT);
    int dir = keyset_has(keys, HID_KEY_ARROW_UP) - keyset_has(keys, HID_KEY_ARROW_DOWN);
    bool left_pressed = left && !prev_left, right_pressed = right && !prev_right;
    prev_left = left;
    prev_right = right;
    uint64_t now = time_us_64();
    bool start = dir != repeat_dir, repeat = dir && !start && now >= repeat_at;
    repeat_dir = dir;
    if (!editing) return;

    if (left_pressed) edit_param = (edit_param + TUNING_PARAM_COUNT - 1) % TUNING_PARAM_COUNT;
    if (right_pressed) edit_param = (edit_param + 1) % TUNING_PARAM_COUNT;
    if (start && dir) {
        edit_step(dir);
        repeat_at = now + REPEAT_DELAY_US;
    } else if (repeat) {
        edit_step(dir);
        repeat_at = now + REPEAT_RATE_US;
    }
}

static void keyset_clear(keyset_t *k, uint8_t usage) {
    k->bits[usage >> 5] &= ~(1u << (usage & 31));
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
    uint32_t buffer_us = tuning.input_buffer_ms * 1000u;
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

static uint8_t pct_to_mag(uint8_t pct) {
    return (uint8_t)((pct * STICK_FULL + 50) / 100);
}

void keymap_apply(const keyset_t *raw_keys, pad_state_t *pad) {
    const keyset_t *keys = buffer_keys(raw_keys);
    bool neutral = handle_hotkeys(keys);
    handle_edit_keys(keys);
    if (neutral) {
        *pad = (pad_state_t){0};
        return;
    }
    // Menu keys don't reach the game while editing
    keyset_t masked;
    if (editing) {
        masked = *keys;
        keyset_clear(&masked, HID_KEY_ARROW_UP);
        keyset_clear(&masked, HID_KEY_ARROW_DOWN);
        keyset_clear(&masked, HID_KEY_ARROW_LEFT);
        keyset_clear(&masked, HID_KEY_ARROW_RIGHT);
        keys = &masked;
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
            case ACT_TILT_PARAM: {
                uint8_t mag = pct_to_mag(e->arg ? tuning.tilt2_pct : tuning.tilt1_pct);
                if (mag > tilt) tilt = mag;
                break;
            }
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
    uint32_t ramp_us = tuning.lstick_ramp_ms * 1000u;
    if (ramp_us) {
        int32_t start = tuning.lstick_ramp_start_pct;
        pad->lx = ramp_axis(&ramp_x, pad->lx, now, ramp_us, start);
        pad->ly = ramp_axis(&ramp_y, pad->ly, now, ramp_us, start);
    }
}

void keymap_status(keymap_status_t *out) {
    memset(out, 0, sizeof *out);
    out->slot = active + 1;
    out->name = keymaps[active]->name;
    out->show_tuning = keymaps[active]->editable || keymaps[active]->show_tuning;
    out->editing = editing;
    out->unsaved = editing && memcmp(&tuning, &edit_start, sizeof tuning) != 0;
    out->param = edit_param;
    out->tuning = tuning;
}
