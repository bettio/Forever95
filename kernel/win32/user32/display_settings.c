/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * EnumDisplaySettingsA and ChangeDisplaySettingsA as Windows 95 answers them
 * (run V1, ADR-405): the modes are the sizes the display server lists, each at
 * the screen's 32 bits, and a change is made inside the call: the desktop goes
 * to a surface of the new size, the window system follows it, and every
 * top-level window hears of it before the call returns.
 */
#include "user32.h"

#include "display_server.h"
#include "gdi32.h"
#include "gui_gateway.h"
#include "gui_region.h"
#include "gui_screen.h"
#include "libk.h"
#include "process.h"
#include "registry.h"
#include "served.h"
#include "user32_internal.h"
#include "user_access.h"

/* DEVMODEA as Windows 95 lays it out, 148 bytes: where the display calls read and write. */
#define DEVMODE_BYTES 148U
#define DEVMODE_SIZE 36U
#define DEVMODE_FIELDS 40U
#define DEVMODE_LOG_PIXELS 102U
#define DEVMODE_BITS_PER_PEL 104U
/* The fewest bytes ChangeDisplaySettingsA reads a mode from: through dmDisplayFrequency. */
#define DEVMODE_DISPLAY_BYTES 124U
#define DM_BITSPERPEL 0x00040000U
#define DM_PELSWIDTH 0x00080000U
#define DM_PELSHEIGHT 0x00100000U
#define DM_DISPLAY_FIELDS (DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT)
/* EnumDisplaySettingsA's indexes Windows NT gave meanings: Windows 95 lists them as modes. */
#define ENUM_CURRENT_SETTINGS 0xFFFFFFFFU
#define ENUM_REGISTRY_SETTINGS 0xFFFFFFFEU

#define CDS_UPDATEREGISTRY 0x00000001U
#define CDS_TEST 0x00000002U
#define CDS_FULLSCREEN 0x00000004U
#define CDS_RESET 0x40000000U

#define DISP_CHANGE_SUCCESSFUL 0
#define DISP_CHANGE_FAILED (-1)
#define DISP_CHANGE_BADMODE (-2)
#define DISP_CHANGE_BADFLAGS (-4)

#define SETTINGS_KEY "Display\\Settings"
/* Two numbers, a comma and the terminator. */
#define RESOLUTION_BYTES (2U * LIBK_DEC32_SIZE)

/*
 * The modes, smallest first, each at the screen's depth: Windows 95 lists its
 * driver's by depth, then by size, and ours has one depth. dmSize and
 * dmDriverExtra are written before anything is asked, so a refusal writes
 * them too; a mode then writes dmFields, dmLogPixels and the display fields,
 * and leaves the rest as it was (Q105MODE: up to byte 123, dmDeviceName,
 * dmSpecVersion, dmDriverVersion and byte 44 kept). Only the NULL device is
 * known (Q105MODE disp, disp2). The indexes -1 and -2 answer TRUE with a mode
 * of zeros, as -2 did (Q105MODE regs; PROVISIONAL for -1, which wrote
 * garbage). The last error is never set.
 */
BOOL WINAPI u32_EnumDisplaySettingsA(const char *lpszDeviceName, DWORD iModeNum, void *lpDevMode)
{
    uint8_t *mode = lpDevMode;
    uint16_t head[2] = {DEVMODE_BYTES, 0};

    if (mode == NULL || !process_copy_out(mode + DEVMODE_SIZE, head, sizeof(head)) ||
        lpszDeviceName != NULL) {
        return FALSE;
    }

    DisplaySize sizes[DISPLAY_SERVER_MODES];
    uint32_t count = display_sizes(sizes, DISPLAY_SERVER_MODES);
    DisplaySize size = {0, 0};

    if (iModeNum < count) {
        size = sizes[iModeNum];
    } else if (iModeNum != ENUM_CURRENT_SETTINGS && iModeNum != ENUM_REGISTRY_SETTINGS) {
        return FALSE;
    }

    uint32_t fields = DM_DISPLAY_FIELDS;
    uint16_t log_pixels = SCREEN_DPI;
    uint32_t display[5] = {size.width != 0 ? SCREEN_BITS_PER_PIXEL : 0U, size.width, size.height, 0,
                           0};

    return process_copy_out(mode + DEVMODE_FIELDS, &fields, sizeof(fields)) &&
           process_copy_out(mode + DEVMODE_LOG_PIXELS, &log_pixels, sizeof(log_pixels)) &&
           process_copy_out(mode + DEVMODE_BITS_PER_PEL, display, sizeof(display));
}

/* Whether the display server lists a size. */
static bool listed(uint32_t width, uint32_t height)
{
    DisplaySize sizes[DISPLAY_SERVER_MODES];
    uint32_t count = display_sizes(sizes, DISPLAY_SERVER_MODES);

    for (uint32_t index = 0; index < count; index++) {
        if (sizes[index].width == width && sizes[index].height == height) {
            return true;
        }
    }

    return false;
}

/* "W,H", as Windows 95 keeps a resolution, into @p out. */
static bool parse_resolution(const RegistryValueView *value, uint32_t *width, uint32_t *height)
{
    uint32_t numbers[2] = {0, 0};
    uint32_t which = 0;
    uint32_t digits = 0;

    for (uint32_t index = 0; index < value->data_length && value->data[index] != '\0'; index++) {
        char c = (char) value->data[index];

        if (c == ',' && which == 0 && digits != 0) {
            which = 1;
            digits = 0;
        } else if (c >= '0' && c <= '9' && digits < 6) {
            numbers[which] = numbers[which] * 10U + (uint32_t) (c - '0');
            digits++;
        } else if (c != ' ') {
            return false;
        }
    }
    if (which != 1 || digits == 0) {
        return false;
    }
    *width = numbers[0];
    *height = numbers[1];

    return true;
}

/*
 * The mode kept in HKEY_CURRENT_CONFIG\Display\Settings, Resolution "W,H"
 * (Q105SWCH reg), else the boot's.
 */
static void kept_mode(uint32_t *width, uint32_t *height)
{
    Registry *registry = registry_machine();
    RegistryValueView value;
    uint32_t key;

    *width = GUI_SCREEN_BOOT_WIDTH;
    *height = GUI_SCREEN_BOOT_HEIGHT;
    if (registry_open(registry, REGISTRY_CURRENT_CONFIG, SETTINGS_KEY, false, &key, NULL) !=
        RegistryOk) {
        return;
    }
    if (registry_query(registry, key, "Resolution", &value) == RegistryOk) {
        (void) parse_resolution(&value, width, height);
    }
    (void) registry_close(registry, key);
}

static void set_string(Registry *registry, uint32_t key, const char *name, const char *text)
{
    (void) registry_set(registry, key, name, REGISTRY_TYPE_SZ, (const uint8_t *) text,
                        (uint32_t) strlen(text) + 1U);
}

/*
 * CDS_UPDATEREGISTRY's: the mode as Windows 95 keeps it, Resolution "W,H"
 * and BitsPerPixel, both strings (Q105SWCH reg800: written, read back by the
 * next boot's settings), and nothing else of the key.
 */
static void keep_mode(uint32_t width, uint32_t height)
{
    Registry *registry = registry_machine();
    char resolution[RESOLUTION_BYTES];
    char number[LIBK_DEC32_SIZE];
    uint32_t key;

    if (registry_open(registry, REGISTRY_CURRENT_CONFIG, SETTINGS_KEY, true, &key, NULL) !=
        RegistryOk) {
        return;
    }
    size_t length;

    libk_u32_to_dec(width, number);
    length = strlen(number);
    memcpy(resolution, number, length);
    resolution[length++] = ',';
    libk_u32_to_dec(height, number);
    memcpy(resolution + length, number, strlen(number) + 1U);
    set_string(registry, key, "Resolution", resolution);
    libk_u32_to_dec(SCREEN_BITS_PER_PIXEL, number);
    set_string(registry, key, "BitsPerPixel", number);
    (void) registry_close(registry, key);
    registry_keep_changed();
}

/*
 * The change itself (Q105SWCH to800, back): the pointer, the drag outline
 * and the carets come off the old screen, the display server shows the new
 * size (waited for outside the gateway, where nothing may wait), the
 * wallpaper is taken again for it, and then the window system follows.
 */
static LONG change_screen(uint32_t width, uint32_t height, bool windows_follow)
{
    RECT old_screen = gui_screen_rect();
    GuiRegion whole;
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDisplayChange);
    gui_region_init(&whole, old_screen);
    user32_draw_begin(&whole);
    gui_gateway_leave(&call);

    display_change_t changed = display_change(width, height);

    if (changed == DisplayChangeDone) {
        user32_wallpaper_resize(width, height);
    }

    gui_gateway_enter(&call, GuiOpDisplayChange);
    if (changed == DisplayChangeDone) {
        user32_screen_changed(&call, old_screen, windows_follow);
    }
    user32_draw_end();
    gui_gateway_leave(&call);

    return changed == DisplayChangeDone ? DISP_CHANGE_SUCCESSFUL : DISP_CHANGE_FAILED;
}

LONG user32_change_screen(uint32_t width, uint32_t height)
{
    return change_screen(width, height, true);
}

/*
 * V1's answers (Q105CDS under CDS_TEST, Q105SWCH for real): flags Windows 95
 * does not know, or CDS_TEST with CDS_UPDATEREGISTRY, are bad flags; NULL is
 * the kept mode; a DEVMODE too short for the display fields is a bad mode; a
 * field not named, or named as 0, is the screen's own; a size the server does
 * not list, or another depth, cannot be shown (Windows 95's driver lists
 * other depths, which answer DISP_CHANGE_RESTART; ours lists none); the
 * refresh rate is not read. The mode shown already, and any mode under
 * CDS_TEST, answer at once; CDS_UPDATEREGISTRY keeps a mode made. The last
 * error is never set. A DEVMODE that cannot be read is a bad mode
 * (PROVISIONAL: not measured).
 */
LONG WINAPI u32_ChangeDisplaySettingsA(const void *lpDevMode, DWORD dwFlags)
{
    uint32_t known = CDS_UPDATEREGISTRY | CDS_TEST | CDS_FULLSCREEN | CDS_RESET;
    uint32_t width = (uint32_t) gui_screen_width();
    uint32_t height = (uint32_t) gui_screen_height();
    uint32_t bits = SCREEN_BITS_PER_PIXEL;

    if ((dwFlags & ~known) != 0 ||
        (dwFlags & (CDS_TEST | CDS_UPDATEREGISTRY)) == (CDS_TEST | CDS_UPDATEREGISTRY)) {
        return DISP_CHANGE_BADFLAGS;
    }
    if (lpDevMode == NULL) {
        kept_mode(&width, &height);
    } else {
        const uint8_t *mode = lpDevMode;
        uint16_t size = 0;
        uint32_t fields = 0;
        uint32_t asked[3] = {0, 0, 0};

        if (!process_copy_in(&size, mode + DEVMODE_SIZE, sizeof(size)) ||
            !process_copy_in(&fields, mode + DEVMODE_FIELDS, sizeof(fields)) ||
            !process_copy_in(asked, mode + DEVMODE_BITS_PER_PEL, sizeof(asked))) {
            return DISP_CHANGE_BADMODE;
        }
        if (size < DEVMODE_DISPLAY_BYTES) {
            return DISP_CHANGE_BADMODE;
        }
        if ((fields & DM_BITSPERPEL) != 0 && asked[0] != 0) {
            bits = asked[0];
        }
        if ((fields & DM_PELSWIDTH) != 0 && asked[1] != 0) {
            width = asked[1];
        }
        if ((fields & DM_PELSHEIGHT) != 0 && asked[2] != 0) {
            height = asked[2];
        }
    }
    if (bits != SCREEN_BITS_PER_PIXEL || !listed(width, height)) {
        return DISP_CHANGE_FAILED;
    }

    LONG answer = DISP_CHANGE_SUCCESSFUL;

    if ((dwFlags & CDS_TEST) == 0 &&
        (width != (uint32_t) gui_screen_width() || height != (uint32_t) gui_screen_height())) {
        /* A full-screen program's own mode leaves the other windows where they are. */
        answer = change_screen(width, height, (dwFlags & CDS_FULLSCREEN) == 0);
    }
    if (answer == DISP_CHANGE_SUCCESSFUL && (dwFlags & CDS_UPDATEREGISTRY) != 0) {
        keep_mode(width, height);
    }

    return answer;
}
