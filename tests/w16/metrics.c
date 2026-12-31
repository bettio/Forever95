/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The system's metrics as a program is told them, nine of which go by the
 * Windows it is marked for: metrics4.c is this program marked for 4.0. Those
 * that the desktop's bar or the mouse make differ are left out, but for the
 * full screen's height, which is held to the work area's.
 */
#include "kit.h"

#ifndef METRICS_NAME
#define METRICS_NAME "W16METRC"
#endif

const char w16_name[] = METRICS_NAME;

/* Windows 95's, which the 3.1 headers lack. */
#define SPI_GETWORKAREA 48
#define ALL_METRICS 80
#define ARRANGE 56
#define MAXIMIZED_HEIGHT 62
#define WHEEL 75

int w16_main(void)
{
    RECT work;
    int at;
    int shown = 0;

    for (at = 0; at < ALL_METRICS; at++) {
        if (at == SM_CYFULLSCREEN || at == ARRANGE || at == MAXIMIZED_HEIGHT || at == WHEEL) {
            continue;
        }
        if (shown % 8 == 0) {
            w16_line("metrics");
            w16_dec("from", at);
        }
        w16_dec("is", GetSystemMetrics(at));
        if (++shown % 8 == 0) {
            w16_flush();
        }
    }
    w16_flush();
    SystemParametersInfo(SPI_GETWORKAREA, 0, &work, 0);
    w16_line("full");
    w16_dec("caption", work.bottom - work.top - GetSystemMetrics(SM_CYFULLSCREEN));
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
