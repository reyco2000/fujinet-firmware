#ifndef CYD_GFX_H_
#define CYD_GFX_H_

/* Software renderer for the CYD UI: draws into a 320x240 RGB565 framebuffer
 * with alpha-blended 4-bit fonts, icons and anti-aliased rounded boxes. */

#include <stdint.h>

#define CYD_GFX_W 320
#define CYD_GFX_H 240

// RGB565 from 8-bit components
#define CYD_RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

struct cyd_glyph
{
    uint32_t offset; // into the font's 4-bit bitmap
    uint8_t w, h;
    int8_t x_off, y_off; // y_off from the top of the line
    uint8_t advance;
};

struct cyd_font
{
    const cyd_glyph *glyphs; // 0x20-0x7E
    const uint8_t *bits;
    uint8_t line_h;
};

struct cyd_icon
{
    uint8_t w, h;
    const uint8_t *bits; // 4-bit alpha
};

enum cyd_align
{
    CYD_LEFT,
    CYD_CENTER,
    CYD_RIGHT,
};

void cyd_gfx_begin(uint16_t *fb);
void cyd_gfx_fill(int x, int y, int w, int h, uint16_t color);
void cyd_gfx_round_rect(int x, int y, int w, int h, int r, uint16_t color);
void cyd_gfx_circle(int cx, int cy, int r, uint16_t color);
void cyd_gfx_icon(const cyd_icon &icon, int x, int y, uint16_t color);

int cyd_gfx_text_width(const cyd_font &font, const char *text);
// Draws text with its line top at y; x is the left, centre or right edge.
// Text wider than max_w (0 = no limit) is cut with "...", from the end or,
// with keep_end, from the start. Returns the drawn width.
int cyd_gfx_text(const cyd_font &font, int x, int y, const char *text, uint16_t color,
                 cyd_align align = CYD_LEFT, int max_w = 0, bool keep_end = false);

#endif // CYD_GFX_H_
