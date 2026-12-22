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
 * Hot keys and shared input:
 *
 *   - Q113HOT (/hot): RegisterHotKey's answers: the same key or the same
 *     number twice, a window that is not there or is another thread's, no
 *     window, ids and modifiers out of range, and what UnregisterHotKey says.
 *   - Q113HOTM (/hotm): the keys pressed: which messages come and what they
 *     carry, what the focus still gets, which modifiers must be exact, what a
 *     held key does, and what happens to the key of a window or a thread that
 *     has gone.
 *   - Q113ATT (/att): AttachThreadInput: its answers, and whose focus, active
 *     window, key state and cursor a thread sees before, during and after.
 */

#include "PROBEIN.H"

#define Q113_MARK 0x5A5A5A5AUL
#define Q113_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q113_CLASS "W95T_Q113K"
#define Q113_WAIT_MS 3000UL
#ifndef MOD_WIN
#define MOD_WIN 8
#endif
#ifndef MOD_SHIFT
#define MOD_ALT 1
#define MOD_CONTROL 2
#define MOD_SHIFT 4
#endif
#ifndef WM_HOTKEY
#define WM_HOTKEY 0x0312
#endif

typedef BOOL(WINAPI *Q113Register)(HWND, int, UINT, UINT);
typedef BOOL(WINAPI *Q113Unregister)(HWND, int);
typedef BOOL(WINAPI *Q113Attach)(DWORD, DWORD, BOOL);

static HINSTANCE q113_instance;
static Q113Register q113_register_key;
static Q113Unregister q113_unregister_key;
static Q113Attach q113_attach;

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

static int q113_get(void)
{
    HMODULE user = GetModuleHandleA("USER32");

    q113_register_key = (Q113Register) GetProcAddress(user, "RegisterHotKey");
    q113_unregister_key = (Q113Unregister) GetProcAddress(user, "UnregisterHotKey");
    q113_attach = (Q113Attach) GetProcAddress(user, "AttachThreadInput");
    probe_start("proc");
    probe_u32("reg", q113_register_key != NULL);
    probe_u32("unreg", q113_unregister_key != NULL);
    probe_u32("attach", q113_attach != NULL);
    probe_end();

    return q113_register_key != NULL && q113_unregister_key != NULL && q113_attach != NULL;
}

static void q113_reg(const char *name, HWND window, int id, UINT modifiers, UINT key)
{
    q113_arm();
    q113_answer("reg", name, (DWORD) q113_register_key(window, id, modifiers, key));
}

static void q113_unreg(const char *name, HWND window, int id)
{
    q113_arm();
    q113_answer("unreg", name, (DWORD) q113_unregister_key(window, id));
}

static LRESULT CALLBACK q113_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_HOTKEY || (message >= WM_KEYFIRST && message <= WM_KEYLAST)) {
        probe_start("msg");
        probe_window("h", window);
        probe_hex("m", message);
        probe_hex("w", wparam);
        probe_hex("l", (DWORD) lparam);
        probe_u32("ctrl", GetKeyState(VK_CONTROL) < 0);
        probe_u32("key", (GetKeyState(VK_F11) & 0x8000) != 0);
        probe_end();
        if (message != WM_HOTKEY) {
            return 0;
        }
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static HWND q113_window(const char *name, int left)
{
    HWND window = CreateWindowExA(0, Q113_CLASS, name, WS_OVERLAPPEDWINDOW | WS_VISIBLE, left, 60,
                                  200, 120, NULL, NULL, q113_instance, NULL);

    probe_name_window(window, name);

    return window;
}

/* The messages of 400 ms: those of the thread alone are written here. */
static void q113_pump(void)
{
    DWORD start = GetTickCount();
    MSG message;

    do {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.hwnd == NULL) {
                probe_start("thr");
                probe_hex("m", message.message);
                probe_hex("w", message.wParam);
                probe_hex("l", (DWORD) message.lParam);
                probe_end();
            }
            DispatchMessageA(&message);
        }
        Sleep(10);
    } while (GetTickCount() - start < 400);
}

/* ---- threads that own a window or a queue ----------------------------- */

typedef struct Q113Peer
{
    volatile DWORD tid;
    volatile HWND window;
    volatile HWND child;
    HANDLE ready;
    HANDLE ask;
    HANDLE told;
    HWND focus;
    HWND active;
    short control;
    HWND set_to;
    BOOL set;
    int with_window;
} Q113Peer;

static Q113Peer q113_peer;

static DWORD WINAPI q113_peer_thread(LPVOID argument)
{
    Q113Peer *peer = (Q113Peer *) argument;
    HANDLE waits[1];
    MSG message;

    peer->tid = GetCurrentThreadId();
    if (peer->with_window) {
        peer->window = CreateWindowExA(0, Q113_CLASS, "peer", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 260,
                                       60, 200, 120, NULL, NULL, q113_instance, NULL);
        peer->child = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE, 10, 10, 80, 20,
                                      peer->window, NULL, q113_instance, NULL);
        SetFocus(peer->child);
    }
    PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE);
    SetEvent(peer->ready);
    waits[0] = peer->ask;
    for (;;) {
        DWORD which = MsgWaitForMultipleObjects(1, waits, FALSE, INFINITE, QS_ALLINPUT);

        if (which == WAIT_OBJECT_0) {
            if (peer->set) {
                SetFocus(peer->set_to);
                peer->set = FALSE;
            }
            peer->focus = GetFocus();
            peer->active = GetActiveWindow();
            peer->control = GetKeyState(VK_CONTROL);
            SetEvent(peer->told);
            continue;
        }
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                return 0;
            }
            DispatchMessageA(&message);
        }
    }
}

static HANDLE q113_start_peer(int with_window)
{
    HANDLE thread;
    DWORD tid;

    probe_zero(&q113_peer, sizeof(q113_peer));
    q113_peer.with_window = with_window;
    q113_peer.ready = CreateEventA(NULL, FALSE, FALSE, NULL);
    q113_peer.ask = CreateEventA(NULL, FALSE, FALSE, NULL);
    q113_peer.told = CreateEventA(NULL, FALSE, FALSE, NULL);
    thread = CreateThread(NULL, 0, q113_peer_thread, &q113_peer, 0, &tid);
    WaitForSingleObject(q113_peer.ready, Q113_WAIT_MS);

    return thread;
}

static void q113_end_peer(HANDLE thread)
{
    PostThreadMessageA(q113_peer.tid, WM_QUIT, 0, 0);
    WaitForSingleObject(thread, Q113_WAIT_MS);
    CloseHandle(thread);
}

/* ---- /hot ------------------------------------------------------------- */

static void q113_hot_entry(void)
{
    HWND one;
    HWND two;
    HANDLE thread;

    if (!q113_get()) {
        return;
    }
    one = q113_window("one", 40);
    two = q113_window("two", 240);
    q113_pump();
    probe_phase("twice");
    q113_reg("ctrl_f11", one, 0x7CB, MOD_CONTROL, VK_F11);
    q113_reg("same_again", one, 0x7CB, MOD_CONTROL, VK_F11);
    q113_reg("same_key", one, 0x7CC, MOD_CONTROL, VK_F11);
    q113_reg("same_key_two", two, 1, MOD_CONTROL, VK_F11);
    q113_reg("same_id", one, 0x7CB, MOD_CONTROL, VK_F12);
    q113_reg("same_id_two", two, 0x7CB, MOD_ALT, VK_F12);
    q113_reg("more_modifiers", one, 0x7CD, MOD_CONTROL | MOD_SHIFT, VK_F11);
    q113_unreg("other_window", two, 0x7CC);
    q113_unreg("two", two, 0x7CB);
    q113_unreg("once", one, 0x7CB);
    q113_unreg("again", one, 0x7CB);
    q113_unreg("again2", one, 0x7CB);
    q113_unreg("more", one, 0x7CD);
    q113_unreg("cc", one, 0x7CC);
    probe_phase("window");
    q113_reg("null", NULL, 5, MOD_CONTROL, VK_F9);
    q113_reg("null_same_id", NULL, 5, MOD_CONTROL, VK_F8);
    q113_unreg("null_by_window", one, 5);
    q113_unreg("null", NULL, 5);
    q113_unreg("null_again", NULL, 5);
    q113_reg("bad", (HWND) 0x1234, 5, MOD_CONTROL, VK_F9);
    q113_unreg("bad", (HWND) 0x1234, 5);
    q113_reg("desktop", GetDesktopWindow(), 5, MOD_CONTROL, VK_F9);
    q113_unreg("desktop", GetDesktopWindow(), 5);
    thread = q113_start_peer(1);
    q113_reg("thread", q113_peer.window, 5, MOD_CONTROL, VK_F9);
    q113_unreg("thread", q113_peer.window, 5);
    q113_end_peer(thread);
    probe_phase("range");
    q113_reg("id_0", one, 0, MOD_CONTROL, VK_F9);
    q113_unreg("id_0", one, 0);
    q113_reg("id_BFFF", one, 0xBFFF, MOD_CONTROL, VK_F9);
    q113_unreg("id_BFFF", one, 0xBFFF);
    q113_reg("id_C000", one, 0xC000, MOD_CONTROL, VK_F9);
    q113_unreg("id_C000", one, 0xC000);
    q113_reg("id_minus", one, -1, MOD_CONTROL, VK_F9);
    q113_unreg("id_minus", one, -1);
    q113_reg("id_big", one, 0x10005, MOD_CONTROL, VK_F9);
    q113_unreg("id_low", one, 5);
    q113_unreg("id_big", one, 0x10005);
    q113_reg("mod_0", one, 1, 0, VK_F9);
    q113_unreg("mod_0", one, 1);
    q113_reg("mod_win", one, 1, MOD_WIN, 'Q');
    q113_unreg("mod_win", one, 1);
    q113_reg("mod_10", one, 1, 0x10, VK_F9);
    q113_unreg("mod_10", one, 1);
    q113_reg("mod_F0", one, 1, 0xF0 | MOD_CONTROL, VK_F9);
    q113_unreg("mod_F0", one, 1);
    q113_reg("key_0", one, 1, MOD_CONTROL, 0);
    q113_unreg("key_0", one, 1);
    q113_reg("key_FF", one, 1, MOD_CONTROL, 0xFF);
    q113_unreg("key_FF", one, 1);
    q113_reg("key_100", one, 1, MOD_CONTROL, 0x100 | VK_F9);
    q113_unreg("key_100", one, 1);
    q113_reg("snapshot", one, 1, 0, VK_SNAPSHOT);
    q113_unreg("snapshot", one, 1);
    q113_reg("alt_tab", one, 1, MOD_ALT, VK_TAB);
    q113_unreg("alt_tab", one, 1);
    q113_reg("f12", one, 1, 0, VK_F12);
    q113_unreg("f12", one, 1);
    probe_phase("owner");
    q113_reg("before", two, 9, MOD_CONTROL, VK_F9);
    DestroyWindow(two);
    q113_reg("after", one, 9, MOD_CONTROL, VK_F9);
    q113_unreg("after", one, 9);
    DestroyWindow(one);
}

/* ---- /hotm ------------------------------------------------------------ */

static void q113_hotm_entry(void)
{
    HWND one;
    HWND two;

    if (!q113_get()) {
        return;
    }
    probe_in_init("Q113HOTM");
    one = q113_window("one", 40);
    two = q113_window("two", 240);
    SetForegroundWindow(one);
    q113_pump();
    probe_phase("plain");
    probe_in_chord(VK_CONTROL, VK_F11);
    q113_pump();
    probe_phase("hot");
    q113_reg("ctrl_f11", one, 0x7CB, MOD_CONTROL, VK_F11);
    probe_in_chord(VK_CONTROL, VK_F11);
    q113_pump();
    probe_phase("modifiers");
    probe_in_key(VK_F11);
    q113_pump();
    probe_in_key_down(VK_SHIFT);
    probe_in_chord(VK_CONTROL, VK_F11);
    probe_in_key_up(VK_SHIFT);
    q113_pump();
    probe_phase("held");
    probe_in_key_down(VK_CONTROL);
    probe_in_key_down(VK_F11);
    probe_in_key_down(VK_F11);
    probe_in_key_down(VK_F11);
    q113_pump();
    probe_in_key_up(VK_CONTROL);
    probe_in_key_up(VK_F11);
    q113_pump();
    probe_phase("elsewhere");
    SetForegroundWindow(two);
    q113_pump();
    probe_in_chord(VK_CONTROL, VK_F11);
    q113_pump();
    probe_phase("thread");
    q113_reg("null", NULL, 5, MOD_CONTROL, VK_F9);
    probe_in_chord(VK_CONTROL, VK_F9);
    q113_pump();
    probe_phase("alt");
    q113_reg("alt_q", one, 6, MOD_ALT, 'Q');
    probe_in_chord(VK_MENU, 'Q');
    q113_pump();
    probe_phase("bare");
    q113_reg("f6", one, 7, 0, VK_F6);
    probe_in_key(VK_F6);
    q113_pump();
    probe_in_chord(VK_SHIFT, VK_F6);
    q113_pump();
    probe_phase("replaced");
    q113_reg("same_id", one, 7, 0, VK_F7);
    probe_in_key(VK_F6);
    q113_pump();
    probe_in_key(VK_F7);
    q113_pump();
    probe_phase("off");
    q113_unreg("ctrl_f11", one, 0x7CB);
    probe_in_chord(VK_CONTROL, VK_F11);
    q113_pump();
    probe_phase("gone");
    SetForegroundWindow(two);
    DestroyWindow(one);
    q113_pump();
    probe_in_chord(VK_MENU, 'Q');
    q113_pump();
    q113_unreg("null", NULL, 5);
    DestroyWindow(two);
}

/* ---- /att ------------------------------------------------------------- */

static void q113_att(const char *name, DWORD from, DWORD to, BOOL attach)
{
    q113_arm();
    q113_answer("att", name, (DWORD) q113_attach(from, to, attach));
}

static void q113_views(const char *name)
{
    probe_start("mine");
    probe_str("f", name);
    probe_window("focus", GetFocus());
    probe_window("active", GetActiveWindow());
    probe_u32("ctrl", GetKeyState(VK_CONTROL) < 0);
    probe_window("front", GetForegroundWindow());
    probe_end();
    SetEvent(q113_peer.ask);
    if (WaitForSingleObject(q113_peer.told, Q113_WAIT_MS) != WAIT_OBJECT_0) {
        probe_start("peer");
        probe_str("f", "silent");
        probe_end();
        return;
    }
    probe_start("peer");
    probe_str("f", name);
    probe_window("focus", q113_peer.focus);
    probe_window("active", q113_peer.active);
    probe_u32("ctrl", q113_peer.control < 0);
    probe_end();
}

/* A thread that never asks USER32 for anything. */
static DWORD WINAPI q113_sleeper(LPVOID argument)
{
    Sleep((DWORD) argument);

    return 0;
}

static void q113_att_entry(void)
{
    HANDLE thread;
    HWND one;
    HWND was;
    DWORD own = GetCurrentThreadId();

    if (!q113_get()) {
        return;
    }
    one = q113_window("one", 40);
    thread = q113_start_peer(1);
    probe_name_window(q113_peer.window, "peer");
    probe_name_window(q113_peer.child, "edit");
    SetForegroundWindow(one);
    q113_pump();
    probe_phase("refused");
    q113_att("self", own, own, TRUE);
    q113_att("zero", 0, own, TRUE);
    q113_att("to_zero", own, 0, TRUE);
    q113_att("no_thread", own, 0x1234, TRUE);
    q113_att("not_attached", own, q113_peer.tid, FALSE);
    probe_phase("before");
    q113_views("before");
    q113_arm();
    was = SetFocus(q113_peer.child);
    q113_line("set", "their_child", was != NULL);
    probe_window("was", was);
    probe_end();
    q113_views("after_set");
    SetForegroundWindow(one);
    SetFocus(one);
    q113_pump();
    probe_phase("attached");
    q113_att("on", own, q113_peer.tid, TRUE);
    q113_views("on");
    q113_att("on_again", own, q113_peer.tid, TRUE);
    q113_att("other_way", q113_peer.tid, own, TRUE);
    q113_arm();
    was = SetFocus(q113_peer.child);
    q113_line("set", "their_child", was != NULL);
    probe_window("was", was);
    probe_end();
    q113_views("their_focus");
    q113_arm();
    was = SetFocus(one);
    q113_line("set", "mine", was != NULL);
    probe_window("was", was);
    probe_end();
    q113_views("my_focus");
    probe_phase("detached");
    q113_att("off", own, q113_peer.tid, FALSE);
    q113_views("off");
    q113_att("off_again", own, q113_peer.tid, FALSE);
    q113_att("off_other", q113_peer.tid, own, FALSE);
    q113_att("off_last", own, q113_peer.tid, FALSE);
    q113_views("off_all");
    q113_end_peer(thread);
    probe_phase("no_queue");
    thread = CreateThread(NULL, 0, q113_sleeper, (LPVOID) 1500, 0, (DWORD *) &q113_peer.tid);
    Sleep(50);
    q113_att("sleeper", own, q113_peer.tid, TRUE);
    q113_att("sleeper_off", own, q113_peer.tid, FALSE);
    WaitForSingleObject(thread, Q113_WAIT_MS);
    q113_att("ended", own, q113_peer.tid, TRUE);
    CloseHandle(thread);
    DestroyWindow(one);
}

typedef struct Q113Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q113Entry;

/* "/hotm" comes first: "/hot" is a part of it. */
static const Q113Entry q113_entries[] = {
    {"/hotm", "Q113HOTM", q113_hotm_entry},
    {"/hot", "Q113HOT", q113_hot_entry},
    {"/att", "Q113ATT", q113_att_entry},
};

void w95t_entry(void)
{
    WNDCLASSA wc;
    DWORD index;

    q113_instance = GetModuleHandleA(NULL);
    for (index = 0; index < Q113_COUNT_OF(q113_entries); index++) {
        if (probe_has_argument(q113_entries[index].argument)) {
            break;
        }
    }
    if (index == Q113_COUNT_OF(q113_entries)) {
        index = 1;
    }
    probe_begin(q113_entries[index].id);
    probe_no_fault_box();
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q113_proc;
    wc.hInstance = q113_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = Q113_CLASS;
    RegisterClassA(&wc);
    q113_entries[index].run();
    probe_finish();
}
