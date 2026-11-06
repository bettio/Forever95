/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Q61OBM: every system bitmap LoadBitmapA(NULL, OBM_...) answers, drawn once
 * on a white window and photographed (PROBESH, shot O01). Q34BMP gave only
 * their sizes, depths and CRCs; three of them (OBM_CLOSE, OBM_CHECKBOXES,
 * OBM_BTNCORNERS) fit no rule tried against those CRCs, and the shot gives
 * their pixels. Like every shot it holds Windows 95's own pictures, so it
 * stays in the guest and in local/shots; the trace holds where each picture
 * was put and its size, nothing more.
 * Cell n (from 0) has its top left corner at 8 + 64 * (n % 6),
 * 8 + 48 * (n / 6) in the window's client area, which is at the screen's
 * 0,0: the window is a popup without a frame.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"

#define Q61_ID "Q61OBM"
#define Q61_COLUMNS 6
#define Q61_CELL_W 64
#define Q61_CELL_H 48
#define Q61_MARGIN 8

typedef struct Q61Obm
{
    const char *name;
    WORD id;
} Q61Obm;

/* Q34BMP's list, in its order, without the two ids that answer NULL. */
static const Q61Obm q61_obms[] = {
    {"close", 32754},    {"uparrow", 32753},  {"dnarrow", 32752},  {"rgarrow", 32751},
    {"lfarrow", 32750},  {"reduce", 32749},   {"zoom", 32748},     {"restore", 32747},
    {"reduced", 32746},  {"zoomd", 32745},    {"restored", 32744}, {"uparrowd", 32743},
    {"dnarrowd", 32742}, {"rgarrowd", 32741}, {"lfarrowd", 32740}, {"mnarrow", 32739},
    {"combo", 32738},    {"uparrowi", 32737}, {"dnarrowi", 32736}, {"rgarrowi", 32735},
    {"lfarrowi", 32734}, {"size", 32766},     {"btsize", 32761},   {"check", 32760},
    {"checkbox", 32759}, {"btncorn", 32758},
};

#define Q61_COUNT (sizeof(q61_obms) / sizeof(q61_obms[0]))

static HINSTANCE q61_instance;

static void q61_paint(HDC dc)
{
    HDC memory = CreateCompatibleDC(dc);
    DWORD index;

    /* A one-bit picture is drawn black on white whatever the DC's colours were. */
    SetTextColor(dc, RGB(0, 0, 0));
    SetBkColor(dc, RGB(255, 255, 255));
    for (index = 0; index < Q61_COUNT; index++) {
        HBITMAP bitmap = LoadBitmapA(NULL, MAKEINTRESOURCE(q61_obms[index].id));
        long x = Q61_MARGIN + Q61_CELL_W * (long) (index % Q61_COLUMNS);
        long y = Q61_MARGIN + Q61_CELL_H * (long) (index / Q61_COLUMNS);
        BITMAP info;
        HGDIOBJ old;

        probe_zero(&info, sizeof(info));
        if (bitmap == NULL || !GetObjectA(bitmap, sizeof(info), &info)) {
            continue;
        }
        old = SelectObject(memory, bitmap);
        BitBlt(dc, x, y, info.bmWidth, info.bmHeight, memory, 0, 0, SRCCOPY);
        SelectObject(memory, old);
        DeleteObject(bitmap);
    }
    DeleteDC(memory);
}

static LRESULT CALLBACK q61_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);

        q61_paint(dc);
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q61_list(void)
{
    DWORD index;

    for (index = 0; index < Q61_COUNT; index++) {
        HBITMAP bitmap = LoadBitmapA(NULL, MAKEINTRESOURCE(q61_obms[index].id));
        BITMAP info;

        probe_zero(&info, sizeof(info));
        if (bitmap != NULL) {
            GetObjectA(bitmap, sizeof(info), &info);
            DeleteObject(bitmap);
        }
        probe_start("cell");
        probe_str("f", q61_obms[index].name);
        probe_point("at", Q61_MARGIN + Q61_CELL_W * (long) (index % Q61_COLUMNS),
                    Q61_MARGIN + Q61_CELL_H * (long) (index / Q61_COLUMNS));
        probe_point("size", info.bmWidth, info.bmHeight);
        probe_u32("bpp", info.bmBitsPixel);
        probe_end();
    }
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    HWND window;
    MSG message;

    probe_no_fault_box();
    probe_begin(Q61_ID);
    probe_in_init(Q61_ID);
    q61_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_in_park();

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q61_proc;
    wc.hInstance = q61_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = "W95T_Q61OBM";
    probe_check(RegisterClassA(&wc) != 0, "class");

    window = CreateWindowExA(WS_EX_TOPMOST, "W95T_Q61OBM", "Q61OBM", WS_POPUP | WS_VISIBLE, 0, 0,
                             Q61_MARGIN * 2 + Q61_CELL_W * Q61_COLUMNS,
                             Q61_MARGIN * 2 + Q61_CELL_H * 5, NULL, NULL, q61_instance, NULL);
    probe_check(window != NULL, "window");
    probe_name_window(window, "o");
    UpdateWindow(window);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    GdiFlush();
    q61_list();
    probe_shot("O01", 0);
    DestroyWindow(window);
    probe_finish();
}
