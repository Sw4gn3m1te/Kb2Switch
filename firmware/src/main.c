#include <stdio.h>

#include "hardware/clocks.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "tusb.h"

#include "display.h"
#include "kb_host.h"
#include "keymap.h"
#include "out_usb_horipad.h"

#define DEV_RHPORT 0
#define LED_BLINK_MS 500
#define LED_FLASH_MS 150

// LED: off = no keyboard, blink = keyboard but no Switch, on = keyboard + Switch.
// Keymap selection overrides it: off gap, then one flash per slot number, then off gap.
static void led_task(void) {
    static bool state;
    static uint8_t flashes;
    static uint32_t flash_start;
    uint32_t now = to_ms_since_boot(get_absolute_time());
    uint8_t slot = keymap_take_selected();
    if (slot) {
        flashes = slot;
        flash_start = now;
    }

    bool want;
    uint32_t phase = (now - flash_start) / LED_FLASH_MS;
    if (flashes && phase >= 2u * flashes + 4) flashes = 0;
    if (flashes) {
        want = phase >= 2 && phase < 2u * flashes + 2 && (phase & 1) == 0;
    } else if (kb_host_count() == 0) {
        want = false;
    } else if (tud_mounted()) {
        want = true;
    } else {
        want = (now / LED_BLINK_MS) & 1;
    }
    if (want != state) {
        state = want;
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, state);
    }
}

int main(void) {
    // PIO-USB bit timing needs a multiple of 12 MHz; 120 MHz also stays below RP2350 default clock
    set_sys_clock_khz(120000, true);
    stdio_init_all();
    printf("kbswitch start\n");
    keymap_init();

    // Must run before PIO-USB init so CYW43 takes PIO0 + low DMA channels (see kb_host.c)
    if (cyw43_arch_init()) printf("cyw43 init failed\n");

    kb_host_start();
    // After cyw43_arch_init (claims the low DMA channels); display uses DMA 10, PIO-USB 11
    display_init();

    tusb_rhport_init_t dev_init = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_AUTO};
    tusb_init(DEV_RHPORT, &dev_init);

    keyset_t keys;
    pad_state_t pad;
    while (true) {
        tud_task();
        kb_host_get(&keys);
        keymap_apply(&keys, &pad);
        out_usb_horipad_task(&pad);
        led_task();
        display_task();
    }
}
