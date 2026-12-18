/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * COMCTL32.DLL, ours, in ring 3 (ADR-407): the committed build's own, for
 * what our Display Properties needs, a property sheet with its tabs, the
 * trackbar and the up-down, at Windows 95's ordinals; every other export a
 * failing stub that says so (ADR-251). Images built with Windows 95's own
 * COMCTL32 carry that one instead. Its classes are registered as the module
 * is loaded, for every module of the process, as Windows 95's are, so
 * InitCommonControls only makes sure it is loaded.
 */

#include "comctl32.h"

#define ICC_SIZE 8UL

HINSTANCE comctl32_instance;

typedef struct
{
    DWORD dwSize;
    DWORD dwICC;
} INITCOMMONCONTROLSEX;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        comctl32_instance = instance;
        if (!comctl32_register_tabs() || !comctl32_register_trackbar() ||
            !comctl32_register_updown()) {
            return FALSE;
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        /* Its classes go with it, so a process that loads it again can register them again. */
        UnregisterClassA("SysTabControl32", instance);
        UnregisterClassA("msctls_trackbar32", instance);
        UnregisterClassA("msctls_updown32", instance);
    }

    return TRUE;
}

void WINAPI InitCommonControls(void)
{
}

/* Every class is there already; only the structure's size is asked after. */
BOOL WINAPI InitCommonControlsEx(const INITCOMMONCONTROLSEX *init)
{
    return init != 0 && init->dwSize == ICC_SIZE ? TRUE : FALSE;
}

void *comctl32_alloc(DWORD size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

void comctl32_free(void *block)
{
    if (block != 0) {
        HeapFree(GetProcessHeap(), 0, block);
    }
}

void comctl32_fill(HDC dc, int left, int top, int right, int bottom, int colour)
{
    RECT rect;

    if (right <= left || bottom <= top) {
        return;
    }
    rect.left = left;
    rect.top = top;
    rect.right = right;
    rect.bottom = bottom;
    FillRect(dc, &rect, GetSysColorBrush(colour));
}

void comctl32_frame(HDC dc, const RECT *rect, int top_left, int bottom_right)
{
    comctl32_fill(dc, rect->left, rect->top, rect->right - 1, rect->top + 1, top_left);
    comctl32_fill(dc, rect->left, rect->top, rect->left + 1, rect->bottom - 1, top_left);
    comctl32_fill(dc, rect->right - 1, rect->top, rect->right, rect->bottom, bottom_right);
    comctl32_fill(dc, rect->left, rect->bottom - 1, rect->right, rect->bottom, bottom_right);
}

LRESULT comctl32_notify(HWND control, UINT code)
{
    NMHDR header;

    header.hwndFrom = control;
    header.idFrom = (UINT) GetDlgCtrlID(control);
    header.code = code;

    return SendMessageA(GetParent(control), WM_NOTIFY, header.idFrom, (LPARAM) &header);
}
