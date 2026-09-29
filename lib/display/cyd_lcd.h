#ifndef CYD_LCD_H
#define CYD_LCD_H

/* Minimal ILI9341 driver for CYD boards: landscape 320x240, RGB565,
 * filled rectangles and framebuffer blits. Not thread-safe; call it from a
 * single task (the CYD UI task). */

#include <stdint.h>

#define CYD_LCD_WIDTH  320
#define CYD_LCD_HEIGHT 240

bool cyd_lcd_init();
void cyd_lcd_fill(int x, int y, int w, int h, uint16_t color);

// Copy a w x h block of native RGB565 pixels, stride pixels per source row
void cyd_lcd_blit(int x, int y, int w, int h, const uint16_t *src, int stride);

#endif // CYD_LCD_H
