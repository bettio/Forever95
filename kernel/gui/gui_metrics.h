/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_METRICS_H_
#define _GUI_METRICS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_window.h"

/* GetSystemMetrics's indexes, SM_CXSCREEN to SM_CMETRICS's 80 as Windows 95 had them. */
#define GUI_METRICS 80U

#define GUI_SM_CYFULLSCREEN 17U
#define GUI_SM_CXDOUBLECLK 36U
#define GUI_SM_CYDOUBLECLK 37U
#define GUI_SM_CXMAXIMIZED 61U
#define GUI_SM_CYMAXIMIZED 62U

/**
 * @brief A system metric, as Windows 95 answered it (Q06METR); 0 past the table
 *
 * The reference machine had a taskbar 28 pixels high, and this desktop has
 * none, so the two metrics it shortened are the whole screen's here:
 * SM_CYFULLSCREEN and SM_CYMAXIMIZED, as maximizing measured (Q15NCWIN).
 */
int32_t gui_metric(uint32_t index);

/**
 * @brief AdjustWindowRectEx: the window rectangle whose client area is @p client
 *
 * The frame and caption the style asks for are added as they are taken
 * away for a window's client area, WS_OVERLAPPED's implied caption not
 * included, as AdjustWindowRect leaves it out (Q06METR).
 */
RECT gui_metrics_adjust(uint32_t style, uint32_t ex_style, RECT client);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_METRICS_H_ */
