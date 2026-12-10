#if defined(FUJINET_CYD) && defined(BUILD_COCO)

#include "cyd_ui.h"
#include "cyd_lcd.h"
#include "cyd_gfx.h"
#include "cyd_screens.h"
#include "cyd_touch.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_wifi.h"

#include "bus.h"
#include "fujiDevice.h"
#include "fnConfig.h"
#include "fnSystem.h"
#include "fnWiFi.h"
#include "disk.h"
#include "httpService.h"
#include "httpServiceBrowse.h"
#include "PSRAMAllocator.h"

#include "../../include/debug.h"

#define UI_TICK_MS        30
#define UI_REFRESH_MS     250
#define UI_MESSAGE_MS     2500
#define TOUCH_RETRY_MS    5000
#define UI_TASK_PRIO      2
#define UI_TASK_STACK     6144
#define BROWSE_MAX_FILES  512
#define FLUSH_BAND        8 // rows compared and pushed together
#define FB_PIXELS         (CYD_GFX_W * CYD_GFX_H)
#define MESSAGE_LEN       40

enum ui_screen
{
    SCREEN_STATUS,
    SCREEN_BROWSE,
    SCREEN_CONFIRM,
    SCREEN_MESSAGE,
};

struct browse_entry
{
    char name[MAX_PATHLEN];
    bool is_dir;
};

static uint16_t *s_fb = nullptr;    // frame being drawn
static uint16_t *s_shown = nullptr; // frame on the panel

static ui_screen s_screen = SCREEN_STATUS;
static cyd_target s_pressed;             // target under the finger
static int s_drive = 0;                  // drive being changed
static std::string s_path = "/";         // directory shown in the browser
static std::vector<browse_entry, PSRAMAllocator<browse_entry>> s_entries;
static int s_page = 0;
static int s_choice = -1;                // entry picked for mounting
static char s_message[MESSAGE_LEN];
static bool s_message_ok = true;
static int64_t s_message_until = 0;

static const char *basename_of(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static int64_t now_ms()
{
    return esp_timer_get_time() / 1000;
}

static cyd_link_state link_state()
{
    if (!SYSTEM_BUS.isBoIP())
        return CYD_LINK_SERIAL;
    if (!fnWiFi.connected())
        return CYD_LINK_NO_WIFI;
    switch (SYSTEM_BUS.boipState())
    {
    case BoIPConnected:
        return CYD_LINK_CONNECTED;
    case BoIPWaitConn:
        return CYD_LINK_LISTENING;
    case BoIPSuspended:
        return CYD_LINK_RETRYING;
    default:
        return CYD_LINK_STOPPED;
    }
}

static int wifi_bars()
{
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) != ESP_OK)
        return 0;
    return ap.rssi >= -60 ? 3 : ap.rssi >= -70 ? 2 : ap.rssi >= -80 ? 1 : 0;
}

// Host slot of the local SD card, or -1 when none is configured. Uses the
// config, since a fujiHost only learns its type when first mounted.
static int sd_host_slot()
{
    for (int i = 0; i < MAX_HOSTS; i++)
        if (Config.get_host_type(i) == fnConfig::host_types::HOSTTYPE_SD)
            return i;
    return -1;
}

static void show_message(bool ok, const char *fmt, int drive = 0)
{
    snprintf(s_message, sizeof(s_message), fmt, drive);
    s_message_ok = ok;
    s_message_until = now_ms() + UI_MESSAGE_MS;
    s_screen = SCREEN_MESSAGE;
}

// Directories and images the DriveWire disk device can mount
static bool is_listable(const fsdir_entry_t *e)
{
    if (e->filename[0] == '.' || strcmp(e->filename, "System Volume Information") == 0)
        return false;
    if (e->isDir)
        return true;
    mediatype_t mt = drivewireDisk::Formats::entryType(e->filename);
    return mt != MEDIATYPE_UNKNOWN && mt != MEDIATYPE_CAS;
}

// Read the whole directory up front: the host's directory stream is shared
// with CONFIG on the CoCo, so keep it open as briefly as possible.
static bool load_directory()
{
    s_entries.clear();
    s_page = 0;

    int slot = sd_host_slot();
    if (slot < 0)
        return false;
    fujiHost *host = SYSTEM_BUS.theFuji->get_host(slot);
    if (!host->mount().is_success() || !host->dir_open(s_path.c_str(), "", 0).is_success())
        return false;

    fsdir_entry_t *e;
    while ((e = host->dir_nextfile()) != nullptr && s_entries.size() < BROWSE_MAX_FILES)
    {
        if (!is_listable(e))
            continue;
        browse_entry be;
        strlcpy(be.name, e->filename, sizeof(be.name));
        size_t len = strlen(be.name);
        if (len > 1 && be.name[len - 1] == '/')
            be.name[len - 1] = '\0';
        be.is_dir = e->isDir;
        s_entries.push_back(be);
    }
    host->dir_close();
    return true;
}

static void open_browser(int drive)
{
    s_drive = drive;
    s_path = "/";
    if (sd_host_slot() < 0)
        show_message(false, "No SD host configured");
    else if (!load_directory())
        show_message(false, "Cannot read SD card");
    else
        s_screen = SCREEN_BROWSE;
}

static void mount_choice(bool writable)
{
    fnHttpBrowse::mount_params params;
    params.host_slot = sd_host_slot();
    params.device_slot = s_drive;
    params.mode = writable ? 2 : 1;
    params.filename = s_path + s_entries[s_choice].name;
    params.filename_given = true;

    fnHTTPD.clearErrMsg();
    bool ok = fnHttpBrowse::mount_file(params);
    fnHTTPD.clearErrMsg();
    show_message(ok, ok ? "Drive %d mounted" : "Mount in drive %d failed", s_drive);
}

static void eject_drive()
{
    fnHTTPD.clearErrMsg();
    bool ok = fnHttpBrowse::eject_slot(s_drive);
    fnHTTPD.clearErrMsg();
    show_message(ok, ok ? "Drive %d ejected" : "Eject drive %d failed", s_drive);
}

static int page_count()
{
    int n = (int)s_entries.size();
    return n == 0 ? 1 : (n + CYD_BROWSE_ROWS - 1) / CYD_BROWSE_ROWS;
}

static void change_dir(const std::string &path)
{
    s_path = path;
    if (!load_directory())
        show_message(false, "Cannot read SD card");
}

// ---- Screens ----

static void draw_status(bool active)
{
    cyd_status_view v = {};
    std::string ssid, ip;
    v.wifi = fnWiFi.connected();
    if (v.wifi)
    {
        ssid = fnWiFi.get_current_ssid();
        ip = fnSystem.Net.get_ip4_address_str();
        v.wifi_bars = wifi_bars();
    }
    v.ssid = ssid.c_str();
    v.ip = ip.c_str();
    v.link = link_state();
    v.port = Config.get_boip_port();
    v.active = active;
    v.uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
    for (int d = 0; d < CYD_DRIVES; d++)
    {
        fujiDisk *disk = SYSTEM_BUS.theFuji->get_disk(d);
        v.drives[d].name = disk->filename[0] ? basename_of(disk->filename) : "";
        v.drives[d].writable = disk->access_mode == DISK_ACCESS_MODE_WRITE;
    }
    cyd_draw_status(v, s_pressed);
}

static void draw_browse()
{
    cyd_browse_view v = {};
    v.drive = s_drive;
    v.path = s_path.c_str();
    v.page = s_page;
    v.pages = page_count();
    v.can_go_up = s_path.size() > 1;
    v.drive_mounted = SYSTEM_BUS.theFuji->get_disk(s_drive)->filename[0] != '\0';
    for (int r = 0; r < CYD_BROWSE_ROWS; r++)
    {
        int i = s_page * CYD_BROWSE_ROWS + r;
        if (i >= (int)s_entries.size())
            break;
        v.rows[r] = {s_entries[i].name, s_entries[i].is_dir};
        v.count++;
    }
    cyd_draw_browse(v, s_pressed);
}

static void draw_screen(bool active)
{
    switch (s_screen)
    {
    case SCREEN_STATUS:
        draw_status(active);
        break;
    case SCREEN_BROWSE:
        draw_browse();
        break;
    case SCREEN_CONFIRM:
        cyd_draw_confirm(s_drive, s_entries[s_choice].name, s_pressed);
        break;
    case SCREEN_MESSAGE:
        cyd_draw_message(s_message, s_message_ok);
        break;
    }
}

// Push only the bands that differ from what the panel shows
static void flush()
{
    for (int y = 0; y < CYD_GFX_H; y += FLUSH_BAND)
    {
        size_t off = y * CYD_GFX_W, bytes = FLUSH_BAND * CYD_GFX_W * 2;
        if (memcmp(s_fb + off, s_shown + off, bytes) != 0)
        {
            cyd_lcd_blit(0, y, CYD_GFX_W, FLUSH_BAND, s_fb + off, CYD_GFX_W);
            memcpy(s_shown + off, s_fb + off, bytes);
        }
    }
}

// ---- Touch ----

static void on_action(cyd_target t)
{
    Debug_printf("CYD touch: action %d arg %d\r\n", t.action, t.arg);

    switch (t.action)
    {
    case CYD_ACT_DRIVE:
        open_browser(t.arg);
        break;
    case CYD_ACT_ENTRY:
    {
        int i = s_page * CYD_BROWSE_ROWS + t.arg;
        if (i >= (int)s_entries.size())
            break;
        if (s_entries[i].is_dir)
            change_dir(s_path + s_entries[i].name + "/");
        else
        {
            s_choice = i;
            s_screen = SCREEN_CONFIRM;
        }
        break;
    }
    case CYD_ACT_BACK:
        s_screen = s_screen == SCREEN_CONFIRM ? SCREEN_BROWSE : SCREEN_STATUS;
        break;
    case CYD_ACT_UP:
        if (s_path.size() > 1)
            change_dir(s_path.substr(0, s_path.find_last_of('/', s_path.size() - 2) + 1));
        break;
    case CYD_ACT_PREV:
        if (s_page > 0)
            s_page--;
        break;
    case CYD_ACT_NEXT:
        if (s_page < page_count() - 1)
            s_page++;
        break;
    case CYD_ACT_EJECT:
        eject_drive();
        break;
    case CYD_ACT_MOUNT_RO:
    case CYD_ACT_MOUNT_RW:
        mount_choice(t.action == CYD_ACT_MOUNT_RW);
        break;
    case CYD_ACT_DISMISS:
        s_screen = SCREEN_STATUS;
        break;
    case CYD_ACT_NONE:
        break;
    }
}

// ---- Task ----

static void ui_task(void *arg)
{
    s_fb = (uint16_t *)heap_caps_malloc(FB_PIXELS * 2, MALLOC_CAP_SPIRAM);
    s_shown = (uint16_t *)heap_caps_calloc(FB_PIXELS, 2, MALLOC_CAP_SPIRAM);
    if (!s_fb || !s_shown || !cyd_lcd_init())
    {
        Debug_println("CYD UI: start-up failed");
        heap_caps_free(s_fb);
        heap_caps_free(s_shown);
        vTaskDelete(nullptr);
        return;
    }
    cyd_gfx_begin(s_fb);
    bool have_touch = cyd_touch_init();

    uint32_t last_activity = SYSTEM_BUS.activityCount;
    int64_t next_refresh = 0;
    int64_t next_touch_retry = now_ms() + TOUCH_RETRY_MS;
    bool was_touched = false;

    while (true)
    {
        bool changed = false;

        // Keep retrying if the touch controller did not answer at start-up
        if (!have_touch && now_ms() >= next_touch_retry)
        {
            have_touch = cyd_touch_init();
            next_touch_retry = now_ms() + TOUCH_RETRY_MS;
        }

        // Highlight on press, act on release
        int x, y;
        bool touched = have_touch && cyd_touch_read(&x, &y);
        if (touched && !was_touched)
        {
            s_pressed = cyd_hit_test(x, y);
            changed = true;
        }
        else if (!touched && was_touched)
        {
            cyd_target t = s_pressed;
            s_pressed = cyd_target();
            on_action(t);
            changed = true;
        }
        was_touched = touched;

        if (s_screen == SCREEN_MESSAGE && now_ms() >= s_message_until)
        {
            s_screen = SCREEN_STATUS;
            changed = true;
        }

        if (changed || now_ms() >= next_refresh)
        {
            uint32_t activity = SYSTEM_BUS.activityCount;
            draw_screen(activity != last_activity);
            flush();
            last_activity = activity;
            next_refresh = now_ms() + UI_REFRESH_MS;
        }

        vTaskDelay(pdMS_TO_TICKS(UI_TICK_MS));
    }
}

void cyd_ui_start()
{
    // Core 0: keep the DriveWire bus loop's core free
    xTaskCreatePinnedToCore(ui_task, "cyd_ui", UI_TASK_STACK, nullptr, UI_TASK_PRIO, nullptr, 0);
}

#endif // FUJINET_CYD && BUILD_COCO
