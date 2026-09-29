#ifdef FUJINET_CYD

#include "cyd_gfx.h"

#include <string.h>

#define ELLIPSIS "..."

static uint16_t *s_fb = nullptr;

void cyd_gfx_begin(uint16_t *fb)
{
    s_fb = fb;
}

// Mix src over dst; a is 0-16
static inline uint16_t blend(uint16_t dst, uint16_t src, int a)
{
    if (a >= 16)
        return src;
    if (a <= 0)
        return dst;
    int r = ((src >> 11) * a + (dst >> 11) * (16 - a)) >> 4;
    int g = (((src >> 5) & 0x3F) * a + ((dst >> 5) & 0x3F) * (16 - a)) >> 4;
    int b = ((src & 0x1F) * a + (dst & 0x1F) * (16 - a)) >> 4;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline void plot(int x, int y, uint16_t color, int a)
{
    if (x >= 0 && y >= 0 && x < CYD_GFX_W && y < CYD_GFX_H)
        s_fb[y * CYD_GFX_W + x] = blend(s_fb[y * CYD_GFX_W + x], color, a);
}

void cyd_gfx_fill(int x, int y, int w, int h, uint16_t color)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > CYD_GFX_W) w = CYD_GFX_W - x;
    if (y + h > CYD_GFX_H) h = CYD_GFX_H - y;
    for (int j = 0; j < h; j++)
    {
        uint16_t *p = &s_fb[(y + j) * CYD_GFX_W + x];
        for (int i = 0; i < w; i++)
            p[i] = color;
    }
}

// Coverage (0-16) of pixel (px, py) by a circle of radius r at (cx, cy),
// sampled 4x4 per pixel
static int circle_coverage(float cx, float cy, float r, int px, int py)
{
    int n = 0;
    for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++)
        {
            float dx = px + (sx + 0.5f) / 4 - cx, dy = py + (sy + 0.5f) / 4 - cy;
            if (dx * dx + dy * dy <= r * r)
                n++;
        }
    return n;
}

void cyd_gfx_round_rect(int x, int y, int w, int h, int r, uint16_t color)
{
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    cyd_gfx_fill(x + r, y, w - 2 * r, h, color);
    cyd_gfx_fill(x, y + r, r, h - 2 * r, color);
    cyd_gfx_fill(x + w - r, y + r, r, h - 2 * r, color);
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++)
        {
            int a = circle_coverage(r, r, r, i, j);
            plot(x + i, y + j, color, a);
            plot(x + w - 1 - i, y + j, color, a);
            plot(x + i, y + h - 1 - j, color, a);
            plot(x + w - 1 - i, y + h - 1 - j, color, a);
        }
}

void cyd_gfx_circle(int cx, int cy, int r, uint16_t color)
{
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++)
            plot(cx + i, cy + j, color, circle_coverage(0.5f, 0.5f, r, i, j));
}

// 4-bit alpha at index i, scaled to 0-16
static inline int alpha4(const uint8_t *bits, uint32_t i)
{
    int v = (i & 1) ? (bits[i >> 1] & 0x0F) : (bits[i >> 1] >> 4);
    return v + (v >> 3);
}

void cyd_gfx_icon(const cyd_icon &icon, int x, int y, uint16_t color)
{
    for (int j = 0; j < icon.h; j++)
        for (int i = 0; i < icon.w; i++)
            plot(x + i, y + j, color, alpha4(icon.bits, j * icon.w + i));
}

static const cyd_glyph &glyph_of(const cyd_font &font, char ch)
{
    unsigned char c = (unsigned char)ch;
    if (c < 0x20 || c > 0x7E)
        c = '?';
    return font.glyphs[c - 0x20];
}

static int width_n(const cyd_font &font, const char *text, int n)
{
    int w = 0;
    for (int i = 0; i < n && text[i]; i++)
        w += glyph_of(font, text[i]).advance;
    return w;
}

int cyd_gfx_text_width(const cyd_font &font, const char *text)
{
    return width_n(font, text, (int)strlen(text));
}

static int draw_run(const cyd_font &font, int x, int y, const char *text, int n, uint16_t color)
{
    int x0 = x;
    for (int k = 0; k < n && text[k]; k++)
    {
        const cyd_glyph &g = glyph_of(font, text[k]);
        const uint8_t *bits = font.bits + g.offset;
        uint32_t i = 0;
        for (int j = 0; j < g.h; j++)
            for (int c = 0; c < g.w; c++, i++)
                plot(x + g.x_off + c, y + g.y_off + j, color, alpha4(bits, i));
        x += g.advance;
    }
    return x - x0;
}

int cyd_gfx_text(const cyd_font &font, int x, int y, const char *text, uint16_t color,
                 cyd_align align, int max_w, bool keep_end)
{
    int len = (int)strlen(text);
    int w = width_n(font, text, len);
    int start = 0, n = len;
    bool cut = max_w > 0 && w > max_w;
    if (cut)
    {
        int room = max_w - cyd_gfx_text_width(font, ELLIPSIS);
        if (keep_end)
            while (start < len && width_n(font, text + start, len - start) > room)
                start++;
        else
            while (n > 0 && width_n(font, text, n) > room)
                n--;
        n = keep_end ? len - start : n;
        w = width_n(font, text + start, n) + cyd_gfx_text_width(font, ELLIPSIS);
    }

    if (align == CYD_CENTER)
        x -= w / 2;
    else if (align == CYD_RIGHT)
        x -= w;

    if (cut && keep_end)
        x += draw_run(font, x, y, ELLIPSIS, 3, color);
    x += draw_run(font, x, y, text + start, n, color);
    if (cut && !keep_end)
        draw_run(font, x, y, ELLIPSIS, 3, color);
    return w;
}

#endif // FUJINET_CYD
