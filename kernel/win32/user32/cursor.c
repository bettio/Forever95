/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_gateway.h"

/*
 * A stock cursor's handle. There is no pointer on screen yet, so a cursor is
 * only a name a program keeps in its window class; each stock one gets a
 * handle of its own that never changes, as Windows 95's did (Q07HANDL).
 */
#define CURSOR_HANDLE_BASE 0x1500U

static const uint32_t stock_cursors[] = {
    IDC_ARROW,    IDC_IBEAM,    IDC_WAIT,   IDC_CROSS,  IDC_UPARROW, IDC_SIZE, IDC_ICON,
    IDC_SIZENWSE, IDC_SIZENESW, IDC_SIZEWE, IDC_SIZENS, IDC_SIZEALL, IDC_NO,   IDC_APPSTARTING,
};

/*
 * A name whose upper sixteen bits are zero is a resource number, which is how
 * the IDC_ constants reach it. A program's own cursors live in its resources,
 * which nothing reads yet, so those are not found (PROVISIONAL, ADR-072).
 */
uint32_t user32_arrow_cursor(void)
{
    return CURSOR_HANDLE_BASE;
}

DWORD WINAPI u32_LoadCursorA(DWORD hInstance, const char *lpCursorName)
{
    GuiCall call;
    uint32_t name = (uint32_t) (uintptr_t) lpCursorName;
    DWORD cursor = 0;

    gui_gateway_enter(&call, GuiOpLoadCursor);

    if (hInstance == 0 && (name & 0xFFFF0000U) == 0) {
        for (uint32_t index = 0; index < sizeof(stock_cursors) / sizeof(stock_cursors[0]);
             index++) {
            if (stock_cursors[index] == name) {
                cursor = CURSOR_HANDLE_BASE + index * 4;
            }
        }
    }

    gui_gateway_leave(&call);

    return cursor;
}
