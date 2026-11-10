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
 * Message filters, menus and keys, beyond Q43USER:
 *
 *   - hooks: what SetWindowsHookExA answers for types out of range, a NULL
 *     procedure, a thread that does not exist and the system filter, and
 *     UnhookWindowsHookEx and CallNextHookEx on a handle already unhooked;
 *   - loops: which messages each modal loop hands a WH_MSGFILTER hook, under
 *     which code, and what the hook's TRUE does: a popup menu, a dialog box,
 *     IsDialogMessageA, a message box, moving and sizing by keys, moving by
 *     the mouse, a scroll bar's arrow held; and, where Windows 95 takes it
 *     for one thread, a WH_SYSMSGFILTER hook beside it, in which order;
 *   - track: where TrackPopupMenu puts its popup for each alignment and near
 *     each edge of the screen, read at WM_ENTERIDLE with nothing queued;
 *   - menuchar: WM_MENUCHAR from an open popup and from the system menu, and
 *     whether a 0 answer ends the menu;
 *   - async: GetAsyncKeyState's low bit for a key held and for a button;
 *   - numlock: MapVirtualKeyA on the keypad with Num Lock the other way;
 *   - thread2: keybd_event from a second thread while the first waits in
 *     GetMessage.
 * Keys and clicks go out only while window m is in front (PROBEIN's guards).
 * Each modal loop is driven from WM_ENTERIDLE or from a timer, never by keys
 * queued before it starts, so that it reaches its idle state as it would.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "W95X.H"

#define Q67_ID "Q67HOOK"
#define Q67_SENTINEL 0x6767
#define Q67_LOG 48
#define Q67_DRIVE 7
#define Q67_WOKEN (WM_USER + 9)

typedef struct Q67Call
{
    char who;
    int code;
    UINT message;
    WPARAM wparam;
} Q67Call;

static HINSTANCE q67_instance;
static HWND q67_m;
static HWND q67_s;
static HHOOK q67_hook;
static HHOOK q67_sys_hook;
static Q67Call q67_log[Q67_LOG];
static DWORD q67_log_count;
static DWORD q67_calls;
static UINT q67_swallow_message;
static WPARAM q67_swallow_wparam;
static DWORD q67_swallowed;
static DWORD q67_idle;
static DWORD q67_tick;
static const char *q67_driving = "";
static RECT q67_popup;
static int q67_popup_named;
static DWORD q67_menuchar_count;
static WPARAM q67_menuchar_wparam;
static int q67_menuchar_popup;
static DWORD q67_menuchar_idle;
static DWORD q67_exit_menu;
static long q67_selected;
static int q67_focus_before;
static int q67_focus_after;
static DWORD q67_keys_seen;
static DWORD q67_keys_before_woken;

/* ---- helpers --------------------------------------------------------------- */

static void q67_arm(void)
{
    SetLastError(Q67_SENTINEL);
}

static void q67_error(void)
{
    DWORD error = GetLastError();

    if (error == Q67_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void q67_settle(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    while (GetTickCount() - start < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(20);
    }
}

static int q67_front(const char *tag)
{
    SetForegroundWindow(q67_m);
    q67_settle(200);
    if (GetForegroundWindow() != q67_m) {
        probe_start("fgmiss");
        probe_str("at", tag);
        probe_end();
        return 0;
    }
    return 1;
}

static int q67_focus_id(void)
{
    HWND focus = GetFocus();

    return focus != NULL ? GetDlgCtrlID(focus) : -1;
}

/* ---- the filters ------------------------------------------------------------ */

static void q67_note(char who, int code, const MSG *message)
{
    DWORD index;

    q67_calls++;
    for (index = 0; index < q67_log_count; index++) {
        if (q67_log[index].who == who && q67_log[index].code == code &&
            q67_log[index].message == message->message) {
            return;
        }
    }
    if (q67_log_count < Q67_LOG) {
        q67_log[q67_log_count].who = who;
        q67_log[q67_log_count].code = code;
        q67_log[q67_log_count].message = message->message;
        q67_log[q67_log_count].wparam = message->wParam;
        q67_log_count++;
    }
}

static LRESULT CALLBACK q67_filter(int code, WPARAM wparam, LPARAM lparam)
{
    MSG *message = (MSG *) lparam;

    if (code >= 0 && message != NULL) {
        q67_note('m', code, message);
        if (q67_swallowed == 0 && message->message == q67_swallow_message &&
            message->wParam == q67_swallow_wparam) {
            q67_swallowed = 1;
            return 1;
        }
    }
    return CallNextHookEx(q67_hook, code, wparam, lparam);
}

static LRESULT CALLBACK q67_sys_filter(int code, WPARAM wparam, LPARAM lparam)
{
    MSG *message = (MSG *) lparam;

    if (code >= 0 && message != NULL) {
        q67_note('s', code, message);
    }
    return CallNextHookEx(q67_sys_hook, code, wparam, lparam);
}

/* A loop's filter calls: how many, then each distinct (hook, code, message)
 * in the order first seen. */
static void q67_log_lines(const char *loop)
{
    DWORD index;

    probe_start("filt");
    probe_str("loop", loop);
    probe_u32("calls", q67_calls);
    probe_u32("kinds", q67_log_count);
    probe_u32("swallowed", q67_swallowed);
    probe_end();
    for (index = 0; index < q67_log_count && index < 16; index++) {
        probe_start("filt_msg");
        probe_str("loop", loop);
        probe_u32("i", index);
        probe_str("hook", q67_log[index].who == 's' ? "sys" : "msg");
        probe_s32("code", q67_log[index].code);
        probe_hex("msg", q67_log[index].message);
        probe_hex("w", (DWORD) q67_log[index].wparam);
        probe_end();
    }
}

static void q67_log_start(const char *driving, UINT swallow, WPARAM swallow_wparam)
{
    q67_log_count = 0;
    q67_calls = 0;
    q67_swallowed = 0;
    q67_swallow_message = swallow;
    q67_swallow_wparam = swallow_wparam;
    q67_idle = 0;
    q67_tick = 0;
    q67_driving = driving;
}

/* ---- hooks without a loop ---------------------------------------------------- */

static void q67_set(const char *tag, int type, HOOKPROC procedure, HINSTANCE module,
                    DWORD thread)
{
    HHOOK hook;

    q67_arm();
    hook = SetWindowsHookExA(type, procedure, module, thread);
    probe_start("set");
    probe_str("case", tag);
    probe_set("h", hook);
    q67_error();
    if (hook != NULL) {
        probe_u32("unhook", (DWORD) UnhookWindowsHookEx(hook));
    }
    probe_end();
}

static void q67_hooks(void)
{
    MSG message;
    HHOOK hook;
    DWORD thread = GetCurrentThreadId();

    probe_phase("hooks");
    q67_set("type13", 13, (HOOKPROC) q67_filter, NULL, thread);
    q67_set("type14", 14, (HOOKPROC) q67_filter, NULL, thread);
    q67_set("type_m2", -2, (HOOKPROC) q67_filter, NULL, thread);
    q67_set("type_m1", WH_MSGFILTER, NULL, NULL, thread);
    q67_set("no_thread", WH_MSGFILTER, (HOOKPROC) q67_filter, NULL, 0x7FFF0);
    q67_set("sys_thread", WH_SYSMSGFILTER, (HOOKPROC) q67_sys_filter, q67_instance, thread);
    q67_set("sys_null_mod", WH_SYSMSGFILTER, (HOOKPROC) q67_sys_filter, NULL, 0);

    hook = SetWindowsHookExA(WH_MSGFILTER, (HOOKPROC) q67_filter, NULL, thread);
    probe_zero(&message, sizeof(message));
    message.hwnd = q67_m;
    message.message = WM_USER + 3;
    q67_arm();
    probe_start("unhook");
    probe_set("h", hook);
    probe_u32("next_live", (DWORD) CallNextHookEx(hook, 0, 0, (LPARAM) &message));
    probe_u32("first", (DWORD) UnhookWindowsHookEx(hook));
    q67_error();
    q67_arm();
    probe_u32("second", (DWORD) UnhookWindowsHookEx(hook));
    q67_error();
    probe_end();
    q67_arm();
    probe_start("stale");
    probe_u32("next", (DWORD) CallNextHookEx(hook, 0, 0, (LPARAM) &message));
    q67_error();
    probe_u32("callmsg", (DWORD) CallMsgFilterA(&message, 0x77));
    probe_end();
}

/* Installs the filters for one loop; the system one only where Windows 95
 * took it for this thread. */
static void q67_install(void)
{
    q67_hook = SetWindowsHookExA(WH_MSGFILTER, (HOOKPROC) q67_filter, NULL, GetCurrentThreadId());
    q67_sys_hook = SetWindowsHookExA(WH_SYSMSGFILTER, (HOOKPROC) q67_sys_filter, q67_instance,
                                     GetCurrentThreadId());
}

static void q67_uninstall(void)
{
    if (q67_hook != NULL) {
        UnhookWindowsHookEx(q67_hook);
    }
    if (q67_sys_hook != NULL) {
        UnhookWindowsHookEx(q67_sys_hook);
    }
    q67_hook = NULL;
    q67_sys_hook = NULL;
}

/* ---- the loops -------------------------------------------------------------- */

static HMENU q67_popup_menu(void)
{
    HMENU menu = CreatePopupMenu();

    AppendMenuA(menu, MF_STRING, 301, "&One");
    AppendMenuA(menu, MF_STRING, 302, "&Two");
    AppendMenuA(menu, MF_STRING, 303, "Th&ree");
    return menu;
}

static void q67_loop_menu(void)
{
    HMENU menu = q67_popup_menu();
    DWORD chosen;

    probe_phase("loop_menu");
    if (!q67_front("loop_menu")) {
        DestroyMenu(menu);
        return;
    }
    q67_install();
    /* The second Down is swallowed: the selection should stay where it is. */
    q67_log_start("menu", WM_KEYDOWN, VK_DOWN);
    q67_swallowed = 2;
    q67_selected = -1;
    probe_in_watch(5000);
    chosen = (DWORD) TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN, 100, 100, 0, q67_m,
                                    NULL);
    probe_in_watch_off();
    q67_uninstall();
    probe_start("menu");
    probe_s32("r", (long) chosen);
    probe_u32("idles", q67_idle);
    probe_s32("sel", q67_selected);
    probe_end();
    q67_log_lines("menu");
    DestroyMenu(menu);
}

static BOOL CALLBACK q67_dialog_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) lparam;
    if (message == WM_INITDIALOG) {
        SetTimer(dialog, Q67_DRIVE, 300, NULL);
        return TRUE;
    }
    if (message == WM_TIMER && wparam == Q67_DRIVE) {
        q67_tick++;
        if (q67_tick == 1) {
            q67_focus_before = q67_focus_id();
            probe_in_key(VK_TAB);
        } else if (q67_tick == 2) {
            q67_focus_after = q67_focus_id();
            probe_in_key(VK_TAB);
        } else if (q67_tick == 3) {
            probe_in_key(VK_ESCAPE);
        } else if (q67_tick >= 6) {
            KillTimer(dialog, Q67_DRIVE);
            EndDialog(dialog, 99);
        }
        return TRUE;
    }
    if (message == WM_COMMAND && (LOWORD(wparam) == IDOK || LOWORD(wparam) == IDCANCEL)) {
        KillTimer(dialog, Q67_DRIVE);
        EndDialog(dialog, LOWORD(wparam));
        return TRUE;
    }
    return FALSE;
}

static void q67_loop_dialog(void)
{
    int answer;

    probe_phase("loop_dialog");
    if (!q67_front("loop_dialog")) {
        return;
    }
    q67_install();
    /* The first Tab is swallowed: the focus should stay. */
    q67_log_start("dialog", WM_KEYDOWN, VK_TAB);
    q67_focus_before = q67_focus_after = -2;
    probe_in_watch(5000);
    answer = DialogBoxParamA(q67_instance, "Q67D", q67_m, (DLGPROC) q67_dialog_proc, 0);
    probe_in_watch_off();
    q67_uninstall();
    probe_start("dialog");
    probe_s32("r", (long) answer);
    probe_s32("focus0", (long) q67_focus_before);
    probe_s32("focus1", (long) q67_focus_after);
    probe_u32("ticks", q67_tick);
    probe_end();
    q67_log_lines("dialog");
}

static void q67_loop_isdialog(void)
{
    HWND dialog;
    MSG message;
    DWORD start;
    int focus0;
    int focus1;

    probe_phase("loop_isdialog");
    dialog = CreateDialogParamA(q67_instance, "Q67D", q67_m, (DLGPROC) q67_dialog_proc, 0);
    if (dialog == NULL) {
        return;
    }
    KillTimer(dialog, Q67_DRIVE);
    ShowWindow(dialog, SW_SHOW);
    SetForegroundWindow(dialog);
    q67_install();
    q67_log_start("isdialog", 0, 0);
    focus0 = q67_focus_id();
    if (GetForegroundWindow() == dialog) {
        keybd_event(VK_TAB, (BYTE) MapVirtualKeyA(VK_TAB, 0), 0, 0);
        keybd_event(VK_TAB, (BYTE) MapVirtualKeyA(VK_TAB, 0), KEYEVENTF_KEYUP, 0);
    }
    start = GetTickCount();
    while (GetTickCount() - start < 600) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (!IsDialogMessageA(dialog, &message)) {
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
        }
        Sleep(20);
    }
    focus1 = q67_focus_id();
    q67_uninstall();
    DestroyWindow(dialog);
    probe_start("isdialog");
    probe_s32("focus0", (long) focus0);
    probe_s32("focus1", (long) focus1);
    probe_end();
    q67_log_lines("isdialog");
    SetForegroundWindow(q67_m);
}

static void q67_loop_box(void)
{
    int answer;

    probe_phase("loop_box");
    if (!q67_front("loop_box")) {
        return;
    }
    q67_install();
    /* The first Right is swallowed. */
    q67_log_start("box", WM_KEYDOWN, VK_RIGHT);
    SetTimer(q67_m, Q67_DRIVE, 300, NULL);
    probe_in_watch(5000);
    answer = MessageBoxA(q67_m, "Q67 box", "Q67", MB_OKCANCEL);
    probe_in_watch_off();
    KillTimer(q67_m, Q67_DRIVE);
    q67_uninstall();
    probe_start("box");
    probe_s32("r", (long) answer);
    probe_u32("ticks", q67_tick);
    probe_end();
    q67_log_lines("box");
}

static void q67_restore(const RECT *rect)
{
    SetWindowPos(q67_m, NULL, rect->left, rect->top, rect->right - rect->left,
                 rect->bottom - rect->top, SWP_NOZORDER | SWP_NOACTIVATE);
}

static BYTE q67_script[8];
static DWORD q67_script_length;

/* Types q67_script, a key every 300 ms, from a thread of its own: a loop that
 * dispatches no timer still takes keys. */
static DWORD WINAPI q67_script_typist(LPVOID unused)
{
    DWORD index;

    (void) unused;
    for (index = 0; index < q67_script_length; index++) {
        Sleep(300);
        keybd_event(q67_script[index], (BYTE) MapVirtualKeyA(q67_script[index], 0), 0, 0);
        keybd_event(q67_script[index], (BYTE) MapVirtualKeyA(q67_script[index], 0),
                    KEYEVENTF_KEYUP, 0);
        q67_tick++;
    }
    return 0;
}

/* Moving and sizing by keys: the loop starts from WM_SYSCOMMAND, and a second
 * thread types into it. */
static void q67_loop_keys(const char *tag, WPARAM command)
{
    RECT before;
    RECT after;
    HANDLE typist;
    DWORD id;

    probe_phase(tag);
    if (!q67_front(tag)) {
        return;
    }
    GetWindowRect(q67_m, &before);
    q67_install();
    q67_log_start("", 0, 0);
    if (command == SC_MOVE) {
        q67_script[0] = VK_LEFT;
        q67_script[1] = VK_LEFT;
        q67_script[2] = VK_RETURN;
        q67_script_length = 3;
    } else {
        q67_script[0] = VK_RIGHT;
        q67_script[1] = VK_RIGHT;
        q67_script[2] = VK_RIGHT;
        q67_script[3] = VK_RETURN;
        q67_script_length = 4;
    }
    typist = CreateThread(NULL, 0, q67_script_typist, NULL, 0, &id);
    probe_in_watch(5000);
    SendMessageA(q67_m, WM_SYSCOMMAND, command, 0);
    probe_in_watch_off();
    if (typist != NULL) {
        WaitForSingleObject(typist, 3000);
        CloseHandle(typist);
    }
    q67_uninstall();
    GetWindowRect(q67_m, &after);
    probe_start(tag);
    probe_rect("before", &before);
    probe_rect("after", &after);
    probe_u32("ticks", q67_tick);
    probe_end();
    q67_log_lines(tag);
    q67_restore(&before);
    probe_in_park();
}

/* Moving by the mouse: a press on the caption, a move, a release, all queued
 * at once; the loop takes them in order. */
static void q67_loop_mouse(void)
{
    RECT before;
    RECT after;
    long x;
    long y;

    probe_phase("loop_drag");
    if (!q67_front("loop_drag")) {
        return;
    }
    GetWindowRect(q67_m, &before);
    x = before.left + 60;
    y = before.top + 10;
    q67_install();
    q67_log_start("drag", 0, 0);
    probe_in_watch(5000);
    probe_in_press(x, y, 3000);
    probe_in_move(x + 16, y + 8);
    probe_in_release();
    q67_settle(800);
    probe_in_watch_off();
    q67_uninstall();
    GetWindowRect(q67_m, &after);
    probe_start("drag");
    probe_rect("before", &before);
    probe_rect("after", &after);
    probe_end();
    q67_log_lines("drag");
    q67_restore(&before);
    probe_in_park();
}

static void q67_loop_scroll(void)
{
    RECT rect;
    long x;
    long y;

    probe_phase("loop_scroll");
    if (!q67_front("loop_scroll")) {
        return;
    }
    GetWindowRect(q67_s, &rect);
    /* The down arrow: the bottom cell of the vertical bar. */
    x = rect.right - 3 - GetSystemMetrics(SM_CXVSCROLL) / 2;
    y = rect.bottom - 3 - GetSystemMetrics(SM_CYHSCROLL) / 2;
    q67_install();
    q67_log_start("scroll", 0, 0);
    probe_in_watch(5000);
    probe_in_press(x, y, 3000);
    probe_in_release();
    q67_settle(800);
    probe_in_watch_off();
    q67_uninstall();
    probe_start("scroll");
    probe_s32("pos", (long) GetScrollPos(q67_s, SB_VERT));
    probe_end();
    q67_log_lines("scroll");
    probe_in_park();
}

/* ---- popups and WM_MENUCHAR ------------------------------------------------- */

typedef struct Q67Track
{
    const char *tag;
    UINT flags;
    int x;
    int y;
} Q67Track;

static void q67_track(void)
{
    static const Q67Track cases[8] = {
        {"left", TPM_LEFTALIGN, 300, 200},     {"center", TPM_CENTERALIGN, 300, 200},
        {"right", TPM_RIGHTALIGN, 300, 200},   {"edge_r", TPM_LEFTALIGN, 630, 200},
        {"edge_b", TPM_LEFTALIGN, 300, 470},   {"corner", TPM_LEFTALIGN, 635, 475},
        {"edge_l", TPM_RIGHTALIGN, 5, 200},    {"bottom", TPM_BOTTOMALIGN, 300, 10}};
    HMENU menu = q67_popup_menu();
    DWORD index;
    DWORD chosen;

    probe_phase("track");
    for (index = 0; index < 8; index++) {
        if (!q67_front(cases[index].tag)) {
            break;
        }
        q67_log_start("track", 0, 0);
        q67_popup.left = q67_popup.top = q67_popup.right = q67_popup.bottom = 0;
        probe_in_watch(4000);
        chosen = (DWORD) TrackPopupMenu(menu, TPM_RETURNCMD | cases[index].flags, cases[index].x,
                                        cases[index].y, 0, q67_m, NULL);
        probe_in_watch_off();
        probe_start("track");
        probe_str("case", cases[index].tag);
        probe_s32("r", (long) chosen);
        probe_u32("named", (DWORD) q67_popup_named);
        probe_rect("popup", &q67_popup);
        probe_end();
    }
    DestroyMenu(menu);
}

static void q67_menuchar(void)
{
    DWORD round;

    probe_phase("menuchar");
    for (round = 0; round < 2; round++) {
        if (!q67_front(round == 0 ? "mc_popup" : "mc_system")) {
            return;
        }
        q67_log_start(round == 0 ? "mc_popup" : "mc_system", 0, 0);
        q67_menuchar_count = 0;
        q67_menuchar_wparam = 0;
        q67_menuchar_popup = -1;
        q67_menuchar_idle = 0;
        q67_exit_menu = 0;
        probe_in_watch(5000);
        if (round == 0) {
            /* Alt, F: the File menu dropped down. */
            probe_in_chord(VK_MENU, 'F');
        } else {
            probe_in_chord(VK_MENU, VK_SPACE);
        }
        q67_settle(1500);
        probe_in_watch_off();
        probe_start("menuchar");
        probe_str("menu", round == 0 ? "popup" : "system");
        probe_u32("n", q67_menuchar_count);
        probe_hex("w", (DWORD) q67_menuchar_wparam);
        probe_s32("is_popup", (long) q67_menuchar_popup);
        probe_u32("idle_after", q67_menuchar_idle);
        probe_u32("exited", q67_exit_menu);
        probe_end();
        /* Whatever is still open goes. */
        if (q67_exit_menu == 0 && GetForegroundWindow() == q67_m) {
            probe_in_key(VK_ESCAPE);
            probe_in_key(VK_ESCAPE);
            q67_settle(300);
        }
    }
}

/* ---- keys -------------------------------------------------------------------- */

static void q67_async(void)
{
    RECT rect;
    WORD k1;
    WORD k2;
    WORD k3;
    WORD k4;
    WORD b1;
    WORD b2;
    WORD b3;

    probe_phase("async");
    if (!q67_front("async")) {
        return;
    }
    GetAsyncKeyState('K');
    probe_in_key_down('K');
    q67_settle(100);
    k1 = (WORD) GetAsyncKeyState('K');
    k2 = (WORD) GetAsyncKeyState('K');
    probe_in_key_down('K');
    q67_settle(100);
    k3 = (WORD) GetAsyncKeyState('K');
    probe_in_key_up('K');
    q67_settle(100);
    k4 = (WORD) GetAsyncKeyState('K');
    probe_start("async_key");
    probe_hex("down", k1);
    probe_hex("again", k2);
    probe_hex("repeat", k3);
    probe_hex("up", k4);
    probe_end();
    GetWindowRect(q67_m, &rect);
    GetAsyncKeyState(VK_LBUTTON);
    probe_in_press(rect.left + 200, rect.top + 150, 3000);
    q67_settle(100);
    b1 = (WORD) GetAsyncKeyState(VK_LBUTTON);
    b2 = (WORD) GetAsyncKeyState(VK_LBUTTON);
    probe_in_release();
    q67_settle(100);
    b3 = (WORD) GetAsyncKeyState(VK_LBUTTON);
    probe_start("async_btn");
    probe_hex("down", b1);
    probe_hex("again", b2);
    probe_hex("up", b3);
    probe_end();
    probe_in_park();
}

static void q67_numlock_line(const char *tag)
{
    probe_start("numlock");
    probe_str("case", tag);
    probe_hex("state", (WORD) GetKeyState(VK_NUMLOCK));
    probe_hex("sc47", MapVirtualKeyA(0x47, 1));
    probe_hex("sc53", MapVirtualKeyA(0x53, 1));
    probe_end();
    probe_start("numlock_vk");
    probe_str("case", tag);
    probe_hex("vk7", MapVirtualKeyA(VK_NUMPAD7, 0));
    probe_hex("home", MapVirtualKeyA(VK_HOME, 0));
    probe_hex("dec", MapVirtualKeyA(VK_DECIMAL, 0));
    probe_end();
}

static void q67_numlock(void)
{
    probe_phase("numlock");
    q67_numlock_line("as_found");
    if (!q67_front("numlock")) {
        return;
    }
    probe_in_key(VK_NUMLOCK);
    q67_settle(200);
    q67_numlock_line("toggled");
    probe_in_key(VK_NUMLOCK);
    q67_settle(200);
    q67_numlock_line("back");
}

static DWORD WINAPI q67_typist(LPVOID unused)
{
    (void) unused;
    Sleep(300);
    keybd_event('J', (BYTE) MapVirtualKeyA('J', 0), 0, 0);
    keybd_event('J', (BYTE) MapVirtualKeyA('J', 0), KEYEVENTF_KEYUP, 0);
    Sleep(500);
    PostMessageA(q67_m, Q67_WOKEN, 0, 0);
    return 0;
}

static void q67_thread2(void)
{
    MSG message;
    HANDLE thread;
    DWORD id;
    DWORD got = 0;

    probe_phase("thread2");
    if (!q67_front("thread2")) {
        return;
    }
    q67_keys_seen = 0;
    q67_keys_before_woken = 0;
    thread = CreateThread(NULL, 0, q67_typist, NULL, 0, &id);
    if (thread == NULL) {
        return;
    }
    while (got < 64 && GetMessageA(&message, NULL, 0, 0) > 0) {
        got++;
        if (message.message == WM_KEYDOWN || message.message == WM_KEYUP) {
            q67_keys_seen++;
        }
        if (message.message == Q67_WOKEN) {
            q67_keys_before_woken = q67_keys_seen;
            break;
        }
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    WaitForSingleObject(thread, 2000);
    CloseHandle(thread);
    probe_start("thread2");
    probe_u32("keys", q67_keys_before_woken);
    probe_u32("gets", got);
    probe_end();
}

/* ---- the windows ------------------------------------------------------------ */

static void q67_drive_loop(void)
{
    q67_tick++;
    if (lstrcmpA(q67_driving, "box") == 0) {
        if (q67_tick == 1) {
            probe_in_key(VK_RIGHT);
        } else if (q67_tick == 2) {
            probe_in_key(VK_RIGHT);
        } else if (q67_tick == 3) {
            probe_in_key(VK_ESCAPE);
        }
    } else if (q67_tick >= 8) {
        probe_in_key(VK_ESCAPE);
    }
}

static LRESULT CALLBACK q67_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_TIMER && wparam == Q67_DRIVE) {
        q67_drive_loop();
        return 0;
    }
    if (message == WM_ENTERIDLE) {
        q67_idle++;
        if (lstrcmpA(q67_driving, "menu") == 0) {
            /* Down, a swallowed Down, Escape: one an idle. */
            if (q67_idle == 1) {
                probe_in_key(VK_DOWN);
            } else if (q67_idle == 2) {
                q67_swallowed = 0;
                probe_in_key(VK_DOWN);
            } else if (q67_idle == 3) {
                probe_in_key(VK_ESCAPE);
            } else if (q67_idle >= 6) {
                probe_in_key(VK_ESCAPE);
            }
        } else if (lstrcmpA(q67_driving, "track") == 0) {
            HWND popup = lparam != 0 ? (HWND) lparam : FindWindowA("#32768", NULL);

            if (q67_popup.right == 0) {
                q67_popup_named = lparam != 0;
                if (popup != NULL) {
                    GetWindowRect(popup, &q67_popup);
                }
            }
            probe_in_key(VK_ESCAPE);
        } else if (lstrcmpA(q67_driving, "mc_popup") == 0 ||
                   lstrcmpA(q67_driving, "mc_system") == 0) {
            if (q67_menuchar_count == 0 && q67_idle == 1) {
                probe_in_key('Z');
            } else if (q67_menuchar_count != 0) {
                q67_menuchar_idle++;
                if (q67_menuchar_idle == 2) {
                    probe_in_key(VK_ESCAPE);
                    probe_in_key(VK_ESCAPE);
                }
            }
        }
        return 0;
    }
    if (message == WM_MENUCHAR) {
        q67_menuchar_count++;
        q67_menuchar_wparam = wparam;
        q67_menuchar_popup = IsMenu((HMENU) lparam) ? 1 : 0;
        return 0;
    }
    if (message == WM_EXITMENULOOP) {
        q67_exit_menu++;
    }
    if (message == WM_MENUSELECT && HIWORD(wparam) != 0xFFFF) {
        q67_selected = (long) LOWORD(wparam);
    }
    if (message == WM_COMMAND && LOWORD(wparam) == 201) {
        return 0;
    }
    if (message == WM_DESTROY && window == q67_m) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q67_register(const char *name, WNDPROC procedure)
{
    WNDCLASSA kind;

    probe_zero(&kind, sizeof(kind));
    kind.lpfnWndProc = procedure;
    kind.hInstance = q67_instance;
    kind.hCursor = LoadCursorA(NULL, IDC_ARROW);
    kind.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    kind.lpszClassName = name;
    RegisterClassA(&kind);
}

void w95t_entry(void)
{
    HMENU bar;
    HMENU file;
    MSG message;

    probe_no_fault_box();
    probe_begin(Q67_ID);
    probe_in_init(Q67_ID);
    q67_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_in_park();
    q67_register("W95T_Q67", q67_proc);
    bar = CreateMenu();
    file = CreatePopupMenu();
    AppendMenuA(file, MF_STRING, 201, "&Open");
    AppendMenuA(file, MF_STRING, 202, "&Save");
    AppendMenuA(bar, MF_POPUP, (UINT) file, "&File");
    q67_m = CreateWindowExA(0, "W95T_Q67", "Q67", WS_OVERLAPPEDWINDOW, 40, 40, 400, 300, NULL,
                            bar, q67_instance, NULL);
    q67_s = CreateWindowExA(0, "W95T_Q67", "s", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_BORDER,
                            220, 20, 120, 160, q67_m, NULL, q67_instance, NULL);
    SetScrollRange(q67_s, SB_VERT, 0, 50, FALSE);
    ShowWindow(q67_m, SW_SHOW);
    UpdateWindow(q67_m);
    SetForegroundWindow(q67_m);
    q67_settle(500);

    q67_hooks();
    q67_loop_menu();
    q67_loop_dialog();
    q67_loop_isdialog();
    q67_loop_box();
    q67_loop_keys("move_keys", SC_MOVE);
    q67_loop_keys("size_keys", SC_SIZE);
    q67_loop_mouse();
    q67_loop_scroll();
    q67_track();
    q67_menuchar();
    q67_async();
    q67_numlock();
    q67_thread2();

    probe_env("end");
    DestroyWindow(q67_m);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    probe_check(!IsWindow(q67_m), "closed");
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
