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

#define GUI_SM_CXICON 11U
#define GUI_SM_CYICON 12U
#define GUI_SM_CXCURSOR 13U
#define GUI_SM_CYCURSOR 14U
#define GUI_SM_CXDOUBLECLK 36U
#define GUI_SM_CYDOUBLECLK 37U
#define GUI_SM_CXSMICON 49U
#define GUI_SM_CYSMICON 50U

/**
 * @brief A system metric, as Windows 95 answered it (Q06METR); 0 past the table
 *
 * The reference machine's desktop has no taskbar, as this one has none:
 * SM_CYFULLSCREEN and SM_CYMAXIMIZED are the whole screen's, and
 * SM_ARRANGE leaves minimized windows on the desktop as Program Manager does.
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
