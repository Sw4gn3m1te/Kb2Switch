#include "settings.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "hardware/flash.h"
#include "pico/flash.h"

#define SETTINGS_MAGIC_V1 0x3153424Bu // "KBS1": {magic, keymap}, single copy at SECTOR_A
#define SETTINGS_MAGIC 0x3253424Bu    // "KBS2"
// Below the RP2350-E10 reserved last sector and the 2 sectors pico_btstack uses for pairing data
#define SECTOR_A (PICO_FLASH_SIZE_BYTES - 4u * FLASH_SECTOR_SIZE)
#define SECTOR_B (PICO_FLASH_SIZE_BYTES - 5u * FLASH_SECTOR_SIZE)

typedef struct {
    uint32_t magic;
    uint32_t seq; // newer copy wins
    settings_t data;
    uint32_t checksum;
} record_t;

static const record_t *at(uint32_t offset) {
    return (const record_t *)(XIP_BASE + offset);
}

static uint32_t checksum(const record_t *r) {
    uint32_t h = 2166136261u; // FNV-1a over everything before the checksum
    const uint8_t *p = (const uint8_t *)r;
    for (size_t i = 0; i < offsetof(record_t, checksum); i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

static bool valid(const record_t *r) {
    return r->magic == SETTINGS_MAGIC && r->checksum == checksum(r);
}

// Newest valid copy, NULL if none
static const record_t *newest(void) {
    const record_t *a = at(SECTOR_A), *b = at(SECTOR_B);
    if (valid(a) && valid(b)) return (int32_t)(a->seq - b->seq) >= 0 ? a : b;
    if (valid(a)) return a;
    if (valid(b)) return b;
    return NULL;
}

void settings_load(settings_t *out) {
    memset(out, 0, sizeof *out);
    out->tuning_slot = SETTINGS_NO_TUNING;
    const record_t *r = newest();
    if (r) {
        *out = r->data;
    } else if (at(SECTOR_A)->magic == SETTINGS_MAGIC_V1) {
        out->keymap = ((const uint8_t *)at(SECTOR_A))[4];
    }
}

typedef struct {
    uint32_t offset;
    const uint8_t *page;
} write_job_t;

static void write_page(void *param) {
    const write_job_t *job = param;
    flash_range_erase(job->offset, FLASH_SECTOR_SIZE);
    flash_range_program(job->offset, job->page, FLASH_PAGE_SIZE);
}

void settings_save(const settings_t *s) {
    const record_t *cur = newest();
    if (cur && memcmp(&cur->data, s, sizeof *s) == 0) return;

    static uint8_t page[FLASH_PAGE_SIZE];
    record_t r;
    memset(&r, 0, sizeof r);
    r.magic = SETTINGS_MAGIC;
    r.seq = cur ? cur->seq + 1 : 1;
    r.data = *s;
    r.checksum = checksum(&r);
    memset(page, 0xFF, sizeof page);
    memcpy(page, &r, sizeof r);

    // Overwrite the older copy, so a power loss mid-write leaves the current one intact
    write_job_t job = {.offset = cur == at(SECTOR_A) ? SECTOR_B : SECTOR_A, .page = page};
    int rc = flash_safe_execute(write_page, &job, 100);
    if (rc != PICO_OK) printf("settings: save failed %d\n", rc);
}
