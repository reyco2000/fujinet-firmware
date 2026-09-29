#ifndef CYD_SCREENS_H
#define CYD_SCREENS_H

/* CYD UI screen layouts. Each draw call renders a whole screen into the
 * cyd_gfx framebuffer from a plain view struct and records its touch targets. */

#include <stdint.h>

#define CYD_DRIVES      4
#define CYD_BROWSE_ROWS 5

enum cyd_action : uint8_t
{
    CYD_ACT_NONE,
    CYD_ACT_DRIVE,  // arg = drive
    CYD_ACT_ENTRY,  // arg = index into the browse page
    CYD_ACT_BACK,
    CYD_ACT_UP,
    CYD_ACT_PREV,
    CYD_ACT_NEXT,
    CYD_ACT_EJECT,
    CYD_ACT_MOUNT_RO,
    CYD_ACT_MOUNT_RW,
    CYD_ACT_DISMISS,
};

struct cyd_target
{
    cyd_action action = CYD_ACT_NONE;
    int arg = 0;
    bool operator==(const cyd_target &o) const { return action == o.action && arg == o.arg; }
};

enum cyd_link_state
{
    CYD_LINK_SERIAL,
    CYD_LINK_NO_WIFI,
    CYD_LINK_LISTENING,
    CYD_LINK_CONNECTED,
    CYD_LINK_RETRYING,
    CYD_LINK_STOPPED,
};

struct cyd_drive_view
{
    const char *name; // "" when empty
    bool writable;
};

struct cyd_status_view
{
    bool wifi;
    int wifi_bars; // 0-3
    const char *ssid;
    const char *ip;
    cyd_link_state link;
    int port;
    bool active; // bus traffic since the last frame
    uint32_t uptime_s;
    cyd_drive_view drives[CYD_DRIVES];
};

struct cyd_browse_row
{
    const char *name;
    bool is_dir;
};

struct cyd_browse_view
{
    int drive;
    const char *path;
    cyd_browse_row rows[CYD_BROWSE_ROWS];
    int count; // rows used on this page
    int page, pages;
    bool can_go_up;
    bool drive_mounted;
};

void cyd_draw_status(const cyd_status_view &v, cyd_target pressed);
void cyd_draw_browse(const cyd_browse_view &v, cyd_target pressed);
void cyd_draw_confirm(int drive, const char *name, cyd_target pressed);
void cyd_draw_message(const char *text, bool ok);

// Target under a point on the screen drawn last
cyd_target cyd_hit_test(int x, int y);

#endif // CYD_SCREENS_H
