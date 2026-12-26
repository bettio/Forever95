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
 * Small calls that programs with a 256-colour screen make, on the desktop as
 * it is. One entry, Q124USR:
 *
 *   - colours: SetSysColors of two, of none, and of an index past the last:
 *     the answer, GetSysColor, the system brush, and every message a top-level
 *     window and its child get; the colours put back at the end;
 *   - child: ChildWindowFromPointEx with each flag over a hidden, a disabled
 *     and a transparent child;
 *   - update: ExcludeUpdateRgn with part of a window's update region valid;
 *   - ime: IMM32.DLL's calls as a program with no input method finds them;
 *   - video: MSVFW32.DLL's ICInfo for a codec nobody has, and past the last.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"

#define Q124U_MARKER 0x51245124UL

/* The two calls the 1994 headers do not declare are looked up by name. */
typedef HBRUSH(WINAPI *Q124USysBrush)(int index);
typedef HWND(WINAPI *Q124UFromPoint)(HWND parent, POINT point, UINT flags);
typedef DWORD(WINAPI *Q124UCall1)(DWORD a);
typedef DWORD(WINAPI *Q124UCall2)(DWORD a, DWORD b);
typedef DWORD(WINAPI *Q124UCall3)(DWORD a, DWORD b, DWORD c);
typedef DWORD(WINAPI *Q124UCall4)(DWORD a, DWORD b, DWORD c, DWORD d);

static HINSTANCE q124u_instance;
static HWND q124u_window;

static void q124u_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static LRESULT CALLBACK q124u_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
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

static void q124u_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    do {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        Sleep(10);
    } while (GetTickCount() - start < ms);
}

static HWND q124u_child(const char *name, DWORD style, DWORD extended, int left)
{
    HWND child = CreateWindowExA(extended, "Q124U", name, WS_CHILD | style, left, 10, 30, 30,
                                 q124u_window, NULL, q124u_instance, NULL);

    probe_name_window(child, name);
    return child;
}

static void q124u_colours(const char *name)
{
    Q124USysBrush find = (Q124USysBrush) GetProcAddress(GetModuleHandleA("USER32.DLL"),
                                                        "GetSysColorBrush");
    HBRUSH brush = find != NULL ? find(COLOR_BTNFACE) : NULL;
    HDC dc;
    COLORREF drawn;
    LOGBRUSH shape;

    probe_quiet++;
    dc = GetDC(q124u_window);
    probe_zero(&shape, sizeof(shape));
    GetObjectA(brush, sizeof(shape), &shape);
    drawn = GetPixel(dc, 5, 60);
    ReleaseDC(q124u_window, dc);
    probe_quiet--;
    probe_start("col");
    probe_str("c", name);
    probe_hex("face", GetSysColor(COLOR_BTNFACE));
    probe_hex("text", GetSysColor(COLOR_BTNTEXT));
    probe_hex("brush", shape.lbColor);
    probe_hex("drawn", drawn);
    probe_end();
}

static void q124u_set(const char *name, int count, const INT *indexes, const COLORREF *values)
{
    BOOL answer;
    DWORD error;

    SetLastError(Q124U_MARKER);
    answer = SetSysColors(count, indexes, values);
    error = GetLastError();
    probe_start("ssc");
    probe_str("c", name);
    probe_u32("r", (DWORD) answer);
    probe_hex("e", error);
    probe_end();
    q124u_pump(400);
    q124u_colours(name);
}

static void q124u_colour_phase(void)
{
    INT indexes[2];
    INT past[1];
    COLORREF values[2];
    COLORREF kept[2];

    indexes[0] = COLOR_BTNFACE;
    indexes[1] = COLOR_BTNTEXT;
    kept[0] = GetSysColor(COLOR_BTNFACE);
    kept[1] = GetSysColor(COLOR_BTNTEXT);
    values[0] = 0x00112233UL;
    values[1] = 0x00445566UL;
    past[0] = 40;
    q124u_colours("start");
    q124u_phase("two");
    q124u_set("two", 2, indexes, values);
    q124u_phase("same");
    q124u_set("same", 2, indexes, values);
    q124u_phase("none");
    q124u_set("none", 0, indexes, values);
    q124u_phase("past");
    q124u_set("past", 1, past, values);
    q124u_phase("kept");
    q124u_set("kept", 2, indexes, kept);
}

static void q124u_child_phase(void)
{
    static const UINT flags[8] = {0, 1, 2, 4, 3, 7, 8, 0xFFFF};
    Q124UFromPoint from = (Q124UFromPoint) GetProcAddress(GetModuleHandleA("USER32.DLL"),
                                                           "ChildWindowFromPointEx");
    int index;
    int at;

    if (from == NULL) {
        return;
    }
    for (index = 0; index < 8; index++) {
        for (at = 0; at < 5; at++) {
            static const int across[5] = {15, 55, 95, 135, 500};
            POINT point;
            HWND found;

            point.x = across[at];
            point.y = 20;
            probe_quiet++;
            found = from(q124u_window, point, flags[index]);
            probe_quiet--;
            probe_start("cwp");
            probe_hex("fl", flags[index]);
            probe_s32("x", point.x);
            probe_window("w", found);
            probe_end();
        }
    }
}

static void q124u_update_phase(void)
{
    HRGN region = CreateRectRgn(0, 0, 0, 0);
    HDC dc;
    RECT part;
    RECT box;
    int excluded;
    int kind;

    probe_quiet++;
    q124u_pump(200);
    UpdateWindow(q124u_window);
    SetRect(&part, 10, 50, 60, 80);
    InvalidateRect(q124u_window, &part, FALSE);
    dc = GetDC(q124u_window);
    excluded = ExcludeUpdateRgn(dc, q124u_window);
    kind = GetClipBox(dc, &box);
    SetRectRgn(region, 0, 0, 0, 0);
    probe_start("eur");
    probe_str("c", "part");
    probe_s32("r", excluded);
    probe_s32("k", kind);
    probe_rect("box", &box);
    probe_u32("in", (DWORD) PtVisible(dc, 20, 60));
    probe_u32("out", (DWORD) PtVisible(dc, 80, 60));
    probe_s32("left", GetUpdateRgn(q124u_window, region, FALSE));
    probe_end();
    ReleaseDC(q124u_window, dc);
    ValidateRect(q124u_window, NULL);
    dc = GetDC(q124u_window);
    excluded = ExcludeUpdateRgn(dc, q124u_window);
    kind = GetClipBox(dc, &box);
    probe_start("eur");
    probe_str("c", "none");
    probe_s32("r", excluded);
    probe_s32("k", kind);
    probe_rect("box", &box);
    probe_end();
    ReleaseDC(q124u_window, dc);
    DeleteObject(region);
    probe_quiet--;
}

static void q124u_said(const char *tag, const char *name, DWORD answer, DWORD error)
{
    probe_start(tag);
    probe_str("c", name);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_end();
}

static void q124u_ime_phase(void)
{
    HMODULE dll = LoadLibraryA("IMM32.DLL");
    Q124UCall1 get;
    Q124UCall2 release;
    Q124UCall2 associate;
    Q124UCall2 set_open;
    Q124UCall1 get_open;
    Q124UCall4 notify;
    Q124UCall1 default_window;
    DWORD context;
    DWORD answer;

    probe_start("dll");
    probe_str("n", "IMM32");
    probe_set("h", dll);
    probe_end();
    if (dll == NULL) {
        return;
    }
    get = (Q124UCall1) GetProcAddress(dll, "ImmGetContext");
    release = (Q124UCall2) GetProcAddress(dll, "ImmReleaseContext");
    associate = (Q124UCall2) GetProcAddress(dll, "ImmAssociateContext");
    set_open = (Q124UCall2) GetProcAddress(dll, "ImmSetOpenStatus");
    get_open = (Q124UCall1) GetProcAddress(dll, "ImmGetOpenStatus");
    notify = (Q124UCall4) GetProcAddress(dll, "ImmNotifyIME");
    default_window = (Q124UCall1) GetProcAddress(dll, "ImmGetDefaultIMEWnd");
    if (get == NULL || release == NULL || associate == NULL || set_open == NULL ||
        get_open == NULL || notify == NULL || default_window == NULL) {
        q124u_said("imm", "names", 0, 0);
        return;
    }
    SetLastError(Q124U_MARKER);
    context = get((DWORD) q124u_window);
    q124u_said("imm", "get", context, GetLastError());
    SetLastError(Q124U_MARKER);
    answer = set_open(context, 0);
    q124u_said("imm", "setopen", answer, GetLastError());
    SetLastError(Q124U_MARKER);
    answer = get_open(context);
    q124u_said("imm", "getopen", answer, GetLastError());
    SetLastError(Q124U_MARKER);
    answer = notify(context, 0x15, 4, 0);
    q124u_said("imm", "notify", answer, GetLastError());
    SetLastError(Q124U_MARKER);
    answer = associate((DWORD) q124u_window, 0);
    q124u_said("imm", "assoc", answer, GetLastError());
    SetLastError(Q124U_MARKER);
    answer = release((DWORD) q124u_window, context);
    q124u_said("imm", "release", answer, GetLastError());
    SetLastError(Q124U_MARKER);
    answer = default_window((DWORD) q124u_window);
    q124u_said("imm", "defwnd", answer, GetLastError());
}

static void q124u_video_phase(void)
{
    static DWORD info[160];
    HMODULE dll = LoadLibraryA("MSVFW32.DLL");
    Q124UCall3 information;
    DWORD answer;

    probe_start("dll");
    probe_str("n", "MSVFW32");
    probe_set("h", dll);
    probe_end();
    if (dll == NULL) {
        return;
    }
    information = (Q124UCall3) GetProcAddress(dll, "ICInfo");
    if (information == NULL) {
        return;
    }
    info[0] = sizeof(info);
    SetLastError(Q124U_MARKER);
    answer = information(0x63646976UL, 0x3531512EUL, (DWORD) info);
    q124u_said("ic", "nobody", answer, GetLastError());
    SetLastError(Q124U_MARKER);
    answer = information(0x63646976UL, 999, (DWORD) info);
    q124u_said("ic", "past", answer, GetLastError());
}

void w95t_entry(void)
{
    WNDCLASSA wc;

    probe_no_fault_box();
    q124u_instance = GetModuleHandleA(NULL);
    probe_begin("Q124USR");
    probe_in_init("Q124USR");
    probe_env("start");
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q124u_proc;
    wc.hInstance = q124u_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = "Q124U";
    RegisterClassA(&wc);
    probe_quiet++;
    q124u_window = CreateWindowExA(0, "Q124U", "Q124USR", WS_POPUP, 40, 40, 240, 160, NULL, NULL,
                                   q124u_instance, NULL);
    probe_name_window(q124u_window, "main");
    q124u_child("shown", WS_VISIBLE, 0, 0);
    q124u_child("hidden", 0, 0, 40);
    q124u_child("disabled", WS_VISIBLE | WS_DISABLED, 0, 80);
    q124u_child("through", WS_VISIBLE, WS_EX_TRANSPARENT, 120);
    ShowWindow(q124u_window, SW_SHOWNORMAL);
    SetForegroundWindow(q124u_window);
    q124u_pump(400);
    probe_quiet--;
    q124u_phase("colours");
    q124u_colour_phase();
    q124u_phase("child");
    q124u_child_phase();
    q124u_phase("update");
    q124u_update_phase();
    q124u_phase("ime");
    q124u_ime_phase();
    q124u_phase("video");
    q124u_video_phase();
    probe_quiet++;
    DestroyWindow(q124u_window);
    q124u_pump(200);
    probe_quiet--;
    probe_env("end");
    probe_finish();
}
