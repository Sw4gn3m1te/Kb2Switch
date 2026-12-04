# KbSwitch – Architecture

## Goal
Standalone box that turns a USB keyboard into a Nintendo Switch controller. No PC needed. Two output modes:
- **Wired** – USB cable to Switch
- **Bluetooth** – wireless, emulates a Pro Controller

```
                                          ┌── micro-USB (native USB device) ──> Switch   [wired]
[Keyboard] ─USB-A─> GP2/GP3 (PIO-USB host) ─ Pico 2 W
                                          └── CYW43 Bluetooth Classic ~~~~~~~~> Switch   [bluetooth]
```

## Hardware
| Part | Use |
|---|---|
| Raspberry Pi Pico 2 W (RP2350 + CYW43439) | Main board |
| USB-A female socket breakout | Keyboard port, driven by PIO-USB |
| 2× 22 Ω resistor (optional) | Series on D+/D- |
| Micro-USB cable + USB-A(f)→USB-C(m) adapter | Pico → Switch (wired) / power bank (BT mode) |
| USB power bank or charger | Power in BT mode |
| Hailege 0.96" 7-pin SPI OLED (SSD1306, 128×64) | Active keymap + edit mode |

### Pinout (bottom view, USB up: board flipped, pin 1 top right)
```
                                  ┌───┤ USB ├───┐
KB VBUS ────────────     VBUS 40 ─┤             ├─  1 GP0   ──── UART TX → Uno pin 1
                         VSYS 39 ─┤             ├─  2 GP1
                          GND 38 ─┤             ├─  3 GND   ──── KB GND
                       3V3_EN 37 ─┤             ├─  4 GP2   ──── KB D+
OLED VCC ───────────  3V3 OUT 36 ─┤             ├─  5 GP3   ──── KB D-
                     ADC_VREF 35 ─┤             ├─  6 GP4
                         GP28 34 ─┤             ├─  7 GP5
                          GND 33 ─┤             ├─  8 GND
                         GP27 32 ─┤             ├─  9 GP6
                         GP26 31 ─┤  Pico 2 W   ├─ 10 GP7
                          RUN 30 ─┤   BOTTOM    ├─ 11 GP8
                         GP22 29 ─┤             ├─ 12 GP9
                          GND 28 ─┤             ├─ 13 GND
                         GP21 27 ─┤             ├─ 14 GP10  ──── OLED SCL
                         GP20 26 ─┤             ├─ 15 GP11  ──── OLED SDA
                         GP19 25 ─┤             ├─ 16 GP12  ──── OLED DC
                         GP18 24 ─┤             ├─ 17 GP13  ──── OLED CS
                          GND 23 ─┤             ├─ 18 GND   ──── OLED GND
                         GP17 22 ─┤             ├─ 19 GP14  ──── OLED RES
                         GP16 21 ─┤             ├─ 20 GP15
                                  └─────────────┘
```
KB = USB-A socket, OLED = Hailege SPI OLED, UART = optional debug.

### Wiring (keyboard socket)
| Socket | Pico |
|---|---|
| VBUS | VBUS (pin 40) |
| D+ | GP2 (pin 4) |
| D- | GP3 (pin 5, must be D+ pin + 1) |
| GND | GND (pin 3) |

GP0/GP1 stay free for the debug UART.

### Wiring (OLED, SPI1)
| OLED pin | Pico |
|---|---|
| GND | GND (pin 18) |
| VCC | 3V3 OUT (pin 36) |
| SCL / D0 (SCK) | GP10 (pin 14) |
| SDA / D1 (MOSI) | GP11 (pin 15) |
| RES | GP14 (pin 19) |
| DC | GP12 (pin 16) |
| CS | GP13 (pin 17) |

Some boards print I2C-style labels (SCL/SDA) on the SPI pins: 7 pins with DC/CS means it's still SPI.

- 10 MHz SPI, CS held low permanently (only device on the bus). Frame (1024 B) goes out via DMA 10, redrawn only when the shown state changes.

### Debug UART (optional)
- Pico TX = GP0 (pin 1), 115200 8N1, prints mount/unmount logs.
- Uno R3 can be used as a USB-serial adapter: Uno RESET → GND, Pico GP0 → Uno pin 1 (TX), GND ↔ GND. Open the Uno's COM port. Only Pico TX is connected (Uno RX side is 5 V).

- Pico must be powered through micro-USB so VBUS carries 5 V for the keyboard.
- Some power banks shut off at low current draw → use one with "always on"/low-current mode if needed.

## Why Pico 2 W
- PIO → software USB host on 2 GPIOs (second USB port), keyboards are low/full speed → fine.
- Native USB device port → wired controller.
- CYW43439 supports **Bluetooth Classic** (Pro Controller is BT Classic HID, BLE not enough).
- Instant boot, no OS/SD card, cheap.

Rejected: Uno R3 (no USB host, no BT, too slow for bit-banged host), ESP32-S3 (BLE only), ESP32 (no USB), Pi 3 (no USB device mode), Pi 4 (works, but slow boot, SD card, power-hungry), PC + NXBT (needs PC + Linux).

## Software stack
- **C, Pico SDK 2.x**, CMake, board `pico2_w`
- **TinyUSB** (in SDK) – dual role: rhport0 = device (native), rhport1 = host via PIO-USB
- **Pico-PIO-USB** (git submodule, 0.7.3) – PIO USB host driver. Needs sys clock multiple of 12 MHz → run at **120 MHz** (below RP2350 default 150 MHz, no overclock)
- **BTstack** (in SDK, `pico_btstack_classic`) – BT Classic HID device, L2CAP, SDP, pairing/link-key storage in flash
- Reference for Pro Controller protocol: NXBT, joycontrol, dekuNukem Nintendo_Switch_Reverse_Engineering docs

## Firmware design
### Cores
- **Core 1** – PIO-USB host task only (timing critical). Parses HID keyboard reports, writes pressed-key set to shared state.
- **Core 0** – TinyUSB device task, BTstack/CYW43 loop, keymap, output.
- Shared state protected by spinlock (small struct, copy under lock).

### Resource allocation
| Resource | Owner |
|---|---|
| PIO0, lowest free DMA channels | CYW43 driver (initialised first) |
| PIO1 SM0–2, DMA 11 | PIO-USB host |
| SPI1, DMA 10, GP10–GP14 | OLED |
| USB rhport 0 | TinyUSB device (Switch) |
| USB rhport 1 | TinyUSB host via PIO-USB (keyboard) |

### Modules (`firmware/src/`)
| File | Role |
|---|---|
| `main.c` | Init clocks, CYW43, launch core 1, main loop, LED |
| `tusb_config.h` | TinyUSB dual-role config |
| `kb_host.c` | Core 1: PIO-USB host, HID boot-protocol keyboards (up to 4, hubs ok) → key bitmap. NKRO later |
| `usb_descriptors.c` | Wired USB device/config/HID/string descriptors |
| `keymap.c` | Key set → `pad_state` (buttons, hat, sticks) via active keymap. Ctrl+Shift+1..9,0 hotkey selects keymap, Ctrl+Shift+Enter edit mode, live tuning values |
| `display.c` | SSD1306 driver + screens (overview, edit mode), 5×7 font |
| `keymap_def.h` | Authoring macros for `firmware/keymaps/*.c` (`KEYMAP`, `BTN`, `DPAD`, `LSTICK`, `RSTICK`, `HALF_TILT`, `TILT`, `TILT1`, `TILT2`, `RSTICK_FOLLOW`) |
| `keymaps_registry.c.in` | Template; CMake generates the keymap list from `firmware/keymaps/*.c` |
| `settings.c` | Persistent settings (selected keymap + tuning of the editable keymap) in two alternating flash sectors at `flash end − 4/5 sectors`, below BTstack bank + RP2350-E10 sector. Record = magic, sequence number, data, FNV-1a checksum; newest valid copy wins, the older one is overwritten, so a power loss mid-write keeps the previous state. No write if unchanged. Reads the old single-copy `KBS1` record once. Writes via `flash_safe_execute` (pauses core 1 briefly) |
| `pad_state.h` | Neutral controller state struct used by all outputs |
| `out_usb_horipad.c` | Wired output: HORIPAD-compatible HID (VID `0x0F0D` PID `0x0092`), no handshake needed |
| `procon.c` | Pro Controller protocol core: 0x30 input reports, 0x21 subcommand replies (device info, SPI flash reads for calibration/colors, report mode, player lights, …) |
| `out_bt_procon.c` | BT transport for `procon.c`: SDP record, HID control/interrupt L2CAP channels, CoD `0x002508`, name "Pro Controller" |

### Mode selection
- At boot: wait up to ~2 s for USB enumeration (`tud_mounted()`).
  - Mounted → **wired** mode.
  - Not mounted (power bank) → **Bluetooth** mode.
- Hotkey toggles mode at runtime.
- Onboard LED: solid = wired, slow blink = BT connecting, fast blink = pairing, on = BT connected.

### Bluetooth
- First pairing: Switch on *Controllers → Change Grip/Order*, hold pairing hotkey.
- Link key + Switch address stored in flash via BTstack TLV → auto-reconnect later.
- Input report 0x30 sent at fixed rate (~8–15 ms).

### Wired
- Switch setting: *Pro Controller Wired Communication = ON*.
- 8-byte HORIPAD report: buttons (2 B), hat, LX, LY, RX, RY, vendor.

## Keymaps
- One file per game in `firmware/keymaps/`, auto-collected by CMake (re-run on build when files are added). 1..10 files.
- Sorted filename order = slot: `01_default.c` → 1, `02_mk8.c` → 2, … 10th → 0.
- **Ctrl + Shift + 1..9, 0** (number row, left or right modifiers) switches. Pad goes neutral only once a digit is in the chord, so Ctrl/Shift held before it still reach the game briefly. Selection saved in flash, restored at boot. LED confirms: 300 ms off, then one 150 ms flash, also when re-selecting the active slot.
- Format:
  ```c
  #include "keymap_def.h"
  KEYMAP("Zelda") {
      LSTICK(W, UP),          // key names = HID_KEY_* without prefix
      LSTICK_DIAG(E, UP, RIGHT), // diagonal key; each stick key adds one unit vector (E + W = NNE)
      BTN(SPACE, A),          // PAD_BTN_* without prefix
      DPAD(ARROW_UP, UP),
      HALF_TILT(CONTROL_LEFT), // left stick only, 50 %; TILT(key, percent) for other magnitudes
      RSTICK_FOLLOW(CAPS_LOCK),// while held: left-stick keys drive the right stick at full tilt, left stick neutral
      LSTICK_REFLICK(SHIFT_LEFT), // on press with left/right/down held: left stick neutral 20 ms, then re-flicks
  };
  ```
- Optional per-keymap settings: `KEYMAP("SSBU", .lstick_ramp_ms = 15, .lstick_ramp_start_pct = 20, .input_buffer_ms = 5)`.
- `TILT1(key)` / `TILT2(key)`: tilt with the magnitude from `.tilt1_pct` / `.tilt2_pct`. `.editable = true` enables edit mode for the keymap (see below).
- A key may appear in several entries (e.g. `BTN(J, A)` + `HALF_TILT(J)`).
- Max 128 entries per keymap; compiled with `-Wall -Werror` so typos fail the build.
- Key names are US HID positions. German layout: `ö` = `SEMICOLON`, `<` (left of Y) = `EUROPE_2` (NUBS), `ä` = `APOSTROPHE`, `ü` = `BRACKET_LEFT`.

## Default keymap (`01_default.c`)
| Key (DE layout) | Controller |
|---|---|
| W A S D | Left stick |
| Arrow keys | Right stick |
| L / K / I / J | A / B / X / Y |
| U / O | L / R |
| Z / P | ZL / ZR |
| + / - | + / - |
| X / , | Left / Right stick click |
| Esc | Home |
| Ctrl + Shift + 1..9, 0 | Select keymap 1..10 (all keymaps) |
| Pause (planned) | Toggle wired ↔ Bluetooth |
| Scroll Lock (hold 3 s) | BT pairing mode (forget old pairing) |

- Opposing directions (A+D) → center.
- Stick = normalized sum of the pressed keys' unit vectors (diagonals ≈ full tilt; cardinal + adjacent diagonal key = 22.5° steps).

## MK8 keymap (`02_mk8.c`, slot 2)
| Key (DE layout) | Controller |
|---|---|
| W A S D | Left stick |
| J | A (accelerate) |
| K | B (brake) |
| ö / Shift (L/R) | L (item) |
| Space / Caps Lock | ZR (drift) |
| L | X |
| T | ZL |
| Backspace | + |
| Esc | - |

## SSBU keymap (`03_ssbu.c`, slot 3)
| Key (DE layout) | Controller |
|---|---|
| W A S D | Left stick N / W / S / E |
| Q E C Y | Left stick NW / NE / SE / SW; with an adjacent WASD key → 16 directions (E + W = NNE, E + D = ENE) |
| J | A + 65 % tilt left stick (`TILT1`; tilt attacks; dash attack while running) |
| K | B |
| I | X (jump) |
| O / Space | Y |
| H | L |
| P / Caps Lock | ZR |
| Shift (L/R) / ö | ZL (shield); pressed with a sideways / down direction held → stick re-flicks = roll / spot dodge |
| L (hold) | Smash: stick keys drive right stick at full tilt, left stick neutral |
| < (NUBS, hold) | 65 % tilt left stick (`TILT2`) |
| Esc | + |
| Backspace | - |

- Left stick ramp: each axis starts at 20 % of target and ramps to 100 % over 15 ms when it leaves center or flips.

- 5 ms input buffer (`.input_buffer_ms`): first key change opens a window, all changes within it are applied at once, so near-simultaneous chords (e.g. J + A/D) don't depend on press order. Adds ≤ 5 ms latency.
- Smash key releases the left stick so a held run direction + C-stick isn't read as a dash attack.
- Shield reflick: shield press while left/right/down held → left stick neutral 20 ms (> 1 game frame), then the held direction returns as a fresh flick inside the shield.
- Unmapped: R, D-pad, stick clicks, Home, Capture.

## SSBU_custom keymap (`04_ssbu_custom.c`, slot 4)
Same mapping and defaults as SSBU, but `.editable = true`: the values below can be tuned live on the OLED. J uses `TILT1`, < uses `TILT2`.

### Edit mode (editable keymaps only)
| Key | Action |
|---|---|
| Ctrl + Shift + Enter | Enter / leave edit mode. Leaving saves to flash, only if the values differ from what is stored |
| ← / → | Previous / next value (wraps) |
| ↑ / ↓ | +1 / −1, clamped to the range; held: repeats after 400 ms every 50 ms |

| Display | Value | Range | Default |
|---|---|---|---|
| LS Ramp MS | `lstick_ramp_ms` | 0–255 ms | 15 |
| LS RmpMin% | `lstick_ramp_start_pct` | 0–100 % | 20 |
| Buffer MS | `input_buffer_ms` | 0–255 ms | 5 |
| Jab Tilt% | `tilt1_pct` (J) | 1–100 % | 65 |
| Tilt Mod% | `tilt2_pct` (<) | 1–100 % | 65 |

- Changes apply immediately; all other keys keep working, arrow keys are swallowed while editing.
- Ctrl+Shift+digit is ignored while editing.
- In editable keymaps the pad is neutral while Ctrl is held (Ctrl is no game key there), so the hotkey leaks no Shift = shield. Press Ctrl first.
- Unplugging while in edit mode loses the unsaved changes.
- Saved values are only used while the keymap file still has the defaults they were tuned from; changing a default in `04_ssbu_custom.c` and reflashing resets the tuning to the new defaults.
- Hotkeys and menu keys go through the input buffer too, so a large Buffer MS delays them.

### Display
- Two-colour panel: rows 0–15 yellow, rest blue. `Slot N - Name` always sits in the yellow part, everything else starts at row 18.
- Normal: all five values for keymaps with `.show_tuning = true` (SSBU) or `.editable = true` (SSBU_custom); other keymaps show only the name.
- Edit mode: `EDIT n/5`, `*` if changed since entering, parameter name, value in large digits.

## Latency
Path: keyboard → PIO-USB host (core 1, busy loop) → spinlock keyset → core 0 busy loop (`keymap_apply`) → HORIPAD report → Switch.
- No sleeps, debounce, queues or logging in the hot path. Firmware adds < 0.1 ms.
- Gamepad IN endpoint `bInterval = 1` (1 ms, minimum at full speed). Report sent on change, resent every 8 ms otherwise.
- Dominant factor = keyboard's own polling interval (1 ms gaming boards, often 8 ms on cheap ones). Use a 1000 Hz keyboard.
- Known stall: keymap switch and leaving edit mode with changes erase a flash sector synchronously (~45 ms typ, up to ~400 ms), pausing both cores. Accepted, neither happens mid-game.
- OLED: redraw (~0.1 ms) only on state change, transfer via DMA; no cost while nothing changes.

## Roadmap
1. **Wired MVP** – PIO-USB keyboard host + HORIPAD output. *Verified on PC (joy.cpl), Switch untested.* Keymap profiles (Ctrl+Shift+digit) implemented, untested on hardware. MVP LED: off = no keyboard, blink = keyboard but no Switch, on = both. Keymap select flashes once.
2. **Bluetooth** – Pro Controller over BTstack. Highest risk part, no known finished Pico implementation.
3. **Optional** – wired Pro Controller mode reusing `procon.c` (USB handshake `0x80` cmds).

## Repo layout (planned)
```
firmware/
  CMakeLists.txt
  src/              modules above
  keymaps/          one keymap per game (01_default.c, 02_mk8.c, 03_ssbu.c, 04_ssbu_custom.c, ...)
  lib/Pico-PIO-USB/ submodule
docs/               wiring, flashing, pairing notes
```

## Build
Toolchain lives in git-ignored `.tools/` (ARM GCC 14.2, Pico SDK 2.3.1, prebuilt picotool + pioasm). Alternative: VS Code "Raspberry Pi Pico" extension.
```
git submodule update --init
cd firmware
cmake -S . -B build -G Ninja   # picks up ../.tools automatically, else pass -DPICO_SDK_PATH etc.
cmake --build build
```
Output: `firmware/build/kbswitch.uf2`.

## Flashing
Hold BOOTSEL while plugging in → Pico appears as drive → copy `kbswitch.uf2`.

## Open points
- Verify Pico-PIO-USB RP2350 support + 240 MHz stability.
- Verify CYW43 + BTstack can coexist with PIO-USB timing on core 1.
- Pro Controller BT timing quirks (Switch is strict about report rate).
