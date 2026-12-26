/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The games' drawing calls, asked as Q53GAME asked Windows 95: an information
 * context of the display, which answers like the screen and draws nothing;
 * GetDCOrgEx of a client, a window, the screen, a memory DC, the information
 * context and nothing; FlashWindow's answers as the caption turns over; and
 * LineDDA's points, which are LineTo's; and a one-bit bitmap of red and white
 * loaded in colour. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    long x;
    long y;
} POINT;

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

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define HORZRES 8
#define VERTRES 10
#define BITSPIXEL 12
#define LOGPIXELSX 88
#define OBJ_DC 3
#define CLR_INVALID 0xFFFFFFFFUL
#define SYSTEM_FONT 13
#define FLASH_ON 64

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindowDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FlashWindow(void *hWnd, int bInvert);
__declspec(dllimport) void *__stdcall LoadBitmapA(void *hInstance, const char *lpBitmapName);
__declspec(dllimport) void *__stdcall LoadImageA(void *hInst, const char *name, unsigned int type,
                                                 int cx, int cy, unsigned int fuLoad);
__declspec(dllimport) void *__stdcall CreateICA(const char *lpszDriver, const char *lpszDevice,
                                               const char *lpszOutput, const void *lpdvmInit);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall GetDeviceCaps(void *hdc, int nIndex);
__declspec(dllimport) unsigned long __stdcall GetObjectType(void *h);
__declspec(dllimport) int __stdcall Rectangle(void *hdc, int nLeftRect, int nTopRect,
                                             int nRightRect, int nBottomRect);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) int __stdcall GetDCOrgEx(void *hdc, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall LineDDA(int nXStart, int nYStart, int nXEnd, int nYEnd,
                                           void *lpLineFunc, long lpData);

static unsigned long before_call;
static int stack_balanced = 1;
static unsigned char points[32];
static unsigned long point_count;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Each point as Q53GAME printed it: a hex digit of x, one of y. */
static void __stdcall dda_point(int x, int y, long data)
{
    if (point_count < sizeof(points) && data == 0x5A) {
        points[point_count++] = (unsigned char) (((x & 15) << 4) | (y & 15));
    }
}

/* Q53GAME ic, iccap and icdraw. */
static int information_right(void)
{
    void *screen = GetDC(0);
    void *ic;
    void *font;
    int right;
    int drawn;
    unsigned long pixel;

    CALL(ic = CreateICA("DISPLAY", 0, 0, 0));
    right = ic != 0 && GetObjectType(ic) == OBJ_DC;
    right = right && GetDeviceCaps(ic, HORZRES) == GetDeviceCaps(screen, HORZRES) &&
            GetDeviceCaps(ic, VERTRES) == GetDeviceCaps(screen, VERTRES) &&
            GetDeviceCaps(ic, BITSPIXEL) == GetDeviceCaps(screen, BITSPIXEL) &&
            GetDeviceCaps(ic, LOGPIXELSX) == 96;
    CALL(drawn = Rectangle(ic, 0, 0, 10, 10));
    CALL(pixel = GetPixel(ic, 1, 1));
    CALL(font = SelectObject(ic, GetStockObject(SYSTEM_FONT)));
    right = right && !drawn && pixel == CLR_INVALID && font != 0;
    {
        POINT origin = {-999, -999};
        int answer;

        CALL(answer = GetDCOrgEx(ic, &origin));
        right = right && answer && origin.x == 0 && origin.y == 0;
    }
    CALL(right = right && DeleteDC(ic));
    ReleaseDC(0, screen);

    return right;
}

static int origin_is(void *dc, long x, long y)
{
    POINT origin = {-999, -999};
    int answer;

    CALL(answer = GetDCOrgEx(dc, &origin));

    return answer && origin.x == x && origin.y == y;
}

/* Q53GAME dcorg. */
static int origins_right(void *window)
{
    POINT client = {0, 0};
    void *dc;
    int right;

    ClientToScreen(window, &client);
    dc = GetDC(window);
    right = origin_is(dc, client.x, client.y);
    ReleaseDC(window, dc);
    dc = GetWindowDC(window);
    right = right && origin_is(dc, 40, 40);
    ReleaseDC(window, dc);
    dc = GetDC(0);
    right = right && origin_is(dc, 0, 0);
    ReleaseDC(0, dc);
    dc = CreateCompatibleDC(0);
    right = right && origin_is(dc, 0, 0);
    DeleteDC(dc);

    {
        POINT origin = {-999, -999};
        int answer;

        CALL(answer = GetDCOrgEx(0, &origin));
        right = right && !answer && origin.x == -999;
    }

    return right;
}

/* Q53GAME flash: t1 t2 t3 f1 f2 t4 f3 answer 64 0 64 0 64 64 0. */
static int flash_right(void *window)
{
    static const int inverts[7] = {1, 1, 1, 0, 0, 1, 0};
    static const int answers[7] = {FLASH_ON, 0, FLASH_ON, 0, FLASH_ON, FLASH_ON, 0};
    int i;
    int right = 1;

    for (i = 0; i < 7; i++) {
        int answer;

        CALL(answer = FlashWindow(window, inverts[i]));
        right = right && answer == answers[i];
    }

    return right;
}

/* The first byte of the red bitmap's bits in its file. */
#define RED_FIRST_BYTE 0xAAU

/*
 * A one-bit bitmap with a black and white table loads monochrome; one with a
 * red and white table, as CARDS.DLL's red number cards are, keeps its red
 * and loads at the screen's depth.
 */
static int bitmaps_right(void)
{
    void *mono;
    void *red;
    BITMAP mono_info;
    BITMAP red_info;
    int right;

    CALL(mono = LoadBitmapA(GetModuleHandleA(0), (const char *) 1));
    CALL(red = LoadBitmapA(GetModuleHandleA(0), (const char *) 2));
    right = mono != 0 && red != 0 && GetObjectA(mono, sizeof(mono_info), &mono_info) != 0 &&
            GetObjectA(red, sizeof(red_info), &red_info) != 0;
    right = right && mono_info.bmBitsPixel == 1 && red_info.bmBitsPixel > 1 &&
            mono_info.bmWidth == 8 && red_info.bmWidth == 8;
    DeleteObject(mono);
    DeleteObject(red);
    /* With LR_CREATEDIBSECTION it is a section of its own depth, its bits to be read there. */
    CALL(red = LoadImageA(GetModuleHandleA(0), (const char *) 2, 0, 0, 0, 0x2000U));
    right = right && red != 0 && GetObjectA(red, sizeof(red_info), &red_info) != 0 &&
            red_info.bmBitsPixel == 1 && red_info.bmWidthBytes == 4 && red_info.bmBits != 0 &&
            ((const unsigned char *) red_info.bmBits)[0] == RED_FIRST_BYTE;
    DeleteObject(red);

    return right;
}

/* Q53GAME linedda s_l and zero. */
static int dda_right(void)
{
    static const unsigned char expected[11] = {0xD8, 0xC8, 0xB7, 0xA7, 0x97, 0x86,
                                               0x76, 0x65, 0x55, 0x45, 0x34};
    unsigned long i;
    int answer;
    int right;

    point_count = 0;
    CALL(answer = LineDDA(13, 8, 2, 4, (void *) dda_point, 0x5A));
    right = answer != 0 && point_count == 11;
    for (i = 0; right && i < 11; i++) {
        right = points[i] == expected[i];
    }
    point_count = 0;
    CALL(answer = LineDDA(7, 7, 7, 7, (void *) dda_point, 0x5A));

    return right && answer == 0 && point_count == 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;
    void *window;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_GAMEGDI";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_GAMEGDI", "games", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, 0,
                             0, GetModuleHandleA(0), 0);
    ShowWindow(window, SW_SHOW);

    if (information_right()) {
        checks |= APP_GUI_GAMEGDI_INFORMATION;
    }
    if (window != 0 && origins_right(window)) {
        checks |= APP_GUI_GAMEGDI_ORIGINS;
    }
    if (window != 0 && flash_right(window)) {
        checks |= APP_GUI_GAMEGDI_FLASH;
    }
    if (dda_right()) {
        checks |= APP_GUI_GAMEGDI_DDA;
    }
    if (bitmaps_right()) {
        checks |= APP_GUI_GAMEGDI_BITMAPS;
    }
    if (stack_balanced) {
        checks |= APP_GUI_GAMEGDI_STACK_BALANCE;
    }

    DestroyWindow(window);
    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
