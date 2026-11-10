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
 * A console's screen and window, beyond Q57CON: the console font's glyphs
 * and colours as pictures, and what the output and buffer calls do at their
 * edges.
 *
 * A windowed program, as Q57CON, so that it starts with no console: it makes
 * one with AllocConsole, puts its standard handles back so that the trace
 * keeps going to TSTRUN's file, and reaches the console through CONOUT$,
 * CONIN$ and "CON".
 *
 *   - none: the console calls with no console, and on TSTRUN's file;
 *   - alloc: AllocConsole, and "CON" opened both ways;
 *   - window: FindWindowA right after the title is set, the window's own
 *     place and thread, then moved to 40,40 and brought forward;
 *   - consts: code pages, mouse buttons, the largest window;
 *   - glyphs: all 256 bytes at attribute 7 and a swatch of every attribute,
 *     photographed with the window at an even and at an odd x (K05, K06);
 *   - cursor: sizes 1, 25, 50 and 100 photographed (K07-K10), and the sizes
 *     refused;
 *   - output: a backspace at column 0, a tab over text, the wrap at column
 *     79, a newline on the last row and the row it brings in, output mode 0;
 *   - buffer: attributes above 0xFF, fills and reads off the buffer, three
 *     more clipped scrolls;
 *   - calls: the cursor's bounds, SetConsoleScreenBufferSize,
 *     SetConsoleWindowInfo, and a second buffer made active (K11);
 *   - title: a long one, a buffer of 0, and the window's own text;
 *   - toolbar: turned off from the system menu (K12) and back;
 *   - edit: the system menu's Edit submenu open (K13);
 *   - fonts: the toolbar's font list dropped down (K14), and its style.
 * The caret blink time is set long while the pictures are taken, so that the
 * cursor is caught shown, and put back. The pictures stay in the guest.
 */

#include "PROBEPX.H"
#include "PROBESH.H"

#define Q64_ID "Q64CON"
#define Q64_SENTINEL 0x6464
#define Q64_TITLE "Q64 console"
#define Q64_DEADLINE_MS 40000
/* The child that makes the wide write, and how long it is given. */
#define Q64_WIDE "/wide"
#define Q64_WIDE_MS 5000
#define Q64_CODE 0x64000000UL

static HANDLE q64_out = INVALID_HANDLE_VALUE;
static HANDLE q64_in = INVALID_HANDLE_VALUE;
static HWND q64_window;
static DWORD q64_window_pid;
static DWORD q64_started;
static UINT q64_blink;
static char q64_text[600];
static char q64_field[32];
static CHAR_INFO q64_cells[16 * 16];
static HWND q64_combo;
static char q64_cui[MAX_PATH];
static char q64_command[MAX_PATH + 16];

/* ---- helpers --------------------------------------------------------------- */

static void q64_arm(void)
{
    SetLastError(Q64_SENTINEL);
}

static void q64_error(void)
{
    DWORD error = GetLastError();

    if (error == Q64_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void q64_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static int q64_late(const char *phase)
{
    if (GetTickCount() - q64_started < Q64_DEADLINE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

/* Up to 22 characters, control characters as '~' and high ones as '^'. */
static void q64_chars(const char *key, const char *text, DWORD length)
{
    DWORD i;

    for (i = 0; i < length && i < 22; i++) {
        BYTE c = (BYTE) text[i];

        q64_field[i] = (char) (c < 32 ? '~' : c >= 128 ? '^' : c);
    }
    q64_field[i] = '\0';
    probe_str(key, i != 0 ? q64_field : "-");
}

static COORD q64_coord(SHORT x, SHORT y)
{
    COORD at;

    at.X = x;
    at.Y = y;
    return at;
}

static SMALL_RECT q64_rect(SHORT left, SHORT top, SHORT right, SHORT bottom)
{
    SMALL_RECT rect;

    rect.Left = left;
    rect.Top = top;
    rect.Right = right;
    rect.Bottom = bottom;
    return rect;
}

static void q64_cursor(const char *tag)
{
    CONSOLE_SCREEN_BUFFER_INFO info;

    probe_zero(&info, sizeof(info));
    GetConsoleScreenBufferInfo(q64_out, &info);
    probe_start("cursor");
    probe_str("after", tag);
    probe_point("at", info.dwCursorPosition.X, info.dwCursorPosition.Y);
    probe_end();
}

static void q64_info(const char *tag)
{
    CONSOLE_SCREEN_BUFFER_INFO info;

    probe_zero(&info, sizeof(info));
    q64_arm();
    probe_start("sbinfo");
    probe_str("after", tag);
    probe_u32("r", (DWORD) GetConsoleScreenBufferInfo(q64_out, &info));
    probe_point("size", info.dwSize.X, info.dwSize.Y);
    probe_point("lt", info.srWindow.Left, info.srWindow.Top);
    probe_point("rb", info.srWindow.Right, info.srWindow.Bottom);
    probe_point("max", info.dwMaximumWindowSize.X, info.dwMaximumWindowSize.Y);
    probe_end();
}

/* Row @p row from column @p x, as characters and as an attribute checksum. */
static void q64_row(const char *tag, SHORT x, SHORT row, DWORD width)
{
    static WORD attributes[96];
    DWORD count = 0;
    DWORD attribute_count = 0;

    probe_zero(q64_text, sizeof(q64_text));
    probe_zero(attributes, sizeof(attributes));
    if (width > 96) {
        width = 96;
    }
    q64_arm();
    ReadConsoleOutputCharacterA(q64_out, q64_text, width, q64_coord(x, row), &count);
    ReadConsoleOutputAttribute(q64_out, attributes, width, q64_coord(x, row), &attribute_count);
    probe_start("row");
    probe_str("t", tag);
    probe_u32("y", (DWORD) row);
    probe_u32("n", count);
    q64_chars("c", q64_text, count);
    probe_hex("a0", attributes[0]);
    probe_hex("acrc", probe_crc32(0, attributes, attribute_count * sizeof(WORD)));
    q64_error();
    probe_end();
}

static void q64_settle(DWORD ms)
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

static void q64_shot(const char *name, const char *what)
{
    probe_start("state");
    probe_str("f", name);
    probe_str("what", what);
    probe_end();
    probe_shot(name, q64_window_pid);
}

static int q64_in_front(void)
{
    return q64_window != NULL && GetForegroundWindow() == q64_window;
}

static void q64_key(BYTE vk, int up)
{
    BYTE scan = (BYTE) MapVirtualKeyA(vk, 0);
    DWORD flags = up ? KEYEVENTF_KEYUP : 0;

    keybd_event(vk, scan, flags, 0);
}

static void q64_tap(BYTE vk)
{
    q64_key(vk, 0);
    q64_key(vk, 1);
}

/* The window's system menu, then one of its letters. */
static int q64_system_menu(BYTE letter)
{
    if (q64_window != NULL) {
        SetForegroundWindow(q64_window);
        q64_settle(200);
    }
    if (!q64_in_front()) {
        probe_start("fgmiss");
        probe_hex("letter", letter);
        probe_end();
        return 0;
    }
    q64_key(VK_MENU, 0);
    q64_tap(VK_SPACE);
    q64_key(VK_MENU, 1);
    q64_settle(400);
    if (letter != 0) {
        q64_tap(letter);
        q64_settle(400);
    }
    return 1;
}

static void q64_place(int x, int y)
{
    RECT rect;
    BOOL answer;

    q64_arm();
    answer = SetWindowPos(q64_window, NULL, x, y, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
    probe_start("place");
    probe_u32("r", (DWORD) answer);
    q64_error();
    GetWindowRect(q64_window, &rect);
    probe_rect("rect", &rect);
    probe_end();
}

static void q64_clear(void)
{
    DWORD written = 0;

    FillConsoleOutputCharacterA(q64_out, ' ', 80 * 25, q64_coord(0, 0), &written);
    FillConsoleOutputAttribute(q64_out, 0x07, 80 * 25, q64_coord(0, 0), &written);
    SetConsoleCursorPosition(q64_out, q64_coord(0, 0));
}

/* ---- no console -------------------------------------------------------------- */

static void q64_none(void)
{
    HANDLE file = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0xFFFF;
    DWORD written = 0;
    DWORD buttons = 0xFFFF;

    q64_phase("none");
    probe_zero(q64_text, sizeof(q64_text));
    q64_arm();
    probe_start("title");
    probe_u32("r", GetConsoleTitleA(q64_text, 64));
    q64_error();
    q64_arm();
    probe_u32("set", (DWORD) SetConsoleTitleA("Q64 none"));
    q64_error();
    probe_end();
    q64_arm();
    probe_start("cp");
    probe_u32("in", GetConsoleCP());
    probe_u32("out", GetConsoleOutputCP());
    q64_error();
    q64_arm();
    probe_u32("mouse_r", (DWORD) GetNumberOfConsoleMouseButtons(&buttons));
    probe_hex("mouse", buttons);
    q64_error();
    probe_end();
    /* TSTRUN's file, which a console program would also be given. */
    q64_arm();
    probe_start("file");
    probe_u32("mode_r", (DWORD) GetConsoleMode(file, &mode));
    probe_hex("mode", mode);
    q64_error();
    q64_arm();
    probe_u32("wcon_r", (DWORD) WriteConsoleA(file, "", 0, &written, NULL));
    q64_error();
    probe_end();
}

/* ---- alloc --------------------------------------------------------------------- */

static HANDLE q64_open(const char *name, DWORD access)
{
    HANDLE handle;

    q64_arm();
    handle = CreateFileA(name, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0,
                         NULL);
    probe_start("open");
    probe_str("f", name);
    probe_hex("access", access);
    probe_u32("ok", (DWORD) (handle != INVALID_HANDLE_VALUE));
    q64_error();
    probe_u32("type", GetFileType(handle));
    probe_end();
    return handle;
}

static int q64_alloc(void)
{
    HANDLE in_before = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE out_before = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE err_before = GetStdHandle(STD_ERROR_HANDLE);
    HANDLE con_out;
    HANDLE con_in;
    BOOL answer;
    DWORD written = 0;
    DWORD mode = 0xFFFF;

    q64_phase("alloc");
    q64_arm();
    answer = AllocConsole();
    SetStdHandle(STD_INPUT_HANDLE, in_before);
    SetStdHandle(STD_OUTPUT_HANDLE, out_before);
    SetStdHandle(STD_ERROR_HANDLE, err_before);
    probe_start("alloc");
    probe_u32("r", (DWORD) answer);
    q64_error();
    probe_end();
    if (!answer) {
        return 0;
    }
    q64_out = q64_open("CONOUT$", GENERIC_READ | GENERIC_WRITE);
    q64_in = q64_open("CONIN$", GENERIC_READ | GENERIC_WRITE);
    con_out = q64_open("CON", GENERIC_WRITE);
    con_in = q64_open("CON", GENERIC_READ);
    if (con_out != INVALID_HANDLE_VALUE) {
        q64_arm();
        probe_start("con_out");
        probe_u32("mode_r", (DWORD) GetConsoleMode(con_out, &mode));
        probe_hex("mode", mode);
        SetConsoleCursorPosition(q64_out, q64_coord(0, 3));
        probe_u32("write", (DWORD) WriteFile(con_out, "via CON", 7, &written, NULL));
        probe_u32("n", written);
        q64_error();
        probe_end();
        CloseHandle(con_out);
    }
    if (con_in != INVALID_HANDLE_VALUE) {
        mode = 0xFFFF;
        q64_arm();
        probe_start("con_in");
        probe_u32("mode_r", (DWORD) GetConsoleMode(con_in, &mode));
        probe_hex("mode", mode);
        q64_error();
        probe_end();
        CloseHandle(con_in);
    }
    if (q64_out != INVALID_HANDLE_VALUE) {
        q64_row("con", 0, 3, 12);
    }
    return q64_out != INVALID_HANDLE_VALUE && q64_in != INVALID_HANDLE_VALUE;
}

/* ---- the window ---------------------------------------------------------------- */

static void q64_window_phase(void)
{
    RECT rect;
    DWORD tid;
    char name[32];

    q64_phase("window");
    q64_arm();
    probe_start("settitle");
    probe_u32("r", (DWORD) SetConsoleTitleA(Q64_TITLE));
    q64_error();
    /* At once, before anything has had the processor. */
    probe_set("found", FindWindowA(NULL, Q64_TITLE));
    probe_end();
    q64_settle(500);
    q64_window = FindWindowA(NULL, Q64_TITLE);
    probe_start("window");
    probe_set("w", q64_window);
    probe_end();
    if (q64_window == NULL) {
        return;
    }
    name[0] = '\0';
    GetClassNameA(q64_window, name, sizeof(name));
    tid = GetWindowThreadProcessId(q64_window, &q64_window_pid);
    GetWindowRect(q64_window, &rect);
    probe_start("own");
    probe_str("class", name);
    probe_u32("pid", (DWORD) (q64_window_pid == GetCurrentProcessId()));
    probe_u32("tid", (DWORD) (tid == GetCurrentThreadId()));
    probe_u32("tid_set", (DWORD) (tid != 0));
    probe_end();
    /* Where Windows 95 put it: a line of its own. */
    probe_start("default");
    probe_rect("r", &rect);
    probe_end();
    q64_place(40, 40);
    q64_arm();
    probe_start("front");
    probe_u32("r", (DWORD) SetForegroundWindow(q64_window));
    q64_error();
    q64_settle(300);
    probe_u32("yes", (DWORD) q64_in_front());
    probe_end();
}

static void q64_consts(void)
{
    DWORD buttons = 0xFFFF;
    COORD largest;

    q64_phase("consts");
    largest = GetLargestConsoleWindowSize(q64_out);
    probe_start("consts");
    probe_u32("cp", GetConsoleCP());
    probe_u32("ocp", GetConsoleOutputCP());
    probe_u32("mouse_r", (DWORD) GetNumberOfConsoleMouseButtons(&buttons));
    probe_u32("mouse", buttons);
    probe_point("largest", largest.X, largest.Y);
    probe_end();
    q64_info("alloc");
}

/* ---- glyphs and the cursor ----------------------------------------------------- */

static void q64_cursor_shown(DWORD size, BOOL visible)
{
    CONSOLE_CURSOR_INFO cursor;

    cursor.dwSize = size;
    cursor.bVisible = visible;
    q64_arm();
    probe_start("setcurinfo");
    probe_u32("size", size);
    probe_u32("vis", (DWORD) visible);
    probe_u32("r", (DWORD) SetConsoleCursorInfo(q64_out, &cursor));
    q64_error();
    probe_zero(&cursor, sizeof(cursor));
    GetConsoleCursorInfo(q64_out, &cursor);
    probe_u32("back", cursor.dwSize);
    probe_u32("back_vis", (DWORD) cursor.bVisible);
    probe_end();
}

static void q64_glyphs(void)
{
    SMALL_RECT region;
    DWORD x;
    DWORD y;

    q64_phase("glyphs");
    q64_clear();
    q64_cursor_shown(25, FALSE);
    /* Every byte, as a cell: no control character is acted on. */
    for (y = 0; y < 16; y++) {
        for (x = 0; x < 16; x++) {
            q64_cells[y * 16 + x].Char.AsciiChar = (CHAR) (y * 16 + x);
            q64_cells[y * 16 + x].Attributes = 0x07;
        }
    }
    region = q64_rect(2, 1, 17, 16);
    q64_arm();
    probe_start("sheet");
    probe_u32("r", (DWORD) WriteConsoleOutputA(q64_out, q64_cells, q64_coord(16, 16),
                                               q64_coord(0, 0), &region));
    q64_error();
    probe_end();
    /* Every attribute, as a half block: its colour left, its background right. */
    for (y = 0; y < 16; y++) {
        for (x = 0; x < 16; x++) {
            q64_cells[y * 16 + x].Char.AsciiChar = (CHAR) 0xDD;
            q64_cells[y * 16 + x].Attributes = (WORD) (y * 16 + x);
        }
    }
    region = q64_rect(22, 1, 37, 16);
    probe_start("swatch");
    probe_u32("r", (DWORD) WriteConsoleOutputA(q64_out, q64_cells, q64_coord(16, 16),
                                               q64_coord(0, 0), &region));
    probe_end();
    for (y = 1; y <= 16; y += 5) {
        q64_row("sheet", 2, (SHORT) y, 16);
    }
    q64_settle(500);
    q64_shot("K05", "glyphs_even");
    q64_place(41, 40);
    q64_settle(500);
    q64_shot("K06", "glyphs_odd");
    q64_place(40, 40);
    q64_settle(300);
}

static void q64_cursor_sizes(void)
{
    static const DWORD sizes[4] = {1, 25, 50, 100};
    static const char *names[4] = {"K07", "K08", "K09", "K10"};
    DWORD index;

    q64_phase("cursor");
    q64_clear();
    for (index = 0; index < 4; index++) {
        q64_cursor_shown(sizes[index], TRUE);
        SetConsoleCursorPosition(q64_out, q64_coord(40, 12));
        q64_settle(300);
        q64_shot(names[index], "cursor");
    }
    q64_cursor_shown(0, TRUE);
    q64_cursor_shown(101, TRUE);
    q64_cursor_shown(25, TRUE);
}

/* ---- output ---------------------------------------------------------------------- */

static void q64_write(const char *tag, const char *text, DWORD length)
{
    DWORD written = 0;

    q64_arm();
    probe_start("wcon");
    probe_str("case", tag);
    probe_u32("r", (DWORD) WriteConsoleA(q64_out, text, length, &written, NULL));
    probe_u32("n", written);
    q64_error();
    probe_end();
    q64_cursor(tag);
}

/* The 90 characters the wide write puts at column 0, wider than the buffer. */
static void q64_wide_text(char *wide)
{
    DWORD i;

    for (i = 0; i < 90; i++) {
        wide[i] = (char) ('0' + i % 10);
    }
}

/*
 * Run 5: a write of 90 characters at column 0 with output mode 0 never
 * returned, and TSTRUN ended the probe in it. A child sharing this console,
 * the probe's console twin, makes it now, and is ended if it has not come
 * back in Q64_WIDE_MS; its exit code says how many it wrote.
 */
static void q64_wide(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    DWORD waited = WAIT_FAILED;
    DWORD code = 0;
    BOOL started;

    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    probe_zero(&process, sizeof(process));
    q64_arm();
    started = CreateProcessA(q64_cui, q64_command, NULL, NULL, FALSE, 0, NULL, NULL, &startup,
                             &process);
    if (started) {
        waited = WaitForSingleObject(process.hProcess, Q64_WIDE_MS);
        if (waited == WAIT_TIMEOUT) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, Q64_WIDE_MS);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("wide");
    probe_u32("started", (DWORD) started);
    if (started) {
        probe_u32("hung", (DWORD) (waited == WAIT_TIMEOUT));
        probe_hex("code", code);
    } else {
        q64_error();
    }
    probe_end();
    q64_cursor("raw_wide");
}

/* The child: the wide write on the screen buffer of the console it shares. */
static void q64_wide_child(void)
{
    static char wide[96];
    HANDLE output = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                                FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD written = 0;

    q64_wide_text(wide);
    if (output != INVALID_HANDLE_VALUE) {
        SetConsoleMode(output, 0);
        SetConsoleCursorPosition(output, q64_coord(0, 10));
        WriteConsoleA(output, wide, 90, &written, NULL);
    }
    ExitProcess(Q64_CODE | written);
}

/* The console twin beside this program, and the command line that makes it the child. */
static void q64_find_twin(void)
{
    DWORD used = GetModuleFileNameA(NULL, q64_cui, MAX_PATH);

    while (used > 0 && q64_cui[used - 1] != '\\') {
        used--;
    }
    q64_cui[used] = '\0';
    lstrcatA(q64_cui, "Q64CUI.EXE");
    lstrcpyA(q64_command, "Q64CUI.EXE " Q64_WIDE);
}

static void q64_output(void)
{
    static const char dots[] = "................";
    DWORD written = 0;
    DWORD mode = 0;

    q64_phase("output");
    q64_clear();
    SetConsoleCursorPosition(q64_out, q64_coord(5, 17));
    WriteConsoleA(q64_out, "above", 5, &written, NULL);
    SetConsoleCursorPosition(q64_out, q64_coord(0, 18));
    q64_write("bs0", "\bX", 2);
    q64_row("bs17", 0, 17, 12);
    q64_row("bs18", 0, 18, 12);

    SetConsoleCursorPosition(q64_out, q64_coord(0, 19));
    WriteConsoleA(q64_out, dots, sizeof(dots) - 1, &written, NULL);
    SetConsoleCursorPosition(q64_out, q64_coord(0, 19));
    q64_write("tab", "a\tb", 3);
    q64_row("tab", 0, 19, 16);

    SetConsoleCursorPosition(q64_out, q64_coord(75, 20));
    q64_write("wrap", "0123456789", 10);
    q64_row("wrap20", 70, 20, 10);
    q64_row("wrap21", 0, 21, 10);

    SetConsoleTextAttribute(q64_out, 0x1E);
    SetConsoleCursorPosition(q64_out, q64_coord(0, 24));
    q64_write("bottom", "last\nnew", 8);
    q64_row("bottom23", 0, 23, 10);
    q64_row("bottom24", 0, 24, 10);
    SetConsoleTextAttribute(q64_out, 0x07);

    GetConsoleMode(q64_out, &mode);
    q64_arm();
    probe_start("outmode");
    probe_hex("was", mode);
    probe_u32("r", (DWORD) SetConsoleMode(q64_out, 0));
    q64_error();
    probe_end();
    SetConsoleCursorPosition(q64_out, q64_coord(0, 8));
    q64_write("raw_ctl", "a\tb\r\nc\bd\a", 9);
    q64_row("raw8", 0, 8, 12);
    q64_row("raw9", 0, 9, 12);
    q64_wide();
    q64_row("raw10", 70, 10, 10);
    q64_row("raw11", 0, 11, 12);
    SetConsoleMode(q64_out, mode);
}

/* ---- the buffer -------------------------------------------------------------------- */

static void q64_scroll(const char *tag, SMALL_RECT source, const SMALL_RECT *clip, COORD to)
{
    CHAR_INFO fill;

    fill.Char.AsciiChar = '.';
    fill.Attributes = 0x07;
    q64_arm();
    probe_start("scroll");
    probe_str("case", tag);
    probe_u32("r", (DWORD) ScrollConsoleScreenBuffer(q64_out, &source, clip, to, &fill));
    q64_error();
    probe_end();
}

static void q64_letters(SHORT row, char first)
{
    DWORD written = 0;
    DWORD i;

    for (i = 0; i < 20; i++) {
        q64_text[i] = (char) (first + i);
    }
    WriteConsoleOutputCharacterA(q64_out, q64_text, 20, q64_coord(0, row), &written);
}

static void q64_buffer(void)
{
    static WORD attributes[4];
    SMALL_RECT clip;
    DWORD written = 0;
    DWORD read = 0;

    q64_phase("buffer");
    q64_clear();
    q64_arm();
    probe_start("attr_hi");
    probe_u32("r", (DWORD) FillConsoleOutputAttribute(q64_out, 0x1F07, 3, q64_coord(0, 5),
                                                      &written));
    probe_u32("n", written);
    q64_error();
    probe_zero(attributes, sizeof(attributes));
    ReadConsoleOutputAttribute(q64_out, attributes, 3, q64_coord(0, 5), &read);
    probe_hex("back", attributes[0]);
    probe_end();
    written = 0;
    q64_arm();
    probe_start("fill_off");
    probe_u32("r", (DWORD) FillConsoleOutputCharacterA(q64_out, '#', 5, q64_coord(90, 30),
                                                       &written));
    probe_u32("n", written);
    q64_error();
    probe_end();
    written = 0;
    q64_arm();
    probe_start("fill_end");
    probe_u32("r", (DWORD) FillConsoleOutputCharacterA(q64_out, '#', 10, q64_coord(75, 24),
                                                       &written));
    probe_u32("n", written);
    q64_error();
    probe_end();
    read = 0;
    q64_arm();
    probe_start("read_end");
    probe_u32("r", (DWORD) ReadConsoleOutputCharacterA(q64_out, q64_text, 20, q64_coord(75, 24),
                                                       &read));
    probe_u32("n", read);
    q64_error();
    probe_end();
    read = 0;
    q64_arm();
    probe_start("read_off");
    probe_u32("r", (DWORD) ReadConsoleOutputCharacterA(q64_out, q64_text, 5, q64_coord(0, 25),
                                                       &read));
    probe_u32("n", read);
    q64_error();
    probe_end();

    /* A destination partly off the buffer. */
    q64_letters(20, 'A');
    q64_scroll("off_buffer", q64_rect(0, 20, 9, 20), NULL, q64_coord(-5, 22));
    q64_row("off20", 0, 20, 12);
    q64_row("off22", 0, 22, 12);
    /* A clip that holds the destination but not the source. */
    q64_letters(2, 'a');
    clip = q64_rect(0, 3, 79, 6);
    q64_scroll("clip_src", q64_rect(0, 2, 9, 2), &clip, q64_coord(2, 4));
    q64_row("clip2", 0, 2, 12);
    q64_row("clip4", 0, 4, 12);
    /* Source and destination overlapping. */
    q64_letters(10, 'A');
    q64_letters(11, 'a');
    q64_letters(12, '0');
    q64_scroll("overlap", q64_rect(0, 10, 19, 12), NULL, q64_coord(1, 11));
    q64_row("over10", 0, 10, 12);
    q64_row("over11", 0, 11, 12);
    q64_row("over12", 0, 12, 12);
    q64_row("over13", 0, 13, 12);
}

/* ---- buffer calls -------------------------------------------------------------------- */

static void q64_cursor_bound(const char *tag, SHORT x, SHORT y)
{
    q64_arm();
    probe_start("curpos");
    probe_str("case", tag);
    probe_u32("r", (DWORD) SetConsoleCursorPosition(q64_out, q64_coord(x, y)));
    q64_error();
    probe_end();
}

static void q64_buffer_size(const char *tag, SHORT width, SHORT height)
{
    COORD largest;

    q64_arm();
    probe_start("sbsize");
    probe_str("case", tag);
    probe_u32("r", (DWORD) SetConsoleScreenBufferSize(q64_out, q64_coord(width, height)));
    q64_error();
    largest = GetLargestConsoleWindowSize(q64_out);
    probe_point("largest", largest.X, largest.Y);
    probe_end();
    q64_info(tag);
}

static void q64_window_info(const char *tag, BOOL absolute, SMALL_RECT rect)
{
    q64_arm();
    probe_start("wininfo");
    probe_str("case", tag);
    probe_u32("r", (DWORD) SetConsoleWindowInfo(q64_out, absolute, &rect));
    q64_error();
    probe_end();
    q64_info(tag);
}

static void q64_calls(void)
{
    HANDLE second;
    DWORD written = 0;
    BOOL answer;
    CONSOLE_SCREEN_BUFFER_INFO info;

    q64_phase("calls");
    q64_clear();
    q64_cursor_bound("last", 79, 24);
    q64_cursor_bound("x80", 80, 0);
    q64_cursor_bound("y25", 0, 25);
    q64_cursor_bound("neg", -1, 0);
    SetConsoleCursorPosition(q64_out, q64_coord(0, 0));

    q64_buffer_size("b80x50", 80, 50);
    q64_buffer_size("b100x25", 100, 25);
    q64_buffer_size("b40x25", 40, 25);
    q64_buffer_size("b80x25", 80, 25);

    q64_window_info("w20", TRUE, q64_rect(0, 0, 79, 19));
    q64_window_info("w_rel", FALSE, q64_rect(0, 1, 0, 1));
    q64_window_info("w_wide", TRUE, q64_rect(0, 0, 99, 24));
    q64_window_info("w25", TRUE, q64_rect(0, 0, 79, 24));

    q64_arm();
    second = CreateConsoleScreenBuffer(GENERIC_READ | GENERIC_WRITE,
                                       FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                       CONSOLE_TEXTMODE_BUFFER, NULL);
    probe_start("second");
    probe_u32("ok", (DWORD) (second != INVALID_HANDLE_VALUE && second != NULL));
    q64_error();
    probe_end();
    if (second == INVALID_HANDLE_VALUE || second == NULL) {
        return;
    }
    probe_zero(&info, sizeof(info));
    GetConsoleScreenBufferInfo(second, &info);
    probe_start("second_info");
    probe_point("size", info.dwSize.X, info.dwSize.Y);
    probe_point("rb", info.srWindow.Right, info.srWindow.Bottom);
    probe_hex("attr", info.wAttributes);
    probe_point("cur", info.dwCursorPosition.X, info.dwCursorPosition.Y);
    probe_end();
    WriteConsoleA(second, "Second buffer", 13, &written, NULL);
    q64_arm();
    answer = SetConsoleActiveScreenBuffer(second);
    probe_start("activate");
    probe_u32("r", (DWORD) answer);
    q64_error();
    probe_end();
    q64_settle(500);
    q64_shot("K11", "second_buffer");
    q64_arm();
    probe_start("back");
    probe_u32("r", (DWORD) SetConsoleActiveScreenBuffer(q64_out));
    q64_error();
    probe_u32("close", (DWORD) CloseHandle(second));
    probe_end();
    q64_settle(300);
}

/* ---- the title, the toolbar, the Edit submenu, the font list ------------------------- */

static void q64_title(void)
{
    DWORD i;
    DWORD answer;

    q64_phase("title");
    for (i = 0; i < 300; i++) {
        q64_text[i] = (char) ('a' + i % 26);
    }
    q64_text[300] = '\0';
    q64_arm();
    probe_start("long");
    probe_u32("r", (DWORD) SetConsoleTitleA(q64_text));
    q64_error();
    probe_zero(q64_text, sizeof(q64_text));
    probe_u32("get", GetConsoleTitleA(q64_text, 512));
    probe_u32("len", (DWORD) lstrlenA(q64_text));
    probe_end();
    q64_settle(500);
    probe_zero(q64_text, sizeof(q64_text));
    probe_start("long_win");
    probe_u32("r", (DWORD) GetWindowTextA(q64_window, q64_text, 512));
    probe_u32("len", (DWORD) lstrlenA(q64_text));
    probe_end();
    probe_zero(q64_text, sizeof(q64_text));
    q64_arm();
    answer = GetConsoleTitleA(q64_text, 0);
    probe_start("size0");
    probe_u32("r", answer);
    probe_u32("len", (DWORD) lstrlenA(q64_text));
    q64_error();
    probe_end();
    SetConsoleTitleA(Q64_TITLE);
    q64_settle(500);
}

static void q64_toolbar(void)
{
    RECT rect;
    RECT client;
    COORD largest;
    DWORD round;

    q64_phase("toolbar");
    for (round = 0; round < 2; round++) {
        if (!q64_system_menu('T')) {
            return;
        }
        q64_settle(300);
        GetWindowRect(q64_window, &rect);
        GetClientRect(q64_window, &client);
        largest = GetLargestConsoleWindowSize(q64_out);
        probe_start("toolbar");
        probe_u32("toggles", round + 1);
        probe_rect("r", &rect);
        probe_rect("client", &client);
        probe_point("largest", largest.X, largest.Y);
        probe_end();
        q64_info(round == 0 ? "bar_off" : "bar_on");
        if (round == 0) {
            q64_shot("K12", "toolbar_off");
        }
    }
}

static void q64_edit_menu(void)
{
    q64_phase("edit");
    if (!q64_system_menu('E')) {
        return;
    }
    q64_shot("K13", "edit_menu");
    q64_tap(VK_ESCAPE);
    q64_settle(200);
    q64_tap(VK_ESCAPE);
    q64_settle(300);
}

static BOOL CALLBACK q64_find_combo(HWND window, LPARAM parameter)
{
    char name[32];

    (void) parameter;
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpiA(name, "ComboBox") == 0) {
        q64_combo = window;
        return FALSE;
    }
    return TRUE;
}

static void q64_fonts(void)
{
    RECT rect;
    char name[32];

    q64_phase("fonts");
    q64_combo = NULL;
    EnumChildWindows(q64_window, q64_find_combo, 0);
    probe_start("combo");
    probe_set("w", q64_combo);
    if (q64_combo != NULL) {
        name[0] = '\0';
        GetClassNameA(GetParent(q64_combo), name, sizeof(name));
        probe_hex("style", (DWORD) GetWindowLongA(q64_combo, GWL_STYLE));
        probe_str("parent", name);
        GetWindowRect(q64_combo, &rect);
        probe_rect("r", &rect);
    }
    probe_end();
    if (q64_combo == NULL) {
        return;
    }
    probe_start("items");
    probe_u32("count", (DWORD) SendMessageA(q64_combo, CB_GETCOUNT, 0, 0));
    probe_s32("sel", (long) SendMessageA(q64_combo, CB_GETCURSEL, 0, 0));
    probe_s32("len0", (long) SendMessageA(q64_combo, CB_GETLBTEXTLEN, 0, 0));
    probe_s32("item_h", (long) SendMessageA(q64_combo, CB_GETITEMHEIGHT, 0, 0));
    probe_end();
    SetForegroundWindow(q64_window);
    q64_settle(200);
    SendMessageA(q64_combo, CB_SHOWDROPDOWN, TRUE, 0);
    q64_settle(500);
    q64_shot("K14", "font_list");
    SendMessageA(q64_combo, CB_SHOWDROPDOWN, FALSE, 0);
    q64_settle(300);
}

/* ---- the end ------------------------------------------------------------------------ */

static void q64_free(void)
{
    q64_phase("free");
    q64_arm();
    probe_start("freecon");
    probe_u32("r", (DWORD) FreeConsole());
    q64_error();
    q64_settle(300);
    probe_u32("window", (DWORD) IsWindow(q64_window));
    probe_end();
    CloseHandle(q64_out);
    CloseHandle(q64_in);
}

void w95t_entry(void)
{
    probe_no_fault_box();
    if (probe_has_argument(Q64_WIDE)) {
        q64_wide_child();
    }
    q64_find_twin();
    probe_begin(Q64_ID);
    probe_env("start");
    q64_started = GetTickCount();
    q64_none();
    if (q64_alloc()) {
        q64_window_phase();
        q64_consts();
        if (q64_window != NULL) {
            q64_blink = GetCaretBlinkTime();
            SetCaretBlinkTime(10000);
            q64_glyphs();
            q64_cursor_sizes();
            q64_output();
            q64_buffer();
            if (!q64_late("calls")) {
                q64_calls();
            }
            if (!q64_late("title")) {
                q64_title();
            }
            if (!q64_late("toolbar")) {
                q64_toolbar();
            }
            if (!q64_late("edit")) {
                q64_edit_menu();
            }
            if (!q64_late("fonts")) {
                q64_fonts();
            }
            SetCaretBlinkTime(q64_blink);
        }
        q64_free();
    }
    probe_env("end");
    probe_finish();
}
