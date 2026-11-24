/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

/*
 * The tray protocol (ADR-217): Shell_NotifyIconA and SHAppBarMessage send
 * WM_COPYDATA to the window of class Shell_TrayWnd, in whatever process it
 * is, and answer what it answers, as run 9's Q85SHL2 measured Windows 95's
 * SHELL32 against a window of that class of the probe's own (85:210-242).
 * With no such window every call answers 0 and writes nothing (85:179-209).
 */

#include "shell32.h"

#include "gui_gateway.h"
#include "libk.h"
#include "shell_page.h"
#include "user32_internal.h"
#include "user_access.h"

#define TRAY_CLASS "Shell_TrayWnd"

/* The two kinds of WM_COPYDATA the tray is sent. */
#define TRAY_APPBAR 0U
#define TRAY_NOTIFY_ICON 1U

/* NOTIFYICONDATAA's 88 bytes after a signature and the NIM_ message (85:212-222). */
#define NOTIFY_SIGNATURE 0x34753423U
#define NOTIFY_DATA_SIZE 88U
#define NOTIFY_FLAGS_FIELD 12U
#define NOTIFY_FLAGS_KEPT 0x7U
#define NOTIFY_WINDOW_FIELD 4U

/* APPBARDATA's 36 bytes, then the ABM_ message and the shared rectangle's address (85:224-240). */
#define APPBAR_DATA_SIZE 36U
#define APPBAR_WINDOW_FIELD 4U
#define APPBAR_RECT_FIELD 16U
#define ABM_QUERYPOS 2U
#define ABM_SETPOS 3U
#define ABM_GETTASKBARPOS 5U

BOOL WINAPI sh32_Shell_NotifyIconA(DWORD dwMessage, const void *lpData)
{
    GuiCall call;
    uint32_t blob[2 + NOTIFY_DATA_SIZE / 4U];
    uint32_t answer = 0;

    gui_gateway_enter(&call, GuiOpSendMessage);

    uint32_t tray = user32_find_class_window(TRAY_CLASS);

    /*
     * The structure is passed whole, whatever its cbSize says, uFlags cut
     * to its three flags (NIF_MESSAGE, NIF_ICON, NIF_TIP: 0x7F came as 7).
     */
    if (tray != 0 && process_copy_in(&blob[2], lpData, NOTIFY_DATA_SIZE)) {
        uint32_t window;

        blob[0] = NOTIFY_SIGNATURE;
        blob[1] = dwMessage;
        blob[2 + NOTIFY_FLAGS_FIELD / 4U] &= NOTIFY_FLAGS_KEPT;
        window = blob[2 + NOTIFY_WINDOW_FIELD / 4U];
        if (!user32_send_copydata(&call, tray, window, TRAY_NOTIFY_ICON, blob, sizeof(blob),
                                  &answer)) {
            answer = 0;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * APPBARDATA is copied whole even when its cbSize is 0; a cbSize past the
 * structure is refused with nothing sent (85:240-241: 40; PROVISIONAL past
 * it). For ABM_QUERYPOS, ABM_SETPOS and ABM_GETTASKBARPOS the tray is given
 * the address of a RECT both processes can write, seeded with rc (PROVISIONAL:
 * what it held before was not seen), and what the tray leaves there is
 * copied back into the caller's rc; uEdge never comes back (85:226-235).
 */
DWORD WINAPI sh32_SHAppBarMessage(DWORD dwMessage, void *pData)
{
    GuiCall call;
    uint32_t blob[APPBAR_DATA_SIZE / 4U + 2U];
    uint32_t answer = 0;
    bool shared_rect =
        dwMessage == ABM_QUERYPOS || dwMessage == ABM_SETPOS || dwMessage == ABM_GETTASKBARPOS;

    if (!process_copy_in(blob, pData, APPBAR_DATA_SIZE) || blob[0] > APPBAR_DATA_SIZE) {
        return 0;
    }

    gui_gateway_enter(&call, GuiOpSendMessage);

    uint32_t tray = user32_find_class_window(TRAY_CLASS);

    if (tray != 0) {
        uint32_t rect = shared_rect ? shell_page_block() + SHELL_PAGE_APPBAR_RECT : 0U;

        blob[APPBAR_DATA_SIZE / 4U] = dwMessage;
        blob[APPBAR_DATA_SIZE / 4U + 1U] = rect;
        if (rect != 0) {
            memcpy(shell_page_bytes(rect), (const uint8_t *) blob + APPBAR_RECT_FIELD, 16U);
        }
        if (!user32_send_copydata(&call, tray, blob[APPBAR_WINDOW_FIELD / 4U], TRAY_APPBAR, blob,
                                  sizeof(blob), &answer)) {
            answer = 0;
        } else if (rect != 0) {
            (void) process_copy_out((uint8_t *) pData + APPBAR_RECT_FIELD, shell_page_bytes(rect),
                                    16U);
        }
    }

    gui_gateway_leave(&call);

    return answer;
}
