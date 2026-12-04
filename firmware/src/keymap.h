#ifndef KEYMAP_H_
#define KEYMAP_H_

#include <stdbool.h>
#include <stdint.h>

#include "kb_host.h"
#include "pad_state.h"

#define KEYMAP_MAX_ENTRIES 128
#define KEYMAP_SLOTS 10 // Ctrl+Shift+1..9,0

typedef enum {
    ACT_BUTTON = 1,
    ACT_DPAD,
    ACT_LSTICK,
    ACT_RSTICK,
    ACT_HALF_TILT,     // left stick at magnitude arg (0..127)
    ACT_RSTICK_FOLLOW, // direction keys drive the right stick at full tilt, left stick neutral
    ACT_LSTICK_REFLICK, // on press with left/right/down held: left stick neutral for one frame, then the direction re-flicks
    ACT_TILT_PARAM,    // like ACT_HALF_TILT, magnitude from tuning tilt1_pct (arg 0) or tilt2_pct (arg 1)
} keymap_action_t;

typedef struct {
    uint8_t usage;
    uint8_t action;
    uint16_t arg;
} keymap_entry_t;

// Values that can be changed at runtime (edit mode, editable keymaps only). Order = edit menu order
#define KEYMAP_TUNING_FIELDS                                                                       \
    uint8_t lstick_ramp_ms;        /* 0 = instant; else each left-stick axis ramps linearly when it leaves center or flips */ \
    uint8_t lstick_ramp_start_pct; /* ramp start as % of the target */                            \
    uint8_t input_buffer_ms;       /* 0 = off; else key changes within this window are applied together */ \
    uint8_t tilt1_pct;             /* magnitude for TILT1(key) entries */                         \
    uint8_t tilt2_pct;             /* magnitude for TILT2(key) entries */

typedef struct {
    KEYMAP_TUNING_FIELDS
} keymap_tuning_t;

typedef struct {
    const char *name;
    const keymap_entry_t *entries; // KEYMAP_MAX_ENTRIES slots, terminated by usage 0
    // Anonymous members keep KEYMAP("X", .lstick_ramp_ms = 15) working; .tuning is the same bytes as one struct
    union {
        keymap_tuning_t tuning;
        struct {
            KEYMAP_TUNING_FIELDS
        };
    };
    bool editable;    // Ctrl+Shift+Enter edit mode, tuning saved in flash
    bool show_tuning; // display lists the tuning values (always on for editable keymaps)
} keymap_t;

typedef struct {
    const char *label; // edit menu / display name, max 10 chars
    uint8_t offset;    // into keymap_tuning_t
    uint8_t min, max;
} tuning_param_t;

#define TUNING_PARAM_COUNT 5
extern const tuning_param_t tuning_params[TUNING_PARAM_COUNT];

static inline uint8_t *tuning_value(keymap_tuning_t *t, uint8_t param) {
    return (uint8_t *)t + tuning_params[param].offset;
}

// Snapshot for the display; zero-filled so it can be compared with memcmp
typedef struct {
    uint8_t slot; // 1..10
    const char *name;
    bool show_tuning;
    bool editing;
    bool unsaved;    // edit mode: tuning differs from when edit mode was entered
    uint8_t param;   // edit mode: selected tuning_params index
    keymap_tuning_t tuning; // values in use
} keymap_status_t;

// Loads the saved keymap selection and tuning
void keymap_init(void);

// Also handles the Ctrl+Shift+digit / Ctrl+Shift+Enter hotkeys and edit mode keys
void keymap_apply(const keyset_t *keys, pad_state_t *pad);

// Slot (1..10) chosen via hotkey since the last call, 0 if none
uint8_t keymap_take_selected(void);

void keymap_status(keymap_status_t *out);

#endif
