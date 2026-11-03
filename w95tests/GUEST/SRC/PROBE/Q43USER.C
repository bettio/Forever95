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
 * The USER32 calls COMCTL32 imports that this kernel lacks: key names and
 * states, a notice to another thread, a new parent, a popup's answer, text
 * with margins, gray text, a message filter and window sizes.
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 20,20 400x300) holds an edit e and a
 * child c; p is a second top-level window, and o a window of a helper thread
 * (which never writes a line: what o receives is kept and written here).
 * Trace kinds: S, D, G and R as in every probe, for m and the subclassed c.
 *
 * Steps, one a tick of 500 ms: GetKeyNameTextA over a table of scan codes;
 * MapVirtualKeyA in three modes; the layout and keyboard type; the keyboard
 * state with Shift held and let go, SetKeyboardState and GetAsyncKeyState
 * with a button held; SendNotifyMessageA to m and to o; SetParent three ways;
 * TrackPopupMenu at two places, its answers and where the popup went;
 * DrawTextExA's margins and tabs; GrayStringA without and with a callback;
 * CallMsgFilterA without and with a WH_MSGFILTER hook; AdjustWindowRectEx
 * over styles; SetLastErrorEx.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q43_ID "Q43USER"
#define Q43_TIMER 1
#define Q43_TICK_MS 500
#define Q43_NOTICE (WM_USER + 0x10)

typedef struct Q43Key
{
    const char *name;
    DWORD scan;
    DWORD extended;
    DWORD dont_care;
} Q43Key;

static const Q43Key q43_keys[] = {
    {"a", 0x1E, 0, 0},    {"one", 0x02, 0, 0},  {"f1", 0x3B, 0, 0},    {"enter", 0x1C, 0, 0},
    {"esc", 0x01, 0, 0},  {"space", 0x39, 0, 0}, {"tab", 0x0F, 0, 0},   {"back", 0x0E, 0, 0},
    {"lshift", 0x2A, 0, 0}, {"rshift", 0x36, 0, 0}, {"ctrl", 0x1D, 0, 0}, {"rctrl", 0x1D, 1, 0},
    {"alt", 0x38, 0, 0},  {"ralt", 0x38, 1, 0}, {"left", 0x4B, 1, 0},  {"num4", 0x4B, 0, 0},
    {"ins", 0x52, 1, 0},  {"del", 0x53, 1, 0},  {"home", 0x47, 1, 0},  {"numlock", 0x45, 0, 0},
    {"numdiv", 0x35, 1, 0}, {"numenter", 0x1C, 1, 0}, {"rshiftdc", 0x36, 0, 1},
    {"caps", 0x3A, 0, 0}, {"minus", 0x0C, 0, 0}, {"none", 0x7F, 0, 0},
};

static const BYTE q43_vks[] = {'A', '1', VK_RETURN, VK_SHIFT, VK_LEFT, VK_NUMPAD4, VK_F1,
                               0xBD, VK_DIVIDE, VK_SPACE, VK_DELETE};
static const BYTE q43_scans[] = {0x1E, 0x02, 0x1C, 0x2A, 0x4B, 0x3B, 0x53, 0x0C};

static HINSTANCE q43_instance;
static HWND q43_m;
static HWND q43_e;
static HWND q43_c;
static HWND q43_p;
static volatile HWND q43_o;
static volatile DWORD q43_o_got;
static volatile WPARAM q43_o_w;
static volatile LPARAM q43_o_l;
static DWORD q43_step;
static BYTE q43_state[256];
static BYTE q43_saved[256];
static int q43_hook_code;
static UINT q43_hook_message;
static DWORD q43_gray_calls;
static int q43_gray_length;
static RECT q43_popup;

/* ---- helpers --------------------------------------------------------------- */

static void q43_answer(const char *name, long result)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", result);
    probe_end();
}

static void q43_keystate_line(const char *when)
{
    probe_zero(q43_state, sizeof(q43_state));
    GetKeyboardState(q43_state);
    probe_start("kbs");
    probe_str("when", when);
    probe_u32("shift", q43_state[VK_SHIFT]);
    probe_u32("lshift", q43_state[0xA0]);
    probe_u32("ctrl", q43_state[VK_CONTROL]);
    probe_u32("caps", q43_state[VK_CAPITAL]);
    probe_u32("a", q43_state['A']);
    probe_u32("lbtn", q43_state[VK_LBUTTON]);
    probe_end();
    probe_start("kbs2");
    probe_str("when", when);
    probe_hex("ks_shift", (DWORD) (WORD) GetKeyState(VK_SHIFT));
    probe_hex("as_shift", (DWORD) (WORD) GetAsyncKeyState(VK_SHIFT));
    probe_hex("as_shift2", (DWORD) (WORD) GetAsyncKeyState(VK_SHIFT));
    probe_hex("as_lbtn", (DWORD) (WORD) GetAsyncKeyState(VK_LBUTTON));
    probe_end();
}

/* ---- steps ------------------------------------------------------------------- */

static int q43_keyname(void)
{
    DWORD index;

    probe_phase("keyname");
    for (index = 0; index < sizeof(q43_keys) / sizeof(q43_keys[0]); index++) {
        char text[32];
        LONG lparam = (LONG) ((q43_keys[index].scan << 16) | (q43_keys[index].extended << 24) |
                              (q43_keys[index].dont_care << 25));
        int length;

        text[0] = '\0';
        length = GetKeyNameTextA(lparam, text, sizeof(text));
        probe_start("kn");
        probe_str("f", q43_keys[index].name);
        probe_s32("r", length);
        probe_str("t", text[0] != '\0' ? text : "-");
        probe_end();
    }
    {
        char tiny[3];

        tiny[0] = '\0';
        q43_answer("kn_short", GetKeyNameTextA(0x1E << 16, tiny, 1));
    }
    return 1;
}

static int q43_mapvk(void)
{
    DWORD index;

    probe_phase("mapvk");
    for (index = 0; index < sizeof(q43_vks); index++) {
        probe_start("vk");
        probe_hex("vk", q43_vks[index]);
        probe_hex("m0", MapVirtualKeyA(q43_vks[index], 0));
        probe_hex("m2", MapVirtualKeyA(q43_vks[index], 2));
        probe_end();
    }
    for (index = 0; index < sizeof(q43_scans); index++) {
        probe_start("sc");
        probe_hex("scan", q43_scans[index]);
        probe_hex("m1", MapVirtualKeyA(q43_scans[index], 1));
        probe_hex("m3", MapVirtualKeyA(q43_scans[index], 3));
        probe_end();
    }
    return 1;
}

static int q43_layout(void)
{
    char name[16];

    probe_phase("layout");
    name[0] = '\0';
    GetKeyboardLayoutNameA(name);
    probe_start("layout");
    probe_hex("hkl", (DWORD) GetKeyboardLayout(0));
    probe_str("name", name);
    probe_s32("type", GetKeyboardType(0));
    probe_s32("sub", GetKeyboardType(1));
    probe_s32("fkeys", GetKeyboardType(2));
    probe_end();
    q43_keystate_line("rest");
    SetFocus(q43_e);
    probe_in_key_down(VK_SHIFT);
    return 1;
}

static int q43_shift_held(void)
{
    q43_keystate_line("shift");
    probe_phase("shift_up");
    probe_in_key_up(VK_SHIFT);
    return 1;
}

static int q43_set_state(void)
{
    DWORD index;

    q43_keystate_line("shift_up");
    probe_phase("setstate");
    GetKeyboardState(q43_saved);
    for (index = 0; index < 256; index++) {
        q43_state[index] = q43_saved[index];
    }
    q43_state['A'] = 0x80;
    q43_answer("set", SetKeyboardState(q43_state));
    q43_keystate_line("set");
    q43_answer("ks_a", (DWORD) (WORD) GetKeyState('A'));
    q43_answer("as_a", (DWORD) (WORD) GetAsyncKeyState('A'));
    q43_answer("restore", SetKeyboardState(q43_saved));
    q43_keystate_line("restored");
    return 1;
}

static int q43_button(void)
{
    RECT rect;

    probe_phase("button");
    GetWindowRect(q43_m, &rect);
    probe_in_press(rect.left + 300, rect.top + 200, 3000);
    return 1;
}

static int q43_button_read(void)
{
    q43_keystate_line("pressed");
    probe_phase("button_up");
    probe_in_release();
    return 1;
}

static int q43_notify(void)
{
    BOOL to_m;
    BOOL to_o;

    q43_keystate_line("released");
    probe_phase("notify");
    to_m = SendNotifyMessageA(q43_m, Q43_NOTICE, 1, 2);
    q43_o_got = 0;
    to_o = SendNotifyMessageA(q43_o, Q43_NOTICE, 3, 4);
    probe_start("notify");
    probe_u32("m", (DWORD) to_m);
    probe_u32("o", (DWORD) to_o);
    probe_u32("o_now", q43_o_got);
    probe_end();
    return 1;
}

static int q43_notify_read(void)
{
    probe_start("notified");
    probe_u32("o_got", q43_o_got);
    probe_u32("w", (DWORD) q43_o_w);
    probe_u32("l", (DWORD) q43_o_l);
    probe_end();
    return 1;
}

static void q43_parent_line(const char *when, HWND window)
{
    RECT rect;

    GetWindowRect(window, &rect);
    probe_start("par");
    probe_str("when", when);
    probe_window("parent", GetParent(window));
    probe_rect("rc", &rect);
    probe_hex("style", (DWORD) GetWindowLongA(window, GWL_STYLE));
    probe_u32("vis", (DWORD) IsWindowVisible(window));
    probe_end();
}

static int q43_setparent(void)
{
    HWND old;

    probe_phase("setparent");
    q43_parent_line("start", q43_c);
    old = SetParent(q43_c, q43_p);
    probe_start("setparent");
    probe_window("old", old);
    probe_end();
    q43_parent_line("to_p", q43_c);
    return 1;
}

static int q43_setparent_null(void)
{
    HWND old;

    probe_phase("setparent0");
    old = SetParent(q43_c, NULL);
    probe_start("setparent");
    probe_window("old", old);
    probe_end();
    q43_parent_line("to_null", q43_c);
    return 1;
}

static int q43_setparent_top(void)
{
    HWND old;

    probe_phase("setparentt");
    old = SetParent(q43_p, q43_m);
    probe_start("setparent");
    probe_window("old", old);
    probe_end();
    q43_parent_line("p_in_m", q43_p);
    return 1;
}

static int q43_track(void)
{
    HMENU menu = CreatePopupMenu();
    BOOL chosen;

    probe_phase("track");
    AppendMenuA(menu, MF_STRING, 301, "&One");
    AppendMenuA(menu, MF_STRING, 302, "&Two");
    AppendMenuA(menu, MF_STRING, 303, "Th&ree");
    SetForegroundWindow(q43_m);
    probe_in_watch(3000);
    probe_in_key(VK_DOWN);
    probe_in_key(VK_DOWN);
    probe_in_key(VK_RETURN);
    q43_popup.left = q43_popup.top = q43_popup.right = q43_popup.bottom = 0;
    chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, 100, 100, 0, q43_m,
                            NULL);
    probe_start("track");
    probe_s32("r", (long) chosen);
    probe_rect("popup", &q43_popup);
    probe_end();
    probe_in_key(VK_ESCAPE);
    q43_popup.left = q43_popup.top = q43_popup.right = q43_popup.bottom = 0;
    chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_BOTTOMALIGN, 300, 300, 0,
                            q43_m, NULL);
    probe_start("track2");
    probe_s32("r", (long) chosen);
    probe_rect("popup", &q43_popup);
    probe_end();
    probe_in_key(VK_ESCAPE);
    q43_popup.left = q43_popup.top = q43_popup.right = q43_popup.bottom = 0;
    chosen = TrackPopupMenu(menu, TPM_LEFTALIGN, 630, 470, 0, q43_m, NULL);
    probe_in_watch_off();
    probe_start("track3");
    probe_s32("r", (long) chosen);
    probe_rect("popup", &q43_popup);
    probe_end();
    DestroyMenu(menu);
    return 1;
}

static int q43_drawtextex(void)
{
    static char text[] = "Tab\there and some more words";
    HDC dc = GetDC(q43_m);
    DRAWTEXTPARAMS params;
    RECT rect;
    RECT ink;
    POINT origin;
    int height;

    probe_phase("drawtextex");
    probe_zero(&params, sizeof(params));
    params.cbSize = sizeof(params);
    params.iTabLength = 4;
    params.iLeftMargin = 3;
    params.iRightMargin = 5;
    rect.left = 10;
    rect.top = 10;
    rect.right = 110;
    rect.bottom = 200;
    height = DrawTextExA(dc, text, -1, &rect,
                         DT_EXPANDTABS | DT_TABSTOP | DT_WORDBREAK | DT_CALCRECT, &params);
    probe_start("dtx_calc");
    probe_s32("r", height);
    probe_rect("rc", &rect);
    probe_u32("drawn", params.uiLengthDrawn);
    probe_end();
    params.uiLengthDrawn = 0;
    rect.left = 10;
    rect.top = 10;
    rect.right = 110;
    rect.bottom = 200;
    height = DrawTextExA(dc, text, -1, &rect, DT_EXPANDTABS | DT_TABSTOP | DT_WORDBREAK,
                         &params);
    probe_start("dtx_draw");
    probe_s32("r", height);
    probe_u32("drawn", params.uiLengthDrawn);
    probe_end();
    ReleaseDC(q43_m, dc);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(q43_m, &origin);
    ink.left = origin.x;
    ink.top = origin.y;
    ink.right = origin.x + 130;
    ink.bottom = origin.y + 120;
    dc = GetDC(NULL);
    probe_px_ink("dtx", dc, &ink, GetSysColor(COLOR_WINDOW));
    ReleaseDC(NULL, dc);
    return 1;
}

static BOOL CALLBACK q43_gray_output(HDC dc, LPARAM data, int length)
{
    (void) data;
    q43_gray_calls++;
    q43_gray_length = length;
    return TextOutA(dc, 0, 0, "Out", 3);
}

static void q43_gray_parity(const char *name, long left, long top)
{
    HDC screen = GetDC(NULL);
    COLORREF background = GetSysColor(COLOR_WINDOW);
    DWORD even = 0;
    DWORD odd = 0;
    long x;
    long y;
    POINT origin;

    origin.x = left;
    origin.y = top;
    ClientToScreen(q43_m, &origin);
    for (y = 0; y < 20; y++) {
        for (x = 0; x < 40; x++) {
            if (GetPixel(screen, origin.x + x, origin.y + y) != background) {
                if (((origin.x + x) + (origin.y + y)) % 2 == 0) {
                    even++;
                } else {
                    odd++;
                }
            }
        }
    }
    ReleaseDC(NULL, screen);
    probe_start("gray");
    probe_str("f", name);
    probe_u32("even", even);
    probe_u32("odd", odd);
    probe_end();
}

static int q43_graystring(void)
{
    HDC dc = GetDC(q43_m);
    RECT clear;
    BOOL plain;
    BOOL gray;
    BOOL called;

    probe_phase("graystring");
    GetClientRect(q43_m, &clear);
    FillRect(dc, &clear, (HBRUSH) (COLOR_WINDOW + 1));
    plain = TextOutA(dc, 150, 10, "Gray", 4);
    gray = GrayStringA(dc, NULL, NULL, (LPARAM) "Gray", 4, 150, 40, 0, 0);
    q43_gray_calls = 0;
    called = GrayStringA(dc, NULL, (GRAYSTRINGPROC) q43_gray_output, (LPARAM) 0x1234, 0, 150, 70,
                         40, 16);
    ReleaseDC(q43_m, dc);
    probe_start("graystr");
    probe_u32("plain", (DWORD) plain);
    probe_u32("gray", (DWORD) gray);
    probe_u32("called", (DWORD) called);
    probe_u32("calls", q43_gray_calls);
    probe_s32("len", q43_gray_length);
    probe_end();
    q43_gray_parity("plain", 150, 10);
    q43_gray_parity("gray", 150, 40);
    q43_gray_parity("proc", 150, 70);
    return 1;
}

static LRESULT CALLBACK q43_filter(int code, WPARAM wparam, LPARAM lparam)
{
    (void) wparam;
    q43_hook_code = code;
    q43_hook_message = lparam != 0 ? ((const MSG *) lparam)->message : 0;
    return 1;
}

static int q43_msgfilter(void)
{
    MSG message;
    HHOOK hook;
    BOOL before;
    BOOL with;
    BOOL after;

    probe_phase("msgfilter");
    probe_zero(&message, sizeof(message));
    message.hwnd = q43_m;
    message.message = WM_USER + 7;
    before = CallMsgFilterA(&message, 0x1234);
    hook = SetWindowsHookExA(WH_MSGFILTER, (HOOKPROC) q43_filter, NULL, GetCurrentThreadId());
    q43_hook_code = -1;
    with = CallMsgFilterA(&message, 0x1234);
    after = hook != NULL ? UnhookWindowsHookEx(hook) : FALSE;
    probe_start("filter");
    probe_u32("before", (DWORD) before);
    probe_set("hook", hook);
    probe_u32("with", (DWORD) with);
    probe_s32("code", q43_hook_code);
    probe_hex("msg", q43_hook_message);
    probe_u32("unhook", (DWORD) after);
    probe_end();
    return 1;
}

static int q43_adjust(void)
{
    static const DWORD styles[9] = {
        WS_OVERLAPPEDWINDOW,
        WS_OVERLAPPEDWINDOW,
        WS_OVERLAPPEDWINDOW,
        WS_POPUP | WS_BORDER,
        WS_POPUP | WS_CAPTION,
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        WS_CHILD | WS_BORDER,
        WS_OVERLAPPED | WS_CAPTION | WS_THICKFRAME,
        WS_POPUP,
    };
    static const DWORD extended[9] = {
        0,
        0,
        WS_EX_CLIENTEDGE,
        0,
        WS_EX_DLGMODALFRAME,
        WS_EX_TOOLWINDOW,
        WS_EX_STATICEDGE,
        WS_EX_WINDOWEDGE,
        WS_EX_CLIENTEDGE | WS_EX_WINDOWEDGE,
    };
    DWORD index;

    probe_phase("adjust");
    for (index = 0; index < 9; index++) {
        RECT rect;
        BOOL answer;

        rect.left = 0;
        rect.top = 0;
        rect.right = 100;
        rect.bottom = 50;
        answer = AdjustWindowRectEx(&rect, styles[index], index == 1, extended[index]);
        probe_start("adjust");
        probe_u32("i", index);
        probe_u32("r", (DWORD) answer);
        probe_rect("rc", &rect);
        probe_end();
    }
    return 1;
}

static int q43_lasterror(void)
{
    probe_phase("lasterror");
    SetLastError(0);
    SetLastErrorEx(5, 1);
    q43_answer("ex5", (long) GetLastError());
    SetLastErrorEx(6, 0);
    q43_answer("ex6", (long) GetLastError());
    return 1;
}

static int q43_end(void)
{
    probe_phase("end_m");
    probe_in_park();
    KillTimer(q43_m, Q43_TIMER);
    if (q43_o != NULL) {
        SendMessageA(q43_o, WM_CLOSE, 0, 0);
    }
    probe_env("end");
    DestroyWindow(q43_p);
    DestroyWindow(q43_m);
    return 1;
}

typedef int (*Q43Step)(void);

static const Q43Step q43_steps[] = {
    q43_keyname,      q43_mapvk,        q43_layout,         q43_shift_held,  q43_set_state,
    q43_button,       q43_button_read,  q43_notify,         q43_notify_read, q43_setparent,
    q43_setparent_null, q43_setparent_top, q43_track,       q43_drawtextex,  q43_graystring,
    q43_msgfilter,    q43_adjust,       q43_lasterror,      q43_end,
};

static void q43_tick(void)
{
    if (q43_step < sizeof(q43_steps) / sizeof(q43_steps[0]) && q43_steps[q43_step]()) {
        q43_step++;
    }
}

/* ---- the helper thread's window ----------------------------------------------- */

static LRESULT CALLBACK q43_other_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q43_NOTICE) {
        q43_o_w = wparam;
        q43_o_l = lparam;
        q43_o_got++;
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static DWORD WINAPI q43_other_thread(LPVOID unused)
{
    MSG message;

    (void) unused;
    q43_o = CreateWindowExA(0, "W95T_Q43O", "o", WS_POPUP, 500, 400, 40, 40, NULL, NULL,
                            q43_instance, NULL);
    while (GetMessageA(&message, NULL, 0, 0)) {
        DispatchMessageA(&message);
    }
    return 0;
}

/* ---- procedure and program ------------------------------------------------- */

static LRESULT CALLBACK q43_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (message == WM_NCCREATE && q43_m == NULL) {
        probe_name_window(window, "m");
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_TIMER && wparam == Q43_TIMER) {
        q43_tick();
        result = 0;
    } else if (message == WM_ENTERIDLE && lparam != 0) {
        GetWindowRect((HWND) lparam, &q43_popup);
        result = 0;
    } else if (message == Q43_NOTICE) {
        result = 0;
    } else if (message == WM_DESTROY && window == q43_m) {
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static void q43_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q43_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

void w95t_entry(void)
{
    MSG message;
    HANDLE thread;
    DWORD thread_id;
    int waited;

    probe_begin(Q43_ID);
    probe_in_init(Q43_ID);
    q43_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();
    q43_register("W95T_Q43", q43_proc);
    q43_register("W95T_Q43O", q43_other_proc);
    thread = CreateThread(NULL, 0, q43_other_thread, NULL, 0, &thread_id);
    for (waited = 0; waited < 100 && q43_o == NULL; waited++) {
        Sleep(10);
    }
    if (thread != NULL) {
        CloseHandle(thread);
    }
    probe_name_window(q43_o, "o");

    probe_phase("create");
    q43_m = CreateWindowExA(0, "W95T_Q43", "Q43", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, NULL,
                            NULL, q43_instance, NULL);
    q43_e = CreateWindowExA(0, "Edit", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 220, 120, 24,
                            q43_m, (HMENU) 1, q43_instance, NULL);
    probe_name_window(q43_e, "e");
    q43_c = CreateWindowExA(0, "Static", "child", WS_CHILD | WS_VISIBLE, 200, 200, 60, 20, q43_m,
                            (HMENU) 2, q43_instance, NULL);
    probe_subclass(q43_c, "c");
    q43_p = CreateWindowExA(0, "W95T_Q43", "p", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 440, 20, 180,
                            150, NULL, NULL, q43_instance, NULL);
    probe_name_window(q43_p, "p");
    probe_phase("show");
    ShowWindow(q43_m, SW_SHOW);
    UpdateWindow(q43_m);
    SetForegroundWindow(q43_m);
    probe_phase("settle");
    SetTimer(q43_m, Q43_TIMER, Q43_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != 0x0118) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q43_m), "closed");
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
