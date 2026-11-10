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
 * A console's input and its processes, beyond Q57CON. Three entries share
 * this program, each with its own trace:
 *
 *   Q65CONI  (no mode word): keys as input records (a first key with no menu
 *            before it, two modifiers, Alt, AltGr, repeats, the locks, right
 *            Ctrl, the keypad), what the Edit menu's Paste puts in the input,
 *            and the cooked line: its limit, Esc, Tab, arrows, ^Z through
 *            ReadConsoleA and ReadFile, short reads, type-ahead, echo off,
 *            processed off, raw reads, and waits on CONIN$ and CONOUT$;
 *   Q65CTRL  (/ctrl): control events: the handlers' order and thread, a
 *            typed Ctrl+C, one written with WriteConsoleInputA, the exit code
 *            of a child with no handler, the ignore flag and its inheritance,
 *            a new process group; and children that share the console or have
 *            none (DETACHED_PROCESS), without STARTF_USESTDHANDLES;
 *   Q65RISK  (/risky): consoles of children: a console program started by a
 *            windowed one with no console, CREATE_NEW_CONSOLE (its place and
 *            title, its window after the child ends, WM_CLOSE on it while the
 *            child runs), both flags at once, AllocConsole in a detached
 *            child, and FreeConsole while a child still uses the console.
 *            Windows 95 may leave a window or a box from these, so a
 *            watchdog closes every new dialog box and says what it was, and
 *            the entry runs after every other.
 *
 * A windowed program, as Q57CON, which makes its console with AllocConsole and
 * puts its standard handles back so that the trace keeps going to TSTRUN's
 * file. Keys are sent with keybd_event while the console window is in front
 * ("fgmiss" otherwise). Children are its console twin Q65CUI.EXE, the same
 * object linked for the console subsystem, with "/child N" and the parent's
 * mode word; they answer through their exit code or the shared block
 * Q65SHARE, because their output is a console, not the trace. The Caps, Num
 * and Scroll Lock states and the clipboard's text are put back as found.
 */

#include "PROBEPX.H"

#define Q65_ID "Q65CONI"
#define Q65_CTRL_ID "Q65CTRL"
#define Q65_RISK_ID "Q65RISK"
#define Q65_CHILD "/child"
#define Q65_CTRL_WORD "/ctrl"
#define Q65_RISKY "/risky"
#define Q65_SENTINEL 0x6565
#define Q65_TITLE "Q65 console"
#define Q65_CHILD_TITLE "Q65 child"
#define Q65_RECORDS 32
#define Q65_LINE 300
#define Q65_WAIT_MS 10000
#define Q65_DEADLINE_MS 40000
#define Q65_CODE 0x65000000UL
#define Q65_BOXES 8
#define Q65_SEEN 32
#define Q65_COMMAND_CAP (MAX_PATH + 64)

/* Children, by number. */
#define Q65_SLEEPER 0x01
#define Q65_STDREPORT 0x02
#define Q65_DETACH_ALLOC 0x03
#define Q65_NEWCON 0x04
#define Q65_WRITER 0x06
#define Q65_IGNORE_ROUND 0x07

/* How long the ignoring round's runner is given before it is ended. */
#define Q65_ROUND_MS 15000

/* What a child leaves for its parent. */
typedef struct Q65Share
{
    DWORD done;
    DWORD value[12];
    char text[32];
} Q65Share;

/* One dialog box the watchdog saw. */
typedef struct Q65Box
{
    char title[24];
    DWORD whose;
    DWORD round;
} Q65Box;

static const char *q65_id = Q65_ID;
static const char *q65_mode = "";
static int q65_kind;
static HANDLE q65_out = INVALID_HANDLE_VALUE;
static HANDLE q65_in = INVALID_HANDLE_VALUE;
static HWND q65_window;
static DWORD q65_started;
static char q65_path[MAX_PATH];
static char q65_cui[MAX_PATH];
static char q65_command[Q65_COMMAND_CAP];
static char q65_text[Q65_LINE];
static char q65_field[32];
static INPUT_RECORD q65_records[Q65_RECORDS];
static Q65Share *q65_share;
static HANDLE q65_stop;
static HANDLE q65_go;

static char q65_line[Q65_LINE];
static DWORD q65_line_size;
static DWORD q65_line_count;
static BOOL q65_line_answer;
static DWORD q65_line_error;
static int q65_line_file;

static char q65_order[16];
static DWORD q65_order_count;
static DWORD q65_handler_thread;
static DWORD q65_handler_event;

static HWND q65_seen[Q65_SEEN];
static DWORD q65_seen_count;
static Q65Box q65_boxes[Q65_BOXES];
static HWND q65_box_windows[Q65_BOXES];
static DWORD q65_box_count;
static DWORD q65_watch_pid;
static volatile LONG q65_watch_stop;

/* ---- helpers --------------------------------------------------------------- */

static void q65_arm(void)
{
    SetLastError(Q65_SENTINEL);
}

static void q65_error_value(DWORD error)
{
    if (error == Q65_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void q65_error(void)
{
    q65_error_value(GetLastError());
}

static void q65_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static int q65_late(const char *what)
{
    if (GetTickCount() - q65_started < Q65_DEADLINE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

/* Up to 22 characters, control characters as '~' and high ones as '^'. */
static void q65_chars(const char *key, const char *text, DWORD length)
{
    DWORD i;

    for (i = 0; i < length && i < 22; i++) {
        BYTE c = (BYTE) text[i];

        q65_field[i] = (char) (c < 32 ? '~' : c >= 128 ? '^' : c);
    }
    q65_field[i] = '\0';
    probe_str(key, i != 0 ? q65_field : "-");
}

static COORD q65_coord(SHORT x, SHORT y)
{
    COORD at;

    at.X = x;
    at.Y = y;
    return at;
}

static void q65_settle(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    while (GetTickCount() - start < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(20);
    }
}

static DWORD q65_copy_text(char *to, DWORD used, DWORD cap, const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && used + 1 < cap; index++) {
        to[used++] = text[index];
    }
    to[used] = '\0';
    return used;
}

/* A file beside this program, in "to". */
static void q65_beside(char *to, const char *name)
{
    DWORD used = q65_copy_text(to, 0, MAX_PATH, q65_path);

    while (used > 0 && to[used - 1] != '\\') {
        used--;
    }
    to[used] = '\0';
    q65_copy_text(to, used, MAX_PATH, name);
}

static int q65_in_front(void)
{
    return q65_window != NULL && GetForegroundWindow() == q65_window;
}

static void q65_key_flags(BYTE vk, BYTE scan, DWORD flags)
{
    keybd_event(vk, scan, flags, 0);
}

static void q65_key(BYTE vk, int up)
{
    q65_key_flags(vk, (BYTE) MapVirtualKeyA(vk, 0), up ? KEYEVENTF_KEYUP : 0);
}

static void q65_tap(BYTE vk)
{
    q65_key(vk, 0);
    q65_key(vk, 1);
}

static void q65_type(const char *text)
{
    for (; *text != '\0'; text++) {
        BYTE vk = (BYTE) *text;

        if (vk >= 'a' && vk <= 'z') {
            vk = (BYTE) (vk - 'a' + 'A');
        }
        q65_tap(vk);
    }
}

/* The console window in front; keys go out only then. */
static int q65_front(const char *tag)
{
    if (q65_window != NULL && !q65_in_front()) {
        SetForegroundWindow(q65_window);
        q65_settle(200);
    }
    if (!q65_in_front()) {
        probe_start("fgmiss");
        probe_str("at", tag);
        probe_end();
        return 0;
    }
    return 1;
}

static void q65_row(const char *tag, SHORT row)
{
    DWORD count = 0;

    probe_zero(q65_text, sizeof(q65_text));
    ReadConsoleOutputCharacterA(q65_out, q65_text, 24, q65_coord(0, row), &count);
    probe_start("row");
    probe_str("t", tag);
    probe_u32("y", (DWORD) row);
    q65_chars("c", q65_text, count);
    probe_end();
}

/* ---- the console ------------------------------------------------------------------ */

static HANDLE q65_open(const char *name)
{
    return CreateFileA(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL, OPEN_EXISTING, 0, NULL);
}

static int q65_alloc(void)
{
    HANDLE in_before = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE out_before = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE err_before = GetStdHandle(STD_ERROR_HANDLE);
    BOOL answer;

    q65_arm();
    answer = AllocConsole();
    SetStdHandle(STD_INPUT_HANDLE, in_before);
    SetStdHandle(STD_OUTPUT_HANDLE, out_before);
    SetStdHandle(STD_ERROR_HANDLE, err_before);
    probe_start("alloc");
    probe_u32("r", (DWORD) answer);
    q65_error();
    probe_end();
    if (!answer) {
        return 0;
    }
    q65_out = q65_open("CONOUT$");
    q65_in = q65_open("CONIN$");
    SetConsoleTitleA(Q65_TITLE);
    q65_settle(500);
    q65_window = FindWindowA(NULL, Q65_TITLE);
    if (q65_window != NULL) {
        SetWindowPos(q65_window, NULL, 40, 40, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
        SetForegroundWindow(q65_window);
        q65_settle(300);
    }
    probe_start("console");
    probe_u32("out", (DWORD) (q65_out != INVALID_HANDLE_VALUE));
    probe_u32("in", (DWORD) (q65_in != INVALID_HANDLE_VALUE));
    probe_set("w", q65_window);
    probe_u32("front", (DWORD) q65_in_front());
    probe_end();
    return q65_out != INVALID_HANDLE_VALUE && q65_in != INVALID_HANDLE_VALUE;
}

static void q65_record(const char *group, DWORD index, const INPUT_RECORD *record)
{
    probe_start("rec");
    probe_str("g", group);
    probe_u32("i", index);
    probe_u32("type", record->EventType);
    if (record->EventType == KEY_EVENT) {
        const KEY_EVENT_RECORD *key = &record->Event.KeyEvent;

        probe_u32("down", (DWORD) key->bKeyDown);
        probe_u32("rep", key->wRepeatCount);
        probe_hex("vk", key->wVirtualKeyCode);
        probe_hex("scan", key->wVirtualScanCode);
        probe_hex("ch", (BYTE) key->uChar.AsciiChar);
        probe_hex("ctl", key->dwControlKeyState);
    } else if (record->EventType == FOCUS_EVENT) {
        probe_u32("focus", (DWORD) record->Event.FocusEvent.bSetFocus);
    } else if (record->EventType == MENU_EVENT) {
        probe_hex("cmd", record->Event.MenuEvent.dwCommandId);
    }
    probe_end();
}

/* Whatever the input holds now, as records. */
static void q65_drain(const char *group)
{
    DWORD count = 0;
    DWORD read = 0;
    DWORD i;

    GetNumberOfConsoleInputEvents(q65_in, &count);
    probe_start("events");
    probe_str("g", group);
    probe_u32("n", count);
    probe_end();
    if (count == 0) {
        return;
    }
    probe_zero(q65_records, sizeof(q65_records));
    ReadConsoleInputA(q65_in, q65_records, Q65_RECORDS, &read);
    for (i = 0; i < read && i < Q65_RECORDS; i++) {
        q65_record(group, i, &q65_records[i]);
    }
    FlushConsoleInputBuffer(q65_in);
}

/* ---- Q65CONI: keys ------------------------------------------------------------------- */

static void q65_lock_tap(BYTE vk)
{
    q65_key_flags(vk, (BYTE) MapVirtualKeyA(vk, 0), 0);
    q65_key_flags(vk, (BYTE) MapVirtualKeyA(vk, 0), KEYEVENTF_KEYUP);
}

static void q65_keys(void)
{
    q65_phase("keys");
    SetConsoleMode(q65_in, 0);
    FlushConsoleInputBuffer(q65_in);
    if (!q65_front("keys")) {
        return;
    }
    /* The first key, with no system menu opened before it. */
    q65_tap('A');
    q65_settle(300);
    q65_drain("fresh");

    q65_key(VK_CONTROL, 0);
    q65_key(VK_SHIFT, 0);
    q65_tap('A');
    q65_key(VK_SHIFT, 1);
    q65_key(VK_CONTROL, 1);
    q65_settle(300);
    q65_drain("ctrl_shift");

    q65_key(VK_MENU, 0);
    q65_tap('A');
    q65_key(VK_MENU, 1);
    q65_settle(300);
    q65_drain("alt");

    /* AltGr: the right Alt, an extended key. */
    q65_key_flags(VK_MENU, 0x38, KEYEVENTF_EXTENDEDKEY);
    q65_tap('Q');
    q65_key_flags(VK_MENU, 0x38, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP);
    q65_settle(300);
    q65_drain("altgr");

    q65_key_flags(VK_CONTROL, 0x1D, KEYEVENTF_EXTENDEDKEY);
    q65_tap('B');
    q65_key_flags(VK_CONTROL, 0x1D, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP);
    q65_settle(300);
    q65_drain("rctrl");

    /* A key held: three downs, one up. */
    q65_key('R', 0);
    q65_key('R', 0);
    q65_key('R', 0);
    q65_key('R', 1);
    q65_settle(300);
    q65_drain("repeat");

    /* The keypad's 7, then its Home (the same key with the other VK). */
    q65_key_flags(VK_NUMPAD7, 0x47, 0);
    q65_key_flags(VK_NUMPAD7, 0x47, KEYEVENTF_KEYUP);
    q65_key_flags(VK_HOME, 0x47, 0);
    q65_key_flags(VK_HOME, 0x47, KEYEVENTF_KEYUP);
    q65_key_flags(VK_HOME, 0x47, KEYEVENTF_EXTENDEDKEY);
    q65_key_flags(VK_HOME, 0x47, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP);
    q65_settle(300);
    q65_drain("keypad");

    /* Each lock on, a key, the lock off again. */
    probe_start("locks");
    probe_hex("caps", (WORD) GetKeyState(VK_CAPITAL));
    probe_hex("num", (WORD) GetKeyState(VK_NUMLOCK));
    probe_hex("scroll", (WORD) GetKeyState(VK_SCROLL));
    probe_end();
    q65_lock_tap(VK_CAPITAL);
    q65_tap('C');
    q65_lock_tap(VK_CAPITAL);
    q65_settle(300);
    q65_drain("caps");
    q65_lock_tap(VK_SCROLL);
    q65_tap('C');
    q65_lock_tap(VK_SCROLL);
    q65_settle(300);
    q65_drain("scroll");
    q65_lock_tap(VK_NUMLOCK);
    q65_key_flags(VK_NUMPAD7, 0x47, 0);
    q65_key_flags(VK_NUMPAD7, 0x47, KEYEVENTF_KEYUP);
    q65_lock_tap(VK_NUMLOCK);
    q65_settle(300);
    q65_drain("num");
    probe_start("locks_after");
    probe_hex("caps", (WORD) GetKeyState(VK_CAPITAL));
    probe_hex("num", (WORD) GetKeyState(VK_NUMLOCK));
    probe_hex("scroll", (WORD) GetKeyState(VK_SCROLL));
    probe_end();
}

/* ---- Q65CONI: Paste ---------------------------------------------------------------- */

static void q65_paste(void)
{
    static char saved[256];
    HGLOBAL memory;
    HANDLE data;
    char *text;
    DWORD length = 0;
    int had = 0;

    q65_phase("paste");
    if (!OpenClipboard(NULL)) {
        probe_start("clip");
        probe_str("open", "no");
        probe_end();
        return;
    }
    data = GetClipboardData(CF_TEXT);
    if (data != NULL) {
        text = (char *) GlobalLock(data);
        if (text != NULL) {
            had = 1;
            length = q65_copy_text(saved, 0, sizeof(saved), text);
            GlobalUnlock(data);
        }
    }
    EmptyClipboard();
    memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 16);
    if (memory != NULL) {
        text = (char *) GlobalLock(memory);
        q65_copy_text(text, 0, 16, "aB1\r\nz");
        GlobalUnlock(memory);
        SetClipboardData(CF_TEXT, memory);
    }
    CloseClipboard();
    probe_start("clip");
    probe_u32("had", (DWORD) had);
    probe_end();

    SetConsoleMode(q65_in, 0);
    FlushConsoleInputBuffer(q65_in);
    if (q65_front("paste")) {
        q65_key(VK_MENU, 0);
        q65_tap(VK_SPACE);
        q65_key(VK_MENU, 1);
        q65_settle(400);
        q65_tap('E');
        q65_settle(300);
        q65_tap('P');
        q65_settle(500);
        q65_drain("paste");
    }

    /* What the clipboard held before, or nothing. */
    if (OpenClipboard(NULL)) {
        EmptyClipboard();
        if (had) {
            memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, length + 1);
            if (memory != NULL) {
                text = (char *) GlobalLock(memory);
                q65_copy_text(text, 0, length + 1, saved);
                GlobalUnlock(memory);
                SetClipboardData(CF_TEXT, memory);
            }
        }
        CloseClipboard();
    }
}

/* ---- Q65CONI: the cooked line -------------------------------------------------------- */

static DWORD WINAPI q65_reader(LPVOID unused)
{
    (void) unused;
    SetLastError(Q65_SENTINEL);
    if (q65_line_file) {
        q65_line_answer = ReadFile(q65_in, q65_line, q65_line_size, &q65_line_count, NULL);
    } else {
        q65_line_answer = ReadConsoleA(q65_in, q65_line, q65_line_size, &q65_line_count, NULL);
    }
    q65_line_error = GetLastError();
    return 0;
}

/* A Return written into the input, which ends a cooked read without the
 * window in front. */
static void q65_unblock(void)
{
    INPUT_RECORD records[2];
    DWORD written = 0;
    DWORD i;

    probe_zero(records, sizeof(records));
    for (i = 0; i < 2; i++) {
        records[i].EventType = KEY_EVENT;
        records[i].Event.KeyEvent.bKeyDown = i == 0;
        records[i].Event.KeyEvent.wRepeatCount = 1;
        records[i].Event.KeyEvent.wVirtualKeyCode = VK_RETURN;
        records[i].Event.KeyEvent.wVirtualScanCode = 0x1C;
        records[i].Event.KeyEvent.uChar.AsciiChar = '\r';
    }
    WriteConsoleInputA(q65_in, records, 2, &written);
}

/* A line read by a thread of its own, so that one that never ends cannot hold
 * the program; @p keys runs between the read's start and the wait. */
static void q65_cooked_case(const char *tag, DWORD mode, DWORD size, int file, SHORT row,
                            void (*keys)(void))
{
    HANDLE thread;
    DWORD id = 0;
    DWORD waited;

    if (q65_late(tag)) {
        return;
    }
    SetConsoleMode(q65_in, mode);
    SetConsoleCursorPosition(q65_out, q65_coord(0, row));
    probe_zero(q65_line, sizeof(q65_line));
    q65_line_size = size;
    q65_line_count = 0;
    q65_line_file = file;
    if (!q65_front(tag)) {
        return;
    }
    thread = CreateThread(NULL, 0, q65_reader, NULL, 0, &id);
    if (thread == NULL) {
        return;
    }
    q65_settle(200);
    keys();
    waited = WaitForSingleObject(thread, 3000);
    probe_start("line");
    probe_str("case", tag);
    probe_hex("wait", waited);
    if (waited == WAIT_OBJECT_0) {
        probe_u32("r", (DWORD) q65_line_answer);
        probe_u32("n", q65_line_count);
        q65_chars("c", q65_line, q65_line_count);
        q65_error_value(q65_line_error);
    }
    probe_end();
    q65_row(tag, row);
    if (waited != WAIT_OBJECT_0) {
        /* A reader left blocked would take the next line: end it with one. */
        q65_unblock();
        WaitForSingleObject(thread, 2000);
    }
    CloseHandle(thread);
    FlushConsoleInputBuffer(q65_in);
}

static void q65_keys_limit(void)
{
    DWORD i;

    for (i = 0; i < 130; i++) {
        q65_tap('X');
    }
    q65_tap(VK_RETURN);
}

static void q65_keys_esc(void)
{
    q65_type("abc");
    q65_tap(VK_ESCAPE);
    q65_type("d");
    q65_tap(VK_RETURN);
}

static void q65_keys_tab(void)
{
    q65_type("a");
    q65_tap(VK_TAB);
    q65_type("b");
    q65_tap(VK_RETURN);
}

static void q65_keys_arrows(void)
{
    q65_type("abc");
    q65_key_flags(VK_LEFT, 0x4B, KEYEVENTF_EXTENDEDKEY);
    q65_key_flags(VK_LEFT, 0x4B, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP);
    q65_key_flags(VK_LEFT, 0x4B, KEYEVENTF_EXTENDEDKEY);
    q65_key_flags(VK_LEFT, 0x4B, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP);
    q65_type("x");
    q65_tap(VK_RETURN);
}

static void q65_keys_ctrl_z(void)
{
    q65_key(VK_CONTROL, 0);
    q65_tap('Z');
    q65_key(VK_CONTROL, 1);
    q65_tap(VK_RETURN);
}

static void q65_keys_word(void)
{
    q65_type("abcdefgh");
    q65_tap(VK_RETURN);
}

static void q65_keys_enter(void)
{
    q65_tap(VK_RETURN);
}

static void q65_keys_ctrl_c(void)
{
    q65_type("a");
    q65_key(VK_CONTROL, 0);
    q65_tap('C');
    q65_key(VK_CONTROL, 1);
    q65_type("b");
    q65_tap(VK_RETURN);
}

static void q65_keys_one(void)
{
    q65_type("q");
}

static void q65_cooked(void)
{
    const DWORD cooked = ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT;
    DWORD read = 0;

    q65_phase("cooked");
    FlushConsoleInputBuffer(q65_in);
    q65_cooked_case("limit", cooked, 256, 0, 2, q65_keys_limit);
    q65_cooked_case("esc", cooked, 64, 0, 5, q65_keys_esc);
    q65_cooked_case("tab", cooked, 64, 0, 6, q65_keys_tab);
    q65_cooked_case("arrows", cooked, 64, 0, 7, q65_keys_arrows);
    q65_cooked_case("ctrlz_con", cooked, 64, 0, 8, q65_keys_ctrl_z);
    q65_cooked_case("ctrlz_file", cooked, 64, 1, 9, q65_keys_ctrl_z);
    q65_cooked_case("short", cooked, 3, 0, 10, q65_keys_word);
    /* The rest of that line, read at once. */
    probe_zero(q65_line, sizeof(q65_line));
    SetConsoleMode(q65_in, cooked);
    probe_start("short_rest");
    probe_u32("pending", (DWORD) (WaitForSingleObject(q65_in, 0) == WAIT_OBJECT_0));
    probe_end();
    if (WaitForSingleObject(q65_in, 0) == WAIT_OBJECT_0) {
        ReadConsoleA(q65_in, q65_line, 64, &read, NULL);
        probe_start("short_rest2");
        probe_u32("n", read);
        q65_chars("c", q65_line, read);
        probe_end();
    }
    FlushConsoleInputBuffer(q65_in);
    /* Keys typed before the read starts. */
    SetConsoleMode(q65_in, cooked);
    if (q65_front("ahead")) {
        q65_type("zz");
        q65_settle(300);
    }
    q65_row("ahead_before", 11);
    q65_cooked_case("ahead", cooked, 64, 0, 11, q65_keys_enter);
    q65_cooked_case("echo_off", ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT, 64, 0, 12,
                    q65_keys_word);
    q65_cooked_case("unprocessed", ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT, 64, 0, 13,
                    q65_keys_ctrl_c);
    q65_cooked_case("raw", 0, 64, 0, 14, q65_keys_one);
}

static void q65_waits(void)
{
    q65_phase("waits");
    SetConsoleMode(q65_in, 0);
    FlushConsoleInputBuffer(q65_in);
    probe_start("wait_empty");
    probe_hex("in", WaitForSingleObject(q65_in, 0));
    probe_hex("out", WaitForSingleObject(q65_out, 0));
    probe_end();
    if (q65_front("waits")) {
        q65_tap('W');
        q65_settle(300);
    }
    probe_start("wait_key");
    probe_hex("in", WaitForSingleObject(q65_in, 0));
    probe_end();
    FlushConsoleInputBuffer(q65_in);
}

/* ---- children ------------------------------------------------------------------------ */

static DWORD q65_append(DWORD used, const char *text)
{
    return q65_copy_text(q65_command, used, Q65_COMMAND_CAP, text);
}

static void q65_command_for(DWORD child)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD used = 0;
    int shift;

    used = q65_append(used, "\"");
    used = q65_append(used, q65_cui);
    used = q65_append(used, "\" " Q65_CHILD " ");
    for (shift = 28; shift >= 0 && used + 1 < Q65_COMMAND_CAP; shift -= 4) {
        q65_command[used++] = table[(child >> shift) & 0xF];
    }
    q65_command[used] = '\0';
    q65_append(used, q65_mode);
}

/* A child of the console twin; @p startup NULL for STARTF_USESTDHANDLES. */
static BOOL q65_spawn(const char *tag, DWORD child, DWORD flags, STARTUPINFOA *startup,
                      PROCESS_INFORMATION *process)
{
    STARTUPINFOA plain;
    BOOL started;

    if (startup == NULL) {
        probe_zero(&plain, sizeof(plain));
        plain.cb = sizeof(plain);
        startup = &plain;
    }
    q65_command_for(child);
    probe_zero(process, sizeof(*process));
    q65_arm();
    started = CreateProcessA(q65_cui, q65_command, NULL, NULL, FALSE, flags, NULL, NULL, startup,
                             process);
    probe_start("spawn");
    probe_str("case", tag);
    probe_hex("flags", flags);
    probe_u32("r", (DWORD) started);
    q65_error();
    probe_end();
    return started;
}

static DWORD q65_reap(const char *tag, PROCESS_INFORMATION *process)
{
    DWORD waited = WaitForSingleObject(process->hProcess, Q65_WAIT_MS);
    DWORD code = 0;

    if (waited == WAIT_TIMEOUT) {
        TerminateProcess(process->hProcess, 0xDEAD);
        WaitForSingleObject(process->hProcess, Q65_WAIT_MS);
    }
    GetExitCodeProcess(process->hProcess, &code);
    probe_start("ended");
    probe_str("case", tag);
    probe_u32("late", (DWORD) (waited == WAIT_TIMEOUT));
    probe_hex("code", code);
    probe_end();
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    return code;
}

static void q65_share_open(void)
{
    HANDLE mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, "Q65SHARE");

    if (mapping != NULL) {
        q65_share = (Q65Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
    q65_stop = CreateEventA(NULL, TRUE, FALSE, "Q65STOP");
    q65_go = CreateEventA(NULL, FALSE, FALSE, "Q65GO");
}

static void q65_share_clear(void)
{
    if (q65_share != NULL) {
        probe_zero(q65_share, sizeof(*q65_share));
    }
}

static DWORD q65_share_wait(DWORD done)
{
    DWORD waited = 0;

    while (q65_share != NULL && q65_share->done < done && waited < 5000) {
        Sleep(50);
        waited += 50;
    }
    return q65_share != NULL ? q65_share->done : 0;
}

/* What a child's standard output and console are, in the shared block. */
static void q65_child_stdreport(void)
{
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE opened;
    DWORD mode = 0;
    DWORD written = 0;
    char title[32];

    if (q65_share == NULL) {
        return;
    }
    q65_share->value[0] = (DWORD) (output != NULL && output != INVALID_HANDLE_VALUE);
    q65_share->value[1] = GetFileType(output);
    q65_share->value[2] = (DWORD) GetConsoleMode(output, &mode);
    q65_arm();
    opened = q65_open("CONOUT$");
    q65_share->value[3] = (DWORD) (opened != INVALID_HANDLE_VALUE);
    q65_share->value[4] = GetLastError();
    if (opened != INVALID_HANDLE_VALUE) {
        q65_share->value[5] = (DWORD) WriteConsoleA(opened, "", 0, &written, NULL);
        CloseHandle(opened);
    }
    q65_arm();
    opened = CreateFileA("CON", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                         OPEN_EXISTING, 0, NULL);
    q65_share->value[6] = (DWORD) (opened != INVALID_HANDLE_VALUE);
    q65_share->value[7] = GetLastError();
    if (opened != INVALID_HANDLE_VALUE) {
        CloseHandle(opened);
    }
    probe_zero(title, sizeof(title));
    q65_arm();
    q65_share->value[8] = GetConsoleTitleA(title, sizeof(title));
    q65_share->value[9] = GetLastError();
    q65_copy_text(q65_share->text, 0, sizeof(q65_share->text), title);
    q65_share->done = 1;
}

/* A child with a console of its own says where its window is, then waits. */
static void q65_child_newcon(void)
{
    HWND window;
    RECT rect;
    char title[32];

    probe_zero(title, sizeof(title));
    GetConsoleTitleA(title, sizeof(title));
    if (q65_share != NULL) {
        q65_copy_text(q65_share->text, 0, sizeof(q65_share->text), title);
    }
    SetConsoleTitleA(Q65_CHILD_TITLE);
    Sleep(500);
    window = FindWindowA(NULL, Q65_CHILD_TITLE);
    probe_zero(&rect, sizeof(rect));
    if (window != NULL) {
        GetWindowRect(window, &rect);
    }
    if (q65_share != NULL) {
        q65_share->value[0] = (DWORD) (window != NULL);
        q65_share->value[1] = (DWORD) rect.left;
        q65_share->value[2] = (DWORD) rect.top;
        q65_share->value[3] = (DWORD) rect.right;
        q65_share->value[4] = (DWORD) rect.bottom;
        q65_share->done = 1;
    }
    WaitForSingleObject(q65_stop, Q65_WAIT_MS);
}

static void q65_child_ignore_round(void);

static void q65_child(DWORD child)
{
    DWORD code = Q65_CODE | child;
    HANDLE output;
    DWORD written = 0;

    switch (child) {
    case Q65_SLEEPER:
        WaitForSingleObject(q65_stop, Q65_WAIT_MS);
        break;
    case Q65_STDREPORT:
        q65_child_stdreport();
        break;
    case Q65_DETACH_ALLOC:
        if (q65_share != NULL) {
            q65_arm();
            q65_share->value[0] = (DWORD) AllocConsole();
            q65_share->value[1] = GetLastError();
            q65_share->done = 1;
        }
        q65_child_stdreport();
        FreeConsole();
        break;
    case Q65_NEWCON:
        q65_child_newcon();
        break;
    case Q65_IGNORE_ROUND:
        q65_child_ignore_round();
        break;
    case Q65_WRITER:
        /* Writes once its parent has let go of the console. */
        WaitForSingleObject(q65_go, Q65_WAIT_MS);
        output = q65_open("CONOUT$");
        if (q65_share != NULL) {
            q65_arm();
            q65_share->value[0] = (DWORD) (output != INVALID_HANDLE_VALUE);
            q65_share->value[1] =
                (DWORD) WriteConsoleA(output, "after free\r\n", 12, &written, NULL);
            q65_share->value[2] = GetLastError();
            q65_share->done = 1;
        }
        WaitForSingleObject(q65_stop, Q65_WAIT_MS);
        break;
    default:
        break;
    }
    ExitProcess(code);
}

/* ---- Q65CTRL ---------------------------------------------------------------------- */

static void q65_note(char letter, DWORD event)
{
    if (q65_order_count < sizeof(q65_order) - 1) {
        q65_order[q65_order_count++] = letter;
        q65_order[q65_order_count] = '\0';
    }
    q65_handler_thread = GetCurrentThreadId();
    q65_handler_event = event;
}

static BOOL WINAPI q65_first_handler(DWORD event)
{
    q65_note('1', event);
    return TRUE;
}

static BOOL WINAPI q65_second_handler(DWORD event)
{
    q65_note('2', event);
    return FALSE;
}

static void q65_order_line(const char *tag)
{
    probe_start("handled");
    probe_str("case", tag);
    probe_str("order", q65_order_count != 0 ? q65_order : "-");
    if (q65_order_count != 0) {
        probe_u32("event", q65_handler_event);
        probe_u32("main", (DWORD) (q65_handler_thread == GetCurrentThreadId()));
    }
    probe_end();
    q65_order_count = 0;
    q65_order[0] = '\0';
}

/*
 * The ignoring round, run by a child on a console of its own (run 5: the
 * probe hung right after GenerateConsoleCtrlEvent in it, and TSTRUN ended it).
 * The child does what the probe did: handlers in place, Ctrl+C ignored while
 * the sleeper starts, then heeded again, then a Ctrl+C to its console. It
 * leaves each step's answer in Q65SHARE, `done` counting the steps, so a
 * round that hangs still says how far it got.
 */
static void q65_child_ignore_round(void)
{
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    DWORD code = 0;
    BOOL started;

    if (q65_share == NULL) {
        return;
    }
    SetConsoleCtrlHandler(q65_first_handler, TRUE);
    SetConsoleCtrlHandler(NULL, TRUE);
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    q65_command_for(Q65_SLEEPER);
    probe_zero(&process, sizeof(process));
    q65_arm();
    started = CreateProcessA(q65_cui, q65_command, NULL, NULL, FALSE, 0, NULL, NULL, &startup,
                             &process);
    q65_share->value[1] = GetLastError();
    SetConsoleCtrlHandler(NULL, FALSE);
    q65_share->value[0] = (DWORD) started;
    q65_share->value[2] = process.dwProcessId;
    q65_share->done = 1;
    if (!started) {
        return;
    }
    Sleep(500);
    q65_share->value[3] = (DWORD) GenerateConsoleCtrlEvent(CTRL_C_EVENT, 0);
    q65_share->done = 2;
    q65_share->value[4] = WaitForSingleObject(process.hProcess, 2000);
    q65_share->done = 3;
    SetEvent(q65_stop);
    q65_share->value[5] = (DWORD) (WaitForSingleObject(process.hProcess, Q65_WAIT_MS) ==
                                   WAIT_TIMEOUT);
    GetExitCodeProcess(process.hProcess, &code);
    q65_share->value[6] = code;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    q65_copy_text(q65_share->text, 0, sizeof(q65_share->text),
                  q65_order_count != 0 ? q65_order : "-");
    q65_share->value[7] = q65_handler_event;
    q65_share->value[8] = (DWORD) (q65_handler_thread == GetCurrentThreadId());
    q65_share->done = 4;
}

/*
 * The parent's side of the ignoring round: the runner started on a new
 * console and given Q65_ROUND_MS, then ended with its sleeper if it has not
 * come back; its steps' lines as the round's own were, and the runner's end.
 */
static void q65_ignoring_round(void)
{
    PROCESS_INFORMATION process;
    HANDLE sleeper;
    DWORD waited;
    DWORD code = 0;

    q65_share_clear();
    ResetEvent(q65_stop);
    if (!q65_spawn("ignoring", Q65_IGNORE_ROUND, CREATE_NEW_CONSOLE, NULL, &process)) {
        return;
    }
    waited = WaitForSingleObject(process.hProcess, Q65_ROUND_MS);
    if (waited == WAIT_TIMEOUT) {
        if (q65_share != NULL && q65_share->done >= 1 && q65_share->value[2] != 0) {
            sleeper = OpenProcess(PROCESS_TERMINATE, FALSE, q65_share->value[2]);
            if (sleeper != NULL) {
                TerminateProcess(sleeper, 0xDEAD);
                CloseHandle(sleeper);
            }
        }
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, Q65_WAIT_MS);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("runner");
    probe_u32("hung", (DWORD) (waited == WAIT_TIMEOUT));
    probe_hex("code", code);
    probe_u32("done", q65_share != NULL ? q65_share->done : 0);
    probe_end();
    if (q65_share == NULL || q65_share->done < 1) {
        return;
    }
    probe_start("spawn2");
    probe_str("case", "sleeper");
    probe_u32("r", q65_share->value[0]);
    q65_error_value(q65_share->value[1]);
    probe_end();
    if (q65_share->done >= 2) {
        probe_start("generate");
        probe_u32("r", q65_share->value[3]);
        probe_end();
    }
    if (q65_share->done >= 3) {
        probe_start("child_after");
        probe_hex("wait", q65_share->value[4]);
        probe_end();
    }
    if (q65_share->done >= 4) {
        probe_start("ended");
        probe_str("case", "ignoring");
        probe_u32("late", q65_share->value[5]);
        probe_hex("code", q65_share->value[6]);
        probe_end();
        probe_start("handled");
        probe_str("case", "ignoring");
        probe_str("order", q65_share->text);
        if (q65_share->text[0] != '-') {
            probe_u32("event", q65_share->value[7]);
            probe_u32("main", q65_share->value[8]);
        }
        probe_end();
    }
    ResetEvent(q65_stop);
}

static void q65_ctrl_handlers(void)
{
    INPUT_RECORD record;
    DWORD written = 0;

    q65_phase("handlers");
    q65_arm();
    probe_start("add");
    probe_u32("first", (DWORD) SetConsoleCtrlHandler(q65_first_handler, TRUE));
    probe_u32("second", (DWORD) SetConsoleCtrlHandler(q65_second_handler, TRUE));
    q65_error();
    probe_end();
    q65_arm();
    probe_start("generate");
    probe_u32("r", (DWORD) GenerateConsoleCtrlEvent(CTRL_C_EVENT, 0));
    q65_error();
    probe_end();
    q65_settle(500);
    q65_order_line("generated");

    SetConsoleMode(q65_in, ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT);
    FlushConsoleInputBuffer(q65_in);
    if (q65_front("typed")) {
        q65_key(VK_CONTROL, 0);
        q65_tap('C');
        q65_key(VK_CONTROL, 1);
        q65_settle(500);
    }
    q65_order_line("typed");
    q65_drain("typed");

    probe_zero(&record, sizeof(record));
    record.EventType = KEY_EVENT;
    record.Event.KeyEvent.bKeyDown = TRUE;
    record.Event.KeyEvent.wRepeatCount = 1;
    record.Event.KeyEvent.wVirtualKeyCode = 'C';
    record.Event.KeyEvent.wVirtualScanCode = 0x2E;
    record.Event.KeyEvent.uChar.AsciiChar = 3;
    record.Event.KeyEvent.dwControlKeyState = LEFT_CTRL_PRESSED;
    q65_arm();
    probe_start("written");
    probe_u32("r", (DWORD) WriteConsoleInputA(q65_in, &record, 1, &written));
    probe_u32("n", written);
    q65_error();
    probe_end();
    q65_settle(500);
    q65_order_line("written");
    q65_drain("written");

    q65_arm();
    probe_start("remove");
    probe_u32("second", (DWORD) SetConsoleCtrlHandler(q65_second_handler, FALSE));
    probe_u32("first", (DWORD) SetConsoleCtrlHandler(q65_first_handler, FALSE));
    probe_u32("again", (DWORD) SetConsoleCtrlHandler(q65_first_handler, FALSE));
    q65_error();
    probe_end();
}

/* A child sharing the console, and a Ctrl+C to everyone on it. */
static void q65_ctrl_children(void)
{
    PROCESS_INFORMATION process;

    q65_phase("ctrl_children");
    SetConsoleCtrlHandler(q65_first_handler, TRUE);
    if (!q65_late("ctrl_children")) {
        ResetEvent(q65_stop);
        if (q65_spawn("no_handler", Q65_SLEEPER, 0, NULL, &process)) {
            Sleep(500);
            probe_start("generate");
            probe_u32("r", (DWORD) GenerateConsoleCtrlEvent(CTRL_C_EVENT, 0));
            probe_end();
            probe_start("child_after");
            probe_hex("wait", WaitForSingleObject(process.hProcess, 2000));
            probe_end();
            SetEvent(q65_stop);
            q65_reap("no_handler", &process);
        }
        q65_order_line("no_handler");
    }
    /* The second round's child is started while its parent ignores Ctrl+C: a runner's. */
    if (!q65_late("ignoring")) {
        q65_ignoring_round();
    }
    ResetEvent(q65_stop);
    if (!q65_late("group") &&
        q65_spawn("group", Q65_SLEEPER, CREATE_NEW_PROCESS_GROUP, NULL, &process)) {
        Sleep(500);
        q65_arm();
        probe_start("break");
        probe_u32("r", (DWORD) GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, process.dwProcessId));
        q65_error();
        probe_end();
        probe_start("child_after");
        probe_hex("wait", WaitForSingleObject(process.hProcess, 2000));
        probe_end();
        SetEvent(q65_stop);
        q65_reap("group", &process);
        q65_order_line("group");
    }
    ResetEvent(q65_stop);
    SetConsoleCtrlHandler(q65_first_handler, FALSE);
}

static void q65_report_line(const char *tag)
{
    DWORD done = q65_share_wait(1);

    probe_start("report");
    probe_str("case", tag);
    probe_u32("done", done);
    if (done != 0) {
        probe_u32("std", q65_share->value[0]);
        probe_u32("type", q65_share->value[1]);
        probe_u32("mode_r", q65_share->value[2]);
        probe_u32("conout", q65_share->value[3]);
        q65_error_value(q65_share->value[4]);
        probe_u32("wcon", q65_share->value[5]);
        probe_u32("con", q65_share->value[6]);
    }
    probe_end();
    if (done != 0) {
        probe_start("report2");
        probe_str("case", tag);
        probe_u32("title_r", q65_share->value[8]);
        q65_error_value(q65_share->value[9]);
        q65_chars("t", q65_share->text, (DWORD) lstrlenA(q65_share->text));
        probe_end();
    }
}

/* Children that share the console with no handles given, or have none. */
static void q65_std_children(void)
{
    PROCESS_INFORMATION process;

    q65_phase("std_children");
    q65_share_clear();
    if (q65_spawn("shared", Q65_STDREPORT, 0, NULL, &process)) {
        q65_reap("shared", &process);
        q65_report_line("shared");
    }
    q65_share_clear();
    if (q65_spawn("detached", Q65_STDREPORT, DETACHED_PROCESS, NULL, &process)) {
        q65_reap("detached", &process);
        q65_report_line("detached");
    }
}

/* ---- Q65RISK -------------------------------------------------------------------------- */

static int q65_is_box(HWND window)
{
    char name[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0 && IsWindowVisible(window);
}

static BOOL CALLBACK q65_snapshot_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q65_is_box(window) && q65_seen_count < Q65_SEEN) {
        q65_seen[q65_seen_count++] = window;
    }
    return TRUE;
}

static BOOL CALLBACK q65_watch_one(HWND window, LPARAM parameter)
{
    DWORD index;
    DWORD pid = 0;
    Q65Box *box;

    (void) parameter;
    if (!q65_is_box(window)) {
        return TRUE;
    }
    for (index = 0; index < q65_seen_count; index++) {
        if (q65_seen[index] == window) {
            return TRUE;
        }
    }
    for (index = 0; index < q65_box_count; index++) {
        if (q65_box_windows[index] == window) {
            return TRUE;
        }
    }
    if (q65_box_count >= Q65_BOXES) {
        return TRUE;
    }
    box = &q65_boxes[q65_box_count];
    q65_box_windows[q65_box_count] = window;
    q65_box_count++;
    probe_zero(box, sizeof(*box));
    GetWindowTextA(window, box->title, sizeof(box->title));
    GetWindowThreadProcessId(window, &pid);
    box->whose = pid == GetCurrentProcessId() ? 1 : pid == q65_watch_pid ? 2 : 3;
    return TRUE;
}

/* Closes each new box: WM_CLOSE first, then IDCANCEL and IDOK, a round of
 * 250 ms each. */
static DWORD WINAPI q65_watchdog(LPVOID parameter)
{
    DWORD round = 0;
    DWORD index;
    HWND window;

    (void) parameter;
    while (!q65_watch_stop && round < 40) {
        EnumWindows(q65_watch_one, 0);
        for (index = 0; index < q65_box_count; index++) {
            window = q65_box_windows[index];
            if (window == NULL) {
                continue;
            }
            if (!IsWindow(window)) {
                q65_box_windows[index] = NULL;
                continue;
            }
            q65_boxes[index].round++;
            if (q65_boxes[index].round == 1) {
                PostMessageA(window, WM_CLOSE, 0, 0);
            } else if (q65_boxes[index].round == 2) {
                PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
            } else {
                PostMessageA(window, WM_COMMAND, IDOK, 0);
            }
        }
        Sleep(250);
        round++;
    }
    return 0;
}

static HANDLE q65_watch_start(void)
{
    DWORD id;

    q65_seen_count = 0;
    q65_box_count = 0;
    EnumWindows(q65_snapshot_one, 0);
    q65_watch_pid = 0;
    q65_watch_stop = 0;
    return CreateThread(NULL, 0, q65_watchdog, NULL, 0, &id);
}

static void q65_watch_end(HANDLE thread)
{
    DWORD index;

    q65_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    for (index = 0; index < q65_box_count; index++) {
        probe_start("box");
        probe_u32("n", index);
        probe_u32("whose", q65_boxes[index].whose);
        probe_u32("closes", q65_boxes[index].round);
        probe_u32("gone", (DWORD) (q65_box_windows[index] == NULL));
        probe_str("t", q65_boxes[index].title);
        probe_end();
    }
}

/* A console child's window: where it was, its title, and what is left of it
 * once the child is gone; @p close sends it WM_CLOSE while the child runs. */
static void q65_new_console(const char *tag, DWORD flags, int close)
{
    PROCESS_INFORMATION process;
    HANDLE watch;
    HWND window;
    DWORD done;
    char title[32];

    if (q65_late(tag)) {
        return;
    }
    q65_share_clear();
    ResetEvent(q65_stop);
    watch = q65_watch_start();
    if (!q65_spawn(tag, Q65_NEWCON, flags, NULL, &process)) {
        q65_watch_end(watch);
        return;
    }
    q65_watch_pid = process.dwProcessId;
    done = q65_share_wait(1);
    probe_start("newcon");
    probe_str("case", tag);
    probe_u32("done", done);
    if (done != 0) {
        probe_u32("found", q65_share->value[0]);
        q65_chars("t", q65_share->text, (DWORD) lstrlenA(q65_share->text));
    }
    probe_end();
    if (done != 0 && q65_share->value[0] != 0) {
        /* Where Windows 95 put it: a line of its own. */
        probe_start("newcon_r");
        probe_s32("l", (long) q65_share->value[1]);
        probe_s32("t", (long) q65_share->value[2]);
        probe_s32("r", (long) q65_share->value[3]);
        probe_s32("b", (long) q65_share->value[4]);
        probe_end();
    }
    window = FindWindowA(NULL, Q65_CHILD_TITLE);
    if (close && window != NULL) {
        q65_arm();
        probe_start("close");
        probe_u32("post", (DWORD) PostMessageA(window, WM_CLOSE, 0, 0));
        q65_error();
        probe_end();
        Sleep(1500);
        probe_start("close_after");
        probe_hex("child", WaitForSingleObject(process.hProcess, 0));
        probe_u32("window", (DWORD) IsWindow(window));
        probe_end();
    }
    SetEvent(q65_stop);
    q65_reap(tag, &process);
    Sleep(500);
    probe_start("left");
    probe_str("case", tag);
    probe_u32("window", (DWORD) (window != NULL && IsWindow(window)));
    if (window != NULL && IsWindow(window)) {
        probe_zero(title, sizeof(title));
        GetWindowTextA(window, title, sizeof(title));
        q65_chars("t", title, (DWORD) lstrlenA(title));
        probe_u32("vis", (DWORD) (IsWindowVisible(window) != 0));
    }
    probe_end();
    if (window != NULL && IsWindow(window)) {
        PostMessageA(window, WM_CLOSE, 0, 0);
        Sleep(500);
        probe_start("left_closed");
        probe_u32("window", (DWORD) IsWindow(window));
        probe_end();
    }
    q65_watch_end(watch);
    ResetEvent(q65_stop);
}

static void q65_risky_before_console(void)
{
    q65_phase("no_console");
    /* A console program started by a windowed one that has no console. */
    q65_new_console("gui_parent", 0, 0);
}

static void q65_risky(void)
{
    PROCESS_INFORMATION process;
    HANDLE watch;
    DWORD done;

    q65_phase("children");
    q65_new_console("new_console", CREATE_NEW_CONSOLE, 0);
    q65_new_console("close_live", CREATE_NEW_CONSOLE, 1);
    if (!q65_late("both")) {
        if (q65_spawn("both", Q65_NEWCON, CREATE_NEW_CONSOLE | DETACHED_PROCESS, NULL,
                      &process)) {
            SetEvent(q65_stop);
            q65_reap("both", &process);
            ResetEvent(q65_stop);
        }
    }
    if (!q65_late("detach_alloc")) {
        q65_share_clear();
        watch = q65_watch_start();
        if (q65_spawn("detach_alloc", Q65_DETACH_ALLOC, DETACHED_PROCESS, NULL, &process)) {
            q65_watch_pid = process.dwProcessId;
            done = q65_share_wait(1);
            probe_start("alloc_child");
            probe_u32("done", done);
            if (done != 0) {
                probe_u32("r", q65_share->value[0]);
                q65_error_value(q65_share->value[1]);
            }
            probe_end();
            q65_reap("detach_alloc", &process);
        }
        q65_watch_end(watch);
    }

    /* FreeConsole while a child still uses the console. */
    q65_phase("free_shared");
    if (q65_late("free_shared")) {
        return;
    }
    q65_share_clear();
    ResetEvent(q65_stop);
    if (q65_spawn("writer", Q65_WRITER, 0, NULL, &process)) {
        Sleep(500);
        q65_arm();
        probe_start("free");
        probe_u32("r", (DWORD) FreeConsole());
        q65_error();
        Sleep(300);
        probe_u32("window", (DWORD) IsWindow(q65_window));
        probe_end();
        SetEvent(q65_go);
        done = q65_share_wait(1);
        probe_start("writer");
        probe_u32("done", done);
        if (done != 0) {
            probe_u32("open", q65_share->value[0]);
            probe_u32("write", q65_share->value[1]);
            q65_error_value(q65_share->value[2]);
        }
        probe_end();
        SetEvent(q65_stop);
        q65_reap("writer", &process);
        Sleep(500);
        probe_start("after_last");
        probe_u32("window", (DWORD) IsWindow(q65_window));
        probe_end();
        ResetEvent(q65_stop);
    }
}

/* ---- the entry -------------------------------------------------------------------- */

void w95t_entry(void)
{
    probe_no_fault_box();
    if (probe_has_argument(Q65_CTRL_WORD)) {
        q65_id = Q65_CTRL_ID;
        q65_mode = " " Q65_CTRL_WORD;
        q65_kind = 1;
    } else if (probe_has_argument(Q65_RISKY)) {
        q65_id = Q65_RISK_ID;
        q65_mode = " " Q65_RISKY;
        q65_kind = 2;
    }
    probe_begin(q65_id);
    GetModuleFileNameA(NULL, q65_path, MAX_PATH);
    q65_beside(q65_cui, "Q65CUI.EXE");
    q65_share_open();
    if (probe_has_argument(Q65_CHILD)) {
        q65_child(probe_argument_hex(Q65_CHILD));
    }
    probe_check(q65_share != NULL && q65_stop != NULL && q65_go != NULL, "shared");
    q65_started = GetTickCount();
    if (q65_kind == 2) {
        q65_risky_before_console();
    }
    if (q65_alloc()) {
        if (q65_kind == 0) {
            q65_keys();
            q65_paste();
            q65_cooked();
            q65_waits();
        } else if (q65_kind == 1) {
            q65_ctrl_handlers();
            q65_ctrl_children();
            q65_std_children();
        } else {
            q65_risky();
        }
        FreeConsole();
    }
    probe_finish();
}
