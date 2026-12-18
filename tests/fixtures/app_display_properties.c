/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Display Properties over the display driver (ADR-408): "CONTROL.EXE
 * DESK.CPL" started from here and driven as a person would, by messages from
 * another process: the sheet as Windows 95's (V1), the Background page's
 * lists, a pattern picked and applied; the Settings page's Desktop area moved
 * to 800 by 600 and applied, the box that warns answered OK, the box that
 * asks answered Yes, the size kept; then 640 by 480 again; OK closes it.
 * The Settings page's strip shows the hue circle, red at its left and cyan
 * at its middle. Its preview shows the pattern picked; Apply keeps the
 * tiling; 800 by 600 answered No goes back. It reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetProfileStringA(const char *lpAppName,
                                                                const char *lpKeyName,
                                                                const char *lpDefault,
                                                                char *lpReturnedString,
                                                                unsigned long nSize);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) long __stdcall RegOpenKeyExA(unsigned long hKey, const char *lpSubKey,
                                                   unsigned long ulOptions,
                                                   unsigned long samDesired, unsigned long *phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(unsigned long hKey, const char *lpValueName,
                                                      unsigned long *lpReserved,
                                                      unsigned long *lpType, unsigned char *lpData,
                                                      unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(unsigned long hKey);

#define WM_COMMAND 0x0111U
#define WM_HSCROLL 0x0114U
#define WM_USER 0x0400U
#define IDOK 1
#define IDYES 6
#define IDNO 7
#define HKEY_CURRENT_USER 0x80000001UL
#define LB_SETCURSEL 0x0186U
#define LB_GETTEXT 0x0189U
#define LB_GETCOUNT 0x018BU
#define LBN_SELCHANGE 1U
#define TBM_GETPOS (WM_USER)
#define TBM_GETRANGEMAX (WM_USER + 2)
#define TBM_SETPOS (WM_USER + 5)
#define TB_ENDTRACK 8U
#define TCM_GETITEMCOUNT (0x1300U + 4)
#define PSM_SETCURSEL (WM_USER + 101)
#define PSM_PRESSBUTTON (WM_USER + 113)
#define PSM_GETTABCONTROL (WM_USER + 116)
#define PSM_GETCURRENTPAGEHWND (WM_USER + 118)
#define PSBTN_OK 3
#define PSBTN_APPLYNOW 4
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SPI_SETDESKPATTERN 21U
#define SPIF_UPDATEINIFILE 0x0001U
#define HKEY_CURRENT_CONFIG 0x80000005UL
#define KEY_READ 0x00020019UL
#define WAIT_MS 20000UL
#define POLL_MS 50UL
#define BLACK 0x00000000UL
#define ID_APPLY 12321
#define GW_OWNER 4U
/* The pattern read at the screen's top right, where no sheet lies: x 500 is a set bit, 501 not. */
#define PATTERN_X 500

#ifndef MODES
#define MODES 1
#endif

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *sheet;

/* A screen pixel's channels, 0xBBGGRR as GetPixel answers. */
#define RED_OF(colour) ((colour) & 0xFFUL)
#define GREEN_OF(colour) (((colour) >> 8) & 0xFFUL)
#define BLUE_OF(colour) (((colour) >> 16) & 0xFFUL)

/* The strip's colours, once its page has painted: red at its left, cyan at its middle. */
static int strip_shown(void *strip)
{
    unsigned long waited;
    RECT rect;

    CALL(GetWindowRect(strip, &rect));
    for (waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *dc;
        unsigned long left;
        unsigned long middle;
        long y = (rect.top + rect.bottom) / 2;

        CALL(dc = GetDC(0));
        CALL(left = GetPixel(dc, rect.left + 3, y));
        CALL(middle = GetPixel(dc, (rect.left + rect.right) / 2, y));
        CALL(ReleaseDC(0, dc));
        if (RED_OF(left) > 200 && BLUE_OF(left) < 60 && RED_OF(middle) < 60 &&
            GREEN_OF(middle) > 200 && BLUE_OF(middle) > 200) {
            return 1;
        }
        CALL(Sleep(POLL_MS));
    }

    return 0;
}

/*
 * A box, once it is shown: a dialog shows itself only after its
 * WM_INITDIALOG, where a sheet lays itself out, and FindWindowExA finds it
 * from its making on.
 */
static void *find_shown(const char *class_name, const char *title, void *other)
{
    unsigned long waited;

    for (waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *window = 0;
        int visible = 0;

        do {
            CALL(window = FindWindowExA(0, window, class_name, title));
        } while (window != 0 && window == other);
        if (window != 0) {
            CALL(visible = IsWindowVisible(window));
        }
        if (visible) {
            return window;
        }
        CALL(Sleep(POLL_MS));
    }

    return 0;
}

static int gone(void *window)
{
    unsigned long waited;

    for (waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        int there;

        CALL(there = IsWindow(window));
        if (!there) {
            return 1;
        }
        CALL(Sleep(POLL_MS));
    }

    return 0;
}

static int text_is(void *window, const char *expected)
{
    char text[64];

    CALL(GetWindowTextA(window, text, sizeof(text)));

    return app_text_equal(text, expected);
}

static void *page(void)
{
    void *current;

    CALL(current = (void *) SendMessageA(sheet, PSM_GETCURRENTPAGEHWND, 0, 0));

    return current;
}

/* WIN.INI's Pattern=, once Apply has kept it. */
static int pattern_kept(const char *expected)
{
    unsigned long waited;
    char value[64];

    for (waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        CALL(GetProfileStringA("Desktop", "Pattern", "", value, sizeof(value)));
        if (app_text_equal(value, expected)) {
            return 1;
        }
        CALL(Sleep(POLL_MS));
    }

    return 0;
}

static int resolution_kept(const char *expected)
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

    return read == 0 && app_text_equal((const char *) data, expected);
}

/* Control Panel\Desktop's TileWallpaper as it is now. */
static int tile_is(const char *expected)
{
    unsigned long key;
    unsigned long type = 0;
    unsigned long size = 8;
    unsigned char data[8];
    long opened;
    long read = 1;

    CALL(opened = RegOpenKeyExA(HKEY_CURRENT_USER, "Control Panel\\Desktop", 0, KEY_READ, &key));
    if (opened != 0) {
        return 0;
    }
    CALL(read = RegQueryValueExA(key, "TileWallpaper", 0, &type, data, &size));
    CALL(RegCloseKey(key));

    return read == 0 && app_text_equal((const char *) data, expected);
}

/*
 * The tiling as Apply keeps it, once kept: Apply writes WIN.INI's pattern,
 * tells every window, and only then the tiling, so its moment comes later.
 */
static int tile_kept(const char *expected)
{
    unsigned long waited;

    for (waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (tile_is(expected)) {
            return 1;
        }
        CALL(Sleep(POLL_MS));
    }

    return 0;
}

/* The preview's screen, 18,19 into it: the pattern's first row, its first bit set, its second not. */
static int preview_shows(void *preview)
{
    unsigned long waited;
    RECT rect;

    CALL(GetWindowRect(preview, &rect));
    for (waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *dc;
        unsigned long first;
        unsigned long second;

        CALL(dc = GetDC(0));
        CALL(first = GetPixel(dc, rect.left + 18, rect.top + 19));
        CALL(second = GetPixel(dc, rect.left + 19, rect.top + 19));
        CALL(ReleaseDC(0, dc));
        if (first == BLACK && second != BLACK) {
            return 1;
        }
        CALL(Sleep(POLL_MS));
    }

    return 0;
}

static int change_size_answered(int position, int width, int height, const char *label,
                                unsigned int answer);

/* The Desktop area moved to @p position, applied, the warning answered OK and the question Yes. */
static int change_size(int position, int width, int height, const char *label)
{
    return change_size_answered(position, width, height, label, IDYES);
}

/* The same, the question answered @p answer. */
static int change_size_answered(int position, int width, int height, const char *label,
                                unsigned int answer)
{
    void *settings = page();
    void *bar = GetDlgItem(settings, 1202);
    void *warning;
    void *question;
    int shown;

    CALL(SendMessageA(bar, TBM_SETPOS, 1, position));
    CALL(SendMessageA(settings, WM_HSCROLL, TB_ENDTRACK, (long) bar));
    if (!text_is(GetDlgItem(settings, 1206), label)) {
        return 0;
    }
    CALL(PostMessageA(sheet, PSM_PRESSBUTTON, PSBTN_APPLYNOW, 0));
    warning = find_shown("#32770", "Display Properties", sheet);
    if (warning == 0) {
        return 0;
    }
    CALL(PostMessageA(warning, WM_COMMAND, IDOK, 0));
    question = find_shown("#32770", "Display Settings", 0);
    if (question == 0) {
        return 0;
    }
    CALL(shown = GetSystemMetrics(SM_CXSCREEN) == width && GetSystemMetrics(SM_CYSCREEN) == height);
    CALL(PostMessageA(question, WM_COMMAND, answer, 0));

    return shown && gone(question);
}

void mainCRTStartup(void)
{
    static char command[] = "CONTROL.EXE DESK.CPL";
    static STARTUPINFOA startup;
    PROCESS_INFORMATION control;
    unsigned long checks = 0;
    unsigned long code = 1;
    int started;

    startup.cb = sizeof(startup);
    CALL(started = CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &control));
    if (!started) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    sheet = find_shown("#32770", "Display Properties", 0);
    if (sheet != 0) {
        RECT rect;
        void *tabs;
        void *owner;

        checks |= APP_DPROPS_OPENED;
        CALL(GetWindowRect(sheet, &rect));
        CALL(tabs = (void *) SendMessageA(sheet, PSM_GETTABCONTROL, 0, 0));
        /* Owned by a window never shown, as RUNDLL32's owns Windows 95's (SHOTSDP own=other). */
        CALL(owner = GetWindow(sheet, GW_OWNER));
        if (rect.right - rect.left == 404 && rect.bottom - rect.top == 448 &&
            SendMessageA(tabs, TCM_GETITEMCOUNT, 0, 0) == 4 && owner != 0 &&
            !IsWindowVisible(owner)) {
            checks |= APP_DPROPS_SHEET;
        }

        /* Background: "(None)" and our twelve patterns, sorted; the preview Windows 95's class. */
        {
            void *background = page();
            void *patterns = GetDlgItem(background, 1100);
            char first[16];
            char second[16];
            char preview[32];

            CALL(SendMessageA(patterns, LB_GETTEXT, 0, (long) first));
            CALL(SendMessageA(patterns, LB_GETTEXT, 1, (long) second));
            CALL(GetClassNameA(GetDlgItem(background, 1108), preview, sizeof(preview)));
            if (SendMessageA(patterns, LB_GETCOUNT, 0, 0) == 13 && app_text_equal(first, "(None)") &&
                app_text_equal(second, "Checks") && app_text_equal(preview, "BackgroundPreview") &&
                !IsWindowEnabled(GetDlgItem(sheet, ID_APPLY))) {
                checks |= APP_DPROPS_BACKGROUND;
            }

            /* Checks picked: in the preview; applied: kept in WIN.INI, on the desktop at once. */
            CALL(SendMessageA(patterns, LB_SETCURSEL, 1, 0));
            CALL(SendMessageA(background, WM_COMMAND, (LBN_SELCHANGE << 16) | 1100, (long) patterns));
            if (preview_shows(GetDlgItem(background, 1108))) {
                checks |= APP_DPROPS_PREVIEW;
            }
            if (IsWindowEnabled(GetDlgItem(sheet, ID_APPLY))) {
                void *dc;
                unsigned long corner;
                unsigned long beside;

                CALL(PostMessageA(sheet, PSM_PRESSBUTTON, PSBTN_APPLYNOW, 0));
                if (pattern_kept("170 85 170 85 170 85 170 85")) {
                    CALL(dc = GetDC(0));
                    CALL(corner = GetPixel(dc, PATTERN_X, 0));
                    CALL(beside = GetPixel(dc, PATTERN_X + 1, 0));
                    CALL(ReleaseDC(0, dc));
                    if (corner == BLACK && beside != BLACK) {
                        checks |= APP_DPROPS_PATTERN;
                    }
                    if (tile_kept("1")) {
                        checks |= APP_DPROPS_TILE;
                    }
                }
            }
        }

        /* Settings: the Desktop area over the driver's sizes, at 640 by 480. */
        CALL(SendMessageA(sheet, PSM_SETCURSEL, 3, 0));
        {
            void *settings = page();
            void *bar = GetDlgItem(settings, 1202);

            if (SendMessageA(bar, TBM_GETRANGEMAX, 0, 0) == MODES - 1 &&
                SendMessageA(bar, TBM_GETPOS, 0, 0) == 0 &&
                text_is(GetDlgItem(settings, 1206), "640 by 480 pixels")) {
                checks |= APP_DPROPS_SETTINGS;
            }
            if (strip_shown(GetDlgItem(settings, 1204))) {
                checks |= APP_DPROPS_STRIP;
            }
        }
        if (change_size(1, 800, 600, "800 by 600 pixels") && resolution_kept("800,600")) {
            checks |= APP_DPROPS_CHANGED;
        }
        if (change_size(0, 640, 480, "640 by 480 pixels") && resolution_kept("640,480")) {
            checks |= APP_DPROPS_BACK;
        }
        /* 800 by 600 tried and answered No: 640 by 480 again, on the page too, and as kept. */
        if (change_size_answered(1, 800, 600, "800 by 600 pixels", IDNO)) {
            unsigned long waited;
            int back = 0;

            for (waited = 0; waited < WAIT_MS && !back; waited += POLL_MS) {
                CALL(back = GetSystemMetrics(SM_CXSCREEN) == 640);
                if (!back) {
                    CALL(Sleep(POLL_MS));
                }
            }
            if (back && GetSystemMetrics(SM_CYSCREEN) == 480 && resolution_kept("640,480") &&
                text_is(GetDlgItem(page(), 1206), "640 by 480 pixels")) {
                checks |= APP_DPROPS_REFUSED;
            }
        }
        CALL(PostMessageA(sheet, PSM_PRESSBUTTON, PSBTN_OK, 0));
    }
    if (WaitForSingleObject(control.hProcess, WAIT_MS) == 0) {
        CALL(GetExitCodeProcess(control.hProcess, &code));
        if (code == 0) {
            checks |= APP_DPROPS_CLOSED;
        }
    } else {
        CALL(TerminateProcess(control.hProcess, 1));
        CALL(WaitForSingleObject(control.hProcess, WAIT_MS));
    }
    CALL(CloseHandle(control.hThread));
    CALL(CloseHandle(control.hProcess));
    CALL(SystemParametersInfoA(SPI_SETDESKPATTERN, 0, "(None)", SPIF_UPDATEINIFILE));
    if (stack_balanced) {
        checks |= APP_DPROPS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
