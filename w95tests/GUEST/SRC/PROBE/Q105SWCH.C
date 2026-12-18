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
 * What a change of the screen's resolution does to the system and to a
 * program's windows. It changes the guest's screen: it runs last, on a
 * throwaway copy of the Explorer reference (copy B), whose taskbar and
 * desktop it reads. One entry, Q105SWCH:
 *
 *   - windows: a plain window, a maximized one, a minimized one, one that
 *     reaches past the screen's right and bottom edges, a child of the plain
 *     one and a popup as large as the screen; each traced;
 *   - to800: ChangeDisplaySettingsA to 800x600 at the screen's depth with no
 *     flags; the messages that follow, for two seconds;
 *   - back: ChangeDisplaySettingsA(NULL, 0), the registry's mode;
 *   - reg800 and reg640: the same two with CDS_UPDATEREGISTRY, the registry's
 *     display settings read after each;
 *   - same: the screen's own mode again with no flags;
 *
 * and after each step a state: GetSystemMetrics for the screen, the work
 * area, GetDeviceCaps' size and depth, each window's rectangle and state,
 * the taskbar's and the desktop's windows and the desktop's list view, and
 * its first icons' positions (asked through the shared page). The screen
 * ends at the mode it started in, in the registry too.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"
#include "PROBESH.H"

#define Q105S_ID "Q105SWCH"
#define Q105S_DEVMODE 256
#define Q105S_WIN95_DEVMODE 148
#define Q105S_AT_SIZE 36
#define Q105S_AT_FIELDS 40
#define Q105S_AT_BITS 104
#define Q105S_AT_WIDTH 108
#define Q105S_AT_HEIGHT 112
#define Q105S_PUMP_CAP 400
#define Q105S_SETTLE_MS 2000UL
#define Q105S_ICONS 4

#define Q105S_CDS_UPDATEREGISTRY 0x00000001UL
#define Q105S_DM_MODE 0x001C0000UL
#define Q105S_HKEY_CURRENT_CONFIG ((HKEY) 0x80000005UL)
#ifndef SPI_GETWORKAREA
#define SPI_GETWORKAREA 48
#endif
#define Q105S_LVM_GETITEMCOUNT 0x1004
#define Q105S_LVM_GETITEMPOSITION 0x1010
#define Q105S_WM_SYSTIMER 0x0118

typedef LONG(WINAPI *Q105SChange)(void *devmode, DWORD flags);

/* Windows 95's, which the 1994 headers lack; VC2's USER32.LIB has it. */
__declspec(dllimport) HWND WINAPI FindWindowExA(HWND parent, HWND after, LPCSTR class_name,
                                                LPCSTR title);

static HINSTANCE q105s_instance;
static Q105SChange q105s_change;
static BYTE q105s_devmode[Q105S_DEVMODE];
static HWND q105s_windows[6];
static const char *const q105s_names[6] = {"plain", "max", "min", "off", "kid", "full"};
static DWORD q105s_width;
static DWORD q105s_height;
static DWORD q105s_bits;

/* "|<key>=" and a text cut to 24 characters, '|', ';' and control characters made '_'. */
static void q105s_text(const char *key, const char *text)
{
    char cut[25];
    DWORD at;

    for (at = 0; at < 24 && text[at] != '\0'; at++) {
        char c = text[at];

        cut[at] = (c == '|' || c == ';' || (unsigned char) c < 0x20) ? '_' : c;
    }
    cut[at] = '\0';
    probe_str(key, cut);
}

static void q105s_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q105s_put32(BYTE *at, DWORD value)
{
    at[0] = (BYTE) (value & 0xFF);
    at[1] = (BYTE) ((value >> 8) & 0xFF);
    at[2] = (BYTE) ((value >> 16) & 0xFF);
    at[3] = (BYTE) ((value >> 24) & 0xFF);
}

static LRESULT CALLBACK q105s_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != Q105S_WM_SYSTIMER;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

/* Messages for this thread's windows for @p ms, traced as 'P' and dispatched. */
static void q105s_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();
    DWORD count = 0;

    for (;;) {
        while (count < Q105S_PUMP_CAP && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            count++;
            if (probe_quiet == 0 && message.message != WM_TIMER &&
                message.message != Q105S_WM_SYSTIMER) {
                probe_trace_x('P', message.hwnd, message.message, message.wParam,
                              message.lParam);
            }
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
    probe_start("pumped");
    probe_u32("n", count);
    probe_end();
}

static HWND q105s_make(DWORD style, HWND parent, long x, long y, long width, long height)
{
    return CreateWindowExA(0, "Q105S", "Q105", style, x, y, width, height, parent, NULL,
                           q105s_instance, NULL);
}

static void q105s_windows_phase(void)
{
    WNDCLASSA wc;
    DWORD index;

    q105s_phase("wins");
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q105s_proc;
    wc.hInstance = q105s_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "Q105S";
    RegisterClassA(&wc);
    q105s_windows[0] = q105s_make(WS_OVERLAPPEDWINDOW, NULL, 40, 40, 240, 160);
    q105s_windows[1] = q105s_make(WS_OVERLAPPEDWINDOW, NULL, 60, 60, 240, 160);
    q105s_windows[2] = q105s_make(WS_OVERLAPPEDWINDOW, NULL, 80, 80, 240, 160);
    q105s_windows[3] = q105s_make(WS_OVERLAPPEDWINDOW, NULL, 500, 380, 300, 200);
    q105s_windows[4] = q105s_make(WS_CHILD | WS_VISIBLE, q105s_windows[0], 10, 10, 100, 50);
    q105s_windows[5] = q105s_make(WS_POPUP, NULL, 0, 0, (long) q105s_width, (long) q105s_height);
    for (index = 0; index < 6; index++) {
        probe_name_window(q105s_windows[index], q105s_names[index]);
    }
    ShowWindow(q105s_windows[0], SW_SHOWNORMAL);
    ShowWindow(q105s_windows[1], SW_SHOWMAXIMIZED);
    ShowWindow(q105s_windows[2], SW_SHOWMINIMIZED);
    ShowWindow(q105s_windows[3], SW_SHOWNORMAL);
    ShowWindow(q105s_windows[5], SW_SHOWNOACTIVATE);
    SetForegroundWindow(q105s_windows[0]);
    q105s_pump(500);
}

/* The registry's display settings, as text. */
static void q105s_registry_lines(void)
{
    static const char *const values[] = {"Resolution", "BitsPerPixel"};
    HKEY roots[2];
    static const char *const paths[2] = {"Display\\Settings", "Config\\0001\\Display\\Settings"};
    DWORD root;

    roots[0] = Q105S_HKEY_CURRENT_CONFIG;
    roots[1] = HKEY_LOCAL_MACHINE;
    for (root = 0; root < 2; root++) {
        HKEY key;
        LONG opened = RegOpenKeyExA(roots[root], paths[root], 0, KEY_READ, &key);
        DWORD index;

        for (index = 0; index < 2; index++) {
            char data[64];
            DWORD size = sizeof(data);
            DWORD type = 0;
            LONG got = ERROR_FILE_NOT_FOUND;

            probe_zero(data, sizeof(data));
            if (opened == ERROR_SUCCESS) {
                got = RegQueryValueExA(key, (LPSTR) values[index], NULL, &type, (BYTE *) data,
                                       &size);
            }
            probe_start("reg");
            probe_u32("k", root);
            probe_str("v", values[index]);
            probe_s32("got", got);
            probe_u32("t", type);
            q105s_text("s", type == REG_SZ ? data : "-");
            probe_end();
        }
        if (opened == ERROR_SUCCESS) {
            RegCloseKey(key);
        }
    }
}

static void q105s_window_line(const char *name, HWND window)
{
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    if (window != NULL) {
        GetWindowRect(window, &rect);
    }
    probe_start("win");
    probe_str("w", name);
    probe_set("h", window);
    probe_rect("r", &rect);
    probe_u32("vis", (DWORD) (window != NULL && IsWindowVisible(window)));
    probe_u32("max", (DWORD) (window != NULL && IsZoomed(window)));
    probe_u32("min", (DWORD) (window != NULL && IsIconic(window)));
    probe_end();
}

/* The desktop's list view and its first icons' positions, through the shared page. */
static void q105s_icon_lines(void)
{
    HWND progman = FindWindowA("Progman", NULL);
    HWND view = NULL;
    BYTE *page = probe_shared();
    DWORD count = 0;
    DWORD index;

    if (progman != NULL) {
        HWND defview = FindWindowExA(progman, NULL, "SHELLDLL_DefView", NULL);

        view = defview != NULL ? FindWindowExA(defview, NULL, "SysListView32", NULL) : NULL;
    }
    q105s_window_line("lv", view);
    if (view != NULL) {
        count = (DWORD) SendMessageA(view, Q105S_LVM_GETITEMCOUNT, 0, 0);
    }
    for (index = 0; index < count && index < Q105S_ICONS && page != NULL; index++) {
        POINT *at = (POINT *) page;
        LRESULT got;

        at->x = -1;
        at->y = -1;
        got = SendMessageA(view, Q105S_LVM_GETITEMPOSITION, index, (LPARAM) page);
        probe_start("icon");
        probe_u32("i", index);
        probe_s32("ok", (long) got);
        probe_point("at", at->x, at->y);
        probe_end();
    }
    probe_start("icons");
    probe_u32("n", count);
    probe_end();
}

static void q105s_state(const char *when)
{
    static const int metrics[] = {0, 1, 16, 17, 59, 60, 61, 62};
    HDC screen = GetDC(NULL);
    RECT area;
    DWORD index;

    probe_start("state");
    probe_str("at", when);
    probe_s32("hres", GetDeviceCaps(screen, HORZRES));
    probe_s32("vres", GetDeviceCaps(screen, VERTRES));
    probe_s32("bpp", GetDeviceCaps(screen, BITSPIXEL));
    probe_end();
    ReleaseDC(NULL, screen);
    for (index = 0; index < sizeof(metrics) / sizeof(metrics[0]); index++) {
        probe_start("sm");
        probe_u32("i", (DWORD) metrics[index]);
        probe_s32("v", GetSystemMetrics(metrics[index]));
        probe_end();
    }
    probe_zero(&area, sizeof(area));
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &area, 0);
    probe_start("work");
    probe_rect("r", &area);
    probe_end();
    for (index = 0; index < 6; index++) {
        q105s_window_line(q105s_names[index], q105s_windows[index]);
    }
    q105s_window_line("tray", FindWindowA("Shell_TrayWnd", NULL));
    q105s_window_line("progman", FindWindowA("Progman", NULL));
    q105s_icon_lines();
}

/* One change, its answer, two seconds of messages, then the state. */
static void q105s_change_step(const char *name, DWORD width, DWORD height, DWORD flags)
{
    LONG answer = -99;
    DWORD error;
    DWORD took;
    DWORD start;

    q105s_phase(name);
    probe_zero(q105s_devmode, sizeof(q105s_devmode));
    q105s_devmode[Q105S_AT_SIZE] = Q105S_WIN95_DEVMODE;
    q105s_put32(q105s_devmode + Q105S_AT_FIELDS, Q105S_DM_MODE);
    q105s_put32(q105s_devmode + Q105S_AT_BITS, q105s_bits);
    q105s_put32(q105s_devmode + Q105S_AT_WIDTH, width);
    q105s_put32(q105s_devmode + Q105S_AT_HEIGHT, height);
    SetLastError(0xE0E0E0E0UL);
    start = GetTickCount();
    if (q105s_change != NULL) {
        answer = q105s_change(width != 0 ? q105s_devmode : NULL, flags);
    }
    took = GetTickCount() - start;
    error = GetLastError();
    probe_start("cds");
    probe_u32("w", width);
    probe_u32("h", height);
    probe_hex("fl", flags);
    probe_s32("r", answer);
    probe_hex("e", error);
    probe_u32("ms", took / 100 * 100);
    probe_end();
    q105s_pump(Q105S_SETTLE_MS);
    q105s_state(name);
    q105s_registry_lines();
}

void w95t_entry(void)
{
    HDC screen;
    DWORD index;

    probe_no_fault_box();
    q105s_instance = GetModuleHandleA(NULL);
    probe_begin(Q105S_ID);
    probe_in_init(Q105S_ID);
    probe_env("start");
    q105s_change = (Q105SChange) GetProcAddress(GetModuleHandleA("USER32.DLL"),
                                                "ChangeDisplaySettingsA");
    screen = GetDC(NULL);
    q105s_width = (DWORD) GetDeviceCaps(screen, HORZRES);
    q105s_height = (DWORD) GetDeviceCaps(screen, VERTRES);
    q105s_bits = (DWORD) GetDeviceCaps(screen, BITSPIXEL);
    ReleaseDC(NULL, screen);
    probe_start("have");
    probe_set("change", (const void *) q105s_change);
    probe_u32("w", q105s_width);
    probe_u32("h", q105s_height);
    probe_u32("bpp", q105s_bits);
    probe_end();
    q105s_windows_phase();
    q105s_state("before");
    q105s_registry_lines();
    q105s_change_step("to800", 800, 600, 0);
    q105s_change_step("back", 0, 0, 0);
    q105s_change_step("reg800", 800, 600, Q105S_CDS_UPDATEREGISTRY);
    q105s_change_step("reg640", q105s_width, q105s_height, Q105S_CDS_UPDATEREGISTRY);
    q105s_change_step("same", q105s_width, q105s_height, 0);
    q105s_phase("end");
    for (index = 6; index > 0; index--) {
        if (q105s_windows[index - 1] != NULL && index - 1 != 4) {
            DestroyWindow(q105s_windows[index - 1]);
        }
    }
    q105s_pump(300);
    probe_env("end");
    probe_finish();
}
