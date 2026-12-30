/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Handles between widths (ADR-279's tables, w16_handles.h). A window's low
 * word widens to the value last seen for it while that window lives; a
 * window 16-bit code never got from us (another process's, as a registered
 * message's word carries one) is found by walking every window, then kept.
 * So a low word names whatever window holds its slot now, as a Windows 95
 * handle does. A DC, a menu or an icon is only ever the task's own, made
 * through us, so a low word not seen is passed on as it is.
 */

#include "w16_handlers.h"

uint16_t w16_window16(W16Host *host, uint32_t hwnd)
{
    return w16_handle_cut(&host->handles, W16HandleWindow, hwnd);
}

uint32_t w16_window32(W16Host *host, uint16_t low)
{
    uint32_t hwnd = 0;

    if (low == 0) {
        return 0;
    }
    if (w16_handle_find(&host->handles, W16HandleWindow, low, &hwnd) &&
        host->os->is_window(host->os_context, hwnd)) {
        return hwnd;
    }
    if (host->os->find_window(host->os_context, low, &hwnd)) {
        (void) w16_handle_cut(&host->handles, W16HandleWindow, hwnd);
        return hwnd;
    }

    return low;
}

uint16_t w16_object16(W16Host *host, w16_handle_t kind, uint32_t full)
{
    return w16_handle_cut(&host->handles, kind, full);
}

uint32_t w16_object32(W16Host *host, w16_handle_t kind, uint16_t low)
{
    uint32_t full = low;

    (void) w16_handle_find(&host->handles, kind, low, &full);

    return kind == W16HandleDc && host->current_dc != NULL ? host->current_dc(full) : full;
}
