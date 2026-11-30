#ifndef DISPLAY_H_
#define DISPLAY_H_

// SSD1306 128x64 SPI OLED on SPI1: GP10 SCK (D0), GP11 MOSI (D1), GP12 DC, GP13 CS, GP14 RES
void display_init(void);

// Call every loop: redraws only when the keymap status changed, frame goes out via DMA (non-blocking)
void display_task(void);

#endif
