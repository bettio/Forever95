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
 * WH_MOUSE for one thread, and WH_JOURNALPLAYBACK:
 *
 *   - Q120MOU (/mouse): WH_MOUSE: when it is called, with which code, window and
 *     hit test; what a message it takes away leaves; two hooks, a capture, and
 *     the hooks that are refused.
 *   - Q120PLY (/play): WH_JOURNALPLAYBACK: the calls for each event, the messages
 *     that the events become, the keys' states meanwhile, an event that waits,
 *     and the hook taken off by its own last call.
 *
 * The pointer moves by SetCursorPos and mouse_event, so nobody has to touch it.
 */

#include "PROBE.H"

#define Q120_MARK 0x5A5A5A5AUL
#define Q120_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

static HWND q120_main;
static HWND q120_field;
static HHOOK q120_hook;
static HHOOK q120_newer;
static UINT q120_taken;
static DWORD q120_start;

static void q120_arm(void)
{
    SetLastError(Q120_MARK);
}

static void q120_error(void)
{
    DWORD error = GetLastError();

    if (error == Q120_MARK) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static void q120_step(const char *name)
{
    probe_start("step");
    probe_str("f", name);
    probe_end();
}

/* What the window is told, but for what only paints or places it. */
static LRESULT CALLBACK q120_window(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_NCHITTEST:
    case WM_SETCURSOR:
    case WM_MOUSEACTIVATE:
    case WM_PARENTNOTIFY:
    case WM_COMMAND:
    case WM_SYSCOMMAND:
        probe_start("told");
        probe_str("m", probe_message_name(message));
        probe_hex("w", message == WM_SETCURSOR ? 0 : wparam);
        probe_hex("l", message == WM_COMMAND ? 0 : (DWORD) lparam);
        probe_end();
        break;
    default:
        break;
    }
    if (message == WM_SYSCOMMAND) {
        return 0;
    }
    return DefWindowProc(window, message, wparam, lparam);
}

static void q120_got(const MSG *message)
{
    probe_start("got");
    probe_str("m", probe_message_name(message->message));
    probe_window("h", message->hwnd);
    probe_hex("w", message->wParam);
    probe_hex("l", (DWORD) message->lParam);
    probe_point("pt", message->pt.x, message->pt.y);
    probe_hex("x", (DWORD) GetMessageExtraInfo());
    probe_end();
}

static int q120_wanted(UINT message)
{
    return (message >= WM_KEYFIRST && message <= WM_KEYLAST) ||
           (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) ||
           (message >= WM_NCMOUSEMOVE && message <= 0x00A9) || message == WM_CANCELJOURNAL;
}

/* Every message that comes in @p time milliseconds. */
static void q120_pump(DWORD time)
{
    DWORD start = GetTickCount();
    MSG message;

    while (GetTickCount() - start < time) {
        while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE)) {
            if (q120_wanted(message.message)) {
                q120_got(&message);
            }
            TranslateMessage(&message);
            DispatchMessage(&message);
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);
    }
}

static void q120_open(void)
{
    WNDCLASS window_class;
    HWND kid;

    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q120_window;
    window_class.hInstance = GetModuleHandle(NULL);
    window_class.hCursor = LoadCursor(NULL, IDC_ARROW);
    window_class.lpszClassName = "Q120MAIN";
    RegisterClass(&window_class);
    SetCursorPos(500, 400);
    q120_main = CreateWindow("Q120MAIN", "Q120", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 240,
                             180, NULL, NULL, window_class.hInstance, NULL);
    probe_name_window(q120_main, "main");
    q120_field = CreateWindow("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 100, 24,
                              q120_main, (HMENU) 5, window_class.hInstance, NULL);
    probe_name_window(q120_field, "field");
    kid = CreateWindow("STATIC", "kid", WS_CHILD | WS_VISIBLE, 10, 50, 60, 40, q120_main,
                       (HMENU) 6, window_class.hInstance, NULL);
    probe_name_window(kid, "kid");
    SetForegroundWindow(q120_main);
    SetFocus(q120_field);
    UpdateWindow(q120_main);
}

/* WH_MOUSE. */

static void q120_say_mouse(const char *tag, int code, WPARAM wparam, LPARAM lparam)
{
    const MOUSEHOOKSTRUCT *mouse = (const MOUSEHOOKSTRUCT *) lparam;

    probe_start(tag);
    probe_s32("n", code);
    probe_str("m", probe_message_name((UINT) wparam));
    probe_point("pt", mouse->pt.x, mouse->pt.y);
    probe_window("h", mouse->hwnd);
    probe_s32("hit", (long) (short) mouse->wHitTestCode);
    probe_hex("x", mouse->dwExtraInfo);
    probe_end();
}

static LRESULT CALLBACK q120_mouse(int code, WPARAM wparam, LPARAM lparam)
{
    LRESULT next;

    q120_say_mouse("hook", code, wparam, lparam);
    next = CallNextHookEx(q120_hook, code, wparam, lparam);
    return wparam == q120_taken ? 1 : next;
}

static LRESULT CALLBACK q120_mouse_newer(int code, WPARAM wparam, LPARAM lparam)
{
    LRESULT next;

    q120_say_mouse("newer", code, wparam, lparam);
    next = CallNextHookEx(q120_newer, code, wparam, lparam);
    probe_start("next");
    probe_s32("r", next);
    probe_end();
    return next;
}

static void q120_click(void)
{
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0x1234);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0x1234);
}

static void q120_set(const char *name, HHOOK hook)
{
    probe_start("set");
    probe_str("f", name);
    probe_set("r", (void *) hook);
    q120_error();
    probe_end();
}

static void q120_mouse_entry(void)
{
    POINT at;
    MSG message;
    BOOL there;

    q120_open();
    q120_pump(300);
    /* Windows 95 sets it. It has to go before the next one: both have one procedure. */
    q120_arm();
    q120_hook = SetWindowsHookEx(WH_MOUSE, (HOOKPROC) q120_mouse, NULL, 0);
    q120_set("no module", q120_hook);
    if (q120_hook != NULL) {
        UnhookWindowsHookEx(q120_hook);
    }
    q120_arm();
    q120_set("no procedure", SetWindowsHookEx(WH_MOUSE, NULL, NULL, GetCurrentThreadId()));
    q120_arm();
    q120_hook = SetWindowsHookEx(WH_MOUSE, (HOOKPROC) q120_mouse, NULL, GetCurrentThreadId());
    q120_set("mouse", q120_hook);

    at.x = 150;
    at.y = 60;
    ClientToScreen(q120_main, &at);
    q120_step("move");
    SetCursorPos(at.x, at.y);
    q120_pump(100);
    q120_step("peek");
    SetCursorPos(at.x + 5, at.y);
    MsgWaitForMultipleObjects(0, NULL, FALSE, 100, QS_ALLINPUT);
    there = PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE);
    probe_start("peeked");
    probe_s32("r", there);
    probe_end();
    there = PeekMessage(&message, NULL, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE);
    probe_start("peeked keys");
    probe_s32("r", there);
    probe_end();
    q120_pump(100);
    q120_step("click");
    q120_click();
    q120_pump(100);
    q120_step("caption");
    SetCursorPos(at.x, at.y - 75);
    q120_pump(100);
    q120_step("kid");
    SetCursorPos(at.x - 120, at.y);
    q120_pump(100);
    q120_step("click kid");
    q120_click();
    q120_pump(100);
    q120_step("taken down");
    SetCursorPos(at.x, at.y);
    q120_pump(100);
    q120_taken = WM_LBUTTONDOWN;
    q120_click();
    q120_pump(100);
    q120_step("taken move");
    q120_taken = WM_MOUSEMOVE;
    SetCursorPos(at.x + 9, at.y);
    q120_pump(100);
    q120_taken = 0;
    q120_step("two");
    q120_arm();
    q120_newer = SetWindowsHookEx(WH_MOUSE, (HOOKPROC) q120_mouse_newer, NULL,
                                  GetCurrentThreadId());
    q120_set("newer", q120_newer);
    SetCursorPos(at.x + 2, at.y);
    q120_pump(100);
    q120_arm();
    there = UnhookWindowsHookEx(q120_newer);
    probe_start("unhook");
    probe_s32("r", there);
    q120_error();
    probe_end();
    q120_step("capture");
    SetCapture(q120_main);
    SetCursorPos(500, 400);
    q120_pump(100);
    q120_click();
    q120_pump(100);
    ReleaseCapture();
    q120_step("elsewhere");
    SetCursorPos(505, 400);
    q120_pump(100);
    q120_arm();
    there = UnhookWindowsHookEx(q120_hook);
    probe_start("unhook");
    probe_s32("r", there);
    q120_error();
    probe_end();
    q120_arm();
    there = UnhookWindowsHookEx(q120_hook);
    probe_start("unhook again");
    probe_s32("r", there);
    q120_error();
    probe_end();
    q120_step("no hook");
    SetCursorPos(at.x, at.y);
    q120_pump(100);
}

/* WH_JOURNALPLAYBACK. */

typedef struct Q120Event
{
    UINT message;
    UINT low;
    UINT high;
    DWORD wait;
} Q120Event;

static const Q120Event q120_typed[] = {
    {WM_KEYDOWN, 0x1E41, 1, 0},          {WM_KEYUP, 0x1E41, 1, 0},
    {WM_KEYDOWN, 0x2A10, 1, 0},          {WM_KEYDOWN, 0x3042, 1, 0},
    {WM_KEYUP, 0x3042, 1, 0},            {WM_KEYUP, 0x2A10, 1, 0},
    {WM_KEYDOWN, 0x4B00 | VK_LEFT, 1, 0}, {WM_KEYUP, 0x4B00 | VK_LEFT, 1, 0},
    {WM_KEYDOWN, 0x2E43, 3, 0},          {WM_KEYUP, 0x2E43, 1, 0},
};

static const Q120Event q120_plain[] = {
    {WM_KEYDOWN, 'D', 0, 0},
    {WM_KEYUP, 'D', 0, 0},
    {WM_KEYDOWN, 'E', 0x8000, 0},
    {WM_KEYUP, 'E', 0x8000, 0},
};

static const Q120Event q120_alt[] = {
    {WM_SYSKEYDOWN, 0x3800 | VK_MENU, 1, 0},
    {WM_SYSKEYDOWN, 0x2146, 1, 0},
    {WM_SYSKEYUP, 0x2146, 1, 0},
    {WM_KEYUP, 0x3800 | VK_MENU, 1, 0},
};

static const Q120Event q120_slow[] = {
    {WM_KEYDOWN, 0x1E41, 1, 0},
    {WM_KEYUP, 0x1E41, 1, 200},
};

static const Q120Event q120_pointer[] = {
    {WM_MOUSEMOVE, 300, 220, 0},
    {WM_LBUTTONDOWN, 300, 220, 0},
    {WM_LBUTTONUP, 300, 220, 0},
};

static const Q120Event *q120_events;
static DWORD q120_events_count;
static DWORD q120_at;
static DWORD q120_asked;

static LRESULT CALLBACK q120_play(int code, WPARAM wparam, LPARAM lparam)
{
    const Q120Event *event = &q120_events[q120_at];

    if (code == HC_GETNEXT && q120_at < q120_events_count) {
        EVENTMSG *next = (EVENTMSG *) lparam;
        DWORD wait = q120_asked == 0 ? event->wait : 0;

        if (q120_asked < 2) {
            probe_start("next");
            probe_u32("at", q120_at);
            probe_u32("ask", q120_asked);
            probe_hex("w", wparam);
            probe_end();
        }
        q120_asked++;
        next->message = event->message;
        next->paramL = event->low;
        next->paramH = event->high;
        next->time = q120_start + q120_at * 10;
        next->hwnd = NULL;
        return (LRESULT) wait;
    }
    if (code == HC_SKIP) {
        probe_start("skip");
        probe_u32("at", q120_at);
        probe_str("asked", q120_asked == 0 ? "never" : q120_asked == 1 ? "once" : "more");
        probe_hex("w", wparam);
        probe_hex("l", (DWORD) lparam);
        probe_end();
        q120_asked = 0;
        q120_at++;
        if (q120_at == q120_events_count) {
            BOOL off = UnhookWindowsHookEx(q120_hook);

            probe_start("off");
            probe_s32("r", off);
            probe_end();
        }
        return 0;
    }
    probe_start("other");
    probe_s32("n", code);
    probe_u32("at", q120_at);
    probe_end();
    return CallNextHookEx(q120_hook, code, wparam, lparam);
}

static void q120_state(void)
{
    probe_s32("shift", GetKeyState(VK_SHIFT) < 0);
    probe_s32("alt", GetKeyState(VK_MENU) < 0);
    probe_s32("async", (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0);
}

static void q120_run(const char *name, const Q120Event *events, DWORD count, DWORD time)
{
    DWORD begun = GetTickCount();
    DWORD ended = begun;
    char text[64];
    MSG message;

    q120_step(name);
    q120_events = events;
    q120_events_count = count;
    q120_at = 0;
    q120_asked = 0;
    q120_start = begun;
    SetWindowText(q120_field, "");
    q120_arm();
    q120_hook = SetWindowsHookEx(WH_JOURNALPLAYBACK, (HOOKPROC) q120_play,
                                 GetModuleHandle(NULL), 0);
    q120_set(name, q120_hook);
    probe_start("status");
    probe_hex("r", GetQueueStatus(QS_ALLINPUT) >> 16);
    probe_end();
    while (GetTickCount() - begun < time) {
        while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE)) {
            if (q120_wanted(message.message)) {
                q120_got(&message);
                probe_start("when");
                probe_s32("t", (long) (message.time - q120_start));
                q120_state();
                probe_end();
                ended = GetTickCount();
            }
            TranslateMessage(&message);
            DispatchMessage(&message);
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);
    }
    GetWindowText(q120_field, text, sizeof(text));
    probe_start("done");
    probe_str("text", text);
    probe_u32("at", q120_at);
    probe_str("took", ended - begun < 150 ? "short" : "long");
    probe_end();
}

static void q120_play_entry(void)
{
    BOOL off;

    q120_open();
    q120_pump(300);
    q120_events = q120_typed;
    q120_events_count = 0;
    q120_arm();
    q120_hook = SetWindowsHookEx(WH_JOURNALPLAYBACK, (HOOKPROC) q120_play, NULL,
                                 GetCurrentThreadId());
    q120_set("for a thread", q120_hook);
    if (q120_hook != NULL) {
        q120_arm();
        off = UnhookWindowsHookEx(q120_hook);
        probe_start("unhook");
        probe_s32("r", off);
        q120_error();
        probe_end();
    }
    q120_arm();
    q120_hook = SetWindowsHookEx(WH_JOURNALPLAYBACK, (HOOKPROC) q120_play, NULL, 0);
    q120_set("no module", q120_hook);
    if (q120_hook != NULL) {
        UnhookWindowsHookEx(q120_hook);
    }
    q120_run("typed", q120_typed, Q120_COUNT_OF(q120_typed), 400);
    q120_run("plain", q120_plain, Q120_COUNT_OF(q120_plain), 400);
    q120_run("slow", q120_slow, Q120_COUNT_OF(q120_slow), 600);
    q120_run("alt", q120_alt, Q120_COUNT_OF(q120_alt), 400);
    q120_run("pointer", q120_pointer, Q120_COUNT_OF(q120_pointer), 400);
    SetCursorPos(500, 400);
}

void w95t_entry(void)
{
    int play = probe_has_argument("/play");

    probe_begin(play ? "Q120PLY" : "Q120MOU");
    probe_no_fault_box();
    if (play) {
        q120_play_entry();
    } else {
        q120_mouse_entry();
    }
    DestroyWindow(q120_main);
    probe_finish();
}
