/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The screen's modes and a change of mode, as Windows 95 answered them (run
 * V1; ADR-405), over the display driver: EnumDisplaySettingsA lists MODES
 * sizes at 32 bits, smallest first, writing only the display fields; the
 * tests of ChangeDisplaySettingsA change nothing; a change to 800 by 600
 * places the windows again and tells each WM_DISPLAYCHANGE inside the call;
 * the metrics follow; the way back; under a work area a taskbar leaves, the
 * places and metrics Q105SWCH measured; a mode kept in the registry, which
 * NULL asks for; and a wallpaper larger than the boot's screen, shown whole
 * at 800 by 600. It reports what it found in its exit status (ADR-029).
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    void *hwnd;
    void *hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    unsigned int flags;
} WINDOWPOS;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall MoveWindow(void *hWnd, int X, int Y, int nWidth, int nHeight,
                                               int bRepaint);
__declspec(dllimport) void *__stdcall GetDesktopWindow(void);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) int __stdcall EnumDisplaySettingsA(const char *lpszDeviceName,
                                                         unsigned long iModeNum,
                                                         void *lpDevMode);
__declspec(dllimport) long __stdcall ChangeDisplaySettingsA(void *lpDevMode, unsigned long dwFlags);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall GetDeviceCaps(void *hdc, int nIndex);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) long __stdcall RegOpenKeyExA(unsigned long hKey, const char *lpSubKey,
                                                   unsigned long ulOptions,
                                                   unsigned long samDesired, unsigned long *phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(unsigned long hKey, const char *lpValueName,
                                                      unsigned long *lpReserved,
                                                      unsigned long *lpType, unsigned char *lpData,
                                                      unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(unsigned long hKey);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define SW_MINIMIZE 6
#define SW_MAXIMIZE 3
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_DISPLAYCHANGE 0x007EU
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SM_CXFULLSCREEN 16
#define SM_CYFULLSCREEN 17
#define SM_CXMAXTRACK 59
#define SM_CXMAXIMIZED 61
#define SM_CYMAXIMIZED 62
#define SPI_SETDESKWALLPAPER 20U
#define SPI_SETWORKAREA 47U
#define SPI_GETWORKAREA 48U
#define HORZRES 8
#define VERTRES 10
#define BITSPIXEL 12
#define HKEY_CURRENT_CONFIG 0x80000005UL
#define KEY_READ 0x00020019UL

/* DEVMODEA as Windows 95 lays it out: 148 bytes. */
#define DEVMODE_BYTES 148
#define DM_BITSPERPEL 0x00040000UL
#define DM_PELSWIDTH 0x00080000UL
#define DM_PELSHEIGHT 0x00100000UL
#define CDS_UPDATEREGISTRY 0x00000001UL
#define CDS_TEST 0x00000002UL
#define CDS_FULLSCREEN 0x00000004UL
#define DISP_CHANGE_SUCCESSFUL 0L
#define DISP_CHANGE_FAILED (-1L)
#define DISP_CHANGE_BADMODE (-2L)
#define DISP_CHANGE_BADFLAGS (-4L)
#define FILL 0xA5
/* C:\WALL.BMP's ring, RGB(200, 40, 160), and its middle, RGB(40, 160, 200). */
#define WALL_RING 0x00A028C8UL
#define WALL_MIDDLE 0x00C8A028UL

#ifndef MODES
#define MODES 1
#endif

enum
{
    PLAIN,
    OFF,
    MAXED,
    MINI,
    FULL,
    WINDOWS
};

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *windows[WINDOWS];
static int in_change;
/* What each window heard of the last change, inside the call. */
static int displays[WINDOWS];
static unsigned int display_wparam[WINDOWS];
static long display_lparam[WINDOWS];
static int plain_x = -1;
static int plain_y = -1;
static unsigned int plain_flags;

static unsigned char mode[DEVMODE_BYTES];

static void put32(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
    at[2] = (unsigned char) (value >> 16);
    at[3] = (unsigned char) (value >> 24);
}

static unsigned long get32(const unsigned char *at)
{
    return (unsigned long) at[0] | ((unsigned long) at[1] << 8) | ((unsigned long) at[2] << 16) |
           ((unsigned long) at[3] << 24);
}

static unsigned long get16(const unsigned char *at)
{
    return (unsigned long) at[0] | ((unsigned long) at[1] << 8);
}

static int which(void *window)
{
    int index;

    for (index = 0; index < WINDOWS; index++) {
        if (windows[index] == window) {
            return index;
        }
    }

    return -1;
}

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    int index = which(window);

    if (message == WM_DISPLAYCHANGE && index >= 0 && in_change) {
        displays[index]++;
        display_wparam[index] = wparam;
        display_lparam[index] = lparam;
    }
    if (message == WM_WINDOWPOSCHANGING && index == PLAIN && in_change) {
        const WINDOWPOS *position = (const WINDOWPOS *) lparam;

        plain_x = position->x;
        plain_y = position->y;
        plain_flags = position->flags;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

/* A mode of @p width by @p height at @p bits, its display fields named. */
static void make_mode(unsigned long width, unsigned long height, unsigned long bits)
{
    app_fill(mode, 0, sizeof(mode));
    mode[36] = DEVMODE_BYTES;
    put32(mode + 40, DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT);
    put32(mode + 104, bits);
    put32(mode + 108, width);
    put32(mode + 112, height);
}

static long change(unsigned long width, unsigned long height, unsigned long flags)
{
    long answer;
    int index;

    for (index = 0; index < WINDOWS; index++) {
        displays[index] = 0;
    }
    plain_x = -1;
    plain_y = -1;
    make_mode(width, height, 32);
    in_change = 1;
    CALL(answer = ChangeDisplaySettingsA(mode, flags));
    in_change = 0;

    return answer;
}

static int rect_is(void *window, long left, long top, long right, long bottom)
{
    RECT rect;
    int got;

    CALL(got = GetWindowRect(window, &rect));

    return got && rect.left == left && rect.top == top && rect.right == right &&
           rect.bottom == bottom;
}

/*
 * Every listed mode at 32 bits, smallest first, MODES of them, 640 by 480 and
 * 800 by 600 among them; dmSize and dmDriverExtra, dmFields, dmLogPixels and
 * the display fields written, dmDeviceName, dmSpecVersion and byte 44 not.
 */
static int lists_modes(void)
{
    unsigned long index;
    unsigned long last_width = 0;
    unsigned long last_height = 0;
    int ordered = 1;
    int has_800 = 0;
    int got;

    for (index = 0;; index++) {
        app_fill(mode, FILL, sizeof(mode));
        CALL(got = EnumDisplaySettingsA(0, index, mode));
        if (!got) {
            break;
        }
        if (get16(mode + 36) != DEVMODE_BYTES || get16(mode + 38) != 0 ||
            get32(mode + 40) != (DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT) ||
            get16(mode + 102) != 96 || get32(mode + 104) != 32 || get32(mode + 116) != 0 ||
            get32(mode + 120) != 0 || !app_all_bytes_are(mode, FILL, 36) ||
            !app_all_bytes_are(mode + 44, FILL, 4)) {
            return 0;
        }
        if (index == 0 && (get32(mode + 108) != 640 || get32(mode + 112) != 480)) {
            return 0;
        }
        if (get32(mode + 108) < last_width ||
            (get32(mode + 108) == last_width && get32(mode + 112) <= last_height)) {
            ordered = 0;
        }
        last_width = get32(mode + 108);
        last_height = get32(mode + 112);
        has_800 = has_800 || (last_width == 800 && last_height == 600);
    }

    /* Past the end: FALSE, dmSize written all the same, dmFields not (Q105MODE i=10). */
    return index == MODES && ordered && has_800 && get16(mode + 36) == DEVMODE_BYTES &&
           get32(mode + 40) == 0xA5A5A5A5UL;
}

/* A device other than NULL refused, dmSize written; -1 and -2 TRUE with a mode of zeros. */
static int refuses(void)
{
    int named;
    int current;
    int kept;

    app_fill(mode, FILL, sizeof(mode));
    CALL(named = EnumDisplaySettingsA("DISPLAY", 0, mode));
    if (named || get16(mode + 36) != DEVMODE_BYTES || get32(mode + 40) != 0xA5A5A5A5UL) {
        return 0;
    }
    app_fill(mode, FILL, sizeof(mode));
    CALL(current = EnumDisplaySettingsA(0, 0xFFFFFFFFUL, mode));
    if (!current || get32(mode + 108) != 0 || get32(mode + 112) != 0) {
        return 0;
    }
    app_fill(mode, FILL, sizeof(mode));
    CALL(kept = EnumDisplaySettingsA(0, 0xFFFFFFFEUL, mode));

    return kept && get32(mode + 104) == 0 && get32(mode + 108) == 0;
}

/* CDS_TEST's answers (Q105CDS); the screen stays 640 by 480 and nobody is told. */
static int tests_modes(void)
{
    long same;
    long bigger;
    long depth;
    long size;
    long short_size;
    long both;
    long unknown;
    long full;
    long unnamed;
    int index;
    int told = 0;

    in_change = 1;
    make_mode(640, 480, 32);
    CALL(same = ChangeDisplaySettingsA(mode, CDS_TEST));
    make_mode(800, 600, 32);
    CALL(bigger = ChangeDisplaySettingsA(mode, CDS_TEST));
    make_mode(640, 480, 8);
    CALL(depth = ChangeDisplaySettingsA(mode, CDS_TEST));
    make_mode(333, 333, 32);
    CALL(size = ChangeDisplaySettingsA(mode, CDS_TEST));
    make_mode(800, 600, 32);
    mode[36] = 64;
    CALL(short_size = ChangeDisplaySettingsA(mode, CDS_TEST));
    make_mode(800, 600, 32);
    CALL(both = ChangeDisplaySettingsA(mode, CDS_TEST | CDS_UPDATEREGISTRY));
    CALL(unknown = ChangeDisplaySettingsA(mode, CDS_TEST | 0x80UL));
    CALL(full = ChangeDisplaySettingsA(mode, CDS_TEST | CDS_FULLSCREEN));
    put32(mode + 40, 0);
    CALL(unnamed = ChangeDisplaySettingsA(mode, CDS_TEST));
    in_change = 0;
    for (index = 0; index < WINDOWS; index++) {
        told += displays[index];
    }

    return same == DISP_CHANGE_SUCCESSFUL && bigger == DISP_CHANGE_SUCCESSFUL &&
           depth == DISP_CHANGE_FAILED && size == DISP_CHANGE_FAILED &&
           short_size == DISP_CHANGE_BADMODE && both == DISP_CHANGE_BADFLAGS &&
           unknown == DISP_CHANGE_BADFLAGS && full == DISP_CHANGE_SUCCESSFUL &&
           unnamed == DISP_CHANGE_SUCCESSFUL && told == 0 && GetSystemMetrics(SM_CXSCREEN) == 640;
}

/* Each window told the depth and the size inside the call, the minimized one too. */
static int all_told(long size)
{
    int index;

    for (index = 0; index < WINDOWS; index++) {
        if (displays[index] != 1 || display_wparam[index] != 32 ||
            display_lparam[index] != size) {
            return 0;
        }
    }

    return 1;
}

static int metrics_are(int width, int height)
{
    RECT work;
    RECT desktop;
    void *dc;
    int caps;
    int got;

    CALL(got = SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0));
    CALL(dc = GetDC(0));
    CALL(caps = GetDeviceCaps(dc, HORZRES) == width && GetDeviceCaps(dc, VERTRES) == height &&
                GetDeviceCaps(dc, BITSPIXEL) == 32);
    CALL(ReleaseDC(0, dc));
    CALL(GetWindowRect(GetDesktopWindow(), &desktop));

    return got && caps && GetSystemMetrics(SM_CXSCREEN) == width &&
           GetSystemMetrics(SM_CYSCREEN) == height &&
           GetSystemMetrics(SM_CXFULLSCREEN) == width &&
           GetSystemMetrics(SM_CYFULLSCREEN) == height - 19 &&
           GetSystemMetrics(SM_CXMAXTRACK) == width + 12 &&
           GetSystemMetrics(SM_CXMAXIMIZED) == width + 8 &&
           GetSystemMetrics(SM_CYMAXIMIZED) == height + 8 && work.left == 0 && work.top == 0 &&
           work.right == width && work.bottom == height && desktop.right == width &&
           desktop.bottom == height;
}

/*
 * Under a taskbar's work area, 0,0,640,452 (Q105SWCH): the work area keeps its
 * inset, 0,0,800,572; a full-screen window has 553 below its caption, a
 * maximized one 808 by 580; the windows go where Windows 95 put them, 50,51
 * and 500,372, the maximized one maximized there and the one as large as the
 * screen as large as the new; back at 640 by 480 they are at 41,41 and
 * 340,252, and the full one covers the work area alone.
 */
static int under_taskbar(void)
{
    RECT work = {0, 0, 640, 452};
    RECT after;
    long up;
    long down;
    int set;
    int placed;
    int metrics;

    CALL(set = SystemParametersInfoA(SPI_SETWORKAREA, 0, &work, 0));
    CALL(MoveWindow(windows[PLAIN], 40, 40, 240, 160, 1));
    CALL(MoveWindow(windows[OFF], 500, 380, 300, 200, 1));
    up = change(800, 600, 0);
    CALL(SystemParametersInfoA(SPI_GETWORKAREA, 0, &after, 0));
    metrics = GetSystemMetrics(SM_CXFULLSCREEN) == 800 &&
              GetSystemMetrics(SM_CYFULLSCREEN) == 553 &&
              GetSystemMetrics(SM_CXMAXIMIZED) == 808 && GetSystemMetrics(SM_CYMAXIMIZED) == 580;
    placed = rect_is(windows[PLAIN], 50, 51, 290, 211) &&
             rect_is(windows[OFF], 500, 372, 800, 572) &&
             rect_is(windows[MAXED], -4, -4, 804, 576) && rect_is(windows[FULL], 0, 0, 800, 600);
    down = change(640, 480, 0);
    placed = placed && rect_is(windows[PLAIN], 41, 41, 281, 201) &&
             rect_is(windows[OFF], 340, 252, 640, 452) &&
             rect_is(windows[MAXED], -4, -4, 644, 456) && rect_is(windows[FULL], 0, 0, 640, 452);
    CALL(SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0));
    CALL(SystemParametersInfoA(SPI_SETWORKAREA, 0, 0, 0));

    return set && up == DISP_CHANGE_SUCCESSFUL && down == DISP_CHANGE_SUCCESSFUL &&
           after.left == 0 && after.top == 0 && after.right == 800 && after.bottom == 572 &&
           metrics && placed && work.right == 640 && work.bottom == 452;
}

/*
 * C:\WALL.BMP, 800 by 600, tiled as the registry's default asks: the boot's
 * screen shows its top left, ring and middle; at 800 by 600 it is taken
 * again from its file and shows whole, its far corner the ring's, where the
 * boot's part of it tiled again would show the middle; back at 640 by 480,
 * its top left again. Taken away last, it leaves no frames behind.
 */
static int wallpaper_follows(void)
{
    void *dc;
    unsigned long corner_800;
    unsigned long far_800;
    unsigned long middle_800;
    unsigned long corner_640;
    long up;
    long down;
    int set;
    int unset;

    CALL(set = SystemParametersInfoA(SPI_SETDESKWALLPAPER, 0, "C:\\WALL.BMP", 0));
    up = change(800, 600, 0);
    CALL(dc = GetDC(0));
    CALL(corner_800 = GetPixel(dc, 5, 5));
    CALL(far_800 = GetPixel(dc, 795, 595));
    CALL(middle_800 = GetPixel(dc, 400, 300));
    CALL(ReleaseDC(0, dc));
    down = change(640, 480, 0);
    CALL(dc = GetDC(0));
    CALL(corner_640 = GetPixel(dc, 5, 5));
    CALL(ReleaseDC(0, dc));
    CALL(unset = SystemParametersInfoA(SPI_SETDESKWALLPAPER, 0, "(None)", 0));

    return set && unset && up == DISP_CHANGE_SUCCESSFUL && down == DISP_CHANGE_SUCCESSFUL &&
           corner_800 == WALL_RING && far_800 == WALL_RING && middle_800 == WALL_MIDDLE &&
           corner_640 == WALL_RING;
}

/* HKEY_CURRENT_CONFIG\Display\Settings's Resolution, as Windows 95 keeps it. */
static int kept_resolution(const char *expected)
{
    unsigned long key;
    unsigned long type = 0;
    unsigned long size = 32;
    unsigned char data[32];
    long opened;
    long read = 1;

    CALL(opened = RegOpenKeyExA(HKEY_CURRENT_CONFIG, "Display\\Settings", 0, KEY_READ, &key));
    if (opened != 0) {
        return 0;
    }
    CALL(read = RegQueryValueExA(key, "Resolution", 0, &type, data, &size));
    CALL(RegCloseKey(key));

    return read == 0 && type == 1 && app_text_equal((const char *) data, expected);
}

void mainCRTStartup(void)
{
    static WNDCLASSA window_class;
    unsigned long checks = 0;
    void *instance;
    int index;
    long answer;

    CALL(instance = GetModuleHandleA(0));
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = "DisplayModes";
    CALL(RegisterClassA(&window_class));
    CALL(windows[PLAIN] = CreateWindowExA(0, "DisplayModes", "plain",
                                          WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 240, 160, 0,
                                          0, instance, 0));
    CALL(windows[OFF] = CreateWindowExA(0, "DisplayModes", "off", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                        500, 380, 300, 200, 0, 0, instance, 0));
    CALL(windows[MAXED] = CreateWindowExA(0, "DisplayModes", "max", WS_OVERLAPPEDWINDOW, 60, 60,
                                          240, 160, 0, 0, instance, 0));
    CALL(ShowWindow(windows[MAXED], SW_MAXIMIZE));
    CALL(windows[MINI] = CreateWindowExA(0, "DisplayModes", "min", WS_OVERLAPPEDWINDOW, 80, 80,
                                         240, 160, 0, 0, instance, 0));
    CALL(ShowWindow(windows[MINI], SW_MINIMIZE));
    CALL(windows[FULL] = CreateWindowExA(0, "DisplayModes", "full", WS_POPUP | WS_VISIBLE, 0, 0,
                                         640, 480, 0, 0, instance, 0));

    if (lists_modes()) {
        checks |= APP_MODES_LIST;
    }
    if (refuses()) {
        checks |= APP_MODES_REFUSALS;
    }
    if (tests_modes()) {
        checks |= APP_MODES_TESTED;
    }

    {
        RECT minimized;

        CALL(GetWindowRect(windows[MINI], &minimized));
        answer = change(800, 600, 0);
        if (answer == DISP_CHANGE_SUCCESSFUL && all_told(0x02580320L) && plain_x == 50 &&
            plain_y == 50 && (plain_flags & 0x14U) == 0x14U) {
            checks |= APP_MODES_CHANGED;
        }
        if (metrics_are(800, 600)) {
            checks |= APP_MODES_METRICS;
        }
        /* The minimized one, which no shell hides here, goes in proportion as the others do. */
        if (rect_is(windows[PLAIN], 50, 50, 290, 210) &&
            rect_is(windows[OFF], 500, 400, 800, 600) &&
            rect_is(windows[MAXED], -4, -4, 804, 604) && rect_is(windows[FULL], 0, 0, 800, 600) &&
            rect_is(windows[MINI], 0, 570, 160, 594)) {
            checks |= APP_MODES_PLACED;
        }

        answer = change(640, 480, 0);
        if (answer == DISP_CHANGE_SUCCESSFUL && all_told(0x01E00280L) && metrics_are(640, 480) &&
            rect_is(windows[PLAIN], 41, 41, 281, 201) &&
            rect_is(windows[OFF], 340, 280, 640, 480) &&
            rect_is(windows[MAXED], -4, -4, 644, 484) && rect_is(windows[FULL], 0, 0, 640, 480) &&
            rect_is(windows[MINI], minimized.left, minimized.top, minimized.right,
                    minimized.bottom)) {
            checks |= APP_MODES_BACK;
        }
    }

    if (under_taskbar()) {
        checks |= APP_MODES_TASKBAR;
    }

    {
        long kept;
        long again;
        long restored;
        long last;
        int kept_800;
        int quiet = 1;

        kept = change(800, 600, CDS_UPDATEREGISTRY);
        kept_800 = kept_resolution("800,600");

        /* NULL asks for the kept mode, shown already: nothing is told. */
        for (index = 0; index < WINDOWS; index++) {
            displays[index] = 0;
        }
        in_change = 1;
        CALL(again = ChangeDisplaySettingsA(0, 0));
        in_change = 0;
        for (index = 0; index < WINDOWS; index++) {
            quiet = quiet && displays[index] == 0;
        }
        restored = change(640, 480, CDS_UPDATEREGISTRY);
        CALL(last = ChangeDisplaySettingsA(0, 0));
        if (kept == DISP_CHANGE_SUCCESSFUL && kept_800 && again == DISP_CHANGE_SUCCESSFUL &&
            quiet && GetSystemMetrics(SM_CXSCREEN) == 640 &&
            restored == DISP_CHANGE_SUCCESSFUL && kept_resolution("640,480") &&
            last == DISP_CHANGE_SUCCESSFUL) {
            checks |= APP_MODES_KEPT;
        }
    }

    for (index = 0; index < WINDOWS; index++) {
        CALL(DestroyWindow(windows[index]));
    }
    if (wallpaper_follows()) {
        checks |= APP_MODES_WALLPAPER;
    }
    if (stack_balanced) {
        checks |= APP_MODES_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
