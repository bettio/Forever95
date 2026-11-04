/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#include "PROBEMS.H"

/* Newer than the VC++ 2.0 headers. */
#define MS_WM_NOTIFY 0x004E
#define MS_WM_NOTIFYFORMAT 0x0055
#define MS_WM_STYLECHANGING 0x007C
#define MS_WM_STYLECHANGED 0x007D
#define MS_WM_MDICREATE 0x0220
#define MS_WM_SYSTIMER 0x0118

typedef struct MsNotify
{
    HWND from;
    UINT id;
    UINT code;
} MsNotify;

typedef struct MsStyle
{
    DWORD old_style;
    DWORD new_style;
} MsStyle;

static int ms_depth;
static int ms_dispatching;
static HWND ms_windows[PROBE_MS_SUBCLASSES];
static WNDPROC ms_originals[PROBE_MS_SUBCLASSES];
static DWORD ms_count;

char probe_ms_enter(void)
{
    ms_depth++;
    return ms_dispatching && ms_depth == 1 ? 'D' : 'S';
}

void probe_ms_leave(void)
{
    ms_depth--;
}

LRESULT probe_ms_dispatch(const MSG *message)
{
    LRESULT result;

    ms_dispatching = 1;
    result = DispatchMessageA(message);
    ms_dispatching = 0;
    return result;
}

LRESULT probe_ask(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    probe_quiet++;
    result = SendMessageA(window, message, wparam, lparam);
    probe_quiet--;
    return result;
}

static int ms_has_struct(UINT message)
{
    switch (message) {
        case WM_MEASUREITEM:
        case WM_DRAWITEM:
        case WM_DELETEITEM:
        case WM_COMPAREITEM:
        case MS_WM_NOTIFY:
        case MS_WM_STYLECHANGING:
        case MS_WM_STYLECHANGED:
        case MS_WM_MDICREATE:
            return 1;
        default:
            return 0;
    }
}

static void ms_measure(const char *tag, const MEASUREITEMSTRUCT *item)
{
    probe_start(tag);
    probe_u32("t", item->CtlType);
    probe_u32("id", item->CtlID);
    probe_s32("item", (long) item->itemID);
    probe_u32("w", item->itemWidth);
    probe_u32("h", item->itemHeight);
    probe_hex("data", (DWORD) item->itemData);
    probe_end();
}

static void ms_struct(UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
        case WM_MEASUREITEM:
            ms_measure("mi", (const MEASUREITEMSTRUCT *) lparam);
            break;

        case WM_DRAWITEM: {
            const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *) lparam;

            probe_start("di");
            probe_u32("t", item->CtlType);
            probe_u32("id", item->CtlID);
            probe_s32("item", (long) item->itemID);
            probe_hex("act", item->itemAction);
            probe_hex("st", item->itemState);
            probe_window("w", item->hwndItem);
            probe_rect("rc", &item->rcItem);
            probe_hex("data", (DWORD) item->itemData);
            probe_end();
            break;
        }

        case WM_DELETEITEM: {
            const DELETEITEMSTRUCT *item = (const DELETEITEMSTRUCT *) lparam;

            probe_start("de");
            probe_u32("t", item->CtlType);
            probe_u32("id", item->CtlID);
            probe_s32("item", (long) item->itemID);
            probe_window("w", item->hwndItem);
            probe_hex("data", (DWORD) item->itemData);
            probe_end();
            break;
        }

        case WM_COMPAREITEM: {
            const COMPAREITEMSTRUCT *item = (const COMPAREITEMSTRUCT *) lparam;

            probe_start("ci");
            probe_u32("t", item->CtlType);
            probe_u32("id", item->CtlID);
            probe_window("w", item->hwndItem);
            probe_s32("i1", (long) item->itemID1);
            probe_hex("d1", (DWORD) item->itemData1);
            probe_s32("i2", (long) item->itemID2);
            probe_hex("d2", (DWORD) item->itemData2);
            probe_end();
            break;
        }

        case MS_WM_NOTIFY: {
            const MsNotify *header = (const MsNotify *) lparam;

            probe_start("nm");
            probe_window("from", header->from);
            probe_u32("id", header->id);
            probe_s32("code", (long) header->code);
            probe_end();
            break;
        }

        case MS_WM_STYLECHANGING:
        case MS_WM_STYLECHANGED: {
            const MsStyle *style = (const MsStyle *) lparam;

            probe_start("sty");
            probe_s32("w", (long) wparam);
            probe_hex("old", style->old_style);
            probe_hex("new", style->new_style);
            probe_end();
            break;
        }

        case MS_WM_MDICREATE: {
            const MDICREATESTRUCTA *create = (const MDICREATESTRUCTA *) lparam;

            probe_start("mdi");
            if (HIWORD((DWORD) create->szClass) != 0) {
                probe_str("class", create->szClass);
            } else {
                probe_hex("class", (DWORD) create->szClass);
            }
            probe_str("title", create->szTitle != NULL ? create->szTitle : "null");
            probe_hex("style", create->style);
            probe_hex("l", (DWORD) create->lParam);
            probe_end();
            /* CW_USEDEFAULT prints as -2147483648: four of them need a line of their own. */
            probe_start("mdi2");
            probe_point("pos", create->x, create->y);
            probe_point("size", create->cx, create->cy);
            probe_end();
            break;
        }

        default:
            break;
    }
}

void probe_trace_x(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == MS_WM_NOTIFYFORMAT) {
        /* wParam is the asking window's handle: named on a line of its own, never printed. */
        probe_trace(kind, window, message, 0, lparam);
        probe_start("nf");
        probe_window("from", (HWND) wparam);
        probe_end();
        return;
    }
    if (!ms_has_struct(message)) {
        probe_trace(kind, window, message, wparam, lparam);
        return;
    }
    probe_trace(kind, window, message, wparam, lparam != 0 ? 1 : 0);
    if (lparam != 0) {
        ms_struct(message, wparam, lparam);
    }
}

void probe_trace_ptr(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    probe_trace(kind, window, message, wparam, lparam != 0 ? 1 : 0);
}

void probe_result_x(UINT message, LRESULT result, LPARAM lparam)
{
    probe_result(message, result);
    if (message == WM_MEASUREITEM && lparam != 0) {
        ms_measure("mi2", (const MEASUREITEMSTRUCT *) lparam);
    }
}

WNDPROC probe_subclass_original(HWND window)
{
    DWORD index;

    for (index = 0; index < ms_count; index++) {
        if (ms_windows[index] == window) {
            return ms_originals[index];
        }
    }
    return NULL;
}

static LRESULT CALLBACK ms_subclass_proc(HWND window, UINT message, WPARAM wparam,
                                         LPARAM lparam)
{
    WNDPROC original = probe_subclass_original(window);
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != MS_WM_SYSTIMER;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (original != NULL) {
        result = CallWindowProcA((FARPROC) original, window, message, wparam, lparam);
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

int probe_unsubclass(HWND window)
{
    DWORD index;

    for (index = 0; index < ms_count; index++) {
        if (ms_windows[index] == window) {
            if (IsWindow(window) &&
                GetWindowLongA(window, GWL_WNDPROC) == (LONG) ms_subclass_proc) {
                SetWindowLongA(window, GWL_WNDPROC, (LONG) ms_originals[index]);
            }
            ms_count--;
            ms_windows[index] = ms_windows[ms_count];
            ms_originals[index] = ms_originals[ms_count];
            return 1;
        }
    }
    return 0;
}

int probe_subclass(HWND window, const char *name)
{
    if (window == NULL || ms_count >= PROBE_MS_SUBCLASSES ||
        probe_subclass_original(window) != NULL) {
        return 0;
    }
    probe_name_window(window, name);
    ms_windows[ms_count] = window;
    /* The table entry exists before the first message reaches the new procedure. */
    ms_originals[ms_count] = (WNDPROC) GetWindowLongA(window, GWL_WNDPROC);
    ms_count++;
    SetWindowLongA(window, GWL_WNDPROC, (LONG) ms_subclass_proc);
    return 1;
}
