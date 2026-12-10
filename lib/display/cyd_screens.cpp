#ifdef FUJINET_CYD

#include "cyd_screens.h"
#include "cyd_gfx.h"
#include "cyd_assets.h"

#include <stdio.h>

// Dark theme with CoCo accents
#define COL_BG        CYD_RGB(0x0D, 0x11, 0x17)
#define COL_SURFACE   CYD_RGB(0x17, 0x1C, 0x24)
#define COL_SURFACE_HI CYD_RGB(0x27, 0x2F, 0x3A)
#define COL_BORDER    CYD_RGB(0x23, 0x2A, 0x34)
#define COL_TEXT      CYD_RGB(0xE6, 0xEA, 0xF0)
#define COL_MUTED     CYD_RGB(0x8B, 0x95, 0xA5)
#define COL_DIM       CYD_RGB(0x4A, 0x52, 0x61)
#define COL_GREEN     CYD_RGB(0x3D, 0xDC, 0x84)
#define COL_GREEN_DK  CYD_RGB(0x2A, 0xA8, 0x62)
#define COL_AMBER     CYD_RGB(0xFF, 0xB5, 0x47)
#define COL_RED       CYD_RGB(0xFF, 0x5F, 0x57)
#define COL_BLUE      CYD_RGB(0x58, 0xA6, 0xFF)

// The eight MC6847 VDG colours, as a stripe under the status header
static const uint16_t s_vdg[8] = {
    CYD_RGB(0x07, 0xFF, 0x00), CYD_RGB(0xFF, 0xFF, 0x00), CYD_RGB(0x3B, 0x08, 0xFF),
    CYD_RGB(0xCC, 0x00, 0x3B), CYD_RGB(0xFF, 0xFF, 0xFF), CYD_RGB(0x07, 0xE3, 0x99),
    CYD_RGB(0xFF, 0x1C, 0xFF), CYD_RGB(0xFF, 0x81, 0x00),
};

#define MAX_HITS 16

struct hit
{
    int16_t x, y, w, h;
    cyd_target target;
};

static hit s_hits[MAX_HITS];
static int s_nhits = 0;

static void add_hit(int x, int y, int w, int h, cyd_action action, int arg = 0)
{
    if (s_nhits < MAX_HITS)
        s_hits[s_nhits++] = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, {action, arg}};
}

cyd_target cyd_hit_test(int x, int y)
{
    for (int i = 0; i < s_nhits; i++)
    {
        const hit &h = s_hits[i];
        if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h)
            return h.target;
    }
    return cyd_target();
}

static bool is_pressed(cyd_target pressed, cyd_action action, int arg = 0)
{
    cyd_target t;
    t.action = action;
    t.arg = arg;
    return pressed == t;
}

static void begin_screen()
{
    s_nhits = 0;
    cyd_gfx_fill(0, 0, CYD_GFX_W, CYD_GFX_H, COL_BG);
}

// Icon and optional label centred in a box
static void icon_label(int x, int y, int w, int h, const cyd_icon *icon, const char *label,
                       const cyd_font &font, uint16_t color)
{
    int iw = icon ? icon->w : 0;
    int tw = label ? cyd_gfx_text_width(font, label) : 0;
    int gap = icon && label ? 6 : 0;
    int left = x + (w - iw - gap - tw) / 2;
    if (icon)
        cyd_gfx_icon(*icon, left, y + (h - icon->h) / 2, color);
    if (label)
        cyd_gfx_text(font, left + iw + gap, y + (h - font.line_h) / 2, label, color);
}

// ---- Status ----

static void link_text(cyd_link_state s, const char **text, uint16_t *color)
{
    switch (s)
    {
    case CYD_LINK_SERIAL:    *text = "Serial";    *color = COL_BLUE;  break;
    case CYD_LINK_NO_WIFI:   *text = "No WiFi";   *color = COL_RED;   break;
    case CYD_LINK_LISTENING: *text = "Listening"; *color = COL_AMBER; break;
    case CYD_LINK_CONNECTED: *text = "Connected"; *color = COL_GREEN; break;
    case CYD_LINK_RETRYING:  *text = "Retrying";  *color = COL_AMBER; break;
    default:                 *text = "Stopped";   *color = COL_RED;   break;
    }
}

static void draw_header(const cyd_status_view &v)
{
    int w = cyd_gfx_text(cyd_font_title, 12, 5, "FujiNet", COL_TEXT);
    cyd_gfx_text(cyd_font_title, 12 + w + 6, 5, "CoCo", COL_GREEN);

    const cyd_icon *arcs[3] = {&cyd_icon_wifi1, &cyd_icon_wifi2, &cyd_icon_wifi3};
    cyd_gfx_icon(cyd_icon_wifi0, 292, 4, v.wifi ? COL_TEXT : COL_RED);
    for (int i = 0; i < 3; i++)
        cyd_gfx_icon(*arcs[i], 292, 4, v.wifi && i < v.wifi_bars ? COL_TEXT : COL_DIM);

    char up[16];
    snprintf(up, sizeof(up), "%02u:%02u:%02u", (unsigned)(v.uptime_s / 3600),
             (unsigned)(v.uptime_s / 60 % 60), (unsigned)(v.uptime_s % 60));
    int uw = cyd_gfx_text(cyd_font_small, 284, 9, up, COL_MUTED, CYD_RIGHT);
    cyd_gfx_circle(284 - uw - 9, 15, 3, v.active ? COL_GREEN : COL_DIM);

    for (int i = 0; i < 8; i++)
        cyd_gfx_fill(i * 40, 30, 40, 2, s_vdg[i]);
}

static void draw_chips(const cyd_status_view &v)
{
    cyd_gfx_round_rect(8, 38, 150, 36, 8, COL_SURFACE);
    cyd_gfx_text(cyd_font_small, 18, 42, v.wifi ? v.ssid : "WiFi", COL_MUTED, CYD_LEFT, 130);
    cyd_gfx_text(cyd_font_body, 18, 55, v.wifi ? v.ip : "Connecting...",
                 v.wifi ? COL_TEXT : COL_AMBER, CYD_LEFT, 130);

    const char *state;
    uint16_t color;
    link_text(v.link, &state, &color);
    char label[24];
    snprintf(label, sizeof(label), "DriveWire  :%d", v.port);
    cyd_gfx_round_rect(162, 38, 150, 36, 8, COL_SURFACE);
    cyd_gfx_text(cyd_font_small, 172, 42, label, COL_MUTED);
    cyd_gfx_circle(176, 63, 3, color);
    cyd_gfx_text(cyd_font_body, 186, 55, state, color);
}

static void draw_drive(int d, const cyd_drive_view &drive, bool pressed)
{
    int y = 80 + d * 40;
    bool mounted = drive.name[0] != '\0';
    cyd_gfx_round_rect(8, y, 304, 36, 8, pressed ? COL_SURFACE_HI : COL_SURFACE);
    cyd_gfx_icon(cyd_icon_floppy, 18, y + 8, mounted ? COL_GREEN : COL_DIM);

    char label[12];
    snprintf(label, sizeof(label), "DRIVE %d", d);
    cyd_gfx_text(cyd_font_small, 48, y + 3, label, COL_MUTED);
    if (mounted)
    {
        cyd_gfx_text(cyd_font_body, 48, y + 16, drive.name, COL_TEXT, CYD_LEFT, 200);
        cyd_gfx_round_rect(256, y + 10, 28, 16, 8, drive.writable ? COL_AMBER : COL_SURFACE_HI);
        cyd_gfx_text(cyd_font_small, 270, y + 11, drive.writable ? "RW" : "RO",
                     drive.writable ? COL_BG : COL_MUTED, CYD_CENTER);
    }
    else
        cyd_gfx_text(cyd_font_body, 48, y + 16, "Empty", COL_DIM);
    cyd_gfx_icon(cyd_icon_chevron_right, 290, y + 10, COL_DIM);
    add_hit(8, y - 2, 304, 40, CYD_ACT_DRIVE, d);
}

void cyd_draw_status(const cyd_status_view &v, cyd_target pressed)
{
    begin_screen();
    draw_header(v);
    draw_chips(v);
    for (int d = 0; d < CYD_DRIVES; d++)
        draw_drive(d, v.drives[d], is_pressed(pressed, CYD_ACT_DRIVE, d));
}

// ---- Browser ----

#define LIST_Y  42
#define ROW_H   31
#define BAR_Y   204
#define BTN_W   72

static void toolbar_button(int i, const cyd_icon *icon, const char *label, cyd_action action,
                           bool enabled, uint16_t color, cyd_target pressed)
{
    int x = 8 + i * (BTN_W + 6);
    bool down = enabled && is_pressed(pressed, action);
    cyd_gfx_round_rect(x, BAR_Y, BTN_W, 32, 8, down ? COL_SURFACE_HI : COL_SURFACE);
    icon_label(x, BAR_Y, BTN_W, 32, icon, label, cyd_font_small, enabled ? color : COL_DIM);
    if (enabled)
        add_hit(x - 3, BAR_Y - 4, BTN_W + 6, 40, action);
}

void cyd_draw_browse(const cyd_browse_view &v, cyd_target pressed)
{
    begin_screen();

    if (is_pressed(pressed, CYD_ACT_BACK))
        cyd_gfx_round_rect(4, 4, 36, 32, 8, COL_SURFACE_HI);
    cyd_gfx_icon(cyd_icon_chevron_left, 12, 10, COL_TEXT);
    add_hit(0, 0, 60, 40, CYD_ACT_BACK);

    char title[16], page[16];
    snprintf(title, sizeof(title), "Drive %d", v.drive);
    snprintf(page, sizeof(page), "%d / %d", v.page + 1, v.pages);
    cyd_gfx_text(cyd_font_bold, 48, 3, title, COL_TEXT);
    int pw = cyd_gfx_text(cyd_font_small, 312, 13, page, COL_MUTED, CYD_RIGHT);
    cyd_gfx_icon(cyd_icon_sdcard, 48, 22, COL_MUTED);
    cyd_gfx_text(cyd_font_small, 66, 22, v.path, COL_MUTED, CYD_LEFT, 312 - pw - 10 - 66, true);
    cyd_gfx_fill(0, 40, CYD_GFX_W, 1, COL_BORDER);

    if (v.count == 0)
    {
        cyd_gfx_icon(cyd_icon_folder, 150, 94, COL_DIM);
        cyd_gfx_text(cyd_font_body, 160, 122, "No disk images here", COL_MUTED, CYD_CENTER);
    }
    for (int r = 0; r < v.count; r++)
    {
        const cyd_browse_row &row = v.rows[r];
        int y = LIST_Y + r * ROW_H;
        if (is_pressed(pressed, CYD_ACT_ENTRY, r))
            cyd_gfx_round_rect(4, y, 312, ROW_H - 1, 6, COL_SURFACE_HI);
        cyd_gfx_icon(row.is_dir ? cyd_icon_folder : cyd_icon_floppy, 12, y + 5,
                     row.is_dir ? COL_AMBER : COL_GREEN);
        cyd_gfx_text(cyd_font_body, 42, y + 6, row.name, COL_TEXT, CYD_LEFT, 246);
        if (row.is_dir)
            cyd_gfx_icon(cyd_icon_chevron_right, 294, y + 7, COL_DIM);
        if (r < v.count - 1)
            cyd_gfx_fill(42, y + ROW_H - 1, 270, 1, COL_BORDER);
        add_hit(0, y, CYD_GFX_W, ROW_H, CYD_ACT_ENTRY, r);
    }

    toolbar_button(0, &cyd_icon_folder_up, "Up", CYD_ACT_UP, v.can_go_up, COL_TEXT, pressed);
    toolbar_button(1, &cyd_icon_chevron_left, nullptr, CYD_ACT_PREV, v.page > 0, COL_TEXT, pressed);
    toolbar_button(2, &cyd_icon_chevron_right_btn, nullptr, CYD_ACT_NEXT, v.page < v.pages - 1,
                   COL_TEXT, pressed);
    toolbar_button(3, &cyd_icon_eject, "Eject", CYD_ACT_EJECT, v.drive_mounted, COL_RED, pressed);
}

// ---- Mount confirmation ----

void cyd_draw_confirm(int drive, const char *name, cyd_target pressed)
{
    begin_screen();
    cyd_gfx_round_rect(16, 16, 288, 208, 14, COL_SURFACE);
    cyd_gfx_icon(cyd_icon_floppy_lg, 144, 30, COL_GREEN);

    char title[24];
    snprintf(title, sizeof(title), "Mount in Drive %d", drive);
    cyd_gfx_text(cyd_font_bold, 160, 68, title, COL_TEXT, CYD_CENTER);
    cyd_gfx_text(cyd_font_body, 160, 88, name, COL_MUTED, CYD_CENTER, 256);

    bool ro = is_pressed(pressed, CYD_ACT_MOUNT_RO), rw = is_pressed(pressed, CYD_ACT_MOUNT_RW);
    cyd_gfx_round_rect(32, 120, 124, 44, 10, ro ? COL_DIM : COL_SURFACE_HI);
    icon_label(32, 120, 124, 44, &cyd_icon_lock, "Read only", cyd_font_body, COL_TEXT);
    add_hit(28, 116, 132, 52, CYD_ACT_MOUNT_RO);

    cyd_gfx_round_rect(164, 120, 124, 44, 10, rw ? COL_GREEN_DK : COL_GREEN);
    icon_label(164, 120, 124, 44, &cyd_icon_pencil, "Read/Write", cyd_font_bold, COL_BG);
    add_hit(160, 116, 132, 52, CYD_ACT_MOUNT_RW);

    if (is_pressed(pressed, CYD_ACT_BACK))
        cyd_gfx_round_rect(32, 174, 256, 38, 10, COL_SURFACE_HI);
    icon_label(32, 174, 256, 38, nullptr, "Cancel", cyd_font_body, COL_MUTED);
    add_hit(24, 170, 272, 54, CYD_ACT_BACK);
}

// ---- Message ----

void cyd_draw_message(const char *text, bool ok)
{
    begin_screen();
    cyd_gfx_round_rect(32, 52, 256, 136, 14, COL_SURFACE);
    cyd_gfx_icon(ok ? cyd_icon_check_lg : cyd_icon_alert_lg, 144, 70, ok ? COL_GREEN : COL_RED);
    cyd_gfx_text(cyd_font_bold, 160, 116, text, COL_TEXT, CYD_CENTER, 236);
    cyd_gfx_text(cyd_font_small, 160, 146, "Tap to continue", COL_MUTED, CYD_CENTER);
    add_hit(0, 0, CYD_GFX_W, CYD_GFX_H, CYD_ACT_DISMISS);
}

#endif // FUJINET_CYD
