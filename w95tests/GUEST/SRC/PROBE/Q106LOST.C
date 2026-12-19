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
 * DirectDraw's exclusive mode when another program's window comes in front.
 * A popup window of its own, whose messages are traced as Q105SWCH traces
 * them. It changes the screen and puts a child's window in front, so it runs
 * last, on a throwaway copy. One entry, Q106LOST:
 *
 *   - setup: exclusive mode at 800x600x16 and a flip chain of one back
 *     buffer;
 *   - away: a child (this program, started with /front) puts a window of its
 *     own in front for 2.5 s; meanwhile this window's messages, the screen,
 *     GetDisplayMode, and IsLost, a Blt, Lock and Restore on both buffers;
 *   - again: once the child has ended, this program's window put in front
 *     again: its messages, the screen, GetDisplayMode, the buffers as
 *     before, and a Flip;
 *   - back: DDSCL_NORMAL, RestoreDisplayMode and Release.
 *
 * Nothing is printed while a surface is locked. The screen ends at the mode
 * it started in.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"

#include "Q106DX.H"

#define Q106L_ID "Q106LOST"
#define Q106L_MARKER 0x51065106UL
#define Q106L_PUMP_CAP 400
#define Q106L_SETTLE_MS 1000UL
#define Q106L_CHILD_MS 2500UL
#define Q106L_WM_SYSTIMER 0x0118
#define Q106L_CHAIN                                                                              \
    (Q106_DDSCAPS_PRIMARYSURFACE | Q106_DDSCAPS_FLIP | Q106_DDSCAPS_COMPLEX |                    \
     Q106_DDSCAPS_3DDEVICE)
#define Q106L_EXCLUSIVE (Q106_DDSCL_FULLSCREEN | Q106_DDSCL_EXCLUSIVE)

typedef LONG(WINAPI *Q106LChange)(void *devmode, DWORD flags);

static HINSTANCE q106l_instance;
static HMODULE q106l_dll;
static Q106DDCreate q106l_create;
static Q106LChange q106l_change;
static void *q106l_dd;
static HWND q106l_window;
static DWORD q106l_desc[32];
static DWORD q106l_fx[Q106_FX_DWORDS];

static void q106l_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q106l_answer(const char *tag, const char *name, long answer)
{
    probe_start(tag);
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_end();
}

static LRESULT CALLBACK q106l_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != Q106L_WM_SYSTIMER;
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

/* The child's own procedure: it prints nothing. */
static LRESULT CALLBACK q106l_child_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

/* Messages for this thread's windows for @p ms, traced as 'P' and dispatched. */
static void q106l_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();
    DWORD count = 0;

    for (;;) {
        while (count < Q106L_PUMP_CAP && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            count++;
            if (probe_quiet == 0 && message.message != WM_TIMER &&
                message.message != Q106L_WM_SYSTIMER) {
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

static void q106l_state(const char *when)
{
    HDC screen = GetDC(NULL);
    RECT rect;
    long answer;

    probe_start("state");
    probe_str("at", when);
    probe_s32("hres", GetDeviceCaps(screen, HORZRES));
    probe_s32("vres", GetDeviceCaps(screen, VERTRES));
    probe_s32("bpp", GetDeviceCaps(screen, BITSPIXEL));
    probe_window("fg", GetForegroundWindow());
    probe_window("act", GetActiveWindow());
    probe_end();
    ReleaseDC(NULL, screen);
    probe_zero(&rect, sizeof(rect));
    GetWindowRect(q106l_window, &rect);
    probe_start("win");
    probe_str("at", when);
    probe_rect("r", &rect);
    probe_hex("st", (DWORD) GetWindowLongA(q106l_window, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(q106l_window, GWL_EXSTYLE));
    probe_u32("vis", (DWORD) IsWindowVisible(q106l_window));
    probe_u32("min", (DWORD) IsIconic(q106l_window));
    probe_window("above", GetWindow(q106l_window, GW_HWNDPREV));
    probe_end();
    if (q106l_dd == NULL) {
        return;
    }
    probe_zero(q106l_desc, sizeof(q106l_desc));
    q106l_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    answer = Q106_CALL1(q106l_dd, Q106_DD_GETDISPLAYMODE, q106l_desc);
    probe_start("gdm");
    probe_str("at", when);
    probe_hex("r", (DWORD) answer);
    probe_u32("w", q106l_desc[Q106_SD_WIDTH]);
    probe_u32("h", q106l_desc[Q106_SD_HEIGHT]);
    probe_u32("bits", q106l_desc[Q106_SD_PF + Q106_PF_BITS]);
    probe_end();
}

static long q106l_fill(void *surface)
{
    probe_zero(q106l_fx, sizeof(q106l_fx));
    q106l_fx[Q106_FX_SIZE] = Q106_FX_BYTES;
    q106l_fx[Q106_FX_FILL] = 0x07E0;
    return Q106_CALL5(surface, Q106_SF_BLT, NULL, NULL, NULL,
                      Q106_DDBLT_COLORFILL | Q106_DDBLT_WAIT, q106l_fx);
}

static long q106l_lock(void *surface)
{
    long answer;

    probe_zero(q106l_desc, sizeof(q106l_desc));
    q106l_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    answer = Q106_CALL4(surface, Q106_SF_LOCK, NULL, q106l_desc, Q106_DDLOCK_WAIT, NULL);
    if (answer == 0) {
        Q106_CALL1(surface, Q106_SF_UNLOCK, q106l_desc[Q106_SD_SURFACE]);
    }
    return answer;
}

static void q106l_buffers(const char *when, void *front, void *back)
{
    void *surfaces[2];
    static const char *const names[2] = {"front", "back"};
    DWORD index;

    surfaces[0] = front;
    surfaces[1] = back;
    for (index = 0; index < 2; index++) {
        long lost;
        long filled;
        long locked;
        long restored;
        long after;

        if (surfaces[index] == NULL) {
            continue;
        }
        lost = Q106_CALL0(surfaces[index], Q106_SF_ISLOST);
        filled = q106l_fill(surfaces[index]);
        locked = q106l_lock(surfaces[index]);
        restored = Q106_CALL0(surfaces[index], Q106_SF_RESTORE);
        after = Q106_CALL0(surfaces[index], Q106_SF_ISLOST);
        probe_start("buf");
        probe_str("at", when);
        probe_str("c", names[index]);
        probe_hex("is", (DWORD) lost);
        probe_hex("blt", (DWORD) filled);
        probe_hex("lock", (DWORD) locked);
        probe_hex("rest", (DWORD) restored);
        probe_hex("is2", (DWORD) after);
        probe_end();
    }
}

static HWND q106l_make_window(WNDPROC procedure, const char *title, long x, long y)
{
    WNDCLASSA wc;
    HWND window;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = procedure;
    wc.hInstance = q106l_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "Q106L";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "Q106L", title, WS_POPUP | WS_CAPTION, x, y, 240, 160, NULL, NULL,
                             q106l_instance, NULL);
    ShowWindow(window, SW_SHOWNORMAL);
    UpdateWindow(window);
    SetForegroundWindow(window);
    return window;
}

/* The child: a window in front for a while, and nothing printed. */
static void q106l_child(void)
{
    MSG message;
    DWORD start;

    q106l_make_window(q106l_child_proc, "Q106LOST child", 100, 100);
    start = GetTickCount();
    while (GetTickCount() - start < Q106L_CHILD_MS) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
    ExitProcess(0);
}

static void q106l_away(void *front, void *back)
{
    PROCESS_INFORMATION process;
    DWORD code = Q106L_MARKER;
    int spawned;

    q106l_phase("away");
    spawned = probe_spawn_self("/front", &process);
    q106l_pump(Q106L_SETTLE_MS);
    q106l_state("away");
    q106l_buffers("away", front, back);
    if (spawned) {
        DWORD start = GetTickCount();

        while (WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT &&
               GetTickCount() - start < Q106L_CHILD_MS + 2000) {
            q106l_pump(100);
        }
        if (WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT) {
            TerminateProcess(process.hProcess, 0x51060001UL);
            WaitForSingleObject(process.hProcess, 2000);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("child");
    probe_u32("ok", (DWORD) spawned);
    probe_hex("x", code);
    probe_end();
    q106l_pump(300);
    q106l_state("gone");
}

void w95t_entry(void)
{
    HWND before;
    HDC screen;
    DWORD width;
    DWORD bits;
    DWORD backbuffer = Q106_DDSCAPS_BACKBUFFER;
    void *front = (void *) Q106L_MARKER;
    void *back = NULL;
    long answer;

    probe_no_fault_box();
    q106l_instance = GetModuleHandleA(NULL);
    if (probe_has_argument("/front")) {
        q106l_child();
    }
    probe_begin(Q106L_ID);
    probe_in_init(Q106L_ID);
    probe_env("start");
    q106l_dll = LoadLibraryA("DDRAW.DLL");
    if (q106l_dll != NULL) {
        q106l_create = (Q106DDCreate) GetProcAddress(q106l_dll, "DirectDrawCreate");
    }
    answer = q106l_create != NULL ? q106l_create(NULL, &q106l_dd, NULL) : -1;
    if (answer != 0 || q106l_dd == NULL) {
        probe_start("none");
        probe_str("dll", "DDRAW.DLL");
        probe_set("h", q106l_dll);
        probe_hex("r", (DWORD) answer);
        probe_end();
        probe_env("end");
        probe_finish();
    }
    q106l_change = (Q106LChange) GetProcAddress(GetModuleHandleA("USER32.DLL"),
                                                "ChangeDisplaySettingsA");
    screen = GetDC(NULL);
    width = (DWORD) GetDeviceCaps(screen, HORZRES);
    bits = (DWORD) GetDeviceCaps(screen, BITSPIXEL);
    ReleaseDC(NULL, screen);
    before = GetForegroundWindow();
    q106l_window = q106l_make_window(q106l_proc, "Q106LOST", 40, 40);
    probe_name_window(q106l_window, "main");
    q106l_pump(300);

    q106l_phase("setup");
    q106l_answer("level", "excl",
                 Q106_CALL2(q106l_dd, Q106_DD_SETCOOPERATIVELEVEL, q106l_window, Q106L_EXCLUSIVE));
    q106l_answer("mode", "m800", Q106_CALL3(q106l_dd, Q106_DD_SETDISPLAYMODE, 800, 600, 16));
    q106l_pump(Q106L_SETTLE_MS);
    probe_zero(q106l_desc, sizeof(q106l_desc));
    q106l_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    q106l_desc[Q106_SD_FLAGS] = Q106_DDSD_CAPS | Q106_DDSD_BACKBUFFERCOUNT;
    q106l_desc[Q106_SD_BACKBUFFERS] = 1;
    q106l_desc[Q106_SD_CAPS] = Q106L_CHAIN;
    answer = Q106_CALL3(q106l_dd, Q106_DD_CREATESURFACE, q106l_desc, &front, NULL);
    q106l_answer("chain", "one", answer);
    if (answer != 0 || front == (void *) Q106L_MARKER) {
        front = NULL;
    }
    if (front != NULL) {
        answer = Q106_CALL2(front, Q106_SF_GETATTACHEDSURFACE, &backbuffer, &back);
        q106l_answer("att", "back", answer);
        if (answer != 0) {
            back = NULL;
        }
    }
    q106l_state("setup");
    q106l_buffers("setup", front, back);

    q106l_away(front, back);

    q106l_phase("again");
    SetForegroundWindow(q106l_window);
    q106l_pump(Q106L_SETTLE_MS);
    q106l_state("again");
    q106l_buffers("again", front, back);
    if (front != NULL) {
        q106l_answer("flip", "again", Q106_CALL2(front, Q106_SF_FLIP, NULL, Q106_DDFLIP_WAIT));
    }

    q106l_phase("back");
    if (back != NULL) {
        Q106_RELEASE(back);
    }
    if (front != NULL) {
        q106l_answer("rel", "front", Q106_RELEASE(front));
    }
    answer = Q106_CALL2(q106l_dd, Q106_DD_SETCOOPERATIVELEVEL, q106l_window, Q106_DDSCL_NORMAL);
    q106l_answer("level", "normal", answer);
    q106l_answer("restore", "mode", Q106_CALL0(q106l_dd, Q106_DD_RESTOREDISPLAYMODE));
    q106l_answer("rel", "dd", Q106_RELEASE(q106l_dd));
    q106l_dd = NULL;
    q106l_pump(Q106L_SETTLE_MS);
    q106l_state("back");

    q106l_phase("end");
    screen = GetDC(NULL);
    if ((DWORD) GetDeviceCaps(screen, HORZRES) != width ||
        (DWORD) GetDeviceCaps(screen, BITSPIXEL) != bits) {
        q106l_answer("cds", "put", q106l_change != NULL ? q106l_change(NULL, 0) : -1);
        q106l_pump(Q106L_SETTLE_MS);
    }
    ReleaseDC(NULL, screen);
    DestroyWindow(q106l_window);
    if (before != NULL && IsWindow(before)) {
        SetForegroundWindow(before);
    }
    q106l_pump(200);
    probe_env("end");
    probe_finish();
}
