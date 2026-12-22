/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Q113OPEN: an Open box with a program's own template, whose static 1119 says
 * where the standard controls go. Q86CDLG and Q100CDLG had it smaller than
 * those controls; here it is as large, taller, wider and both, with controls
 * of the program's right of it, below it, on its edges and inside it. For each
 * template: the box, the child, the static and every control, once laid out.
 */

#include "PROBE.H"

#include <commdlg.h>

#define Q113_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q113_SPOT 1119
#define Q113_RIGHT 201
#define Q113_BELOW 202
#define Q113_EDGE_X 203
#define Q113_EDGE_Y 204
#define Q113_INSIDE 205
#define Q113_CORNER 206
/* Windows 95's, which VC++ 2.0's headers predate. */
#ifndef OFN_EXPLORER
#define OFN_EXPLORER 0x00080000
#endif
#ifndef DS_3DLOOK
#define DS_3DLOOK 0x0004L
#endif
#ifndef DS_CONTROL
#define DS_CONTROL 0x0400L
#endif
#ifndef WM_NOTIFY
#define WM_NOTIFY 0x004E
#endif
#define Q113_INIT_DONE (-601)

typedef struct Q113Notice
{
    HWND from;
    UINT id;
    int code;
} Q113Notice;

typedef struct Q113Shape
{
    const char *name;
    short width;
    short height;
} Q113Shape;

/* In dialog units; the standard controls take 280 by 147. */
static const Q113Shape q113_shapes[] = {
    {"small", 100, 50},  {"same", 280, 147},   {"taller", 278, 154}, {"wider", 300, 140},
    {"larger", 300, 160}, {"narrow", 100, 170}, {"flat", 320, 40},
};

static const Q113Shape *q113_shape;
static WORD q113_room[512];
static int q113_told;

/* The template's items are written by hand: the resource compiler has no part in it. */
static WORD *q113_item(WORD *at, short x, short y, short cx, short cy, WORD id, DWORD style)
{
    DLGITEMTEMPLATE *item;

    if (((DWORD) at & 2) != 0) {
        at++;
    }
    item = (DLGITEMTEMPLATE *) at;
    item->style = WS_CHILD | WS_VISIBLE | style;
    item->dwExtendedStyle = 0;
    item->x = x;
    item->y = y;
    item->cx = cx;
    item->cy = cy;
    item->id = id;
    at = (WORD *) (item + 1);
    /* STATIC, no text, no data. */
    *at++ = 0xFFFF;
    *at++ = 0x0082;
    *at++ = 0;
    *at++ = 0;

    return at;
}

static HGLOBAL q113_template(const Q113Shape *shape)
{
    static const char face[] = "MS Shell Dlg";
    DLGTEMPLATE *box = (DLGTEMPLATE *) q113_room;
    WORD *at = (WORD *) (box + 1);
    HGLOBAL global;
    BYTE *copy;
    DWORD size;
    DWORD index;
    short w = shape->width;
    short h = shape->height;

    probe_zero(q113_room, sizeof(q113_room));
    box->style = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | DS_3DLOOK | DS_CONTROL | DS_SETFONT;
    box->cdit = 7;
    box->cx = (short) (w + 60);
    box->cy = (short) (h + 40);
    *at++ = 0;
    *at++ = 0;
    *at++ = 0;
    *at++ = 8;
    for (index = 0; index < sizeof(face); index++) {
        *at++ = (BYTE) face[index];
    }
    at = q113_item(at, 0, 0, w, h, Q113_SPOT, 0);
    at = q113_item(at, (short) (w + 8), 3, 40, 14, Q113_RIGHT, SS_BLACKFRAME);
    at = q113_item(at, 5, (short) (h + 6), 40, 14, Q113_BELOW, SS_BLACKFRAME);
    at = q113_item(at, w, 30, 20, 10, Q113_EDGE_X, SS_BLACKFRAME);
    at = q113_item(at, 60, h, 20, 10, Q113_EDGE_Y, SS_BLACKFRAME);
    at = q113_item(at, 20, 20, 20, 10, Q113_INSIDE, SS_BLACKFRAME);
    at = q113_item(at, (short) (w + 10), (short) (h + 10), 20, 10, Q113_CORNER, SS_BLACKFRAME);
    size = (DWORD) ((BYTE *) at - (BYTE *) q113_room);
    global = GlobalAlloc(GMEM_FIXED, size);
    copy = (BYTE *) global;
    for (index = 0; index < size; index++) {
        copy[index] = ((const BYTE *) q113_room)[index];
    }

    return global;
}

static void q113_place(const char *who, HWND window, HWND parent)
{
    RECT rect;

    if (window == NULL) {
        return;
    }
    GetWindowRect(window, &rect);
    MapWindowPoints(NULL, parent, (POINT *) &rect, 2);
    probe_start("at");
    probe_str("f", q113_shape->name);
    probe_str("w", who);
    probe_u32("id", (DWORD) GetWindowLongA(window, GWL_ID) & 0xFFFF);
    probe_rect("r", &rect);
    probe_u32("v", IsWindowVisible(window) != 0);
    probe_end();
}

static void q113_places(const char *when, HWND child)
{
    static const int standard[] = {0x0460, 0x0461, 0x0480, 0x0470, 0x0471, 0x0442, 0x0441,
                                   0x0440, 0x0410, 1,      2,      0x040E};
    HWND box = GetParent(child);
    HWND control;
    RECT rect;
    RECT client;
    DWORD index;

    GetWindowRect(box, &rect);
    GetClientRect(box, &client);
    probe_start("box");
    probe_str("f", q113_shape->name);
    probe_str("when", when);
    probe_point("size", rect.right - rect.left, rect.bottom - rect.top);
    probe_point("client", client.right, client.bottom);
    probe_end();
    q113_place("child", child, box);
    for (control = GetWindow(child, GW_CHILD); control != NULL;
         control = GetWindow(control, GW_HWNDNEXT)) {
        q113_place("mine", control, child);
    }
    for (index = 0; index < Q113_COUNT_OF(standard); index++) {
        q113_place("theirs", GetDlgItem(box, standard[index]), box);
    }
}

static UINT CALLBACK q113_hook(HWND child, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) wparam;
    if (message == WM_INITDIALOG) {
        q113_places("init", child);
        return 1;
    }
    if (message == WM_NOTIFY && ((const Q113Notice *) lparam)->code == Q113_INIT_DONE) {
        q113_places("done", child);
        q113_told = 1;
        PostMessageA(GetParent(child), WM_COMMAND, IDCANCEL, 0);
    }

    return 0;
}

void w95t_entry(void)
{
    typedef BOOL(WINAPI * Q113Open)(OPENFILENAMEA *);
    typedef DWORD(WINAPI * Q113Error)(void);
    static OPENFILENAMEA open;
    static char file[MAX_PATH];
    HMODULE dialogs = LoadLibraryA("COMDLG32.DLL");
    Q113Open open_box = (Q113Open) GetProcAddress(dialogs, "GetOpenFileNameA");
    Q113Error last_error = (Q113Error) GetProcAddress(dialogs, "CommDlgExtendedError");
    DWORD index;

    probe_begin("Q113OPEN");
    probe_no_fault_box();
    probe_start("proc");
    probe_u32("open", open_box != NULL);
    probe_u32("error", last_error != NULL);
    probe_end();
    if (open_box == NULL || last_error == NULL) {
        probe_finish();
    }
    for (index = 0; index < Q113_COUNT_OF(q113_shapes); index++) {
        HGLOBAL global = q113_template(&q113_shapes[index]);
        BOOL answer;

        q113_shape = &q113_shapes[index];
        q113_told = 0;
        probe_phase(q113_shape->name);
        probe_zero(&open, sizeof(open));
        file[0] = '\0';
        open.lStructSize = sizeof(open);
        open.hInstance = (HINSTANCE) global;
        open.lpstrFilter = "All files\0*.*\0";
        open.lpstrFile = file;
        open.nMaxFile = sizeof(file);
        open.lpstrInitialDir = "C:\\";
        open.lpfnHook = (UINT(CALLBACK *)(HWND, UINT, WPARAM, LPARAM)) q113_hook;
        open.Flags = OFN_EXPLORER | OFN_ENABLETEMPLATEHANDLE | OFN_ENABLEHOOK;
        answer = open_box(&open);
        probe_start("end");
        probe_str("f", q113_shape->name);
        probe_u32("r", (DWORD) answer);
        probe_u32("err", last_error());
        probe_u32("told", (DWORD) q113_told);
        probe_end();
        GlobalFree(global);
    }
    probe_finish();
}
