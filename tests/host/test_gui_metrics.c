/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Every system metric Q06METR read on Windows 95 is held here to the trace
 * itself, w95tests/REF/OSR2/RESULTS/AUTO/Q06METR.TXT, and so is every
 * rectangle it asked AdjustWindowRect for.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_frame.h"
#include "gui_metrics.h"
#include "gui_window.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q06METR.TXT"
#define ADJUST_TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q43USER.TXT"

#define WS_POPUP 0x80000000U
#define WS_BORDER 0x00800000U
#define WS_CAPTION 0x00C00000U
#define WS_SYSMENU 0x00080000U
#define WS_THICKFRAME 0x00040000U
#define WS_OVERLAPPEDWINDOW 0x00CF0000U

static char trace[16384];

static bool load_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");

    if (file == NULL) {
        return false;
    }

    size_t size = fread(trace, 1, sizeof(trace) - 1, file);

    trace[size] = '\0';
    fclose(file);

    return size > 0 && size < sizeof(trace) - 1;
}

static void test_metrics(void)
{
    uint32_t checked = 0;
    char message[96];

    for (const char *line = strstr(trace, "Q06METR|metrics|first="); line != NULL;
         line = strstr(line + 1, "Q06METR|metrics|first=")) {
        unsigned first = 0;

        sscanf(line, "Q06METR|metrics|first=%u", &first);

        for (unsigned column = 0; column < 6; column++) {
            char key[8];
            const char *field;
            const char *end = strchr(line, '\n');

            snprintf(key, sizeof(key), "|m%u=", column);
            field = strstr(line, key);
            if (field == NULL || (end != NULL && field > end)) {
                break;
            }

            long measured = strtol(field + strlen(key), NULL, 10);
            uint32_t index = first + column;

            snprintf(message, sizeof(message), "metric %u", index);
            host_expect_u32(message, (uint32_t) gui_metric(index), (uint32_t) measured);
            checked++;
        }
    }

    host_expect_u32("all 80 metrics are in the trace", checked, GUI_METRICS);
    host_expect_u32("past the table is 0", (uint32_t) gui_metric(GUI_METRICS), 0);
}

static void expect_adjusted(const char *style_name, uint32_t style)
{
    char prefix[64];
    char message[96];
    RECT client = {0, 0, 320, 240};
    RECT measured;

    snprintf(prefix, sizeof(prefix), "Q06METR|adjust|style=%s|rc=", style_name);

    const char *line = strstr(trace, prefix);

    snprintf(message, sizeof(message), "%s is in the trace", style_name);
    host_expect(message, line != NULL);
    if (line == NULL) {
        return;
    }

    sscanf(line + strlen(prefix), "%d,%d,%d,%d", &measured.left, &measured.top, &measured.right,
           &measured.bottom);

    RECT adjusted = gui_metrics_adjust(style, 0, client);

    snprintf(message, sizeof(message), "%s adjusts as on Windows 95", style_name);
    host_expect(message, adjusted.left == measured.left && adjusted.top == measured.top &&
                             adjusted.right == measured.right &&
                             adjusted.bottom == measured.bottom);
}

/*
 * Q43USER's AdjustWindowRectEx over nine styles, the second with a menu,
 * each from a client rectangle of 0,0,100,50: the styles and extended
 * styles the probe asked about, in its order.
 */
static void test_adjust_from_trace(void)
{
    static const uint32_t styles[9] = {
        WS_OVERLAPPEDWINDOW,  WS_OVERLAPPEDWINDOW,        WS_OVERLAPPEDWINDOW,
        WS_POPUP | WS_BORDER, WS_POPUP | WS_CAPTION,      WS_POPUP | WS_CAPTION | WS_SYSMENU,
        WS_CHILD | WS_BORDER, WS_CAPTION | WS_THICKFRAME, WS_POPUP,
    };
    static const uint32_t extended[9] = {
        0,
        0,
        WS_EX_CLIENTEDGE,
        0,
        WS_EX_DLGMODALFRAME,
        WS_EX_TOOLWINDOW,
        WS_EX_STATICEDGE,
        WS_EX_WINDOWEDGE,
        WS_EX_CLIENTEDGE | WS_EX_WINDOWEDGE,
    };
    FILE *file = fopen(ADJUST_TRACE_PATH, "rb");
    char line[160];
    uint32_t replayed = 0;

    host_expect("the Q43USER trace can be read", file != NULL);
    if (file == NULL) {
        return;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        unsigned index;
        int answer;
        long left;
        long top;
        long right;
        long bottom;
        char label[64];

        if (sscanf(line, "Q43USER|adjust|i=%u|r=%d|rc=%ld,%ld,%ld,%ld", &index, &answer, &left,
                   &top, &right, &bottom) != 6 ||
            index >= 9) {
            continue;
        }

        RECT client = {0, 0, 100, 50};
        RECT window = gui_metrics_adjust(styles[index], extended[index], client);

        /* The probe's second style asked for a menu bar, which the caller adds. */
        if (index == 1) {
            window.top -= GUI_MENU_BAR_HEIGHT;
        }
        snprintf(label, sizeof(label), "AdjustWindowRectEx's style %u", index);
        host_expect_u32(label, (uint32_t) window.left, (uint32_t) left);
        host_expect_u32(label, (uint32_t) window.top, (uint32_t) top);
        host_expect_u32(label, (uint32_t) window.right, (uint32_t) right);
        host_expect_u32(label, (uint32_t) window.bottom, (uint32_t) bottom);
        replayed++;
    }
    fclose(file);

    host_expect_u32("every adjusted style was replayed", replayed, 9);
}

/*
 * At 800x600 the metrics that follow the screen answer as V1's Q105SWCH read them after
 * its change, the work area whole (SM_CYFULLSCREEN and SM_CYMAXIMIZED there were the
 * taskbar's work area's: 553 and 580); so do a default window's width and the largest
 * track size. The screen goes back to 640x480 after, for every later test.
 */
static void test_screen_metrics(void)
{
    gui_screen_set(800, 600);

    host_expect("SM_CXSCREEN follows the screen", gui_metric(0) == 800);
    host_expect("SM_CYSCREEN follows the screen", gui_metric(1) == 600);
    host_expect("SM_CXFULLSCREEN is its width", gui_metric(16) == 800);
    host_expect("SM_CYFULLSCREEN is its height less a caption", gui_metric(17) == 581);
    host_expect("SM_CXMAXTRACK is its width and 12", gui_metric(59) == 812);
    host_expect("SM_CYMAXTRACK is its height and 12", gui_metric(60) == 612);
    host_expect("SM_CXMAXIMIZED is its width and 8", gui_metric(61) == 808);
    host_expect("SM_CYMAXIMIZED is its height and 8", gui_metric(62) == 608);

    RECT whole = {0, 0, 800, 600};
    RECT window = gui_frame_default_window(0, whole);
    MINMAXINFO limits = gui_frame_minmax(WS_OVERLAPPEDWINDOW, 0, whole);

    host_expect("a default window is three quarters of the screen across",
                window.right - window.left == 600);
    host_expect("the largest track size follows the screen",
                limits.ptMaxTrackSize.x == 812 && limits.ptMaxTrackSize.y == 612);

    RECT screen = gui_screen_rect();

    host_expect("the screen's rectangle",
                screen.left == 0 && screen.top == 0 && screen.right == 800 && screen.bottom == 600);

    gui_screen_set(0, 0);
    host_expect("a size of nothing is refused", gui_screen_width() == 800);

    gui_screen_set(GUI_SCREEN_BOOT_WIDTH, GUI_SCREEN_BOOT_HEIGHT);
    host_expect("the boot's screen again", gui_metric(0) == 640 && gui_metric(17) == 461);
}

void test_gui_metrics(void)
{
    host_expect("the Q06METR trace can be read", load_trace());

    test_metrics();
    expect_adjusted("overlappedwindow", WS_OVERLAPPEDWINDOW);
    expect_adjusted("caption_sysmenu", WS_CAPTION | WS_SYSMENU);
    expect_adjusted("caption_thick", WS_CAPTION | WS_THICKFRAME);
    expect_adjusted("popup_border", WS_POPUP | WS_BORDER);
    expect_adjusted("popup", WS_POPUP);
    test_adjust_from_trace();
    test_screen_metrics();
}
