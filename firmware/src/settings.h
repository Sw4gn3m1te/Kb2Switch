#ifndef SETTINGS_H_
#define SETTINGS_H_

#include <stdint.h>

#include "keymap.h"

#define SETTINGS_NO_TUNING 0xFF

typedef struct {
    uint8_t keymap;       // active slot index (0-based)
    uint8_t tuning_slot;  // slot index the tuning belongs to, SETTINGS_NO_TUNING = none
    keymap_tuning_t tuning;
    keymap_tuning_t tuning_base; // compiled-in defaults at save time; tuning is dropped if the keymap file changes them
} settings_t;

// Persistent settings in flash, two alternating copies with checksum.
// Saving pauses core 1 (~50 ms), so only call on user action
void settings_load(settings_t *out);

// No-op if equal to what is stored
void settings_save(const settings_t *s);

#endif
