/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Every system metric Q06METR read on Windows 95 is held here to the trace
 * itself, w95tests/REF/OSR2/RESULTS/AUTO/Q06METR.TXT, but for the two the
 * reference machine's taskbar shortened; and every rectangle it asked
 * AdjustWindowRect for.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_metrics.h"
#include "gui_window.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q06METR.TXT"

/* The taskbar was 28 pixels high; here there is none. */
#define TASKBAR_HEIGHT 28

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

static int32_t expected_metric(uint32_t index, int32_t measured)
{
    if (index == GUI_SM_CYFULLSCREEN || index == GUI_SM_CYMAXIMIZED) {
        return measured + TASKBAR_HEIGHT;
    }

    return measured;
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
            host_expect_u32(message, (uint32_t) gui_metric(index),
                            (uint32_t) expected_metric(index, (int32_t) measured));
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

void test_gui_metrics(void)
{
    host_expect("the Q06METR trace can be read", load_trace());

    test_metrics();
    expect_adjusted("overlappedwindow", WS_OVERLAPPEDWINDOW);
    expect_adjusted("caption_sysmenu", WS_CAPTION | WS_SYSMENU);
    expect_adjusted("caption_thick", WS_CAPTION | WS_THICKFRAME);
    expect_adjusted("popup_border", WS_POPUP | WS_BORDER);
    expect_adjusted("popup", WS_POPUP);
}
