/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * GDI32's calls Paint and MFC import that GDI here lacked (ADR-250), each
 * drawn into a memory DC and read back pixel by pixel. The rules no probe
 * measured yet are PROVISIONAL, so these checks hold what the rules say, not
 * Windows 95's pixels; B7's Q100GDI measures those. It reports through its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long biSize;
    long biWidth;
    long biHeight;
    unsigned short biPlanes;
    unsigned short biBitCount;
    unsigned long biCompression;
    unsigned long biSizeImage;
    long biXPelsPerMeter;
    long biYPelsPerMeter;
    unsigned long biClrUsed;
    unsigned long biClrImportant;
} BITMAPINFOHEADER;

typedef struct
{
    long bmType;
    long bmWidth;
    long bmHeight;
    long bmWidthBytes;
    unsigned short bmPlanes;
    unsigned short bmBitsPixel;
    void *bmBits;
} BITMAP;

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateDIBitmap(void *hdc, const BITMAPINFOHEADER *lpbmih,
                                                    unsigned long fdwInit, const void *lpbInit,
                                                    const void *lpbmi, unsigned int fuUsage);

#define CBM_INIT 0x04UL
#define DIB_RGB_COLORS 0
#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *screen;

/*
 * CreateDIBitmap: on the screen's DC a colour bitmap holding the DIB's rows,
 * the first of them the bottom one; in a fresh memory DC a monochrome one.
 */
static void check_dibitmap(void)
{
    static const BITMAPINFOHEADER header = {40, 2, 2, 1, 24, 0, 0, 0, 0, 0, 0};
    /* Two rows of two 24-bit pixels, each row padded to four bytes: blue first. */
    static const unsigned char bits[16] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0, 0,
                                           0xFF, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0, 0};
    void *memory;
    void *fresh;
    void *colour;
    void *mono;
    BITMAP described;
    unsigned long top_left;
    unsigned long bottom_left;

    CALL(memory = CreateCompatibleDC(screen));
    CALL(colour = CreateDIBitmap(screen, &header, CBM_INIT, bits, &header, DIB_RGB_COLORS));
    SelectObject(memory, colour);
    CALL(top_left = GetPixel(memory, 0, 0));
    CALL(bottom_left = GetPixel(memory, 0, 1));
    if (colour != 0 && top_left == RGB(0, 0, 0xFF) && bottom_left == RGB(0xFF, 0, 0)) {
        checks |= APP_GUI_GDIP_DIBITMAP;
    }
    DeleteDC(memory);
    DeleteObject(colour);

    CALL(fresh = CreateCompatibleDC(screen));
    CALL(mono = CreateDIBitmap(fresh, &header, 0, 0, 0, DIB_RGB_COLORS));
    app_fill(&described, 0, sizeof(described));
    GetObjectA(mono, sizeof(described), &described);
    if (mono != 0 && described.bmBitsPixel == 1 && described.bmWidth == 2 &&
        described.bmHeight == 2) {
        checks |= APP_GUI_GDIP_DIBITMAP_MONO;
    }
    DeleteDC(fresh);
    DeleteObject(mono);
}

void mainCRTStartup(void)
{
    CALL(screen = GetDC(0));

    check_dibitmap();

    ReleaseDC(0, screen);
    if (stack_balanced) {
        checks |= APP_GUI_GDIP_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
