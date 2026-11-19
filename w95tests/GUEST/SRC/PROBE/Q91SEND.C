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
 * Sends between threads and processes, and three small USER points TASKMAN
 * left open. A windowed program; every window it makes is gone before the
 * verdict. Each phase is announced on a "phase" line:
 *
 *   - hung: a child (this program with /q91kid 1) makes a hidden window and
 *     then does not look at its queue for 15 s. A thread of this program
 *     sends it WM_GETICON with SendMessageTimeoutA (1000 ms) at once, with
 *     SMTO_ABORTIFHUNG; 6.5 s later with each flag; 11.5 s later with
 *     SMTO_ABORTIFHUNG and SMTO_NORMAL. The child counts what still came
 *     once it looked again. The other phases run meanwhile; this one's lines
 *     come last;
 *   - dead: *result after windows destroyed on this thread, on another
 *     thread and in another process (/q91kid 3), NULL and a value that never
 *     named a window, each with two sentinels;
 *   - loops: another thread posts to this one's window, then sends to it,
 *     while this thread is inside a popup menu's loop, a keyboard move and a
 *     keyboard size: answered inside the loop, after it, or not at all;
 *   - order: while this thread does not look, another posts, sends notices
 *     (SendNotifyMessageA), a thread message, an activation and a send; the
 *     order this thread's procedure meets them, first in a PeekMessageA that
 *     takes only the thread message; InSendMessage inside the send and inside
 *     a send to itself nested in it; ReplyMessage inside and outside a send;
 *   - cross: another process's windows (/q91kid 2): WM_GETTEXT on a
 *     300-character caption and edit text with buffers of 255 to 400 bytes,
 *     GetWindowTextA, WM_SETTEXT of 300 characters, WM_COPYDATA, the list box
 *     and edit messages that carry text, and a private message whose lParam
 *     points at this program's static data, its shared block, its heap and
 *     its stack: what arrives there. EM_GETLINE and EM_REPLACESEL are sent
 *     by a child of their own (/q91kid 4): run 9's first try ended this
 *     program inside its own EM_GETLINE to the other process's edit control;
 *   - lbins: LB_INSERTSTRING at indexes in, at and past the end, and
 *     negative, in owner-drawn list boxes with and without LBS_HASSTRINGS;
 *   - popup: GetLastActivePopup as owned popups are shown, activated, hidden,
 *     disabled and destroyed, with a modal dialog box and a message box up;
 *   - atoms: local atoms' values across AddAtomA and DeleteAtom, with
 *     references counted, and the global table's for the same names.
 *
 * Names this project's kernel may lack (ReplyMessage, PostThreadMessageA)
 * are taken with GetProcAddress. A child never writes a line: it answers
 * through the shared block Q91SHARE and its exit code. Only the first thread
 * writes lines; the others leave what they saw in variables it reads.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q91_ID "Q91SEND"
#define Q91_KID "/q91kid"
#define Q91_KID_HUNG 1
#define Q91_KID_SERVER 2
#define Q91_KID_DEAD 3
#define Q91_KID_EDIT 4
#define Q91_SHARE_NAME "Q91SHARE"
#define Q91_READY "Q91READY"
#define Q91_DEPTH "Q91DEPTH"
#define Q91_SENTINEL 0x9191UL
#define Q91_CODE 0x91000000UL
#define Q91_KEPT1 0xC0DEC0DEUL
#define Q91_KEPT2 0x12345678UL
#define Q91_SMTO_MS 1000
#define Q91_HANG_MS 15000
#define Q91_WOKE_MS 1500
#define Q91_LOOP_SEND_MS 2000
#define Q91_LATE_MS 30000
#define Q91_LONG_TEXT 300
#define Q91_ARRIVALS 48
#define Q91_HUNG_SENDS 6
#define Q91_TIMER 0x91

#define Q91_PING (WM_USER + 0x91)
#define Q91_POSTED (WM_USER + 0x92)
#define Q91_POINTER (WM_USER + 0x93)
#define Q91_P1 (WM_USER + 0x11)
#define Q91_P2 (WM_USER + 0x12)
#define Q91_P3 (WM_USER + 0x13)
#define Q91_N1 (WM_USER + 0x21)
#define Q91_N2 (WM_USER + 0x22)
#define Q91_N3 (WM_USER + 0x23)
#define Q91_S1 (WM_USER + 0x31)
#define Q91_T1 (WM_USER + 0x41)
#define Q91_INNER (WM_USER + 0x51)

/* The 1994 headers predate them. */
#ifndef WM_ENTERSIZEMOVE
#define WM_ENTERSIZEMOVE 0x0231
#define WM_EXITSIZEMOVE 0x0232
#endif

#define Q91_LOOP "W95T_Q91L"
#define Q91_ORDER "W95T_Q91O"
#define Q91_PLAIN "W95T_Q91W"
#define Q91_OWNER "W95T_Q91B"
#define Q91_KIDWIN "W95T_Q91K"

typedef BOOL(WINAPI *Q91Reply)(LRESULT result);
typedef BOOL(WINAPI *Q91PostThread)(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam);

/* What a child leaves for this program. */
typedef struct Q91Share
{
    DWORD hung_window;
    DWORD hung_late;
    DWORD hung_first;
    DWORD dead_window;
    DWORD top;
    DWORD edit;
    DWORD list;
    DWORD got_message;
    DWORD got_length;
    DWORD got_crc;
    DWORD got_value;
    DWORD got_kind;
    DWORD got_data;
    DWORD got_size;
    DWORD got_insend;
    DWORD edit_stage;
    DWORD edit_line;
    DWORD edit_written;
    DWORD edit_crc;
    DWORD edit_replace;
    char shared_text[32];
} Q91Share;

/* One of the hung phase's sends, made by its own thread. */
typedef struct Q91Hung
{
    const char *tag;
    UINT flags;
    DWORD at;
    DWORD sent_at;
    DWORD answer;
    DWORD result;
    DWORD error;
    DWORD elapsed;
} Q91Hung;

/* What the loops phase's sender saw. */
typedef struct Q91LoopSend
{
    DWORD missed;
    DWORD posted;
    DWORD answer;
    DWORD result;
    DWORD elapsed;
    DWORD escape;
} Q91LoopSend;

/* One message the order phase's window met. */
typedef struct Q91Arrival
{
    DWORD pass;
    char kind;
    UINT message;
    WPARAM wparam;
} Q91Arrival;

static HINSTANCE q91_instance;
static Q91Share *q91_share;
static HANDLE q91_share_mapping;
static Q91Reply q91_reply;
static Q91PostThread q91_post_thread;
static DWORD q91_started;
static char q91_text[Q91_LONG_TEXT + 104];
static char q91_buffer[512];
/* The private message's static data: "PARENT" here, "KIDKID" in a child. */
static char q91_marker[32];

/* The hung phase. */
static Q91Hung q91_hung_sends[Q91_HUNG_SENDS] = {
    {"early", SMTO_ABORTIFHUNG, 200, 0, 0, 0, 0, 0},
    {"h65", SMTO_ABORTIFHUNG, 6500, 0, 0, 0, 0, 0},
    {"h65", SMTO_NORMAL, 0, 0, 0, 0, 0, 0},
    {"h65", SMTO_BLOCK, 0, 0, 0, 0, 0, 0},
    {"h115", SMTO_ABORTIFHUNG, 11500, 0, 0, 0, 0, 0},
    {"h115", SMTO_NORMAL, 0, 0, 0, 0, 0, 0},
};
static HWND q91_hung_window;
static DWORD q91_hung_t0;

/* The loops phase. */
static HWND q91_loop_window;
static HANDLE q91_in_loop_event;
static volatile LONG q91_in_loop;
static volatile LONG q91_ping_in;
static volatile LONG q91_post_in;
static Q91LoopSend q91_loop_send;

/* The order phase. */
static HWND q91_order_window;
static HWND q91_order_other;
static DWORD q91_order_thread_id;
static HANDLE q91_order_ready;
static HANDLE q91_order_parked;
static HANDLE q91_order_go;
static HANDLE q91_order_finish;
static HANDLE q91_order_sender;
static DWORD q91_order_pass;
static Q91Arrival q91_arrivals[Q91_ARRIVALS];
static DWORD q91_arrival_count;
static DWORD q91_arrival_lost;
static DWORD q91_arrival_mouse;
static DWORD q91_s1_insend;
static DWORD q91_inner_insend;
static DWORD q91_inner_seen;
static DWORD q91_reply_inside;
static DWORD q91_s1_answer;
static DWORD q91_s1_result;
static DWORD q91_s1_elapsed;
static DWORD q91_order_foreground;
static DWORD q91_order_fg_ms;
static DWORD q91_order_waited;

/* The lbins phase. */
static DWORD q91_measures;
static DWORD q91_measure_id;
static DWORD q91_measure_data;
static DWORD q91_deletes;
static DWORD q91_compares;
static const char *const q91_items[7] = {"bb", "dd", "cc", "aa", "zz", "ee", "ff"};

/* The popup phase. */
static HWND q91_popup_owner;
static HWND q91_popup_dialog;
static HWND q91_popup_box;
static HWND q91_popup_seen;
static HWND q91_popup_seen_dialog;
static DWORD q91_popup_ticks;
static DWORD q91_template_store[32];
static DWORD q91_template_used;

/* ---- helpers --------------------------------------------------------------- */

static void q91_arm(void)
{
    SetLastError(Q91_SENTINEL);
}

static void q91_error_value(DWORD error)
{
    if (error == Q91_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void q91_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static int q91_late(const char *phase)
{
    if (GetTickCount() - q91_started < Q91_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

/* Half-seconds, rounded: a 1000 ms timeout reads 2 on any clock grid. */
static DWORD q91_bucket(DWORD ms)
{
    return (ms + 250) / 500;
}

static void q91_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(20);
    }
}

static int q91_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

/* A key pressed and let go, only while one of this program's windows is in front. */
static DWORD q91_quiet_key(BYTE vk)
{
    BYTE scan = (BYTE) MapVirtualKeyA(vk, 0);

    if (!q91_ours(GetForegroundWindow())) {
        return 0;
    }
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
    return 1;
}

/* A 300-character text, "<head>" then digits that say where they are. */
static void q91_long_text(char *text, const char *head)
{
    DWORD used = (DWORD) lstrlenA(head);

    lstrcpyA(text, head);
    while (used < Q91_LONG_TEXT) {
        text[used] = (char) ('0' + used % 10);
        used++;
    }
    text[used] = '\0';
}

static void q91_share_open(void)
{
    q91_share_mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, Q91_SHARE_NAME);
    if (q91_share_mapping != NULL) {
        q91_share = (Q91Share *) MapViewOfFile(q91_share_mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
}

/* This program again with "/q91kid N", its process handle; NULL if it never ran. */
static HANDLE q91_kid_start(DWORD role)
{
    PROCESS_INFORMATION process;
    char arguments[24];
    DWORD length;

    lstrcpyA(arguments, Q91_KID " ");
    length = (DWORD) lstrlenA(arguments);
    probe_format_hex(arguments, length, role);
    if (!probe_spawn_self(arguments, &process)) {
        return NULL;
    }
    CloseHandle(process.hThread);
    return process.hProcess;
}

/* Waits for a child, pumping; ends it past @p ms. Its exit code. */
static DWORD q91_kid_end(HANDLE process, DWORD ms)
{
    DWORD code = 0;
    DWORD start = GetTickCount();

    if (process == NULL) {
        return 0;
    }
    while (WaitForSingleObject(process, 50) != WAIT_OBJECT_0) {
        q91_pump(0);
        if (GetTickCount() - start >= ms) {
            TerminateProcess(process, 0xDEAD);
            WaitForSingleObject(process, 3000);
            break;
        }
    }
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    return code;
}

static void q91_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q91_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static HWND q91_window(const char *kind, const char *title, DWORD style, long x, long y,
                       long width, long height, HWND parent)
{
    return CreateWindowA(kind, title, style, x, y, width, height, parent, NULL, q91_instance,
                         NULL);
}

/* ---- the children ------------------------------------------------------------- */

static LRESULT CALLBACK q91_kid_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_GETICON && q91_share != NULL) {
        if (q91_share->hung_late == 0) {
            q91_share->hung_first = (DWORD) wparam;
        }
        q91_share->hung_late++;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The CRC-32 of zlib, over @p size bytes. */
static DWORD q91_crc(const char *data, DWORD size)
{
    return probe_crc32(0, data, size);
}

/* What lParam points at: 0 nothing readable, 1 "PARENT", 2 "KIDKID", 3 "SHARED", 4 else. */
static DWORD q91_kind_of(LPARAM lparam)
{
    const char *text = (const char *) lparam;

    if (lparam == 0 || IsBadReadPtr(text, 6)) {
        return 0;
    }
    if (text[0] == 'P' && text[1] == 'A' && text[2] == 'R' && text[3] == 'E' && text[4] == 'N' &&
        text[5] == 'T') {
        return 1;
    }
    if (text[0] == 'K' && text[1] == 'I' && text[2] == 'D' && text[3] == 'K' && text[4] == 'I' &&
        text[5] == 'D') {
        return 2;
    }
    if (text[0] == 'S' && text[1] == 'H' && text[2] == 'A' && text[3] == 'R' && text[4] == 'E' &&
        text[5] == 'D') {
        return 3;
    }
    return 4;
}

/* The server's windows: what each message that carries a pointer brought. */
static LRESULT CALLBACK q91_server_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (q91_share != NULL && message == WM_SETTEXT) {
        const char *text = (const char *) lparam;

        q91_share->got_message = message;
        q91_share->got_value = (DWORD) lparam;
        if (lparam == 0 || IsBadStringPtrA(text, 0x7FFF)) {
            q91_share->got_length = 0xFFFFFFFF;
            q91_share->got_crc = 0;
        } else {
            q91_share->got_length = (DWORD) lstrlenA(text);
            q91_share->got_crc = q91_crc(text, q91_share->got_length);
        }
    }
    if (q91_share != NULL && message == WM_COPYDATA) {
        const COPYDATASTRUCT *copy = (const COPYDATASTRUCT *) lparam;

        q91_share->got_message = message;
        q91_share->got_value = (DWORD) lparam;
        q91_share->got_kind = 0;
        if (copy != NULL && !IsBadReadPtr(copy, sizeof(*copy))) {
            q91_share->got_data = copy->dwData;
            q91_share->got_size = copy->cbData;
            q91_share->got_kind = q91_kind_of((LPARAM) copy->lpData);
            q91_share->got_length = (DWORD) copy->lpData;
            q91_share->got_crc = copy->lpData != NULL && copy->cbData <= 4096 &&
                                         !IsBadReadPtr(copy->lpData, copy->cbData)
                                     ? q91_crc((const char *) copy->lpData, copy->cbData)
                                     : 0;
        }
        return 0x9191;
    }
    if (q91_share != NULL && message == Q91_POINTER) {
        q91_share->got_message = message;
        q91_share->got_value = (DWORD) lparam;
        q91_share->got_kind = q91_kind_of(lparam);
        q91_share->got_insend = (DWORD) (InSendMessage() != 0);
        return (LRESULT) (0x930 + q91_share->got_kind);
    }
    /* Its own end, should the probe never close it. */
    if (message == WM_TIMER && wparam == Q91_TIMER) {
        KillTimer(window, Q91_TIMER);
        DestroyWindow(window);
        return 0;
    }
    if (message == WM_DESTROY && GetParent(window) == NULL) {
        PostQuitMessage(0);
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static DWORD q91_written(void)
{
    DWORD index;
    DWORD written = 0;

    for (index = 0; index < sizeof(q91_buffer); index++) {
        if ((BYTE) q91_buffer[index] != 0xEE) {
            written = index + 1;
        }
    }
    return written;
}

static void q91_buffer_fill(void)
{
    DWORD index;

    for (index = 0; index < sizeof(q91_buffer); index++) {
        q91_buffer[index] = (char) 0xEE;
    }
}

static void q91_kid(DWORD role)
{
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, Q91_READY);
    HWND window;
    HWND list;
    MSG message;
    DWORD start;

    q91_share_open();
    if (q91_share == NULL) {
        ExitProcess(Q91_CODE | 0xEF);
    }
    lstrcpyA(q91_marker, "KIDKIDKIDKID");
    if (role == Q91_KID_HUNG) {
        q91_register(Q91_KIDWIN, q91_kid_proc);
        window = q91_window(Q91_KIDWIN, "Q91 hung", WS_OVERLAPPEDWINDOW, 400, 300, 160, 100, NULL);
        q91_share->hung_window = (DWORD) window;
        q91_share->hung_late = 0;
        if (ready != NULL) {
            SetEvent(ready);
        }
        Sleep(Q91_HANG_MS);
        for (start = GetTickCount(); GetTickCount() - start < Q91_WOKE_MS;) {
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                DispatchMessageA(&message);
            }
            Sleep(20);
        }
        DestroyWindow(window);
        ExitProcess(Q91_CODE | (q91_share->hung_late & 0xFF) | (q91_share->hung_first << 8));
    }
    if (role == Q91_KID_EDIT) {
        /* The stage says where the child was, should one of the sends end it. */
        q91_share->edit_stage = 1;
        q91_buffer_fill();
        *(WORD *) q91_buffer = 400;
        q91_share->edit_line =
            (DWORD) SendMessageA((HWND) q91_share->edit, EM_GETLINE, 0, (LPARAM) q91_buffer);
        q91_share->edit_written = q91_written();
        q91_share->edit_crc =
            q91_crc(q91_buffer, q91_share->edit_line < 400 ? q91_share->edit_line : 0);
        q91_share->edit_stage = 2;
        SendMessageA((HWND) q91_share->edit, EM_SETSEL, 0, 3);
        q91_share->edit_stage = 3;
        q91_share->edit_replace =
            (DWORD) SendMessageA((HWND) q91_share->edit, EM_REPLACESEL, 0, (LPARAM) "PARENT");
        q91_share->edit_stage = 4;
        ExitProcess(Q91_CODE | Q91_KID_EDIT);
    }
    if (role == Q91_KID_DEAD) {
        q91_register(Q91_KIDWIN, q91_kid_proc);
        window = q91_window(Q91_KIDWIN, "Q91 dead", WS_OVERLAPPEDWINDOW, 400, 300, 160, 100, NULL);
        q91_share->dead_window = (DWORD) window;
        ExitProcess(Q91_CODE | (window != NULL ? 3 : 0xEE));
    }
    if (role == Q91_KID_SERVER) {
        q91_register(Q91_KIDWIN, q91_server_proc);
        q91_long_text(q91_text, "Q91 server ");
        window = q91_window(Q91_KIDWIN, q91_text, WS_OVERLAPPEDWINDOW, 400, 300, 200, 120, NULL);
        q91_long_text(q91_text, "Q91 edit ");
        q91_share->edit = (DWORD) CreateWindowA("EDIT", q91_text, WS_CHILD | ES_AUTOHSCROLL, 4, 4,
                                                160, 20, window, (HMENU) 101, q91_instance, NULL);
        list = CreateWindowA("LISTBOX", "", WS_CHILD | LBS_NOTIFY, 4, 30, 160, 60, window,
                             (HMENU) 102, q91_instance, NULL);
        SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) "Item one");
        SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) "Item two");
        q91_long_text(q91_text, "Q91 item ");
        SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) q91_text);
        q91_share->top = (DWORD) window;
        q91_share->list = (DWORD) list;
        SetTimer(window, Q91_TIMER, 20000, NULL);
        if (ready != NULL) {
            SetEvent(ready);
        }
        start = GetTickCount();
        while (GetMessageA(&message, NULL, 0, 0) > 0 && GetTickCount() - start < 25000) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        ExitProcess(Q91_CODE | Q91_KID_SERVER);
    }
    ExitProcess(Q91_CODE | 0xFF);
}

/* ---- hung: its thread, started first; its lines last ------------------------------ */

static DWORD WINAPI q91_hung_thread(LPVOID parameter)
{
    DWORD index;
    DWORD start;

    (void) parameter;
    for (index = 0; index < Q91_HUNG_SENDS; index++) {
        Q91Hung *send = &q91_hung_sends[index];

        while (send->at != 0 && GetTickCount() - q91_hung_t0 < send->at) {
            Sleep(20);
        }
        send->sent_at = GetTickCount() - q91_hung_t0;
        send->result = Q91_KEPT1;
        SetLastError(Q91_SENTINEL);
        start = GetTickCount();
        send->answer = (DWORD) SendMessageTimeoutA(q91_hung_window, WM_GETICON, (WPARAM) index, 0,
                                                   send->flags, Q91_SMTO_MS, &send->result);
        send->error = GetLastError();
        send->elapsed = GetTickCount() - start;
    }
    return 0;
}

static void q91_result_value(const char *key, DWORD result, DWORD kept, HWND window)
{
    probe_hex(key, result);
    probe_str("is", result == kept                         ? "kept"
                    : result == 0                          ? "zero"
                    : result == 0xFFFFFFFF                 ? "ones"
                    : result == (DWORD) window             ? "hwnd"
                    : result == (DWORD) LOWORD((DWORD) window) ? "lo"
                                                           : "other");
}

static void q91_hung_lines(HANDLE process, HANDLE thread)
{
    DWORD index;
    DWORD code;

    q91_phase("hung");
    if (thread != NULL) {
        WaitForSingleObject(thread, 20000);
        CloseHandle(thread);
    }
    code = q91_kid_end(process, 20000);
    for (index = 0; index < Q91_HUNG_SENDS; index++) {
        const Q91Hung *send = &q91_hung_sends[index];

        probe_start("smto");
        probe_str("f", send->tag);
        probe_u32("fl", send->flags);
        probe_u32("at", (send->sent_at + 250) / 500);
        probe_hex("r", send->answer);
        q91_result_value("res", send->result, Q91_KEPT1, q91_hung_window);
        q91_error_value(send->error);
        probe_u32("el", q91_bucket(send->elapsed));
        probe_end();
    }
    probe_start("woke");
    probe_hex("code", code);
    probe_u32("late", code & 0xFF);
    probe_u32("first", (code >> 8) & 0xFF);
    probe_end();
}

/* ---- dead: *result after a window has gone ------------------------------------ */

static void q91_dead_send(const char *label, HWND window, DWORD kept)
{
    DWORD result = kept;
    DWORD start;
    DWORD elapsed;
    DWORD error;
    LRESULT answer;

    q91_arm();
    start = GetTickCount();
    answer = SendMessageTimeoutA(window, WM_GETICON, ICON_BIG, 0, SMTO_NORMAL, Q91_SMTO_MS,
                                 &result);
    elapsed = GetTickCount() - start;
    error = GetLastError();
    probe_start("dead");
    probe_str("c", label);
    probe_hex("kept", kept);
    probe_hex("r", (DWORD) answer);
    q91_result_value("res", result, kept, window);
    q91_error_value(error);
    probe_u32("el", q91_bucket(elapsed));
    probe_end();
}

static DWORD WINAPI q91_dead_thread(LPVOID parameter)
{
    HWND *made = (HWND *) parameter;

    *made = q91_window(Q91_PLAIN, "Q91 gone", WS_OVERLAPPEDWINDOW, 40, 40, 100, 80, NULL);
    return 0;
}

static void q91_dead(void)
{
    HWND own;
    HWND other = NULL;
    HWND remote = NULL;
    HANDLE thread;
    HANDLE process;
    DWORD id;
    DWORD code;

    q91_phase("dead");
    own = q91_window(Q91_PLAIN, "Q91 dead", WS_OVERLAPPEDWINDOW, 40, 40, 100, 80, NULL);
    DestroyWindow(own);
    q91_dead_send("own", own, Q91_KEPT1);
    q91_dead_send("own", own, Q91_KEPT2);
    thread = CreateThread(NULL, 0, q91_dead_thread, &other, 0, &id);
    if (thread != NULL) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
    probe_start("deadthread");
    probe_set("w", other);
    probe_u32("alive", (DWORD) (other != NULL && IsWindow(other)));
    probe_end();
    if (other != NULL) {
        q91_dead_send("thread", other, Q91_KEPT1);
        q91_dead_send("thread", other, Q91_KEPT2);
    }
    q91_share->dead_window = 0;
    process = q91_kid_start(Q91_KID_DEAD);
    code = q91_kid_end(process, 8000);
    remote = (HWND) q91_share->dead_window;
    probe_start("deadkid");
    probe_hex("code", code);
    probe_set("w", remote);
    probe_u32("alive", (DWORD) (remote != NULL && IsWindow(remote)));
    probe_end();
    if (remote != NULL) {
        q91_dead_send("process", remote, Q91_KEPT1);
        q91_dead_send("process", remote, Q91_KEPT2);
    }
    q91_dead_send("null", NULL, Q91_KEPT1);
    q91_dead_send("bogus", (HWND) 0x4321, Q91_KEPT1);
    q91_dead_send("bogus", (HWND) 0x4321, Q91_KEPT2);
}

/* ---- loops: a send into a menu's, a move's and a size's loop ------------------------ */

static LRESULT CALLBACK q91_loop_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_ENTERMENULOOP:
    case WM_ENTERSIZEMOVE:
        q91_in_loop = 1;
        if (q91_in_loop_event != NULL) {
            SetEvent(q91_in_loop_event);
        }
        break;
    case WM_EXITMENULOOP:
    case WM_EXITSIZEMOVE:
        q91_in_loop = 0;
        break;
    case Q91_PING:
        q91_ping_in = q91_in_loop ? 1 : 2;
        return (LRESULT) (0x9100 + wparam);
    case Q91_POSTED:
        q91_post_in = q91_in_loop ? 1 : 2;
        return 0;
    default:
        break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static DWORD WINAPI q91_loop_sender(LPVOID parameter)
{
    DWORD start;

    (void) parameter;
    if (WaitForSingleObject(q91_in_loop_event, 3000) != WAIT_OBJECT_0) {
        q91_loop_send.missed = 1;
        return 0;
    }
    Sleep(300);
    q91_loop_send.posted = (DWORD) PostMessageA(q91_loop_window, Q91_POSTED, 1, 0);
    q91_loop_send.result = Q91_KEPT1;
    start = GetTickCount();
    q91_loop_send.answer =
        (DWORD) SendMessageTimeoutA(q91_loop_window, Q91_PING, 1, 0, SMTO_NORMAL,
                                    Q91_LOOP_SEND_MS, &q91_loop_send.result);
    q91_loop_send.elapsed = GetTickCount() - start;
    Sleep(300);
    q91_loop_send.escape = q91_quiet_key(VK_ESCAPE);
    return 0;
}

static void q91_loop_case(const char *label, int kind, HMENU menu)
{
    RECT before;
    RECT after;
    HANDLE thread;
    DWORD id;
    DWORD chosen = 0;
    LRESULT answer = 0;
    int same;

    if (q91_late(label)) {
        return;
    }
    probe_zero(&q91_loop_send, sizeof(q91_loop_send));
    q91_in_loop = 0;
    q91_ping_in = 0;
    q91_post_in = 0;
    ResetEvent(q91_in_loop_event);
    SetForegroundWindow(q91_loop_window);
    q91_pump(200);
    GetWindowRect(q91_loop_window, &before);
    thread = CreateThread(NULL, 0, q91_loop_sender, NULL, 0, &id);
    probe_in_watch(5000);
    if (kind == 0) {
        chosen = (DWORD) TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN, 150, 150, 0,
                                        q91_loop_window, NULL);
    } else {
        answer = SendMessageA(q91_loop_window, WM_SYSCOMMAND, kind == 1 ? SC_MOVE : SC_SIZE, 0);
    }
    probe_in_watch_off();
    if (thread != NULL) {
        WaitForSingleObject(thread, 6000);
        CloseHandle(thread);
    }
    q91_pump(300);
    GetWindowRect(q91_loop_window, &after);
    same = before.left == after.left && before.top == after.top &&
           before.right == after.right && before.bottom == after.bottom;
    probe_start("loop");
    probe_str("c", label);
    probe_u32("r", kind == 0 ? chosen : (DWORD) answer);
    probe_u32("missed", q91_loop_send.missed);
    probe_u32("posted", q91_loop_send.posted);
    probe_hex("sr", q91_loop_send.answer);
    probe_hex("res", q91_loop_send.result);
    probe_u32("el", q91_bucket(q91_loop_send.elapsed));
    probe_end();
    probe_start("loop2");
    probe_str("c", label);
    probe_u32("ping", (DWORD) q91_ping_in);
    probe_u32("post", (DWORD) q91_post_in);
    probe_u32("esc", q91_loop_send.escape);
    probe_u32("watch", probe_in_watch_fired());
    probe_u32("same", (DWORD) same);
    probe_u32("inloop", (DWORD) q91_in_loop);
    probe_end();
}

static void q91_loops(void)
{
    HMENU menu;

    q91_phase("loops");
    q91_in_loop_event = CreateEventA(NULL, TRUE, FALSE, NULL);
    q91_loop_window = q91_window(Q91_LOOP, "Q91 loop", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 120, 120,
                                 260, 160, NULL);
    menu = CreatePopupMenu();
    AppendMenuA(menu, MF_STRING, 1, "&One");
    AppendMenuA(menu, MF_STRING, 2, "&Two");
    probe_start("loopset");
    probe_set("w", q91_loop_window);
    probe_set("menu", menu);
    probe_set("event", q91_in_loop_event);
    probe_end();
    if (q91_loop_window != NULL && menu != NULL && q91_in_loop_event != NULL) {
        q91_loop_case("menu", 0, menu);
        q91_loop_case("move", 1, menu);
        q91_loop_case("size", 2, menu);
    }
    if (menu != NULL) {
        DestroyMenu(menu);
    }
    if (q91_loop_window != NULL) {
        DestroyWindow(q91_loop_window);
    }
    q91_pump(100);
    if (q91_in_loop_event != NULL) {
        CloseHandle(q91_in_loop_event);
    }
}

/* ---- order: what a thread that did not look meets first ---------------------------- */

static void q91_arrive(char kind, UINT message, WPARAM wparam)
{
    if (message == WM_NCHITTEST || message == WM_SETCURSOR || message == WM_MOUSEMOVE ||
        message == WM_NCMOUSEMOVE || message == WM_TIMER) {
        q91_arrival_mouse++;
        return;
    }
    if (q91_arrival_count >= Q91_ARRIVALS) {
        q91_arrival_lost++;
        return;
    }
    q91_arrivals[q91_arrival_count].pass = q91_order_pass;
    q91_arrivals[q91_arrival_count].kind = kind;
    q91_arrivals[q91_arrival_count].message = message;
    q91_arrivals[q91_arrival_count].wparam = wparam;
    q91_arrival_count++;
}

static LRESULT CALLBACK q91_order_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result;

    q91_arrive(kind, message, wparam);
    if (message == Q91_S1) {
        q91_s1_insend = (DWORD) (InSendMessage() != 0);
        SendMessageA(window, Q91_INNER, 0, 0);
        q91_reply_inside = q91_reply != NULL ? (DWORD) (q91_reply(0x5151) != 0) : 2;
        Sleep(300);
        probe_ms_leave();
        return 0x9191;
    }
    if (message == Q91_INNER) {
        q91_inner_seen = 1;
        q91_inner_insend = (DWORD) (InSendMessage() != 0);
        probe_ms_leave();
        return 0;
    }
    if (message >= WM_USER) {
        probe_ms_leave();
        return 0;
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    probe_ms_leave();
    return result;
}

static DWORD WINAPI q91_order_send_thread(LPVOID parameter)
{
    DWORD start;

    (void) parameter;
    q91_s1_result = Q91_KEPT1;
    start = GetTickCount();
    q91_s1_answer = (DWORD) SendMessageTimeoutA(q91_order_window, Q91_S1, 1, 0, SMTO_NORMAL, 4000,
                                                &q91_s1_result);
    q91_s1_elapsed = GetTickCount() - start;
    return 0;
}

/* Makes its own window the front one, then, once the first thread is parked, queues it all. */
static DWORD WINAPI q91_order_thread(LPVOID parameter)
{
    MSG message;
    DWORD id;

    (void) parameter;
    q91_order_other = q91_window(Q91_PLAIN, "Q91 other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 360,
                                 60, 160, 100, NULL);
    SetForegroundWindow(q91_order_other);
    SetEvent(q91_order_ready);
    while (WaitForSingleObject(q91_order_parked, 20) != WAIT_OBJECT_0) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
    }
    PostMessageA(q91_order_window, Q91_P1, 1, 0);
    SendNotifyMessageA(q91_order_window, Q91_N1, 1, 0);
    if (q91_post_thread != NULL) {
        q91_post_thread(q91_order_thread_id, Q91_T1, 1, 0);
    }
    q91_order_fg_ms = GetTickCount();
    q91_order_foreground = (DWORD) SetForegroundWindow(q91_order_window);
    q91_order_fg_ms = GetTickCount() - q91_order_fg_ms;
    PostMessageA(q91_order_window, Q91_P2, 2, 0);
    SendNotifyMessageA(q91_order_window, Q91_N2, 2, 0);
    q91_order_sender = CreateThread(NULL, 0, q91_order_send_thread, NULL, 0, &id);
    Sleep(300);
    SendNotifyMessageA(q91_order_window, Q91_N3, 3, 0);
    PostMessageA(q91_order_window, Q91_P3, 3, 0);
    SetEvent(q91_order_go);
    while (WaitForSingleObject(q91_order_finish, 20) != WAIT_OBJECT_0) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
    }
    DestroyWindow(q91_order_other);
    return 0;
}

static const char *q91_order_name(UINT message)
{
    static char hex[12];
    const char *name;

    switch (message) {
    case Q91_P1:
        return "P1";
    case Q91_P2:
        return "P2";
    case Q91_P3:
        return "P3";
    case Q91_N1:
        return "N1";
    case Q91_N2:
        return "N2";
    case Q91_N3:
        return "N3";
    case Q91_S1:
        return "S1";
    case Q91_T1:
        return "T1";
    case Q91_INNER:
        return "IN";
    default:
        break;
    }
    name = probe_message_name(message);
    if (name != NULL) {
        return name;
    }
    hex[0] = '#';
    probe_format_hex(hex, 1, message);
    return hex;
}

static void q91_order(void)
{
    MSG message;
    HANDLE thread;
    DWORD id;
    DWORD quiet;
    DWORD start;
    DWORD index;
    DWORD peeked = 0;
    DWORD filtered = 0;

    q91_phase("order");
    if (q91_late("order")) {
        return;
    }
    q91_order_thread_id = GetCurrentThreadId();
    q91_order_window = q91_window(Q91_ORDER, "Q91 order", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300,
                                  300, 160, 100, NULL);
    q91_order_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    q91_order_parked = CreateEventA(NULL, TRUE, FALSE, NULL);
    q91_order_go = CreateEventA(NULL, TRUE, FALSE, NULL);
    q91_order_finish = CreateEventA(NULL, TRUE, FALSE, NULL);
    q91_pump(200);
    thread = CreateThread(NULL, 0, q91_order_thread, NULL, 0, &id);
    if (thread == NULL || q91_order_window == NULL ||
        WaitForSingleObject(q91_order_ready, 5000) != WAIT_OBJECT_0) {
        probe_start("orderset");
        probe_str("missing", "thread");
        probe_end();
        return;
    }
    q91_pump(300);
    q91_arrival_count = 0;
    q91_arrival_lost = 0;
    q91_arrival_mouse = 0;
    q91_order_pass = 0;
    /* Parked: this thread looks at nothing until the other has queued it all. */
    SetEvent(q91_order_parked);
    q91_order_waited = WaitForSingleObject(q91_order_go, 3000);
    q91_order_pass = 1;
    if (PeekMessageA(&message, NULL, Q91_T1, Q91_T1, PM_REMOVE)) {
        filtered = message.message;
        q91_arrive('G', message.message, message.wParam);
    }
    q91_order_pass = 2;
    /* Until the other thread has queued it all, its sender has its answer, and 300 ms pass. */
    start = GetTickCount();
    for (quiet = 0; GetTickCount() - start < 6000;) {
        if (quiet >= 300 && WaitForSingleObject(q91_order_go, 0) == WAIT_OBJECT_0 &&
            q91_order_sender != NULL && WaitForSingleObject(q91_order_sender, 0) == WAIT_OBJECT_0) {
            break;
        }
        if (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            peeked++;
            if (message.hwnd == NULL) {
                q91_arrive('T', message.message, message.wParam);
            } else {
                TranslateMessage(&message);
                probe_ms_dispatch(&message);
            }
            quiet = 0;
        } else {
            Sleep(20);
            quiet += 20;
        }
    }
    q91_order_pass = 3;
    SetEvent(q91_order_finish);
    WaitForSingleObject(thread, 5000);
    CloseHandle(thread);
    if (q91_order_sender != NULL) {
        WaitForSingleObject(q91_order_sender, 5000);
        CloseHandle(q91_order_sender);
    }
    q91_pump(200);
    probe_start("orderset");
    probe_str("filtered", filtered != 0 ? q91_order_name(filtered) : "-");
    probe_u32("peeked", peeked);
    probe_u32("n", q91_arrival_count);
    probe_u32("lost", q91_arrival_lost);
    probe_u32("fg", q91_order_foreground);
    probe_u32("fgel", q91_bucket(q91_order_fg_ms));
    probe_u32("go", (DWORD) (q91_order_waited == WAIT_OBJECT_0));
    probe_set("post_thread", (const void *) q91_post_thread);
    probe_end();
    for (index = 0; index < q91_arrival_count; index++) {
        char kind[2];

        kind[0] = q91_arrivals[index].kind;
        kind[1] = '\0';
        probe_start("arr");
        probe_u32("i", index);
        probe_u32("p", q91_arrivals[index].pass);
        probe_str("k", kind);
        probe_str("m", q91_order_name(q91_arrivals[index].message));
        probe_hex("w", (DWORD) q91_arrivals[index].wparam);
        probe_end();
    }
    probe_start("s1");
    probe_hex("r", q91_s1_answer);
    probe_hex("res", q91_s1_result);
    probe_u32("el", q91_bucket(q91_s1_elapsed));
    probe_u32("insend", q91_s1_insend);
    probe_u32("inner", q91_inner_seen);
    probe_u32("inner_insend", q91_inner_insend);
    probe_u32("reply", q91_reply_inside);
    probe_end();
    if (q91_reply != NULL) {
        DWORD replied;
        DWORD error;

        q91_arm();
        replied = (DWORD) (q91_reply(1) != 0);
        error = GetLastError();
        probe_start("reply");
        probe_str("c", "outside");
        probe_u32("r", replied);
        q91_error_value(error);
        probe_end();
    } else {
        probe_start("reply");
        probe_str("c", "outside");
        probe_str("missing", "ReplyMessage");
        probe_end();
    }
    DestroyWindow(q91_order_window);
    q91_pump(100);
    CloseHandle(q91_order_ready);
    CloseHandle(q91_order_parked);
    CloseHandle(q91_order_go);
    CloseHandle(q91_order_finish);
}

/* ---- cross: another process's windows ------------------------------------------ */

/* The text in q91_buffer, as far as its terminator or the buffer's end. */
static void q91_buffer_fields(void)
{
    DWORD length = 0;
    DWORD start;

    while (length < sizeof(q91_buffer) && q91_buffer[length] != '\0' &&
           (BYTE) q91_buffer[length] != 0xEE) {
        length++;
    }
    probe_u32("len", length);
    probe_hex("crc", q91_crc(q91_buffer, length));
    start = length > 8 ? length - 8 : 0;
    if (length != 0) {
        char tail[9];
        DWORD index;

        for (index = 0; start + index < length; index++) {
            tail[index] = q91_buffer[start + index];
        }
        tail[index] = '\0';
        probe_str("tail", tail);
    }
}

static void q91_get_text(const char *label, HWND window, UINT message, WPARAM size)
{
    LRESULT answer;
    DWORD error;

    q91_buffer_fill();
    q91_arm();
    answer = SendMessageA(window, message, size, (LPARAM) q91_buffer);
    error = GetLastError();
    probe_start("gt");
    probe_str("c", label);
    probe_u32("wp", (DWORD) size);
    probe_s32("r", (long) answer);
    q91_error_value(error);
    probe_u32("wr", q91_written());
    q91_buffer_fields();
    probe_end();
}

static void q91_window_text(const char *label, HWND window, int size)
{
    int answer;

    q91_buffer_fill();
    q91_arm();
    answer = GetWindowTextA(window, q91_buffer, size);
    probe_start("gwt");
    probe_str("c", label);
    probe_u32("sz", (DWORD) size);
    probe_s32("r", (long) answer);
    q91_error_value(GetLastError());
    probe_u32("wr", q91_written());
    q91_buffer_fields();
    probe_end();
}

static void q91_got_line(const char *label, LRESULT answer)
{
    probe_start("got");
    probe_str("c", label);
    probe_hex("r", (DWORD) answer);
    probe_hex("m", q91_share->got_message);
    probe_hex("len", q91_share->got_length);
    probe_hex("crc", q91_share->got_crc);
    probe_u32("kind", q91_share->got_kind);
    probe_end();
}

static void q91_pointer_case(const char *label, const void *pointer)
{
    LRESULT answer;

    q91_share->got_message = 0;
    q91_share->got_kind = 0xFF;
    answer = SendMessageA((HWND) q91_share->top, Q91_POINTER, 0, (LPARAM) pointer);
    probe_start("ptr");
    probe_str("c", label);
    probe_hex("r", (DWORD) answer);
    probe_u32("kind", q91_share->got_kind);
    probe_u32("same", (DWORD) (q91_share->got_value == (DWORD) pointer));
    probe_u32("insend", q91_share->got_insend);
    probe_end();
}

static void q91_cross(void)
{
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, Q91_READY);
    HANDLE process;
    HWND top;
    HWND edit;
    HWND list;
    COPYDATASTRUCT copy;
    LRESULT answer;
    LRESULT values[3];
    DWORD code;
    DWORD up;
    char stack_text[32];
    char *heap_text;

    q91_phase("cross");
    if (q91_late("cross")) {
        return;
    }
    if (ready != NULL) {
        ResetEvent(ready);
    }
    q91_share->top = 0;
    process = q91_kid_start(Q91_KID_SERVER);
    up = (DWORD) (process != NULL && ready != NULL &&
                  WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0);
    probe_start("server");
    probe_set("r", process);
    probe_u32("ready", up);
    probe_end();
    top = (HWND) q91_share->top;
    edit = (HWND) q91_share->edit;
    list = (HWND) q91_share->list;
    if (top == NULL || !IsWindow(top)) {
        q91_kid_end(process, 3000);
        return;
    }
    values[0] = SendMessageA(top, WM_GETTEXTLENGTH, 0, 0);
    values[1] = (LRESULT) GetWindowTextLengthA(top);
    probe_start("gtl");
    probe_s32("r", (long) values[0]);
    probe_s32("gwtl", (long) values[1]);
    probe_end();
    q91_get_text("top", top, WM_GETTEXT, 400);
    q91_get_text("top", top, WM_GETTEXT, 301);
    q91_get_text("top", top, WM_GETTEXT, 300);
    q91_get_text("top", top, WM_GETTEXT, 257);
    q91_get_text("top", top, WM_GETTEXT, 256);
    q91_get_text("top", top, WM_GETTEXT, 255);
    q91_window_text("top", top, 400);
    q91_window_text("top", top, 256);
    q91_get_text("edit", edit, WM_GETTEXT, 400);
    q91_get_text("edit", edit, WM_GETTEXT, 256);
    q91_window_text("edit", edit, 400);

    q91_long_text(q91_text, "Q91 set ");
    q91_share->got_message = 0;
    answer = SendMessageA(top, WM_SETTEXT, 0, (LPARAM) q91_text);
    q91_got_line("settext", answer);
    q91_window_text("top_set", top, 400);
    q91_long_text(q91_text, "Q91 edit set ");
    answer = SendMessageA(edit, WM_SETTEXT, 0, (LPARAM) q91_text);
    probe_start("editset");
    probe_hex("r", (DWORD) answer);
    probe_end();
    q91_get_text("edit_set", edit, WM_GETTEXT, 400);

    lstrcpyA(q91_text, "PARENT copy data");
    copy.dwData = 0x91;
    copy.cbData = (DWORD) lstrlenA(q91_text) + 1;
    copy.lpData = q91_text;
    q91_share->got_message = 0;
    answer = SendMessageA(top, WM_COPYDATA, 0, (LPARAM) &copy);
    probe_start("copy");
    probe_hex("r", (DWORD) answer);
    probe_hex("m", q91_share->got_message);
    probe_hex("data", q91_share->got_data);
    probe_u32("size", q91_share->got_size);
    probe_u32("kind", q91_share->got_kind);
    probe_u32("same", (DWORD) (q91_share->got_length == (DWORD) q91_text));
    probe_hex("crc", q91_share->got_crc);
    probe_u32("ok", (DWORD) (q91_share->got_crc == q91_crc(q91_text, copy.cbData)));
    probe_end();

    values[0] = SendMessageA(list, LB_GETCOUNT, 0, 0);
    values[1] = SendMessageA(list, LB_GETTEXTLEN, 0, 0);
    values[2] = SendMessageA(list, LB_GETTEXTLEN, 2, 0);
    probe_start("lb");
    probe_s32("count", (long) values[0]);
    probe_s32("len0", (long) values[1]);
    probe_s32("len2", (long) values[2]);
    probe_end();
    q91_get_text("lb0", list, LB_GETTEXT, 0);
    q91_get_text("lb2", list, LB_GETTEXT, 2);
    answer = SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) "PARENT item");
    values[0] = SendMessageA(list, LB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) "Item two");
    values[1] = SendMessageA(list, LB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) "PARENT item");
    probe_start("lbadd");
    probe_s32("r", (long) answer);
    probe_s32("find", (long) values[0]);
    probe_s32("findnew", (long) values[1]);
    probe_end();
    if (answer >= 0) {
        q91_get_text("lbnew", list, LB_GETTEXT, (WPARAM) answer);
    }
    q91_share->edit_stage = 0;
    code = q91_kid_end(q91_kid_start(Q91_KID_EDIT), 5000);
    probe_start("emkid");
    probe_hex("code", code);
    probe_u32("stage", q91_share->edit_stage);
    probe_end();
    if (q91_share->edit_stage >= 2) {
        probe_start("emline");
        probe_s32("r", (long) q91_share->edit_line);
        probe_u32("wr", q91_share->edit_written);
        probe_hex("crc", q91_share->edit_crc);
        probe_end();
    }
    if (q91_share->edit_stage >= 4) {
        probe_start("emrepl");
        probe_s32("r", (long) q91_share->edit_replace);
        probe_end();
    }
    q91_get_text("edit_repl", edit, WM_GETTEXT, 400);

    lstrcpyA(q91_marker, "PARENT static");
    lstrcpyA(q91_share->shared_text, "SHARED block");
    lstrcpyA(stack_text, "PARENT stack");
    heap_text = (char *) HeapAlloc(GetProcessHeap(), 0, 32);
    if (heap_text != NULL) {
        lstrcpyA(heap_text, "PARENT heap");
    }
    q91_pointer_case("static", q91_marker);
    q91_pointer_case("shared", q91_share->shared_text);
    q91_pointer_case("stack", stack_text);
    if (heap_text != NULL) {
        q91_pointer_case("heap", heap_text);
        HeapFree(GetProcessHeap(), 0, heap_text);
    }
    q91_pointer_case("null", NULL);

    PostMessageA(top, WM_CLOSE, 0, 0);
    code = q91_kid_end(process, 8000);
    probe_start("serverend");
    probe_hex("code", code);
    probe_end();
    if (ready != NULL) {
        CloseHandle(ready);
    }
}

/* ---- lbins: LB_INSERTSTRING in owner-drawn boxes ---------------------------------- */

static LRESULT CALLBACK q91_owner_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_MEASUREITEM) {
        MEASUREITEMSTRUCT *measure = (MEASUREITEMSTRUCT *) lparam;

        q91_measures++;
        q91_measure_id = measure->itemID;
        q91_measure_data = measure->itemData;
        measure->itemHeight = 16;
        return TRUE;
    }
    if (message == WM_DELETEITEM) {
        q91_deletes++;
        return TRUE;
    }
    if (message == WM_COMPAREITEM) {
        q91_compares++;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* Which of the inserted strings a value is: "s:<text>", "0" or "other". */
static void q91_item_value(const char *key, DWORD value)
{
    DWORD index;

    for (index = 0; index < 7; index++) {
        if (value == (DWORD) q91_items[index]) {
            lstrcpyA(q91_buffer, "s:");
            lstrcatA(q91_buffer, q91_items[index]);
            probe_str(key, q91_buffer);
            return;
        }
    }
    if (value == 0) {
        probe_str(key, "0");
    } else if (value == (DWORD) LB_ERR) {
        probe_str(key, "err");
    } else {
        probe_str(key, "other");
    }
}

static void q91_lbins_box(const char *label, DWORD style, HWND owner)
{
    static const int indexes[7] = {0, -1, 1, 0, 9, 4, -2};
    HWND box = CreateWindowA("LISTBOX", "", WS_CHILD | style, 0, 0, 120, 100, owner,
                             (HMENU) 201, q91_instance, NULL);
    LRESULT answer;
    LRESULT count;
    LRESULT length;
    DWORD data;
    DWORD index;
    int strings = (style & LBS_HASSTRINGS) != 0;

    if (box == NULL) {
        probe_start("lbins");
        probe_str("b", label);
        probe_str("box", "none");
        probe_end();
        return;
    }
    for (index = 0; index < 7; index++) {
        q91_measures = 0;
        q91_measure_id = 0xFFFF;
        q91_measure_data = 0;
        answer = SendMessageA(box, LB_INSERTSTRING, (WPARAM) indexes[index],
                              (LPARAM) q91_items[index]);
        count = SendMessageA(box, LB_GETCOUNT, 0, 0);
        probe_start("lbins");
        probe_str("b", label);
        probe_s32("at", (long) indexes[index]);
        probe_str("s", q91_items[index]);
        probe_s32("r", (long) answer);
        probe_s32("n", (long) count);
        probe_u32("mi", q91_measures);
        if (q91_measures != 0) {
            probe_u32("mid", q91_measure_id);
            q91_item_value("mdata", q91_measure_data);
        }
        probe_end();
    }
    count = SendMessageA(box, LB_GETCOUNT, 0, 0);
    for (index = 0; (LRESULT) index < count && index < 8; index++) {
        length = SendMessageA(box, LB_GETTEXTLEN, index, 0);
        q91_buffer_fill();
        answer = SendMessageA(box, LB_GETTEXT, index, (LPARAM) q91_buffer);
        data = (DWORD) SendMessageA(box, LB_GETITEMDATA, index, 0);
        probe_start("lbi");
        probe_str("b", label);
        probe_u32("i", index);
        probe_s32("len", (long) length);
        probe_s32("r", (long) answer);
        if (strings && answer > 0 && answer < 16) {
            q91_buffer[answer] = '\0';
            probe_str("t", q91_buffer);
        } else if (!strings && answer == 4) {
            q91_item_value("t", *(DWORD *) q91_buffer);
        }
        q91_item_value("data", data);
        probe_end();
    }
    q91_deletes = 0;
    DestroyWindow(box);
    probe_start("lbend");
    probe_str("b", label);
    probe_u32("deletes", q91_deletes);
    probe_u32("compares", q91_compares);
    probe_end();
}

static void q91_lbins(void)
{
    HWND owner;

    q91_phase("lbins");
    owner = q91_window(Q91_OWNER, "Q91 owner", WS_OVERLAPPEDWINDOW, 20, 20, 200, 160, NULL);
    q91_compares = 0;
    q91_lbins_box("fixed_str", LBS_OWNERDRAWFIXED | LBS_HASSTRINGS, owner);
    q91_lbins_box("var_str", LBS_OWNERDRAWVARIABLE | LBS_HASSTRINGS, owner);
    q91_lbins_box("fixed", LBS_OWNERDRAWFIXED, owner);
    q91_lbins_box("plain", 0, owner);
    if (owner != NULL) {
        DestroyWindow(owner);
    }
}

/* ---- popup: GetLastActivePopup ---------------------------------------------------- */

static void q91_popup_line(const char *label, HWND window)
{
    HWND answer;

    q91_arm();
    answer = GetLastActivePopup(window);
    probe_start("glap");
    probe_str("c", label);
    probe_window("of", window);
    probe_window("r", answer);
    q91_error_value(GetLastError());
    probe_end();
}

static void q91_word(WORD value)
{
    WORD *words = (WORD *) q91_template_store;

    if (q91_template_used < 2 * (sizeof(q91_template_store) / sizeof(q91_template_store[0]))) {
        words[q91_template_used++] = value;
    }
}

/* A modal dialog with a caption and no controls. */
static void q91_build_template(void)
{
    const char *title = "Q91 modal";
    DWORD index;

    q91_template_used = 0;
    q91_word(LOWORD(WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME));
    q91_word(HIWORD(WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME));
    q91_word(0);
    q91_word(0);
    q91_word(0);
    q91_word(20);
    q91_word(20);
    q91_word(120);
    q91_word(40);
    q91_word(0);
    q91_word(0);
    for (index = 0; title[index] != '\0'; index++) {
        q91_word((WORD) (BYTE) title[index]);
    }
    q91_word(0);
}

static BOOL CALLBACK q91_modal_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) lparam;
    if (message == WM_INITDIALOG) {
        q91_popup_dialog = dialog;
        SetTimer(dialog, Q91_TIMER, 300, NULL);
        return TRUE;
    }
    if (message == WM_TIMER && wparam == Q91_TIMER) {
        KillTimer(dialog, Q91_TIMER);
        q91_popup_seen = GetLastActivePopup(q91_popup_owner);
        q91_popup_seen_dialog = GetLastActivePopup(dialog);
        EndDialog(dialog, 91);
        return TRUE;
    }
    if (message == WM_COMMAND && (LOWORD(wparam) == IDOK || LOWORD(wparam) == IDCANCEL)) {
        EndDialog(dialog, LOWORD(wparam));
        return TRUE;
    }
    return FALSE;
}

static BOOL CALLBACK q91_box_one(HWND window, LPARAM parameter)
{
    char name[16];
    HWND *found = (HWND *) parameter;

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpA(name, "#32770") == 0 && IsWindowVisible(window) && q91_ours(window)) {
        *found = window;
        return FALSE;
    }
    return TRUE;
}

/*
 * The owner's timer, which the message box's loop dispatches: it reads, then
 * closes the box. It answers an int, as the 1994 headers' TIMERPROC has it.
 */
static int CALLBACK q91_box_tick(HWND window, UINT message, UINT id, DWORD time)
{
    HWND box = NULL;

    (void) message;
    (void) id;
    (void) time;
    q91_popup_ticks++;
    EnumWindows(q91_box_one, (LPARAM) &box);
    if (box != NULL && q91_popup_box == NULL) {
        q91_popup_box = box;
        q91_popup_seen = GetLastActivePopup(q91_popup_owner);
        q91_popup_seen_dialog = GetLastActivePopup(box);
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    } else if (box != NULL) {
        PostMessageA(box, WM_COMMAND, IDOK, 0);
    }
    if (q91_popup_ticks > 12) {
        KillTimer(window, Q91_TIMER);
    }
    return 0;
}

static void q91_popup(void)
{
    HWND owner;
    HWND first;
    HWND second;
    HWND child;
    int answer;

    q91_phase("popup");
    if (q91_late("popup")) {
        return;
    }
    probe_forget_windows(0);
    owner = q91_window(Q91_PLAIN, "Q91 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60, 240, 160,
                       NULL);
    q91_popup_owner = owner;
    probe_name_window(owner, "ow");
    SetForegroundWindow(owner);
    q91_pump(200);
    q91_popup_line("alone", owner);
    child = q91_window(Q91_PLAIN, "", WS_CHILD | WS_VISIBLE, 4, 4, 40, 20, owner);
    probe_name_window(child, "ch");
    first = q91_window(Q91_PLAIN, "Q91 popup 1", WS_POPUP | WS_CAPTION | WS_VISIBLE, 100, 100,
                       160, 80, owner);
    probe_name_window(first, "p1");
    q91_pump(100);
    q91_popup_line("shown", owner);
    q91_popup_line("child", child);
    SetActiveWindow(owner);
    q91_pump(100);
    q91_popup_line("owner_active", owner);
    ShowWindow(first, SW_HIDE);
    q91_pump(100);
    q91_popup_line("hidden", owner);
    ShowWindow(first, SW_SHOW);
    q91_pump(100);
    q91_popup_line("reshown", owner);
    second = q91_window(Q91_PLAIN, "Q91 popup 2", WS_POPUP | WS_CAPTION | WS_VISIBLE, 140, 140,
                        160, 80, first);
    probe_name_window(second, "p2");
    q91_pump(100);
    q91_popup_line("grand", owner);
    q91_popup_line("grand_of_p1", first);
    DestroyWindow(second);
    q91_pump(100);
    q91_popup_line("grand_gone", owner);
    EnableWindow(first, FALSE);
    q91_pump(100);
    q91_popup_line("disabled", owner);
    EnableWindow(first, TRUE);
    DestroyWindow(first);
    q91_pump(100);
    q91_popup_line("gone", owner);
    q91_popup_line("null", NULL);

    q91_build_template();
    q91_popup_dialog = NULL;
    q91_popup_seen = NULL;
    q91_popup_seen_dialog = NULL;
    probe_in_watch(6000);
    answer = (int) DialogBoxIndirectParamA(q91_instance, (LPCDLGTEMPLATEA) q91_template_store,
                                           owner, (DLGPROC) q91_modal_proc, 0);
    probe_in_watch_off();
    probe_name_window(q91_popup_dialog, "dlg");
    probe_start("modal");
    probe_s32("r", (long) answer);
    probe_window("seen", q91_popup_seen);
    probe_window("seen_dlg", q91_popup_seen_dialog);
    probe_end();
    q91_popup_line("after_modal", owner);

    q91_popup_box = NULL;
    q91_popup_seen = NULL;
    q91_popup_seen_dialog = NULL;
    q91_popup_ticks = 0;
    SetTimer(owner, Q91_TIMER, 300, q91_box_tick);
    probe_in_watch(6000);
    answer = MessageBoxA(owner, "Q91 box", "Q91", MB_OK);
    probe_in_watch_off();
    KillTimer(owner, Q91_TIMER);
    probe_name_window(q91_popup_box, "box");
    probe_start("mbox");
    probe_s32("r", (long) answer);
    probe_set("box", q91_popup_box);
    probe_window("seen", q91_popup_seen);
    probe_window("seen_box", q91_popup_seen_dialog);
    probe_u32("ticks", q91_popup_ticks);
    probe_end();
    q91_popup_line("after_box", owner);
    DestroyWindow(owner);
    q91_pump(100);
    probe_forget_windows(0);
}

/* ---- atoms ----------------------------------------------------------------------- */

static void q91_atom_line(const char *label, DWORD atom, DWORD base)
{
    probe_start("atom");
    probe_str("c", label);
    probe_hex("v", atom);
    probe_s32("d", atom != 0 && base != 0 ? (long) atom - (long) base : 0);
    q91_error_value(GetLastError());
    probe_end();
}

static void q91_atoms(void)
{
    char name[300];
    DWORD index;
    ATOM a;
    ATOM b;
    ATOM c;
    ATOM d;
    ATOM g;
    UINT got;

    q91_phase("atoms");
    q91_arm();
    a = AddAtomA("Q91ATOMA");
    q91_atom_line("add_a", a, a);
    q91_arm();
    b = AddAtomA("Q91ATOMB");
    q91_atom_line("add_b", b, a);
    q91_arm();
    c = AddAtomA("Q91ATOMC");
    q91_atom_line("add_c", c, a);
    q91_arm();
    q91_atom_line("del_b", DeleteAtom(b), a);
    q91_arm();
    q91_atom_line("find_b", FindAtomA("Q91ATOMB"), a);
    q91_arm();
    d = AddAtomA("Q91ATOMD");
    q91_atom_line("add_d", d, a);
    q91_arm();
    q91_atom_line("add_a2", AddAtomA("q91atoma"), a);
    q91_arm();
    q91_atom_line("del_a", DeleteAtom(a), a);
    q91_arm();
    q91_atom_line("find_a", FindAtomA("Q91ATOMA"), a);
    q91_arm();
    q91_atom_line("del_a2", DeleteAtom(a), a);
    q91_arm();
    q91_atom_line("find_a2", FindAtomA("Q91ATOMA"), a);
    q91_arm();
    q91_atom_line("del_a3", DeleteAtom(a), a);
    q91_arm();
    q91_atom_line("add_e", AddAtomA("Q91ATOME"), a);
    for (index = 0; index < 255; index++) {
        name[index] = (char) ('A' + index % 26);
    }
    name[255] = '\0';
    q91_arm();
    q91_atom_line("add_255", AddAtomA(name), a);
    name[255] = 'Z';
    name[256] = '\0';
    q91_arm();
    q91_atom_line("add_256", AddAtomA(name), a);
    q91_arm();
    q91_atom_line("add_int", AddAtomA("#100"), a);
    q91_arm();
    q91_atom_line("del_int", DeleteAtom(100), a);
    q91_arm();
    got = GetAtomNameA(c, q91_buffer, 4);
    probe_start("atomname");
    probe_u32("r", got);
    probe_str("t", q91_buffer);
    q91_error_value(GetLastError());
    probe_end();
    q91_arm();
    g = GlobalAddAtomA("Q91ATOMC");
    q91_atom_line("gadd_c", g, a);
    q91_arm();
    q91_atom_line("gdel_c", GlobalDeleteAtom(g), a);
    q91_arm();
    q91_atom_line("del_c", DeleteAtom(c), a);
    q91_arm();
    q91_atom_line("del_d", DeleteAtom(d), a);
}

/* ---- the entry -------------------------------------------------------------- */

static void q91_bind(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");

    q91_reply = user != NULL ? (Q91Reply) GetProcAddress(user, "ReplyMessage") : NULL;
    q91_post_thread =
        user != NULL ? (Q91PostThread) GetProcAddress(user, "PostThreadMessageA") : NULL;
    probe_start("bind");
    probe_set("reply", (const void *) q91_reply);
    probe_set("post_thread", (const void *) q91_post_thread);
    probe_end();
}

void w95t_entry(void)
{
    HANDLE ready;
    HANDLE hung_process;
    HANDLE hung_thread = NULL;
    char depth[8];
    DWORD id;
    DWORD waited = WAIT_TIMEOUT;

    probe_no_fault_box();
    q91_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q91_KID)) {
        q91_kid(probe_argument_hex(Q91_KID));
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q91_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q91_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q91_DEPTH, "1");
    probe_begin(Q91_ID);
    probe_in_init(Q91_ID);
    q91_started = GetTickCount();
    lstrcpyA(q91_marker, "PARENT static");
    probe_env("start");
    q91_bind();
    q91_share_open();
    probe_check(q91_share != NULL, "shared block");
    if (q91_share == NULL) {
        probe_finish();
    }
    probe_zero(q91_share, sizeof(*q91_share));
    q91_register(Q91_LOOP, q91_loop_proc);
    q91_register(Q91_ORDER, q91_order_proc);
    q91_register(Q91_PLAIN, DefWindowProcA);
    q91_register(Q91_OWNER, q91_owner_proc);

    /* The hung child's clock runs while the other phases go. */
    q91_phase("hungkid");
    ready = CreateEventA(NULL, TRUE, FALSE, Q91_READY);
    if (ready != NULL) {
        ResetEvent(ready);
    }
    hung_process = q91_kid_start(Q91_KID_HUNG);
    if (hung_process != NULL && ready != NULL) {
        waited = WaitForSingleObject(ready, 5000);
    }
    q91_hung_window = (HWND) q91_share->hung_window;
    q91_hung_t0 = GetTickCount();
    if (waited == WAIT_OBJECT_0 && q91_hung_window != NULL) {
        hung_thread = CreateThread(NULL, 0, q91_hung_thread, NULL, 0, &id);
    }
    probe_start("hungkid");
    probe_set("r", hung_process);
    probe_u32("ready", (DWORD) (waited == WAIT_OBJECT_0));
    probe_set("w", q91_hung_window);
    probe_set("thread", hung_thread);
    probe_end();

    q91_dead();
    q91_loops();
    q91_order();
    q91_cross();
    q91_lbins();
    q91_popup();
    q91_atoms();
    q91_hung_lines(hung_process, hung_thread);
    if (ready != NULL) {
        CloseHandle(ready);
    }
    probe_env("end");
    probe_finish();
}
