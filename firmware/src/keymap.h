#ifndef KEYMAP_H_
#define KEYMAP_H_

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
} keymap_action_t;

typedef struct {
    uint8_t usage;
    uint8_t action;
    uint16_t arg;
} keymap_entry_t;

typedef struct {
    const char *name;
    const keymap_entry_t *entries; // KEYMAP_MAX_ENTRIES slots, terminated by usage 0
    uint8_t lstick_ramp_ms;        // 0 = instant; else each left-stick axis ramps linearly when it leaves center or flips
    uint8_t lstick_ramp_start_pct; // ramp start as % of the target
    uint8_t input_buffer_ms;       // 0 = off; else key changes within this window are applied together
} keymap_t;

// Loads the saved keymap selection
void keymap_init(void);

// Also handles the Ctrl+Shift+digit keymap hotkey; pad stays neutral while the chord is held
void keymap_apply(const keyset_t *keys, pad_state_t *pad);

// Slot (1..10) chosen via hotkey since the last call, 0 if none
uint8_t keymap_take_selected(void);

#endif
