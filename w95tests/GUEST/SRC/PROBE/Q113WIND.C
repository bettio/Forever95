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
 * What programs with a drawing thread, a player's skin or an installer's
 * progress box ask of USER32:
 *
 *   - Q113ODC (/odc): the DCs of a window another thread made, and another
 *     process: whether they are given, whether drawing through them shows, and
 *     who may release them.
 *   - Q113ACT (/act): where the focus is after an activation whose WM_ACTIVATE
 *     the program keeps to itself, and SetActiveWindow given a child.
 *   - Q113END (/end): a dialog box ended inside a message another thread sent:
 *     how long until DialogBox returns with no input.
 *   - Q113HOOK (/hook): WH_GETMESSAGE for a thread of the program's own.
 *   - Q113SMAL (/small): CopyIcon, WindowFromDC, the help context, DrawTextW.
 */

#include "PROBE.H"

#define Q113_MARK 0x5A5A5A5AUL
#define Q113_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q113_CLASS "W95T_Q113W"
#define Q113_WAIT_MS 3000UL
#define Q113_INK RGB(255, 0, 0)

static HINSTANCE q113_instance;

static void q113_arm(void)
{
    SetLastError(Q113_MARK);
}

static void q113_line(const char *tag, const char *name, DWORD answer)
{
    DWORD error = GetLastError();

    probe_start(tag);
    probe_str("f", name);
    probe_hex("r", answer);
    if (error == Q113_MARK) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static void q113_answer(const char *tag, const char *name, DWORD answer)
{
    q113_line(tag, name, answer);
    probe_end();
}

/* A handle's value differs from run to run: only whether there is one is written. */
static void q113_given(const char *tag, const char *name, const void *handle)
{
    q113_answer(tag, name, handle != NULL);
}

static void q113_register(WNDPROC procedure, const char *name, UINT style)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.style = style;
    wc.lpfnWndProc = procedure;
    wc.hInstance = q113_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static void q113_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    do {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(10);
    } while (GetTickCount() - start < ms);
}

/* ---- /odc ------------------------------------------------------------- */

static volatile HWND q113_target;
static volatile HWND q113_target_child;
static HANDLE q113_target_ready;
static volatile HDC q113_handed;
static volatile DWORD q113_handed_answer;
static HANDLE q113_hand_out;
static HANDLE q113_hand_back;

static DWORD WINAPI q113_target_thread(LPVOID argument)
{
    MSG message;
    HWND window = CreateWindowExA(0, Q113_CLASS, "Q113 target", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                  60, 60, 200, 150, NULL, NULL, q113_instance, NULL);

    q113_target_child =
        CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE, 100, 20, 40, 40, window, NULL,
                        q113_instance, NULL);
    UpdateWindow(window);
    q113_target = window;
    if (argument != NULL) {
        /* The shared section says which window the other process made. */
        *(volatile HWND *) argument = window;
    }
    SetEvent(q113_target_ready);
    while (GetMessageA(&message, NULL, 0, 0)) {
        if (message.message == WM_USER) {
            q113_handed_answer = (DWORD) ReleaseDC(window, q113_handed);
            SetEvent(q113_hand_back);
            continue;
        }
        DispatchMessageA(&message);
    }

    return 0;
}

/* A mark drawn through the DC, then read back from the screen itself. */
static void q113_try_dc(const char *name, HWND window, HDC dc, int whole)
{
    RECT mark;
    RECT clip;
    POINT origin;
    POINT spot;
    HDC screen;
    HBRUSH ink;
    int kind;

    if (dc == NULL) {
        return;
    }
    SetRect(&mark, 4, whole ? 40 : 30, 20, whole ? 46 : 36);
    ink = CreateSolidBrush(Q113_INK);
    FillRect(dc, &mark, ink);
    DeleteObject(ink);
    GdiFlush();
    origin.x = 0;
    origin.y = 0;
    GetDCOrgEx(dc, &origin);
    kind = GetClipBox(dc, &clip);
    spot.x = origin.x + 6;
    spot.y = origin.y + mark.top + 2;
    screen = GetDC(NULL);
    probe_start("dc");
    probe_str("f", name);
    probe_u32("ink", GetPixel(screen, spot.x, spot.y) == Q113_INK);
    probe_point("org", origin.x, origin.y);
    probe_s32("clip", kind);
    probe_rect("box", &clip);
    probe_u32("win", WindowFromDC(dc) == window);
    probe_end();
    ReleaseDC(NULL, screen);
    InvalidateRect(window, NULL, TRUE);
    Sleep(100);
}

static void q113_dcs(const char *who, HWND window, HWND child)
{
    char name[24];
    HDC dc;
    PAINTSTRUCT paint;

    q113_arm();
    dc = GetDC(window);
    wsprintfA(name, "%s_client", who);
    q113_given("get", name, dc);
    q113_try_dc(name, window, dc, 0);
    q113_arm();
    q113_answer("rel", name, (DWORD) ReleaseDC(window, dc));

    q113_arm();
    dc = GetWindowDC(window);
    wsprintfA(name, "%s_whole", who);
    q113_given("get", name, dc);
    q113_try_dc(name, window, dc, 1);
    q113_arm();
    q113_answer("rel", name, (DWORD) ReleaseDC(window, dc));

    q113_arm();
    dc = GetDCEx(window, NULL, DCX_CACHE | DCX_CLIPSIBLINGS | DCX_CLIPCHILDREN);
    wsprintfA(name, "%s_ex", who);
    q113_given("get", name, dc);
    q113_try_dc(name, window, dc, 0);
    q113_arm();
    q113_answer("rel", name, (DWORD) ReleaseDC(window, dc));

    if (child != NULL) {
        q113_arm();
        dc = GetDC(child);
        wsprintfA(name, "%s_child", who);
        q113_given("get", name, dc);
        q113_arm();
        q113_answer("rel", name, (DWORD) ReleaseDC(child, dc));
    }
    probe_zero(&paint, sizeof(paint));
    InvalidateRect(window, NULL, FALSE);
    q113_arm();
    dc = BeginPaint(window, &paint);
    wsprintfA(name, "%s_paint", who);
    q113_given("get", name, dc);
    if (dc != NULL) {
        q113_arm();
        q113_answer("rel", name, (DWORD) EndPaint(window, &paint));
    }
}

/* The other process: one window, until its parent ends it. */
static void q113_kid_window(void)
{
    HANDLE mapping = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, "Q113WSHARE");
    HANDLE ready = OpenEventA(EVENT_ALL_ACCESS, FALSE, "Q113WREADY");
    void *view = mapping != NULL ? MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0) : NULL;

    if (view == NULL || ready == NULL) {
        ExitProcess(9);
    }
    q113_register(DefWindowProcA, Q113_CLASS, 0);
    q113_target_ready = ready;
    q113_target_thread(view);
    ExitProcess(0);
}

static void q113_odc_entry(void)
{
    PROCESS_INFORMATION child;
    HANDLE mapping;
    HANDLE thread;
    HANDLE ready;
    HWND *shared;
    DWORD tid;
    HDC dc;

    q113_register(DefWindowProcA, Q113_CLASS, 0);
    q113_target_ready = CreateEventA(NULL, FALSE, FALSE, NULL);
    q113_hand_out = CreateEventA(NULL, FALSE, FALSE, NULL);
    q113_hand_back = CreateEventA(NULL, FALSE, FALSE, NULL);
    thread = CreateThread(NULL, 0, q113_target_thread, NULL, 0, &tid);
    WaitForSingleObject(q113_target_ready, Q113_WAIT_MS);
    Sleep(200);
    probe_phase("thread");
    q113_dcs("thread", q113_target, q113_target_child);

    probe_phase("release");
    q113_handed = GetDC(q113_target);
    PostThreadMessageA(tid, WM_USER, 0, 0);
    WaitForSingleObject(q113_hand_back, Q113_WAIT_MS);
    probe_start("other");
    probe_u32("theirs", q113_handed_answer);
    q113_arm();
    probe_u32("mine", (DWORD) ReleaseDC(q113_target, q113_handed));
    probe_end();
    dc = GetDC(q113_target);
    q113_arm();
    q113_answer("rel", "wrong_window", (DWORD) ReleaseDC(NULL, dc));
    q113_arm();
    q113_answer("rel", "again", (DWORD) ReleaseDC(q113_target, dc));

    probe_phase("process");
    mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFFUL, NULL, PAGE_READWRITE, 0, 4096,
                                 "Q113WSHARE");
    ready = CreateEventA(NULL, FALSE, FALSE, "Q113WREADY");
    shared = (HWND *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    if (shared != NULL && probe_spawn_self("/kidwin", &child)) {
        WaitForSingleObject(ready, 5000);
        Sleep(300);
        q113_dcs("process", *shared, NULL);
        PostThreadMessageA(child.dwThreadId, WM_QUIT, 0, 0);
        WaitForSingleObject(child.hProcess, Q113_WAIT_MS);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
    }
    PostThreadMessageA(tid, WM_QUIT, 0, 0);
    WaitForSingleObject(thread, Q113_WAIT_MS);
}

/* ---- /act ------------------------------------------------------------- */

static int q113_keeping;

/* WM_ACTIVATE is answered here and never reaches DefWindowProc while q113_keeping. */
static LRESULT CALLBACK q113_act_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_ACTIVATE:
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ACTIVATEAPP:
        probe_trace('S', window, message, wparam, 0);
        if (message == WM_ACTIVATE && q113_keeping) {
            return 0;
        }
        break;
    case WM_MOUSEACTIVATE:
        return MA_ACTIVATE;
    default:
        break;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void q113_where(const char *name)
{
    probe_start("now");
    probe_str("f", name);
    probe_window("active", GetActiveWindow());
    probe_window("focus", GetFocus());
    probe_window("front", GetForegroundWindow());
    probe_end();
}

static HWND q113_top(const char *name, DWORD style, int left)
{
    HWND window = CreateWindowExA(0, Q113_CLASS "A", name, WS_OVERLAPPEDWINDOW | style, left, 80,
                                  180, 120, NULL, NULL, q113_instance, NULL);

    probe_name_window(window, name);

    return window;
}

static void q113_activations(const char *label, int keeping)
{
    HWND first;
    HWND second;
    HWND third;
    HWND child;
    HWND answer;

    q113_keeping = keeping;
    probe_phase(label);
    first = q113_top("one", 0, 40);
    child = CreateWindowExA(0, "BUTTON", "b", WS_CHILD | WS_VISIBLE, 10, 10, 40, 20, first, NULL,
                            q113_instance, NULL);
    probe_name_window(child, "child");
    ShowWindow(first, SW_SHOW);
    q113_where("shown");
    second = q113_top("two", WS_VISIBLE, 240);
    q113_where("made_visible");
    SetActiveWindow(first);
    q113_where("set_active");
    SetFocus(child);
    q113_where("child_focus");
    SetActiveWindow(second);
    q113_where("second");
    SetActiveWindow(first);
    q113_where("back");
    SetWindowPos(second, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    q113_where("placed");
    third = q113_top("three", 0, 440);
    SetWindowPos(third, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    q113_where("placed_shown");
    BringWindowToTop(first);
    q113_where("to_top");
    SetForegroundWindow(second);
    q113_where("foreground");
    DestroyWindow(second);
    q113_where("destroyed");
    SetActiveWindow(third);
    q113_arm();
    answer = SetActiveWindow(child);
    q113_line("set", "child", answer != NULL);
    probe_window("was", answer);
    probe_end();
    q113_where("given_child");
    q113_arm();
    answer = SetActiveWindow(NULL);
    q113_line("set", "null", answer != NULL);
    probe_window("was", answer);
    probe_end();
    q113_where("given_null");
    ShowWindow(first, SW_HIDE);
    q113_where("hidden");
    ShowWindow(third, SW_MINIMIZE);
    q113_where("minimized");
    ShowWindow(third, SW_RESTORE);
    q113_where("restored");
    DestroyWindow(third);
    DestroyWindow(first);
    q113_where("gone");
    q113_pump(100);
    probe_forget_windows(0);
}

static void q113_act_entry(void)
{
    q113_register(q113_act_proc, Q113_CLASS "A", 0);
    q113_activations("kept", 1);
    q113_activations("passed", 0);
}

/* ---- /end ------------------------------------------------------------- */

typedef struct Q113Box
{
    int modeless;
    volatile HWND window;
    volatile DWORD ended;
    volatile DWORD closed;
    volatile LRESULT answer;
} Q113Box;

static Q113Box q113_box;
static HANDLE q113_box_ready;

static BOOL CALLBACK q113_box_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) lparam;
    switch (message) {
    case WM_INITDIALOG:
        q113_box.window = window;
        SetEvent(q113_box_ready);
        return TRUE;
    case WM_USER:
        q113_box.ended = GetTickCount();
        EndDialog(window, (int) wparam);
        SetWindowLongA(window, DWL_MSGRESULT, 0x55);
        return TRUE;
    case WM_CLOSE:
        /* The watchdog's: nothing else sends it here. */
        q113_box.closed = 1;
        EndDialog(window, 99);
        return TRUE;
    default:
        return FALSE;
    }
}

static DWORD WINAPI q113_box_sender(LPVOID argument)
{
    WaitForSingleObject(q113_box_ready, Q113_WAIT_MS);
    Sleep(500);
    if (argument != NULL) {
        PostMessageA(q113_box.window, WM_USER, 7, 0);
    } else {
        q113_box.answer = SendMessageA(q113_box.window, WM_USER, 7, 0);
    }
    Sleep(4000);
    if (IsWindow(q113_box.window)) {
        PostMessageA(q113_box.window, WM_CLOSE, 0, 0);
    }

    return 0;
}

static void q113_box_run(const char *name, HWND owner, int post)
{
    static DWORD aligned[32];
    DLGTEMPLATE *box = (DLGTEMPLATE *) aligned;
    HANDLE thread;
    DWORD tid;
    DWORD done;
    int answer;

    probe_zero(aligned, sizeof(aligned));
    box->style = WS_POPUP | WS_VISIBLE | WS_CAPTION | WS_SYSMENU;
    box->x = 20;
    box->y = 20;
    box->cx = 100;
    box->cy = 50;
    probe_zero((void *) &q113_box, sizeof(q113_box));
    q113_box_ready = CreateEventA(NULL, FALSE, FALSE, NULL);
    thread = CreateThread(NULL, 0, q113_box_sender, (LPVOID) (DWORD) post, 0, &tid);
    q113_arm();
    answer = DialogBoxIndirectParamA(q113_instance, box, owner, (DLGPROC) q113_box_proc, 0);
    done = GetTickCount();
    q113_line("box", name, (DWORD) answer);
    probe_u32("late", q113_box.closed);
    probe_u32("tenths", (done - q113_box.ended + 50) / 100);
    probe_hex("sent", (DWORD) q113_box.answer);
    probe_u32("is", IsWindow(q113_box.window) != 0);
    probe_end();
    WaitForSingleObject(thread, 6000);
    CloseHandle(thread);
    CloseHandle(q113_box_ready);
}

static void q113_end_entry(void)
{
    HWND owner;

    q113_register(DefWindowProcA, Q113_CLASS, 0);
    probe_phase("bare");
    q113_box_run("posted", NULL, 1);
    q113_box_run("sent", NULL, 0);
    probe_phase("owned");
    owner = CreateWindowExA(0, Q113_CLASS, "owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 300,
                            200, NULL, NULL, q113_instance, NULL);
    q113_box_run("sent_owned", owner, 0);
    DestroyWindow(owner);
}

/* ---- /hook ------------------------------------------------------------ */

static HHOOK q113_hook;
static HHOOK q113_hook_two;
static DWORD q113_hook_calls;
static int q113_hook_quiet;

static void q113_hook_line(const char *who, int code, WPARAM wparam, LPARAM lparam)
{
    MSG *message = (MSG *) lparam;

    probe_start("hook");
    probe_str("f", who);
    probe_s32("c", code);
    probe_hex("w", wparam);
    probe_hex("m", message->message);
    probe_hex("mw", message->wParam);
    probe_window("h", message->hwnd);
    probe_end();
}

static LRESULT CALLBACK q113_hook_proc(int code, WPARAM wparam, LPARAM lparam)
{
    MSG *message = (MSG *) lparam;
    LRESULT answer;

    q113_hook_calls++;
    if (!q113_hook_quiet && message->message >= WM_USER) {
        q113_hook_line("first", code, wparam, lparam);
    }
    /* What the hook writes into the message is what the program gets. */
    if (message->message == WM_USER + 1) {
        message->message = WM_NULL;
        message->wParam = 0x33;
    }
    answer = CallNextHookEx(q113_hook, code, wparam, lparam);
    if (!q113_hook_quiet && message->message >= WM_USER) {
        probe_start("next");
        probe_hex("r", (DWORD) answer);
        probe_end();
    }

    return 0x77;
}

static LRESULT CALLBACK q113_hook_newer(int code, WPARAM wparam, LPARAM lparam)
{
    if (((MSG *) lparam)->message >= WM_USER) {
        q113_hook_line("newer", code, wparam, lparam);
    }

    return CallNextHookEx(q113_hook_two, code, wparam, lparam);
}

static void q113_taken(const char *name, BOOL answer, const MSG *message)
{
    probe_start("got");
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    probe_hex("m", message->message);
    probe_hex("mw", message->wParam);
    probe_u32("calls", q113_hook_calls);
    probe_end();
    q113_hook_calls = 0;
}

static DWORD WINAPI q113_hook_other(LPVOID argument)
{
    MSG message;

    (void) argument;
    PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE);
    SetEvent(q113_target_ready);
    while (GetMessageA(&message, NULL, 0, 0)) {
        SetEvent(q113_hand_back);
    }

    return 0;
}

static void q113_hook_entry(void)
{
    HANDLE thread;
    HWND window;
    MSG message;
    DWORD tid;
    HHOOK hook;

    q113_register(DefWindowProcA, Q113_CLASS, 0);
    window = CreateWindowExA(0, Q113_CLASS, "hook", WS_OVERLAPPEDWINDOW, 40, 40, 200, 100, NULL,
                             NULL, q113_instance, NULL);
    probe_name_window(window, "win");
    probe_phase("set");
    q113_arm();
    q113_hook = SetWindowsHookExA(WH_GETMESSAGE, (HOOKPROC) q113_hook_proc, NULL,
                                  GetCurrentThreadId());
    q113_given("set", "own", q113_hook);
    probe_phase("get");
    PostMessageA(window, WM_USER, 5, 6);
    q113_taken("get", GetMessageA(&message, NULL, 0, 0), &message);
    PostMessageA(window, WM_USER, 5, 6);
    q113_taken("peek_stay", PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE), &message);
    q113_taken("peek_stay2", PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE), &message);
    q113_taken("peek_take", PeekMessageA(&message, NULL, 0, 0, PM_REMOVE), &message);
    probe_zero(&message, sizeof(message));
    q113_taken("peek_none", PeekMessageA(&message, NULL, 0, 0, PM_REMOVE), &message);
    PostThreadMessageA(GetCurrentThreadId(), WM_USER + 2, 1, 2);
    q113_taken("thread", GetMessageA(&message, NULL, 0, 0), &message);
    PostMessageA(window, WM_USER, 5, 6);
    q113_taken("filtered", PeekMessageA(&message, window, WM_USER + 5, WM_USER + 6, PM_REMOVE),
               &message);
    q113_taken("filter_hit", PeekMessageA(&message, window, WM_USER, WM_USER, PM_REMOVE),
               &message);
    probe_phase("change");
    PostMessageA(window, WM_USER + 1, 5, 6);
    q113_taken("changed", GetMessageA(&message, NULL, 0, 0), &message);
    PostMessageA(window, WM_USER + 1, 5, 6);
    q113_taken("stay", PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE), &message);
    q113_taken("take", PeekMessageA(&message, NULL, 0, 0, PM_REMOVE), &message);
    probe_phase("other");
    q113_hook_quiet = 1;
    q113_hook_calls = 0;
    PostQuitMessage(3);
    q113_taken("quit", GetMessageA(&message, NULL, 0, 0), &message);
    SetTimer(window, 1, 20, NULL);
    q113_taken("timer", GetMessageA(&message, window, WM_TIMER, WM_TIMER), &message);
    KillTimer(window, 1);
    q113_pump(100);
    q113_hook_calls = 0;
    ShowWindow(window, SW_SHOWNOACTIVATE);
    InvalidateRect(window, NULL, FALSE);
    q113_hook_calls = 0;
    q113_taken("paint", GetMessageA(&message, window, WM_PAINT, WM_PAINT), &message);
    ValidateRect(window, NULL);
    q113_hook_calls = 0;
    SendMessageA(window, WM_USER, 0, 0);
    q113_taken("sent", 0, &message);
    q113_hook_quiet = 0;
    probe_phase("two");
    q113_hook_two = SetWindowsHookExA(WH_GETMESSAGE, (HOOKPROC) q113_hook_newer, NULL,
                                      GetCurrentThreadId());
    PostMessageA(window, WM_USER, 5, 6);
    q113_taken("both", GetMessageA(&message, NULL, 0, 0), &message);
    q113_arm();
    q113_answer("off", "newer", (DWORD) UnhookWindowsHookEx(q113_hook_two));
    PostMessageA(window, WM_USER, 5, 6);
    q113_taken("one", GetMessageA(&message, NULL, 0, 0), &message);
    q113_arm();
    q113_answer("off", "first", (DWORD) UnhookWindowsHookEx(q113_hook));
    PostMessageA(window, WM_USER, 5, 6);
    q113_taken("none", GetMessageA(&message, NULL, 0, 0), &message);
    probe_phase("thread");
    q113_target_ready = CreateEventA(NULL, FALSE, FALSE, NULL);
    q113_hand_back = CreateEventA(NULL, FALSE, FALSE, NULL);
    thread = CreateThread(NULL, 0, q113_hook_other, NULL, 0, &tid);
    WaitForSingleObject(q113_target_ready, Q113_WAIT_MS);
    q113_hook_quiet = 1;
    q113_hook_calls = 0;
    q113_arm();
    q113_hook = SetWindowsHookExA(WH_GETMESSAGE, (HOOKPROC) q113_hook_proc, NULL, tid);
    q113_given("set", "other_thread", q113_hook);
    PostThreadMessageA(tid, WM_USER, 0, 0);
    WaitForSingleObject(q113_hand_back, Q113_WAIT_MS);
    probe_start("other");
    probe_u32("calls", q113_hook_calls);
    probe_end();
    UnhookWindowsHookEx(q113_hook);
    PostThreadMessageA(tid, WM_QUIT, 0, 0);
    WaitForSingleObject(thread, Q113_WAIT_MS);
    probe_phase("refused");
    q113_arm();
    hook = SetWindowsHookExA(WH_GETMESSAGE, (HOOKPROC) q113_hook_proc, NULL, 0x1234);
    q113_given("set", "no_thread", hook);
    if (hook != NULL) {
        UnhookWindowsHookEx(hook);
    }
    DestroyWindow(window);
}

/* ---- /small ----------------------------------------------------------- */

typedef HICON(WINAPI *Q113CopyIcon)(HICON);
typedef BOOL(WINAPI *Q113SetHelp)(HWND, DWORD);
typedef DWORD(WINAPI *Q113GetHelp)(HWND);
typedef int(WINAPI *Q113TextW)(HDC, const WCHAR *, int, RECT *, UINT);

static void q113_icon(Q113CopyIcon copy, const char *name, HICON icon)
{
    HICON made;
    ICONINFO info;

    q113_arm();
    made = copy(icon);
    q113_line("icon", name, made != NULL);
    probe_u32("same", made == icon);
    if (made != NULL) {
        BITMAP colour;

        probe_zero(&info, sizeof(info));
        probe_u32("info", GetIconInfo(made, &info) != 0);
        probe_u32("icon", info.fIcon != 0);
        probe_point("hot", (long) info.xHotspot, (long) info.yHotspot);
        probe_zero(&colour, sizeof(colour));
        GetObjectA(info.hbmMask, sizeof(colour), &colour);
        probe_point("mask", colour.bmWidth, colour.bmHeight);
        probe_u32("free", DestroyIcon(made) != 0);
    }
    probe_end();
}

static void q113_small_entry(void)
{
    static const WCHAR wide[] = {'a', 'b', 0};
    HMODULE user = GetModuleHandleA("USER32");
    Q113CopyIcon copy = (Q113CopyIcon) GetProcAddress(user, "CopyIcon");
    Q113SetHelp set_help = (Q113SetHelp) GetProcAddress(user, "SetWindowContextHelpId");
    Q113GetHelp get_help = (Q113GetHelp) GetProcAddress(user, "GetWindowContextHelpId");
    Q113TextW text = (Q113TextW) GetProcAddress(user, "DrawTextW");
    HWND window;
    HWND child;
    RECT rect;
    HDC dc;

    probe_start("proc");
    probe_u32("icon", copy != NULL);
    probe_u32("set", set_help != NULL);
    probe_u32("get", get_help != NULL);
    probe_u32("text", text != NULL);
    probe_end();
    if (copy == NULL || set_help == NULL || get_help == NULL || text == NULL) {
        return;
    }
    q113_register(DefWindowProcA, Q113_CLASS, 0);
    window = CreateWindowExA(0, Q113_CLASS, "small", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 200,
                             100, NULL, NULL, q113_instance, NULL);
    child = CreateWindowExA(0, "BUTTON", "b", WS_CHILD | WS_VISIBLE, 0, 0, 40, 20, window, NULL,
                            q113_instance, NULL);
    probe_name_window(window, "win");
    probe_name_window(child, "child");

    probe_phase("icon");
    q113_icon(copy, "system", LoadIconA(NULL, IDI_EXCLAMATION));
    q113_icon(copy, "cursor", (HICON) LoadCursorA(NULL, IDC_IBEAM));
    q113_icon(copy, "null", NULL);
    q113_icon(copy, "bad", (HICON) 0x1234);

    probe_phase("help");
    q113_arm();
    q113_answer("help", "unset", get_help(window));
    q113_arm();
    q113_answer("help", "set", (DWORD) set_help(window, 0x12345));
    q113_arm();
    q113_answer("help", "get", get_help(window));
    q113_arm();
    q113_answer("help", "child", get_help(child));
    set_help(child, 7);
    q113_arm();
    q113_answer("help", "child_own", get_help(child));
    set_help(child, 0);
    q113_arm();
    q113_answer("help", "child_zero", get_help(child));
    q113_arm();
    q113_answer("help", "null", (DWORD) set_help(NULL, 1));
    q113_arm();
    q113_answer("help", "bad", (DWORD) set_help((HWND) 0x1234, 1));
    q113_arm();
    q113_answer("help", "get_bad", get_help((HWND) 0x1234));

    probe_phase("from");
    dc = GetDC(window);
    probe_start("from");
    probe_window("client", WindowFromDC(dc));
    ReleaseDC(window, dc);
    probe_window("released", WindowFromDC(dc));
    dc = GetWindowDC(child);
    probe_window("whole", WindowFromDC(dc));
    ReleaseDC(child, dc);
    dc = GetDC(NULL);
    probe_u32("screen", WindowFromDC(dc) == GetDesktopWindow());
    probe_set("screen_set", WindowFromDC(dc));
    ReleaseDC(NULL, dc);
    dc = CreateDCA("DISPLAY", NULL, NULL, NULL);
    probe_set("made", WindowFromDC(dc));
    DeleteDC(dc);
    dc = CreateCompatibleDC(NULL);
    probe_set("memory", WindowFromDC(dc));
    DeleteDC(dc);
    probe_set("null", WindowFromDC(NULL));
    probe_end();

    probe_phase("text");
    SetRect(&rect, 1, 2, 30, 40);
    dc = GetDC(window);
    q113_arm();
    q113_line("text", "wide", (DWORD) text(dc, wide, -1, &rect, DT_CALCRECT));
    probe_rect("rect", &rect);
    probe_end();
    ReleaseDC(window, dc);
    DestroyWindow(window);
}

typedef struct Q113Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q113Entry;

static const Q113Entry q113_entries[] = {
    {"/odc", "Q113ODC", q113_odc_entry},   {"/act", "Q113ACT", q113_act_entry},
    {"/end", "Q113END", q113_end_entry},   {"/hook", "Q113HOOK", q113_hook_entry},
    {"/small", "Q113SMAL", q113_small_entry},
};

void w95t_entry(void)
{
    DWORD index;

    q113_instance = GetModuleHandleA(NULL);
    if (probe_has_argument("/kidwin")) {
        q113_kid_window();
    }
    for (index = 0; index < Q113_COUNT_OF(q113_entries); index++) {
        if (probe_has_argument(q113_entries[index].argument)) {
            break;
        }
    }
    if (index == Q113_COUNT_OF(q113_entries)) {
        index = 0;
    }
    probe_begin(q113_entries[index].id);
    probe_no_fault_box();
    q113_entries[index].run();
    probe_finish();
}
