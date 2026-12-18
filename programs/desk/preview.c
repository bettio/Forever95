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
 * The preview Display Properties shows its desktop in (ADR-408): a monitor of
 * our own drawing, its screen where Windows 95's monitor has its own, 18,19
 * to 170,131 of the 188 by 174 control (V1's DP01), and in it the desktop:
 * its colour, its pattern at its own size from the screen's top left (V1's
 * vb-09-bricks), its wallpaper made smaller in the screen's proportion,
 * tiled or centred. A page tells it what to show with DESK_PREVIEW_SHOW. The
 * picture is read from its file here: USER32's LoadImageA reads no files.
 */

#include "desk.h"

#define SCREEN_LEFT 18
#define SCREEN_TOP 19
#define SCREEN_RIGHT 170
#define SCREEN_BOTTOM 131
#define COLOR_BACKGROUND 1
#define COLOR_3DDKSHADOW 21
#define COLOR_3DLIGHT 22
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define WM_ERASEBKGND 0x0014U
#define CS_GLOBALCLASS 0x4000U
#define FILE_HEADER 14

__declspec(dllimport) int WINAPI StretchDIBits(HDC hdc, int xDest, int yDest, int DestWidth,
                                               int DestHeight, int xSrc, int ySrc, int SrcWidth,
                                               int SrcHeight, const void *lpBits,
                                               const BITMAPINFO *lpbmi, UINT iUsage, DWORD rop);
#define PICTURE_MAX 0x00400000UL

typedef struct
{
    DeskLook look;
    /* The wallpaper's file, read whole, and where its header and bits are. */
    BYTE *file;
    const BITMAPINFO *info;
    const BYTE *bits;
    int width;
    int height;
} Preview;

static Preview *preview_of(HWND window)
{
    return (Preview *) GetWindowLongA(window, 0);
}

static void fill(HDC dc, int left, int top, int right, int bottom, int colour)
{
    RECT rect = {left, top, right, bottom};

    FillRect(dc, &rect, GetSysColorBrush(colour));
}

/* A box's edges: one colour at its top and left, another at its bottom and right. */
static void edges(HDC dc, int left, int top, int right, int bottom, int top_left, int bottom_right)
{
    fill(dc, left, top, right, top + 1, top_left);
    fill(dc, left, top, left + 1, bottom, top_left);
    fill(dc, left, bottom - 1, right, bottom, bottom_right);
    fill(dc, right - 1, top, right, bottom, bottom_right);
}

/* Our monitor: a raised case, the screen sunk into it, a light, a neck and a foot. */
static void draw_monitor(HDC dc)
{
    RECT light = {150, 134, 154, 137};
    HBRUSH green = CreateSolidBrush(0x0000C000UL);

    fill(dc, 4, 4, 184, 142, COLOR_3DFACE);
    edges(dc, 4, 4, 184, 142, COLOR_3DHILIGHT, COLOR_3DDKSHADOW);
    edges(dc, 5, 5, 183, 141, COLOR_3DLIGHT, COLOR_3DSHADOW);
    edges(dc, SCREEN_LEFT - 2, SCREEN_TOP - 2, SCREEN_RIGHT + 2, SCREEN_BOTTOM + 2, COLOR_3DSHADOW,
          COLOR_3DHILIGHT);
    edges(dc, SCREEN_LEFT - 1, SCREEN_TOP - 1, SCREEN_RIGHT + 1, SCREEN_BOTTOM + 1,
          COLOR_3DDKSHADOW, COLOR_3DLIGHT);
    FillRect(dc, &light, green);
    DeleteObject(green);
    fill(dc, 74, 142, 114, 152, COLOR_3DFACE);
    edges(dc, 74, 142, 114, 152, COLOR_3DHILIGHT, COLOR_3DDKSHADOW);
    fill(dc, 44, 152, 144, 166, COLOR_3DFACE);
    edges(dc, 44, 152, 144, 166, COLOR_3DHILIGHT, COLOR_3DDKSHADOW);
}

/*
 * Windows 95's monitor where DESK.CPL carries it (a build with Windows 95's
 * assets): 184 by 170, its screen 16,17 in, so drawn at 2,2 the screen is
 * ours; its surround already the dialog's grey (win95-assets.sh).
 */
static BOOL draw_their_monitor(HDC dc)
{
    HGDIOBJ monitor = LoadBitmapA(desk_instance, MAKEINTRESOURCEA(DESK_MONITOR));
    HDC source;

    if (monitor == 0) {
        return FALSE;
    }
    source = CreateCompatibleDC(dc);
    if (source != 0) {
        HGDIOBJ old = SelectObject(source, monitor);

        BitBlt(dc, 2, 2, 184, 170, source, 0, 0, SRCCOPY);
        SelectObject(source, old);
        DeleteDC(source);
    }
    DeleteObject(monitor);

    return source != 0;
}

static void forget_picture(Preview *preview)
{
    if (preview->file != 0) {
        HeapFree(GetProcessHeap(), 0, preview->file);
    }
    preview->file = 0;
    preview->info = 0;
    preview->bits = 0;
}

/* The wallpaper's file, read whole when it is a bitmap file of a sane size. */
static void read_picture(Preview *preview)
{
    HANDLE file;
    DWORD size;
    DWORD read = 0;

    forget_picture(preview);
    if (preview->look.wallpaper[0] == '\0') {
        return;
    }
    file =
        CreateFileA(preview->look.wallpaper, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    size = GetFileSize(file, 0);
    if (size > FILE_HEADER + 40 && size <= PICTURE_MAX) {
        preview->file = (BYTE *) HeapAlloc(GetProcessHeap(), 0, size);
    }
    if (preview->file != 0 && (!ReadFile(file, preview->file, size, &read, 0) || read != size ||
                               preview->file[0] != 'B' || preview->file[1] != 'M')) {
        forget_picture(preview);
    }
    CloseHandle(file);
    if (preview->file != 0) {
        DWORD bits_at = *(const DWORD *) (preview->file + 10);

        preview->info = (const BITMAPINFO *) (preview->file + FILE_HEADER);
        preview->width = (int) preview->info->bmiHeader.biWidth;
        preview->height = (int) preview->info->bmiHeader.biHeight;
        if (bits_at >= size || preview->width <= 0 || preview->height <= 0) {
            forget_picture(preview);
            return;
        }
        preview->bits = preview->file + bits_at;
    }
}

/* The desktop in the monitor's screen: colour, pattern, then the wallpaper made smaller. */
static void draw_desktop(Preview *preview, HDC dc)
{
    int screen_width = GetSystemMetrics(SM_CXSCREEN);
    int screen_height = GetSystemMetrics(SM_CYSCREEN);
    int width = SCREEN_RIGHT - SCREEN_LEFT;
    int height = SCREEN_BOTTOM - SCREEN_TOP;

    fill(dc, SCREEN_LEFT, SCREEN_TOP, SCREEN_RIGHT, SCREEN_BOTTOM, COLOR_BACKGROUND);
    if (preview->look.patterned) {
        for (int y = 0; y < height; y++) {
            BYTE row = preview->look.pattern[y % 8];

            for (int x = 0; row != 0 && x < width; x++) {
                if ((row & (0x80U >> (x % 8))) != 0) {
                    SetPixel(dc, SCREEN_LEFT + x, SCREEN_TOP + y, 0);
                }
            }
        }
    }
    if (preview->bits == 0 || screen_width <= 0 || screen_height <= 0) {
        return;
    }

    int small_width = preview->width * width / screen_width;
    int small_height = preview->height * height / screen_height;

    if (small_width < 1) {
        small_width = 1;
    }
    if (small_height < 1) {
        small_height = 1;
    }
    if (!preview->look.tiled) {
        StretchDIBits(dc, SCREEN_LEFT + (width - small_width) / 2,
                      SCREEN_TOP + (height - small_height) / 2, small_width, small_height, 0, 0,
                      preview->width, preview->height, preview->bits, preview->info, DIB_RGB_COLORS,
                      SRCCOPY);
        return;
    }
    /* Whole tiles from the screen's top left, cut at its edges. */
    SaveDC(dc);
    IntersectClipRect(dc, SCREEN_LEFT, SCREEN_TOP, SCREEN_RIGHT, SCREEN_BOTTOM);
    for (int y = 0; y < height; y += small_height) {
        for (int x = 0; x < width; x += small_width) {
            StretchDIBits(dc, SCREEN_LEFT + x, SCREEN_TOP + y, small_width, small_height, 0, 0,
                          preview->width, preview->height, preview->bits, preview->info,
                          DIB_RGB_COLORS, SRCCOPY);
        }
    }
    RestoreDC(dc, -1);
}

static LRESULT WINAPI preview_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    Preview *preview = preview_of(window);

    switch (message) {
    case WM_CREATE:
        preview = (Preview *) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Preview));
        if (preview == 0) {
            return -1;
        }
        desk_current_look(&preview->look);
        read_picture(preview);
        SetWindowLongA(window, 0, (LONG) preview);
        return 0;
    case WM_DESTROY:
        if (preview != 0) {
            forget_picture(preview);
            HeapFree(GetProcessHeap(), 0, preview);
            SetWindowLongA(window, 0, 0);
        }
        return 0;
    case DESK_PREVIEW_SHOW:
        if (preview != 0 && lparam != 0) {
            BOOL other =
                lstrcmpiA(preview->look.wallpaper, ((const DeskLook *) lparam)->wallpaper) != 0;

            /* Byte by byte: a structure's copy would call memcpy, which no library gives us. */
            for (unsigned at = 0; at < sizeof(DeskLook); at++) {
                ((BYTE *) &preview->look)[at] = ((const BYTE *) lparam)[at];
            }
            if (other) {
                read_picture(preview);
            }
            InvalidateRect(window, 0, FALSE);
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        RECT client;
        HDC dc = BeginPaint(window, &ps);

        GetClientRect(window, &client);
        FillRect(dc, &client, GetSysColorBrush(COLOR_3DFACE));
        if (!draw_their_monitor(dc)) {
            draw_monitor(dc);
        }
        if (preview != 0) {
            draw_desktop(preview, dc);
        }
        EndPaint(window, &ps);
        return 0;
    }
    }
    (void) wparam;

    return DefWindowProcA(window, message, wparam, lparam);
}

BOOL desk_register_preview(void)
{
    WNDCLASSA preview_class;

    for (unsigned long at = 0; at < sizeof(preview_class); at++) {
        ((char *) &preview_class)[at] = 0;
    }
    preview_class.style = CS_GLOBALCLASS;
    preview_class.lpfnWndProc = preview_procedure;
    preview_class.cbWndExtra = sizeof(LONG);
    preview_class.hInstance = desk_instance;
    preview_class.hCursor = LoadCursorA(0, IDC_ARROW);
    preview_class.lpszClassName = "BackgroundPreview";

    /* Loaded a second time in a process, the class is there already. */
    return RegisterClassA(&preview_class) != 0 ||
           GetClassInfoA(desk_instance, "BackgroundPreview", &preview_class);
}
