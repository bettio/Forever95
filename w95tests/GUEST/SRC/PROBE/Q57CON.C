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
 * A console of its own: what the console calls answer on Windows 95, and
 * what the console window looks like.
 *
 * A windowed program, so that it starts with no console: TSTRUN's runs its
 * output into a file, and a console program would share TSTRUN's. It makes
 * one with AllocConsole, after keeping its standard handles: whether
 * AllocConsole replaces them is recorded, and they are put back so that the
 * trace keeps going to TSTRUN's file. The console is reached through
 * CONOUT$ and CONIN$.
 *
 *   - alloc: AllocConsole, twice, and the standard handles around it;
 *   - modes: both handles' modes, set and read back;
 *   - buffer: the screen buffer's size, window, attributes and cursor, a
 *     cursor moved, the largest window;
 *   - write: WriteConsoleA and WriteFile with control characters, where the
 *     cursor ends, the characters and attributes read back, filling,
 *     scrolling a rectangle, a block written as cells;
 *   - title: the title set, and read into buffers of several sizes;
 *   - input: keys from keybd_event as the console's input records, raw;
 *   - cooked: a line typed with a Backspace, read by ReadConsoleA from a
 *     thread of its own, so that a line that never ends cannot hold the
 *     program;
 *   - ctrl: SetConsoleCtrlHandler's answers;
 *   - free: FreeConsole, twice, and the console handles after it.
 * The window is photographed four times (K01-K04: fresh, with text, its
 * system menu open, after the typed line), its process's windows listed by
 * PROBESH; the pictures stay in the guest.
 */

#include "PROBEPX.H"
#include "PROBESH.H"

#define Q57_ID "Q57CON"
#define Q57_SENTINEL 0x5757
#define Q57_TITLE "Q57 console"
#define Q57_RECORDS 24
#define Q57_LINE 64

static HANDLE q57_out = INVALID_HANDLE_VALUE;
static HANDLE q57_in = INVALID_HANDLE_VALUE;
static HWND q57_window;
static DWORD q57_window_pid;
static char q57_text[128];
static char q57_field[32];
static INPUT_RECORD q57_records[Q57_RECORDS];
static char q57_line[Q57_LINE];
static DWORD q57_line_count;
static BOOL q57_line_answer;
static DWORD q57_line_error;

/* ---- helpers --------------------------------------------------------------- */

static void q57_arm(void)
{
    SetLastError(Q57_SENTINEL);
}

static void q57_error(void)
{
    DWORD error = GetLastError();

    if (error == Q57_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void q57_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

/* Up to 22 characters, control characters shown as '~', cut at length. */
static void q57_chars(const char *key, const char *text, DWORD length)
{
    DWORD i;

    for (i = 0; i < length && i < 22; i++) {
        BYTE c = (BYTE) text[i];

        q57_field[i] = (char) (c < 32 ? '~' : c);
    }
    q57_field[i] = '\0';
    probe_str(key, i != 0 ? q57_field : "-");
}

static COORD q57_coord(SHORT x, SHORT y)
{
    COORD at;

    at.X = x;
    at.Y = y;
    return at;
}

static void q57_cursor(const char *tag)
{
    CONSOLE_SCREEN_BUFFER_INFO info;

    probe_zero(&info, sizeof(info));
    GetConsoleScreenBufferInfo(q57_out, &info);
    probe_start("cursor");
    probe_str("after", tag);
    probe_point("at", info.dwCursorPosition.X, info.dwCursorPosition.Y);
    probe_end();
}

/* Row @p row from column 0, as characters and as an attribute checksum. */
static void q57_row(const char *tag, SHORT row, DWORD width)
{
    WORD attributes[80];
    DWORD count = 0;
    DWORD attribute_count = 0;

    probe_zero(q57_text, sizeof(q57_text));
    probe_zero(attributes, sizeof(attributes));
    q57_arm();
    ReadConsoleOutputCharacterA(q57_out, q57_text, width, q57_coord(0, row), &count);
    ReadConsoleOutputAttribute(q57_out, attributes, width, q57_coord(0, row), &attribute_count);
    probe_start("row");
    probe_str("t", tag);
    probe_u32("y", (DWORD) row);
    probe_u32("n", count);
    q57_chars("c", q57_text, count);
    probe_hex("a0", attributes[0]);
    probe_hex("acrc", probe_crc32(0, attributes, attribute_count * sizeof(WORD)));
    q57_error();
    probe_end();
}

static void q57_shot(const char *name, const char *what)
{
    probe_start("state");
    probe_str("f", name);
    probe_str("what", what);
    probe_end();
    probe_shot(name, q57_window_pid);
}

/* The console window by its title, placed at 40,40 and brought forward. */
static void q57_find_window(void)
{
    RECT rect;

    q57_window = FindWindowA(NULL, Q57_TITLE);
    q57_window_pid = 0;
    probe_start("window");
    probe_set("w", q57_window);
    if (q57_window != NULL) {
        char name[32];

        GetWindowThreadProcessId(q57_window, &q57_window_pid);
        name[0] = '\0';
        GetClassNameA(q57_window, name, sizeof(name));
        probe_str("class", name);
        probe_u32("own", (DWORD) (q57_window_pid == GetCurrentProcessId()));
        SetWindowPos(q57_window, NULL, 40, 40, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
        SetForegroundWindow(q57_window);
        GetWindowRect(q57_window, &rect);
        probe_rect("r", &rect);
    }
    probe_end();
}

static int q57_window_in_front(void)
{
    return q57_window != NULL && GetForegroundWindow() == q57_window;
}

static void q57_key(BYTE vk, int up)
{
    BYTE scan = (BYTE) MapVirtualKeyA(vk, 0);
    DWORD flags = up ? KEYEVENTF_KEYUP : 0;

    if (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN) {
        flags |= KEYEVENTF_EXTENDEDKEY;
    }
    keybd_event(vk, scan, flags, 0);
}

static void q57_tap(BYTE vk)
{
    q57_key(vk, 0);
    q57_key(vk, 1);
}

/* Lets the console's own machinery take the keys just sent. */
static void q57_settle(DWORD ms)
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

/* ---- alloc ----------------------------------------------------------------------- */

static int q57_alloc(void)
{
    HANDLE in_before = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE out_before = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE err_before = GetStdHandle(STD_ERROR_HANDLE);
    HANDLE in_after;
    HANDLE out_after;
    HANDLE err_after;
    BOOL answer;
    DWORD error;
    BOOL second;
    DWORD second_error;

    q57_phase("alloc");
    q57_arm();
    answer = AllocConsole();
    error = GetLastError();
    in_after = GetStdHandle(STD_INPUT_HANDLE);
    out_after = GetStdHandle(STD_OUTPUT_HANDLE);
    err_after = GetStdHandle(STD_ERROR_HANDLE);
    SetStdHandle(STD_INPUT_HANDLE, in_before);
    SetStdHandle(STD_OUTPUT_HANDLE, out_before);
    SetStdHandle(STD_ERROR_HANDLE, err_before);
    q57_arm();
    second = AllocConsole();
    second_error = GetLastError();
    SetStdHandle(STD_INPUT_HANDLE, in_before);
    SetStdHandle(STD_OUTPUT_HANDLE, out_before);
    SetStdHandle(STD_ERROR_HANDLE, err_before);

    probe_start("alloc");
    probe_u32("r", (DWORD) answer);
    probe_hex("err", error == Q57_SENTINEL ? 0xFFFF : error);
    probe_u32("in_chg", (DWORD) (in_after != in_before));
    probe_u32("out_chg", (DWORD) (out_after != out_before));
    probe_u32("err_chg", (DWORD) (err_after != err_before));
    probe_u32("again", (DWORD) second);
    probe_hex("again_err", second_error == Q57_SENTINEL ? 0xFFFF : second_error);
    probe_end();
    if (!answer) {
        return 0;
    }

    q57_arm();
    q57_out = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    probe_start("open");
    probe_str("f", "CONOUT$");
    probe_u32("ok", (DWORD) (q57_out != INVALID_HANDLE_VALUE));
    q57_error();
    probe_u32("type", GetFileType(q57_out));
    probe_end();
    q57_arm();
    q57_in = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    probe_start("open");
    probe_str("f", "CONIN$");
    probe_u32("ok", (DWORD) (q57_in != INVALID_HANDLE_VALUE));
    q57_error();
    probe_u32("type", GetFileType(q57_in));
    probe_end();
    return q57_out != INVALID_HANDLE_VALUE && q57_in != INVALID_HANDLE_VALUE;
}

/* ---- modes, buffer, title ------------------------------------------------------------ */

static void q57_mode_set(const char *tag, HANDLE handle, DWORD mode)
{
    DWORD back = 0xFFFF;
    BOOL answer;

    q57_arm();
    answer = SetConsoleMode(handle, mode);
    probe_start("setmode");
    probe_str("case", tag);
    probe_hex("mode", mode);
    probe_u32("r", (DWORD) answer);
    q57_error();
    GetConsoleMode(handle, &back);
    probe_hex("back", back);
    probe_end();
}

static void q57_modes(void)
{
    DWORD in_mode = 0xFFFF;
    DWORD out_mode = 0xFFFF;
    DWORD file_mode = 0xFFFF;

    q57_phase("modes");
    probe_start("mode");
    probe_u32("in_r", (DWORD) GetConsoleMode(q57_in, &in_mode));
    probe_hex("in", in_mode);
    probe_u32("out_r", (DWORD) GetConsoleMode(q57_out, &out_mode));
    probe_hex("out", out_mode);
    q57_arm();
    probe_u32("file_r", (DWORD) GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &file_mode));
    q57_error();
    probe_end();
    q57_mode_set("in_raw", q57_in, 0);
    q57_mode_set("in_line", q57_in, ENABLE_LINE_INPUT);
    q57_mode_set("in_echo_only", q57_in, ENABLE_ECHO_INPUT);
    q57_mode_set("in_bad", q57_in, 0x80);
    q57_mode_set("in_back", q57_in, in_mode);
    q57_mode_set("out_none", q57_out, 0);
    q57_mode_set("out_back", q57_out, out_mode);
}

static void q57_buffer(void)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    CONSOLE_CURSOR_INFO cursor;
    COORD largest;

    q57_phase("buffer");
    probe_zero(&info, sizeof(info));
    q57_arm();
    probe_start("sbinfo");
    probe_u32("r", (DWORD) GetConsoleScreenBufferInfo(q57_out, &info));
    q57_error();
    probe_point("size", info.dwSize.X, info.dwSize.Y);
    probe_point("cur", info.dwCursorPosition.X, info.dwCursorPosition.Y);
    probe_hex("attr", info.wAttributes);
    probe_end();
    probe_start("sbwin");
    probe_point("lt", info.srWindow.Left, info.srWindow.Top);
    probe_point("rb", info.srWindow.Right, info.srWindow.Bottom);
    probe_point("max", info.dwMaximumWindowSize.X, info.dwMaximumWindowSize.Y);
    probe_end();
    probe_zero(&cursor, sizeof(cursor));
    probe_start("curinfo");
    probe_u32("r", (DWORD) GetConsoleCursorInfo(q57_out, &cursor));
    probe_u32("size", cursor.dwSize);
    probe_u32("visible", (DWORD) cursor.bVisible);
    probe_end();
    q57_arm();
    probe_start("setcur");
    probe_u32("r", (DWORD) SetConsoleCursorPosition(q57_out, q57_coord(10, 5)));
    q57_error();
    probe_u32("off", (DWORD) SetConsoleCursorPosition(q57_out, q57_coord(500, 500)));
    probe_end();
    q57_cursor("setcur");
    SetConsoleCursorPosition(q57_out, q57_coord(0, 0));
    largest = GetLargestConsoleWindowSize(q57_out);
    probe_start("largest");
    probe_point("xy", largest.X, largest.Y);
    probe_end();
}

static void q57_title(void)
{
    static const DWORD sizes[4] = {64, 12, 11, 1};
    DWORD i;

    q57_phase("title");
    probe_zero(q57_text, sizeof(q57_text));
    probe_start("gettitle0");
    probe_u32("r", GetConsoleTitleA(q57_text, sizeof(q57_text)));
    q57_chars("t", q57_text, (DWORD) lstrlenA(q57_text));
    probe_end();
    q57_arm();
    probe_start("settitle");
    probe_u32("r", (DWORD) SetConsoleTitleA(Q57_TITLE));
    q57_error();
    probe_end();
    for (i = 0; i < 4; i++) {
        DWORD answer;

        probe_zero(q57_text, sizeof(q57_text));
        q57_arm();
        answer = GetConsoleTitleA(q57_text, sizes[i]);
        probe_start("gettitle");
        probe_u32("size", sizes[i]);
        probe_u32("r", answer);
        q57_chars("t", q57_text, (DWORD) lstrlenA(q57_text));
        q57_error();
        probe_end();
    }
    /* The window takes the new title on its own time. */
    q57_settle(500);
}

/* ---- writing --------------------------------------------------------------------- */

static void q57_write(void)
{
    static const char text1[] = "Hello\r\nTab\there\a!\bX\r\n";
    static const char text2[] = "Written by WriteFile\nLF only\r\n";
    CHAR_INFO cells[8];
    SMALL_RECT region;
    SMALL_RECT clip;
    CHAR_INFO fill;
    DWORD written = 0;
    DWORD i;

    q57_phase("write");
    SetConsoleCursorPosition(q57_out, q57_coord(0, 0));
    q57_arm();
    probe_start("wcon");
    probe_u32("r", (DWORD) WriteConsoleA(q57_out, text1, sizeof(text1) - 1, &written, NULL));
    probe_u32("n", written);
    q57_error();
    probe_end();
    q57_cursor("wcon");
    written = 0;
    q57_arm();
    probe_start("wfile");
    probe_u32("r", (DWORD) WriteFile(q57_out, text2, sizeof(text2) - 1, &written, NULL));
    probe_u32("n", written);
    q57_error();
    probe_end();
    q57_cursor("wfile");
    for (i = 0; i < 5; i++) {
        q57_row("text", (SHORT) i, 24);
    }

    written = 0;
    probe_start("fill");
    probe_u32("cr", (DWORD) FillConsoleOutputCharacterA(q57_out, '#', 30, q57_coord(5, 8),
                                                        &written));
    probe_u32("cn", written);
    written = 0;
    probe_u32("ar", (DWORD) FillConsoleOutputAttribute(q57_out, 0x1F, 30, q57_coord(5, 8),
                                                       &written));
    probe_u32("an", written);
    written = 0;
    probe_u32("wrap_n", (DWORD) FillConsoleOutputCharacterA(q57_out, '=', 10,
                                                            q57_coord(75, 9), &written));
    probe_u32("wrap", written);
    probe_end();
    q57_row("fill", 8, 40);
    q57_row("wrap9", 9, 80);
    q57_row("wrap10", 10, 10);

    region.Left = 0;
    region.Top = 0;
    region.Right = 19;
    region.Bottom = 2;
    fill.Char.AsciiChar = '.';
    fill.Attributes = 0x07;
    q57_arm();
    probe_start("scroll");
    probe_u32("r", (DWORD) ScrollConsoleScreenBuffer(q57_out, &region, NULL, q57_coord(0, 12),
                                                     &fill));
    q57_error();
    probe_end();
    q57_row("scroll0", 0, 24);
    q57_row("scroll12", 12, 24);
    q57_row("scroll13", 13, 24);
    region.Left = 0;
    region.Top = 12;
    region.Right = 19;
    region.Bottom = 14;
    clip.Left = 0;
    clip.Top = 12;
    clip.Right = 9;
    clip.Bottom = 20;
    probe_start("scrollclip");
    probe_u32("r", (DWORD) ScrollConsoleScreenBuffer(q57_out, &region, &clip, q57_coord(4, 13),
                                                     &fill));
    probe_end();
    q57_row("clip12", 12, 24);
    q57_row("clip13", 13, 24);

    for (i = 0; i < 8; i++) {
        cells[i].Char.AsciiChar = (CHAR) ('a' + i);
        cells[i].Attributes = (WORD) (0x20 + i);
    }
    region.Left = 50;
    region.Top = 1;
    region.Right = 53;
    region.Bottom = 2;
    q57_arm();
    probe_start("cells");
    probe_u32("r", (DWORD) WriteConsoleOutputA(q57_out, cells, q57_coord(4, 2),
                                               q57_coord(0, 0), &region));
    q57_error();
    probe_point("lt", region.Left, region.Top);
    probe_point("rb", region.Right, region.Bottom);
    probe_end();
    q57_row("cells1", 1, 56);
    q57_row("cells2", 2, 56);
}

/* ---- input ------------------------------------------------------------------------- */

static void q57_record(DWORD index, const INPUT_RECORD *record)
{
    probe_start("rec");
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
    }
    probe_end();
}

static void q57_input(void)
{
    DWORD count = 0;
    DWORD peeked = 0;
    DWORD read = 0;
    DWORD i;

    q57_phase("input");
    SetConsoleMode(q57_in, 0);
    FlushConsoleInputBuffer(q57_in);
    q57_find_window();
    q57_settle(300);
    probe_start("front");
    probe_u32("yes", (DWORD) q57_window_in_front());
    probe_end();
    if (!q57_window_in_front()) {
        return;
    }
    q57_tap('A');
    q57_key(VK_SHIFT, 0);
    q57_tap('B');
    q57_key(VK_SHIFT, 1);
    q57_tap(VK_F1);
    q57_tap(VK_LEFT);
    q57_key(VK_CONTROL, 0);
    q57_tap('C');
    q57_key(VK_CONTROL, 1);
    q57_settle(400);
    probe_start("events");
    probe_u32("r", (DWORD) GetNumberOfConsoleInputEvents(q57_in, &count));
    probe_u32("n", count);
    probe_u32("pr", (DWORD) PeekConsoleInputA(q57_in, q57_records, 2, &peeked));
    probe_u32("pn", peeked);
    probe_end();
    if (count == 0) {
        return;
    }
    probe_zero(q57_records, sizeof(q57_records));
    probe_start("read");
    probe_u32("r", (DWORD) ReadConsoleInputA(q57_in, q57_records, Q57_RECORDS, &read));
    probe_u32("n", read);
    probe_end();
    for (i = 0; i < read && i < Q57_RECORDS; i++) {
        q57_record(i, &q57_records[i]);
    }
    count = 0;
    GetNumberOfConsoleInputEvents(q57_in, &count);
    probe_start("left");
    probe_u32("n", count);
    probe_u32("flush", (DWORD) FlushConsoleInputBuffer(q57_in));
    probe_end();
}

static DWORD WINAPI q57_reader(LPVOID unused)
{
    (void) unused;
    SetLastError(Q57_SENTINEL);
    q57_line_answer = ReadConsoleA(q57_in, q57_line, Q57_LINE - 1, &q57_line_count, NULL);
    q57_line_error = GetLastError();
    return 0;
}

static void q57_cooked(void)
{
    HANDLE thread;
    DWORD id = 0;
    DWORD waited;

    q57_phase("cooked");
    SetConsoleMode(q57_in, ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT);
    FlushConsoleInputBuffer(q57_in);
    SetConsoleCursorPosition(q57_out, q57_coord(0, 16));
    probe_zero(q57_line, sizeof(q57_line));
    thread = CreateThread(NULL, 0, q57_reader, NULL, 0, &id);
    probe_check(thread != NULL, "reader");
    if (thread == NULL) {
        return;
    }
    if (q57_window != NULL) {
        SetForegroundWindow(q57_window);
    }
    q57_settle(300);
    if (q57_window_in_front()) {
        q57_tap('A');
        q57_tap('B');
        q57_tap('C');
        q57_tap(VK_BACK);
        q57_tap('D');
        q57_tap(VK_RETURN);
    }
    waited = WaitForSingleObject(thread, 3000);
    probe_start("line");
    probe_hex("wait", waited);
    if (waited == WAIT_OBJECT_0) {
        probe_u32("r", (DWORD) q57_line_answer);
        probe_u32("n", q57_line_count);
        q57_chars("c", q57_line, q57_line_count);
        probe_str("err", q57_line_error == Q57_SENTINEL ? "kept" : "set");
    }
    probe_end();
    q57_cursor("line");
    q57_row("echo", 16, 24);
    if (waited != WAIT_OBJECT_0) {
        /* The reader is left blocked; the process's end takes it. */
        probe_start("reader");
        probe_str("left", "blocked");
        probe_end();
    }
    CloseHandle(thread);
}

/* ---- control handlers and the end ---------------------------------------------------- */

static BOOL WINAPI q57_handler(DWORD event)
{
    (void) event;
    return FALSE;
}

static void q57_ctrl(void)
{
    q57_phase("ctrl");
    probe_start("ctrlh");
    q57_arm();
    probe_u32("add", (DWORD) SetConsoleCtrlHandler(q57_handler, TRUE));
    q57_error();
    probe_u32("ignore", (DWORD) SetConsoleCtrlHandler(NULL, TRUE));
    probe_u32("unignore", (DWORD) SetConsoleCtrlHandler(NULL, FALSE));
    probe_u32("remove", (DWORD) SetConsoleCtrlHandler(q57_handler, FALSE));
    probe_u32("remove2", (DWORD) SetConsoleCtrlHandler(q57_handler, FALSE));
    probe_end();
}

static void q57_free(void)
{
    DWORD written = 0;
    DWORD mode = 0;

    q57_phase("free");
    q57_arm();
    probe_start("freecon");
    probe_u32("r", (DWORD) FreeConsole());
    q57_error();
    q57_arm();
    probe_u32("again", (DWORD) FreeConsole());
    q57_error();
    probe_end();
    q57_arm();
    probe_start("after");
    probe_u32("write", (DWORD) WriteConsoleA(q57_out, "x", 1, &written, NULL));
    q57_error();
    probe_u32("mode", (DWORD) GetConsoleMode(q57_in, &mode));
    probe_u32("window", (DWORD) IsWindow(q57_window));
    probe_end();
    CloseHandle(q57_out);
    CloseHandle(q57_in);
}

void w95t_entry(void)
{
    probe_no_fault_box();
    probe_begin(Q57_ID);
    probe_env("start");
    if (q57_alloc()) {
        q57_modes();
        q57_buffer();
        q57_title();
        q57_find_window();
        q57_settle(300);
        q57_shot("K01", "fresh");
        q57_write();
        q57_settle(300);
        q57_shot("K02", "text");
        if (q57_window_in_front()) {
            q57_key(VK_MENU, 0);
            q57_tap(VK_SPACE);
            q57_key(VK_MENU, 1);
            q57_settle(500);
            q57_shot("K03", "system_menu");
            q57_tap(VK_ESCAPE);
            q57_settle(300);
        }
        q57_input();
        q57_cooked();
        q57_settle(300);
        q57_shot("K04", "line");
        q57_ctrl();
        q57_free();
    }
    probe_env("end");
    probe_finish();
}
