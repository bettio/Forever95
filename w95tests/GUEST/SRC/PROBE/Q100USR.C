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
 * USER's odds that later groups wrote from Win32's documentation or from Wine,
 * each measured where the rule stands. Three entries share the program:
 *
 *   Q100USR (/usr):
 *     - oem: OemToCharA over the 255 bytes 1 to 255 and their terminator,
 *       into another buffer and in place;
 *     - lower: CharLowerBuffA over all 256 bytes, over a NUL in the middle,
 *       and over none;
 *     - tabs: GetTabbedTextExtentA with no stops, one (wide and narrower than
 *       the text before it), two, stops in the wrong order and text past the
 *       last stop, in the system font and in DEFAULT_GUI_FONT;
 *     - accel: CopyAcceleratorTableA of the RC's table (whose last entry RC
 *       marks with 0x80): the count, every entry, fewer and more than it
 *       has, and the bytes it leaves; and of a table CreateAcceleratorTableA
 *       made with the mark on a middle entry;
 *     - pqueue: PostThreadMessageA to a thread that has made no USER call yet,
 *       then after it did, to it once it ended, to thread 0 and to itself;
 *     - smq: SetMessageQueue's answers and whether a posted message outlives
 *       it;
 *     - owned: ShowOwnedPopups(FALSE) and (TRUE) with popups shown, hidden by
 *       the program, owned by a popup, and one whose procedure keeps
 *       WM_SHOWWINDOW from DefWindowProcA; the messages each popup gets;
 *     - clip: ClipCursor with the pointer outside the rectangle, then an
 *       absolute mouse_event and SetCursorPos outside it, a rectangle partly
 *       off the screen, an empty one, and NULL;
 *     - place: SetWindowPlacement with a normal rectangle wholly off the
 *       screen each way, partly off, at CW_USEDEFAULT, and with
 *       SW_SHOWMINIMIZED, SW_SHOWMAXIMIZED, SW_HIDE and the showing commands
 *       on a hidden window: where the window goes, whether it is shown and
 *       who is active after, and what GetWindowPlacement says;
 *     - findex: FindWindowExA by class, title, both and atom, after each of
 *       the children, after a grandchild, a top-level window, the parent
 *       itself and a dead window, under a dead parent, at the top level and
 *       under the desktop window;
 *     - dchild: DestroyWindow of a child from its parent's WM_DESTROY, the
 *       messages of all three in order;
 *     - minmax: SetWindowPos far below and above the tracking sizes the
 *       procedure answers, on windows with and without a sizing frame,
 *       popups and a child.
 *   Q100USRS (/spi), copy T1's RUN12S: SetDoubleClickTime(0) and other
 *     values, and SPI_SETDOUBLECLICKTIME with and without SPIF_UPDATEINIFILE:
 *     GetDoubleClickTime, and whether WIN.INI's DoubleClickSpeed (the file's
 *     bytes and GetProfileStringA) or the registry's changed. WIN.INI may be
 *     rewritten, so this is not copy A's.
 *   Q100USRX (/usrx), copy T2's RUN12X: ClipCursor with a rectangle that
 *     cannot be read, from a child (/q100uclip), since it may stop the
 *     machine.
 *
 * Errors are read right after each call; a call that left the last error
 * alone says "kept". Names this project's kernel lacks (GetClipCursor,
 * CreateAcceleratorTableA, DestroyAcceleratorTable) are taken by name.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q100U_ID "Q100USR"
#define Q100U_SPI_ID "Q100USRS"
#define Q100U_X_ID "Q100USRX"

/* The children's word holds no mode word. */
#define Q100U_KID_CLIP "/q100uclip"
#define Q100U_DEPTH "Q100UDEPTH"

#define Q100U_SHARE_NAME "Q100USH"
#define Q100U_SHARE_SIZE 4096
#define Q100U_SENTINEL 0xC100UL
#define Q100U_CODE 0xC3000000UL
#define Q100U_CLASS "W95T_Q100S"
#define Q100U_FX "W95T_Q100FX"
#define Q100U_FY "W95T_Q100FY"
#define Q100U_ACCEL "Q100ACC"
#define Q100U_MOUSE_KEY "Control Panel\\Mouse"
#define Q100U_SPEED "DoubleClickSpeed"
#define Q100U_INI_CAP 32768

#ifndef DEFAULT_GUI_FONT
#define DEFAULT_GUI_FONT 17
#endif
#ifndef ERROR_INVALID_THREAD_ID
#define ERROR_INVALID_THREAD_ID 1444
#endif

/* Windows 95's, which the 1994 headers do not declare. */
__declspec(dllimport) HWND WINAPI FindWindowExA(HWND parent, HWND after, LPCSTR class_name,
                                                LPCSTR title);

typedef BOOL(WINAPI *Q100UGetClip)(RECT *rect);
typedef HACCEL(WINAPI *Q100UCreateAccel)(ACCEL *entries, int count);
typedef BOOL(WINAPI *Q100UDestroyAccel)(HACCEL table);

typedef struct Q100UShare
{
    DWORD stage;
    DWORD clip_had;
    RECT before;
    DWORD answer[2];
    DWORD error[2];
    RECT after[2];
} Q100UShare;

static HINSTANCE q100u_instance;
static Q100UShare *q100u_share;
static HWND q100u_main;
static int q100u_tracing;
static Q100UGetClip q100u_get_clip;

/* Windows whose procedure does something besides tracing. */
static HWND q100u_swallow;
static HWND q100u_killer;
static HWND q100u_victim;
static int q100u_mm_set;
static HWND q100u_mm_windows[6];
static DWORD q100u_mm_asks[6];

static BYTE q100u_src[264];
static BYTE q100u_dst[264];
static BYTE q100u_tmp[264];
static char q100u_ini[Q100U_INI_CAP + 4];

/* ---- helpers ------------------------------------------------------------------------- */

static void *q100u_map(const char *name, DWORD size)
{
    HANDLE mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, size, name);

    if (mapping == NULL) {
        return NULL;
    }
    return MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
}

static void q100u_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_ALLINPUT);
    }
}

static void q100u_error(const char *key, DWORD error)
{
    if (error == Q100U_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

/* @p count bytes in hex, 36 a line in three 24-character values. */
static void q100u_hex_lines(const char *tag, const BYTE *bytes, DWORD count)
{
    static const char digits[] = "0123456789ABCDEF";
    static const char *const keys[3] = {"h0", "h1", "h2"};
    char parts[3][28];
    DWORD at = 0;
    DWORD part;
    DWORD index;
    DWORD used;
    DWORD from;

    while (at < count) {
        for (part = 0; part < 3; part++) {
            used = 0;
            for (index = 0; index < 12; index++) {
                from = at + part * 12 + index;
                if (from >= count) {
                    break;
                }
                parts[part][used++] = digits[bytes[from] >> 4];
                parts[part][used++] = digits[bytes[from] & 15];
            }
            parts[part][used] = '\0';
        }
        probe_start(tag);
        probe_u32("at", at);
        for (part = 0; part < 3; part++) {
            if (parts[part][0] != '\0') {
                probe_str(keys[part], parts[part]);
            }
        }
        probe_end();
        at += 36;
    }
}

static LRESULT CALLBACK q100u_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result;
    DWORD index;
    MINMAXINFO *limits;
    BOOL killed;

    if (q100u_tracing && probe_quiet == 0 && message != WM_TIMER) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_SHOWWINDOW && window == q100u_swallow && q100u_swallow != NULL) {
        probe_ms_leave();
        return 0;
    }
    if (message == WM_DESTROY && window == q100u_killer && q100u_killer != NULL) {
        killed = DestroyWindow(q100u_victim);
        probe_start("dkill");
        probe_u32("r", (DWORD) killed);
        probe_u32("alive", (DWORD) IsWindow(q100u_victim));
        probe_end();
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (message == WM_GETMINMAXINFO && q100u_mm_set) {
        limits = (MINMAXINFO *) lparam;
        for (index = 0; index < 6; index++) {
            if (q100u_mm_windows[index] == window) {
                q100u_mm_asks[index]++;
            }
        }
        limits->ptMinTrackSize.x = 150;
        limits->ptMinTrackSize.y = 100;
        limits->ptMaxTrackSize.x = 500;
        limits->ptMaxTrackSize.y = 400;
    }
    probe_ms_leave();
    return result;
}

static ATOM q100u_class(const char *name)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q100u_proc;
    wc.hInstance = q100u_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    return RegisterClassA(&wc);
}

static HWND q100u_make(const char *class_name, const char *title, DWORD style, HWND parent, long x,
                       long y, long cx, long cy)
{
    return CreateWindowExA(0, class_name, title, style, x, y, cx, cy, parent, NULL, q100u_instance,
                           NULL);
}

/* ---- oem, lower, tabs ---------------------------------------------------------------- */

static void q100u_phase_text(void)
{
    BOOL answer;
    DWORD index;
    DWORD error;
    DWORD same = 1;
    DWORD length;

    probe_phase("oem");
    for (index = 0; index < 255; index++) {
        q100u_src[index] = (BYTE) (index + 1);
    }
    q100u_src[255] = 0;
    for (index = 0; index < sizeof(q100u_dst); index++) {
        q100u_dst[index] = 0xEE;
    }
    SetLastError(Q100U_SENTINEL);
    answer = OemToCharA((LPCSTR) q100u_src, (LPSTR) q100u_dst);
    error = GetLastError();
    probe_start("oem");
    probe_u32("r", (DWORD) answer);
    q100u_error("e", error);
    probe_hex("term", (DWORD) q100u_dst[255]);
    probe_hex("past", (DWORD) q100u_dst[256]);
    probe_end();
    q100u_hex_lines("oemb", q100u_dst, 255);
    for (index = 0; index < 256; index++) {
        q100u_tmp[index] = q100u_src[index];
    }
    answer = OemToCharA((LPCSTR) q100u_tmp, (LPSTR) q100u_tmp);
    for (index = 0; index < 256; index++) {
        if (q100u_tmp[index] != q100u_dst[index]) {
            same = 0;
        }
    }
    probe_start("oemip");
    probe_u32("r", (DWORD) answer);
    probe_u32("same", same);
    probe_hex("crc", probe_crc32(0, q100u_tmp, 256));
    probe_end();

    probe_phase("lower");
    for (index = 0; index < 256; index++) {
        q100u_tmp[index] = (BYTE) index;
    }
    SetLastError(Q100U_SENTINEL);
    length = CharLowerBuffA((LPSTR) q100u_tmp, 256);
    error = GetLastError();
    probe_start("low");
    probe_u32("r", length);
    q100u_error("e", error);
    probe_end();
    q100u_hex_lines("lowb", q100u_tmp, 256);
    q100u_tmp[0] = 'A';
    q100u_tmp[1] = 'B';
    q100u_tmp[2] = 0;
    q100u_tmp[3] = 'C';
    q100u_tmp[4] = 'D';
    length = CharLowerBuffA((LPSTR) q100u_tmp, 5);
    probe_start("low2");
    probe_u32("r", length);
    probe_end();
    q100u_hex_lines("low2b", q100u_tmp, 5);
    length = CharLowerBuffA((LPSTR) q100u_tmp, 0);
    probe_start("low0");
    probe_u32("r", length);
    probe_end();
}

typedef struct Q100UTab
{
    const char *name;
    const char *text;
    int count;
    int stops[2];
} Q100UTab;

/*
 * No stop of 0 or below: one stop is the distance between all of them, and one
 * of 0 may stop the machine.
 */
static const Q100UTab q100u_tabs[] = {
    {"none", "a\tb", 0, {0, 0}},           {"one40", "a\tb\tc", 1, {40, 0}},
    {"two", "a\tb\tc", 2, {30, 100}},      {"lead", "\tx", 1, {25, 0}},
    {"past", "abcdefghij\tk", 1, {20, 0}}, {"double", "a\t\tb", 1, {16, 0}},
    {"down", "a\tb\tc", 2, {50, 30}},      {"beyond", "a\tb\tc\td", 2, {30, 60}},
    {"notab", "abc", 1, {40, 0}},          {"one7", "ab\tc\td", 1, {7, 0}},
};

static void q100u_tab_font(HDC dc, const char *font_name)
{
    TEXTMETRICA metrics;
    DWORD index;
    DWORD extent;
    int stops[2];

    probe_zero(&metrics, sizeof(metrics));
    GetTextMetricsA(dc, &metrics);
    probe_start("tabf");
    probe_str("f", font_name);
    probe_s32("ave", metrics.tmAveCharWidth);
    probe_s32("h", metrics.tmHeight);
    probe_end();
    for (index = 0; index < sizeof(q100u_tabs) / sizeof(q100u_tabs[0]); index++) {
        stops[0] = q100u_tabs[index].stops[0];
        stops[1] = q100u_tabs[index].stops[1];
        extent = GetTabbedTextExtentA(dc, q100u_tabs[index].text, lstrlenA(q100u_tabs[index].text),
                                      q100u_tabs[index].count,
                                      q100u_tabs[index].count != 0 ? stops : NULL);
        probe_start("tab");
        probe_str("f", font_name);
        probe_str("c", q100u_tabs[index].name);
        probe_u32("cx", (DWORD) LOWORD(extent));
        probe_u32("cy", (DWORD) HIWORD(extent));
        probe_end();
    }
}

static void q100u_phase_tabs(void)
{
    HDC dc = GetDC(q100u_main);
    HGDIOBJ old;

    probe_phase("tabs");
    if (dc == NULL) {
        return;
    }
    old = SelectObject(dc, GetStockObject(SYSTEM_FONT));
    q100u_tab_font(dc, "sys");
    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    q100u_tab_font(dc, "gui");
    SelectObject(dc, old);
    ReleaseDC(q100u_main, dc);
}

/* ---- accelerators ---------------------------------------------------------------------- */

static ACCEL q100u_accel[10];

static void q100u_accel_fill(void)
{
    BYTE *bytes = (BYTE *) q100u_accel;
    DWORD index;

    for (index = 0; index < sizeof(q100u_accel); index++) {
        bytes[index] = 0xEE;
    }
}

static void q100u_accel_lines(const char *what, DWORD count)
{
    DWORD index;
    const BYTE *bytes;

    for (index = 0; index < count && index < 10; index++) {
        bytes = (const BYTE *) &q100u_accel[index];
        probe_start("acce");
        probe_str("c", what);
        probe_u32("i", index);
        probe_hex("v", (DWORD) bytes[0]);
        probe_hex("pad", (DWORD) bytes[1]);
        probe_hex("key", (DWORD) q100u_accel[index].key);
        probe_hex("cmd", (DWORD) q100u_accel[index].cmd);
        probe_end();
    }
}

static void q100u_copy_line(const char *what, HACCEL table, int with_array, int count, DWORD shown)
{
    int answer;
    DWORD error;

    q100u_accel_fill();
    SetLastError(Q100U_SENTINEL);
    answer = CopyAcceleratorTableA(table, with_array ? q100u_accel : NULL, count);
    error = GetLastError();
    probe_start("acc");
    probe_str("c", what);
    probe_s32("r", (long) answer);
    q100u_error("e", error);
    probe_end();
    q100u_accel_lines(what, shown);
}

static void q100u_phase_accel(void)
{
    HACCEL table;
    HACCEL made = NULL;
    HMODULE user = GetModuleHandleA("USER32.DLL");
    Q100UCreateAccel create_table = NULL;
    Q100UDestroyAccel destroy_table = NULL;
    ACCEL entries[3];

    probe_phase("accel");
    table = LoadAcceleratorsA(q100u_instance, Q100U_ACCEL);
    probe_start("accl");
    probe_set("h", table);
    probe_end();
    if (table != NULL) {
        q100u_copy_line("count", table, 0, 0, 0);
        q100u_copy_line("all", table, 1, 4, 5);
        q100u_copy_line("two", table, 1, 2, 3);
        q100u_copy_line("more", table, 1, 9, 6);
        q100u_copy_line("none", table, 1, 0, 1);
    }
    q100u_copy_line("null", NULL, 0, 0, 0);
    if (user != NULL) {
        create_table = (Q100UCreateAccel) GetProcAddress(user, "CreateAcceleratorTableA");
        destroy_table = (Q100UDestroyAccel) GetProcAddress(user, "DestroyAcceleratorTable");
    }
    if (create_table == NULL) {
        probe_start("accm");
        probe_str("missing", "CreateAcceleratorTableA");
        probe_end();
        return;
    }
    entries[0].fVirt = FVIRTKEY | FCONTROL;
    entries[0].key = 'X';
    entries[0].cmd = 201;
    entries[1].fVirt = (BYTE) (FVIRTKEY | 0x80);
    entries[1].key = 'Y';
    entries[1].cmd = 202;
    entries[2].fVirt = FVIRTKEY;
    entries[2].key = 'Z';
    entries[2].cmd = 203;
    made = create_table(entries, 3);
    probe_start("accm");
    probe_set("h", made);
    probe_end();
    if (made != NULL) {
        q100u_copy_line("m_count", made, 0, 0, 0);
        q100u_copy_line("m_all", made, 1, 3, 4);
        if (destroy_table != NULL) {
            destroy_table(made);
        }
    }
}

/* ---- PostThreadMessageA and SetMessageQueue ----------------------------------------------- */

static HANDLE q100u_go;
static HANDLE q100u_ready;
static MSG q100u_got[8];
static DWORD q100u_got_count;

/* Makes no USER call until told: its queue, if any, is what Windows 95 made for it. */
static DWORD WINAPI q100u_worker(LPVOID unused)
{
    MSG message;
    DWORD start;

    (void) unused;
    WaitForSingleObject(q100u_go, 5000);
    PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE);
    SetEvent(q100u_ready);
    start = GetTickCount();
    while (GetTickCount() - start < 3000) {
        if (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (q100u_got_count < 8) {
                q100u_got[q100u_got_count].hwnd = message.hwnd;
                q100u_got[q100u_got_count].message = message.message;
                q100u_got[q100u_got_count].wParam = message.wParam;
                q100u_got_count++;
            }
            if (message.message == WM_USER + 3) {
                break;
            }
        } else {
            Sleep(10);
        }
    }
    return 0;
}

static void q100u_post_line(const char *what, BOOL answer, DWORD error)
{
    probe_start("ptm");
    probe_str("c", what);
    probe_u32("r", (DWORD) answer);
    q100u_error("e", error);
    probe_end();
}

static void q100u_phase_queue(void)
{
    HANDLE thread;
    DWORD thread_id = 0;
    BOOL answer;
    DWORD error;
    DWORD index;
    MSG message;
    int found;
    DWORD nonzero[3];

    probe_phase("pqueue");
    q100u_go = CreateEventA(NULL, TRUE, FALSE, NULL);
    q100u_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    q100u_got_count = 0;
    thread = CreateThread(NULL, 0, q100u_worker, NULL, 0, &thread_id);
    if (thread == NULL || q100u_go == NULL || q100u_ready == NULL) {
        probe_start("ptm");
        probe_str("setup", "failed");
        probe_end();
        return;
    }
    Sleep(100);
    SetLastError(Q100U_SENTINEL);
    answer = PostThreadMessageA(thread_id, WM_USER + 1, 1, 0);
    error = GetLastError();
    q100u_post_line("noqueue", answer, error);
    SetEvent(q100u_go);
    WaitForSingleObject(q100u_ready, 3000);
    SetLastError(Q100U_SENTINEL);
    answer = PostThreadMessageA(thread_id, WM_USER + 2, 2, 0);
    error = GetLastError();
    q100u_post_line("queue", answer, error);
    PostThreadMessageA(thread_id, WM_USER + 3, 3, 0);
    WaitForSingleObject(thread, 4000);
    probe_start("ptmgot");
    probe_u32("n", q100u_got_count);
    probe_end();
    for (index = 0; index < q100u_got_count; index++) {
        probe_start("ptmg");
        probe_u32("i", index);
        probe_hex("m", q100u_got[index].message);
        probe_hex("w", (DWORD) q100u_got[index].wParam);
        probe_set("h", q100u_got[index].hwnd);
        probe_end();
    }
    /* Its handle is still open, so the ended thread's record is still there. */
    SetLastError(Q100U_SENTINEL);
    answer = PostThreadMessageA(thread_id, WM_USER + 4, 4, 0);
    error = GetLastError();
    q100u_post_line("ended", answer, error);
    CloseHandle(thread);
    SetLastError(Q100U_SENTINEL);
    answer = PostThreadMessageA(0, WM_USER + 5, 5, 0);
    error = GetLastError();
    q100u_post_line("zero", answer, error);
    /* Win16's PostAppMessage took task 0 for the caller's own. */
    found = PeekMessageA(&message, NULL, WM_USER + 5, WM_USER + 5, PM_REMOVE);
    probe_start("ptmzero");
    probe_u32("got", (DWORD) found);
    probe_end();
    SetLastError(Q100U_SENTINEL);
    answer = PostThreadMessageA(GetCurrentThreadId(), WM_USER + 7, 7, 0);
    error = GetLastError();
    q100u_post_line("self", answer, error);
    found = PeekMessageA(&message, NULL, WM_USER + 7, WM_USER + 7, PM_REMOVE);
    probe_start("ptmself");
    probe_u32("got", (DWORD) found);
    probe_set("h", found ? message.hwnd : NULL);
    probe_end();
    CloseHandle(q100u_go);
    CloseHandle(q100u_ready);

    /* Windows 95's SetMessageQueue answers non-zero, whatever its argument. */
    probe_phase("smq");
    PostMessageA(q100u_main, WM_USER + 9, 9, 0);
    nonzero[0] = (DWORD) (SetMessageQueue(32) != 0);
    found = PeekMessageA(&message, q100u_main, WM_USER + 9, WM_USER + 9, PM_REMOVE);
    nonzero[1] = (DWORD) (SetMessageQueue(0) != 0);
    nonzero[2] = (DWORD) (SetMessageQueue(8) != 0);
    probe_start("smq");
    probe_u32("nz32", nonzero[0]);
    probe_u32("kept", (DWORD) found);
    probe_u32("nz0", nonzero[1]);
    probe_u32("nz8", nonzero[2]);
    probe_end();
}

/* ---- ShowOwnedPopups ----------------------------------------------------------------------- */

static void q100u_visible_line(const char *what, BOOL answer, HWND *windows, DWORD count)
{
    char bits[12];
    DWORD index;

    for (index = 0; index < count && index < 10; index++) {
        bits[index] =
            (char) (windows[index] != NULL && IsWindowVisible(windows[index]) ? '1' : '0');
    }
    bits[index] = '\0';
    probe_start("sop");
    probe_str("c", what);
    probe_u32("r", (DWORD) answer);
    probe_str("v", bits);
    probe_end();
}

static void q100u_phase_owned(void)
{
    HWND owner;
    HWND windows[5];
    DWORD index;
    BOOL answer;

    probe_forget_windows(1);
    owner = q100u_make(Q100U_CLASS, "o", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 300, 40, 260, 170);
    windows[0] =
        q100u_make(Q100U_CLASS, "p1", WS_POPUP | WS_CAPTION | WS_VISIBLE, owner, 320, 230, 120, 70);
    windows[1] = q100u_make(Q100U_CLASS, "p2", WS_POPUP | WS_CAPTION, owner, 450, 230, 120, 70);
    windows[2] = q100u_make(Q100U_CLASS, "p3", WS_POPUP | WS_CAPTION | WS_VISIBLE, windows[0], 320,
                            310, 120, 70);
    windows[3] =
        q100u_make(Q100U_CLASS, "p4", WS_POPUP | WS_CAPTION | WS_VISIBLE, owner, 450, 310, 120, 70);
    windows[4] = q100u_make(Q100U_CLASS, "c1", WS_CHILD | WS_VISIBLE, owner, 10, 10, 60, 30);
    probe_name_window(owner, "o");
    probe_name_window(windows[0], "p1");
    probe_name_window(windows[1], "p2");
    probe_name_window(windows[2], "p3");
    probe_name_window(windows[3], "p4");
    probe_name_window(windows[4], "c1");
    q100u_swallow = windows[3];
    SetActiveWindow(owner);
    q100u_pump(150);
    q100u_visible_line("start", TRUE, windows, 5);
    q100u_tracing = 1;
    probe_phase("own_hide");
    answer = ShowOwnedPopups(owner, FALSE);
    q100u_pump(100);
    q100u_visible_line("hide", answer, windows, 5);
    probe_phase("own_show");
    answer = ShowOwnedPopups(owner, TRUE);
    q100u_pump(100);
    q100u_visible_line("show", answer, windows, 5);
    probe_phase("own_again");
    answer = ShowOwnedPopups(owner, TRUE);
    q100u_pump(100);
    q100u_visible_line("again", answer, windows, 5);
    probe_phase("own_p1");
    answer = ShowOwnedPopups(windows[0], FALSE);
    q100u_pump(100);
    q100u_visible_line("p1_hide", answer, windows, 5);
    answer = ShowOwnedPopups(windows[0], TRUE);
    q100u_pump(100);
    q100u_visible_line("p1_show", answer, windows, 5);
    q100u_tracing = 0;
    q100u_swallow = NULL;
    for (index = 0; index < 5; index++) {
        if (windows[4 - index] != NULL) {
            DestroyWindow(windows[4 - index]);
        }
    }
    DestroyWindow(owner);
    q100u_pump(100);
    probe_forget_windows(1);
}

/* ---- ClipCursor ---------------------------------------------------------------------------- */

static void q100u_clip_line(const char *what, BOOL answer, DWORD error)
{
    POINT point;
    RECT clip;
    int have = 0;

    GetCursorPos(&point);
    probe_zero(&clip, sizeof(clip));
    if (q100u_get_clip != NULL) {
        have = q100u_get_clip(&clip);
    }
    probe_start("clip");
    probe_str("c", what);
    probe_u32("r", (DWORD) answer);
    q100u_error("e", error);
    probe_point("pt", point.x, point.y);
    probe_end();
    probe_start("clipr");
    probe_str("c", what);
    if (have) {
        probe_rect("clip", &clip);
    } else {
        probe_str("clip", "-");
    }
    probe_end();
}

static void q100u_settle(void)
{
    Sleep(60);
    q100u_pump(40);
}

static void q100u_phase_clip(void)
{
    RECT rect;
    RECT found;
    RECT left;
    BOOL answer;
    DWORD error;
    int restored;

    probe_phase("clip");
    probe_zero(&found, sizeof(found));
    probe_zero(&left, sizeof(left));
    if (q100u_get_clip != NULL) {
        q100u_get_clip(&found);
    }
    SetCursorPos(300, 300);
    q100u_settle();
    q100u_clip_line("before", TRUE, Q100U_SENTINEL);
    rect.left = 100;
    rect.top = 100;
    rect.right = 200;
    rect.bottom = 200;
    SetLastError(Q100U_SENTINEL);
    answer = ClipCursor(&rect);
    error = GetLastError();
    q100u_clip_line("set", answer, error);
    q100u_settle();
    q100u_clip_line("set_later", answer, Q100U_SENTINEL);
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, (400UL * 65536 + 32768) / 640,
                (400UL * 65536 + 32768) / 480, 0, 0);
    q100u_settle();
    q100u_clip_line("abs", TRUE, Q100U_SENTINEL);
    SetCursorPos(50, 50);
    q100u_settle();
    q100u_clip_line("setpos", TRUE, Q100U_SENTINEL);
    rect.left = 600;
    rect.top = 400;
    rect.right = 700;
    rect.bottom = 500;
    SetLastError(Q100U_SENTINEL);
    answer = ClipCursor(&rect);
    error = GetLastError();
    q100u_settle();
    q100u_clip_line("off", answer, error);
    rect.left = 200;
    rect.top = 200;
    rect.right = 150;
    rect.bottom = 150;
    SetLastError(Q100U_SENTINEL);
    answer = ClipCursor(&rect);
    error = GetLastError();
    q100u_settle();
    q100u_clip_line("empty", answer, error);
    SetLastError(Q100U_SENTINEL);
    answer = ClipCursor(NULL);
    error = GetLastError();
    q100u_settle();
    q100u_clip_line("null", answer, error);
    /* The clip is the whole machine's: back as it was, read where it can be. */
    restored = answer != FALSE;
    if (q100u_get_clip != NULL) {
        q100u_get_clip(&left);
        restored = left.left == found.left && left.top == found.top &&
                   left.right == found.right && left.bottom == found.bottom;
    }
    probe_start("cliprest");
    probe_u32("restored", (DWORD) restored);
    probe_end();
    probe_in_park();
    q100u_settle();
}

/* ---- SetWindowPlacement -------------------------------------------------------------------- */

typedef struct Q100UPlace
{
    const char *name;
    long rect[4];
    UINT show;
    int hide_first;
    int traced;
} Q100UPlace;

/*
 * CW_USEDEFAULT's case is not traced: a WINDOWPOS of four such numbers would
 * not fit a line.
 */
static const Q100UPlace q100u_places[] = {
    {"off_br", {700, 500, 900, 650}, SW_SHOWNORMAL, 0, 1},
    {"off_tl", {-300, -300, -100, -150}, SW_SHOWNORMAL, 0, 1},
    {"off_r", {660, 100, 860, 250}, SW_SHOWNORMAL, 0, 1},
    {"part", {600, 400, 800, 560}, SW_SHOWNORMAL, 0, 1},
    {"cwd",
     {(long) CW_USEDEFAULT, (long) CW_USEDEFAULT, (long) CW_USEDEFAULT + 300,
      (long) CW_USEDEFAULT + 200},
     SW_SHOWNORMAL,
     0,
     0},
    {"min", {120, 120, 420, 320}, SW_SHOWMINIMIZED, 0, 1},
    {"max", {120, 120, 420, 320}, SW_SHOWMAXIMIZED, 0, 1},
    {"hide", {120, 120, 420, 320}, SW_HIDE, 0, 1},
    {"h_nrm", {130, 130, 430, 330}, SW_SHOWNORMAL, 1, 1},
    {"h_noact", {130, 130, 430, 330}, SW_SHOWNOACTIVATE, 1, 1},
    {"h_minna", {130, 130, 430, 330}, SW_SHOWMINNOACTIVE, 1, 1},
    {"h_hide", {130, 130, 430, 330}, SW_HIDE, 1, 1},
    {"h_show", {130, 130, 430, 330}, SW_SHOW, 1, 1},
};

static void q100u_placement_set(HWND window, const long *rect, UINT show)
{
    WINDOWPLACEMENT place;

    probe_zero(&place, sizeof(place));
    place.length = sizeof(place);
    place.showCmd = show;
    place.ptMinPosition.x = -1;
    place.ptMinPosition.y = -1;
    place.ptMaxPosition.x = -1;
    place.ptMaxPosition.y = -1;
    place.rcNormalPosition.left = rect[0];
    place.rcNormalPosition.top = rect[1];
    place.rcNormalPosition.right = rect[2];
    place.rcNormalPosition.bottom = rect[3];
    SetWindowPlacement(window, &place);
}

static void q100u_phase_place(void)
{
    static const long home[4] = {100, 100, 400, 300};
    HWND window;
    WINDOWPLACEMENT place;
    WINDOWPLACEMENT got;
    RECT rect;
    DWORD index;
    BOOL answer;
    DWORD error;
    DWORD visible;
    DWORD iconic;
    DWORD zoomed;
    HWND active;
    HWND front;

    window =
        q100u_make(Q100U_CLASS, "pl", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 100, 100, 300, 200);
    probe_name_window(window, "pl");
    for (index = 0; index < sizeof(q100u_places) / sizeof(q100u_places[0]); index++) {
        q100u_tracing = 0;
        if (IsIconic(window) || IsZoomed(window)) {
            ShowWindow(window, SW_RESTORE);
        }
        q100u_placement_set(window, home, SW_SHOWNORMAL);
        ShowWindow(window, SW_SHOWNORMAL);
        if (q100u_places[index].hide_first) {
            ShowWindow(window, SW_HIDE);
        }
        SetActiveWindow(q100u_main);
        q100u_pump(80);
        q100u_tracing = q100u_places[index].traced;
        probe_phase(q100u_places[index].name);
        probe_zero(&place, sizeof(place));
        place.length = sizeof(place);
        place.showCmd = q100u_places[index].show;
        place.ptMinPosition.x = -1;
        place.ptMinPosition.y = -1;
        place.ptMaxPosition.x = -1;
        place.ptMaxPosition.y = -1;
        place.rcNormalPosition.left = q100u_places[index].rect[0];
        place.rcNormalPosition.top = q100u_places[index].rect[1];
        place.rcNormalPosition.right = q100u_places[index].rect[2];
        place.rcNormalPosition.bottom = q100u_places[index].rect[3];
        SetLastError(Q100U_SENTINEL);
        answer = SetWindowPlacement(window, &place);
        error = GetLastError();
        q100u_pump(120);
        q100u_tracing = 0;
        GetWindowRect(window, &rect);
        visible = (DWORD) (IsWindowVisible(window) != 0);
        iconic = (DWORD) (IsIconic(window) != 0);
        zoomed = (DWORD) (IsZoomed(window) != 0);
        active = GetActiveWindow();
        front = GetForegroundWindow();
        probe_zero(&got, sizeof(got));
        got.length = sizeof(got);
        GetWindowPlacement(window, &got);
        probe_start("wp");
        probe_str("c", q100u_places[index].name);
        probe_u32("r", (DWORD) answer);
        q100u_error("e", error);
        probe_u32("v", visible);
        probe_u32("i", iconic);
        probe_u32("z", zoomed);
        probe_window("act", active);
        probe_window("fg", front);
        probe_end();
        probe_start("wprc");
        probe_str("c", q100u_places[index].name);
        probe_rect("rc", &rect);
        probe_end();
        probe_start("wpg");
        probe_str("c", q100u_places[index].name);
        probe_hex("f", got.flags);
        probe_u32("sc", got.showCmd);
        probe_point("min", got.ptMinPosition.x, got.ptMinPosition.y);
        probe_point("max", got.ptMaxPosition.x, got.ptMaxPosition.y);
        probe_end();
        probe_start("wpgn");
        probe_str("c", q100u_places[index].name);
        probe_rect("rn", &got.rcNormalPosition);
        probe_end();
    }
    q100u_tracing = 0;
    DestroyWindow(window);
    q100u_pump(100);
    probe_forget_windows(1);
}

/* ---- FindWindowExA ------------------------------------------------------------------------- */

typedef struct Q100UFind
{
    const char *name;
    int parent;
    int after;
    int by;
    const char *title;
} Q100UFind;

/* The windows the cases name, by index; 8 is NULL, 9 the desktop window. */
#define Q100U_F_FP 0
#define Q100U_F_C1 1
#define Q100U_F_C2 2
#define Q100U_F_C3 3
#define Q100U_F_G 4
#define Q100U_F_FO 5
#define Q100U_F_DEAD 6
#define Q100U_F_NULL 8
#define Q100U_F_DESK 9

/* by: 0 no class, 1 W95T_Q100FX, 2 W95T_Q100FX's atom. */
static const Q100UFind q100u_finds[] = {
    {"x_first", Q100U_F_FP, Q100U_F_NULL, 1, NULL},
    {"x_after1", Q100U_F_FP, Q100U_F_C1, 1, NULL},
    {"x_after3", Q100U_F_FP, Q100U_F_C3, 1, NULL},
    {"t_two", Q100U_F_FP, Q100U_F_NULL, 0, "two"},
    {"xt_three", Q100U_F_FP, Q100U_F_NULL, 1, "three"},
    {"t_case", Q100U_F_FP, Q100U_F_NULL, 0, "THREE"},
    {"t_empty", Q100U_F_FP, Q100U_F_NULL, 0, ""},
    {"x_grand", Q100U_F_FP, Q100U_F_NULL, 1, "four"},
    {"after_g", Q100U_F_FP, Q100U_F_G, 1, NULL},
    {"after_top", Q100U_F_FP, Q100U_F_FO, 1, NULL},
    {"after_self", Q100U_F_FP, Q100U_F_FP, 0, NULL},
    {"after_dead", Q100U_F_FP, Q100U_F_DEAD, 1, NULL},
    {"atom", Q100U_F_FP, Q100U_F_NULL, 2, NULL},
    {"any", Q100U_F_FP, Q100U_F_NULL, 0, NULL},
    {"in_c1", Q100U_F_C1, Q100U_F_NULL, 1, NULL},
    {"in_c2", Q100U_F_C2, Q100U_F_NULL, 1, NULL},
    {"top", Q100U_F_NULL, Q100U_F_NULL, 1, NULL},
    {"top_one", Q100U_F_NULL, Q100U_F_NULL, 1, "one"},
    {"desk", Q100U_F_DESK, Q100U_F_NULL, 1, NULL},
    {"dead_par", Q100U_F_DEAD, Q100U_F_NULL, 1, NULL},
};

static void q100u_phase_find(void)
{
    HWND windows[10];
    ATOM atom_x;
    DWORD index;
    HWND found;
    DWORD error;
    LPCSTR by;
    const Q100UFind *find;

    probe_phase("findex");
    probe_forget_windows(1);
    atom_x = q100u_class(Q100U_FX);
    q100u_class(Q100U_FY);
    windows[Q100U_F_FP] = q100u_make(Q100U_CLASS, "fp", WS_OVERLAPPED, NULL, 0, 0, 200, 150);
    windows[Q100U_F_C1] = q100u_make(Q100U_FX, "one", WS_CHILD, windows[Q100U_F_FP], 0, 0, 50, 40);
    windows[Q100U_F_C2] = q100u_make(Q100U_FY, "two", WS_CHILD, windows[Q100U_F_FP], 0, 0, 50, 40);
    windows[Q100U_F_C3] =
        q100u_make(Q100U_FX, "three", WS_CHILD, windows[Q100U_F_FP], 0, 0, 50, 40);
    windows[Q100U_F_G] = q100u_make(Q100U_FX, "four", WS_CHILD, windows[Q100U_F_C1], 0, 0, 20, 20);
    windows[Q100U_F_FO] = q100u_make(Q100U_FX, "five", WS_OVERLAPPED, NULL, 0, 0, 100, 80);
    windows[Q100U_F_DEAD] = q100u_make(Q100U_FY, "dead", WS_OVERLAPPED, NULL, 0, 0, 100, 80);
    DestroyWindow(windows[Q100U_F_DEAD]);
    windows[7] = NULL;
    windows[Q100U_F_NULL] = NULL;
    windows[Q100U_F_DESK] = GetDesktopWindow();
    probe_name_window(windows[Q100U_F_FP], "fp");
    probe_name_window(windows[Q100U_F_C1], "c1");
    probe_name_window(windows[Q100U_F_C2], "c2");
    probe_name_window(windows[Q100U_F_C3], "c3");
    probe_name_window(windows[Q100U_F_G], "g");
    probe_name_window(windows[Q100U_F_FO], "fo");
    probe_name_window(windows[Q100U_F_DESK], "desk");
    for (index = 0; index < sizeof(q100u_finds) / sizeof(q100u_finds[0]); index++) {
        find = &q100u_finds[index];
        by = find->by == 1 ? Q100U_FX : find->by == 2 ? (LPCSTR) MAKEINTATOM(atom_x) : NULL;
        SetLastError(Q100U_SENTINEL);
        found = FindWindowExA(windows[find->parent], windows[find->after], by, find->title);
        error = GetLastError();
        probe_start("fx");
        probe_str("c", find->name);
        probe_window("r", found);
        q100u_error("e", error);
        probe_end();
    }
    DestroyWindow(windows[Q100U_F_FO]);
    DestroyWindow(windows[Q100U_F_FP]);
    UnregisterClassA(Q100U_FX, q100u_instance);
    UnregisterClassA(Q100U_FY, q100u_instance);
    probe_forget_windows(1);
}

/* ---- a child destroyed from its parent's WM_DESTROY, and the tracking sizes ---------------- */

static void q100u_phase_destroy(void)
{
    HWND parent;
    HWND first;
    HWND second;
    DWORD alive[3];

    probe_forget_windows(1);
    parent = q100u_make(Q100U_CLASS, "dp", WS_OVERLAPPEDWINDOW, NULL, 60, 60, 200, 150);
    first = q100u_make(Q100U_CLASS, "k1", WS_CHILD | WS_VISIBLE, parent, 5, 5, 60, 30);
    second = q100u_make(Q100U_CLASS, "k2", WS_CHILD | WS_VISIBLE, parent, 70, 5, 60, 30);
    probe_name_window(parent, "dp");
    probe_name_window(first, "k1");
    probe_name_window(second, "k2");
    q100u_killer = parent;
    q100u_victim = first;
    q100u_tracing = 1;
    probe_phase("dchild");
    DestroyWindow(parent);
    q100u_tracing = 0;
    q100u_killer = NULL;
    alive[0] = (DWORD) IsWindow(parent);
    alive[1] = (DWORD) IsWindow(first);
    alive[2] = (DWORD) IsWindow(second);
    probe_start("dgone");
    probe_u32("dp", alive[0]);
    probe_u32("k1", alive[1]);
    probe_u32("k2", alive[2]);
    probe_end();
    q100u_pump(50);
    probe_forget_windows(1);
}

typedef struct Q100UMinMax
{
    const char *name;
    DWORD style;
    int child;
} Q100UMinMax;

static const Q100UMinMax q100u_minmaxes[6] = {
    {"n1", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, 0},
    {"n2", WS_OVERLAPPEDWINDOW, 0},
    {"n3", WS_POPUP | WS_CAPTION | WS_SYSMENU, 0},
    {"n4", WS_POPUP | WS_THICKFRAME, 0},
    {"n5", WS_CHILD | WS_THICKFRAME, 1},
    {"n6", WS_POPUP, 0},
};

static void q100u_phase_minmax(void)
{
    DWORD index;
    HWND parent = NULL;
    RECT small;
    RECT big;
    DWORD asks[2];

    probe_phase("minmax");
    for (index = 0; index < 6; index++) {
        q100u_mm_windows[index] =
            q100u_make(Q100U_CLASS, q100u_minmaxes[index].name, q100u_minmaxes[index].style,
                       q100u_minmaxes[index].child ? parent : NULL, 20, 20, 200, 150);
        if (index == 1) {
            parent = q100u_mm_windows[index];
        }
        q100u_mm_asks[index] = 0;
    }
    q100u_mm_set = 1;
    for (index = 0; index < 6; index++) {
        if (q100u_mm_windows[index] == NULL) {
            continue;
        }
        q100u_mm_asks[index] = 0;
        SetWindowPos(q100u_mm_windows[index], NULL, 10, 10, 30, 20, SWP_NOZORDER | SWP_NOACTIVATE);
        GetWindowRect(q100u_mm_windows[index], &small);
        asks[0] = q100u_mm_asks[index];
        SetWindowPos(q100u_mm_windows[index], NULL, 10, 10, 900, 700,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        GetWindowRect(q100u_mm_windows[index], &big);
        asks[1] = q100u_mm_asks[index] - asks[0];
        probe_start("mm");
        probe_str("w", q100u_minmaxes[index].name);
        probe_point("small", small.right - small.left, small.bottom - small.top);
        probe_point("big", big.right - big.left, big.bottom - big.top);
        probe_point("asks", (long) asks[0], (long) asks[1]);
        probe_end();
    }
    q100u_mm_set = 0;
    for (index = 0; index < 6; index++) {
        if (q100u_mm_windows[5 - index] != NULL && IsWindow(q100u_mm_windows[5 - index])) {
            DestroyWindow(q100u_mm_windows[5 - index]);
        }
        q100u_mm_windows[5 - index] = NULL;
    }
    q100u_pump(50);
}

static void q100u_run_usr(void)
{
    q100u_main = q100u_make(Q100U_CLASS, "Q100 usr", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 20, 20,
                            240, 160);
    probe_check(q100u_main != NULL, "main window");
    if (q100u_main == NULL) {
        return;
    }
    probe_name_window(q100u_main, "m");
    SetForegroundWindow(q100u_main);
    q100u_pump(150);
    q100u_phase_text();
    q100u_phase_tabs();
    q100u_phase_accel();
    q100u_phase_queue();
    q100u_phase_owned();
    q100u_phase_clip();
    q100u_phase_place();
    q100u_phase_find();
    q100u_phase_destroy();
    q100u_phase_minmax();
    DestroyWindow(q100u_main);
    q100u_pump(100);
}

/* ---- Q100USRS: the double-click time and WIN.INI ------------------------------------------- */

typedef struct Q100USpeed
{
    DWORD size;
    DWORD crc;
    int ini_had;
    char ini[24];
    char profile[24];
    int reg_had;
    char reg[24];
} Q100USpeed;

static int q100u_lower(int value)
{
    return value >= 'A' && value <= 'Z' ? value - 'A' + 'a' : value;
}

/* WIN.INI's bytes and a DoubleClickSpeed line found in them, whichever section it is in. */
static void q100u_speed_read(Q100USpeed *speed)
{
    static const char key[] = "doubleclickspeed=";
    char path[MAX_PATH + 16];
    HANDLE file;
    DWORD read = 0;
    DWORD index;
    DWORD match;
    DWORD used;
    HKEY handle;
    DWORD size;
    DWORD type;

    probe_zero(speed, sizeof(*speed));
    GetWindowsDirectoryA(path, MAX_PATH);
    lstrcatA(path, "\\WIN.INI");
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                       0, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        ReadFile(file, q100u_ini, Q100U_INI_CAP, &read, NULL);
        CloseHandle(file);
    }
    q100u_ini[read] = '\0';
    speed->size = read;
    speed->crc = probe_crc32(0, q100u_ini, read);
    for (index = 0; index < read; index++) {
        if (index != 0 && q100u_ini[index - 1] != '\n') {
            continue;
        }
        for (match = 0; key[match] != '\0' && index + match < read; match++) {
            if (q100u_lower(q100u_ini[index + match]) != key[match]) {
                break;
            }
        }
        if (key[match] != '\0') {
            continue;
        }
        speed->ini_had = 1;
        used = 0;
        for (index += match; index < read && q100u_ini[index] != '\r' && q100u_ini[index] != '\n' &&
                             used < sizeof(speed->ini) - 1;
             index++) {
            speed->ini[used++] = q100u_ini[index];
        }
        speed->ini[used] = '\0';
        break;
    }
    GetProfileStringA("windows", Q100U_SPEED, "none", speed->profile, sizeof(speed->profile));
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q100U_MOUSE_KEY, 0, KEY_READ, &handle) == ERROR_SUCCESS) {
        size = sizeof(speed->reg) - 1;
        speed->reg_had = RegQueryValueExA(handle, Q100U_SPEED, NULL, &type, (BYTE *) speed->reg,
                                          &size) == ERROR_SUCCESS;
        speed->reg[sizeof(speed->reg) - 1] = '\0';
        RegCloseKey(handle);
    }
}

static void q100u_speed_line(const char *what, BOOL answer)
{
    Q100USpeed speed;
    UINT time = GetDoubleClickTime();

    q100u_speed_read(&speed);
    probe_start("dc");
    probe_str("at", what);
    probe_u32("r", (DWORD) answer);
    probe_u32("dbl", time);
    probe_u32("ini", (DWORD) speed.ini_had);
    probe_str("iv", speed.ini_had ? speed.ini : "-");
    probe_str("pv", speed.profile);
    probe_u32("reg", (DWORD) speed.reg_had);
    probe_str("rv", speed.reg_had ? speed.reg : "-");
    probe_end();
    probe_start("dcf");
    probe_str("at", what);
    probe_u32("sz", speed.size);
    probe_hex("crc", speed.crc);
    probe_end();
}

static int q100u_same_speed(const Q100USpeed *one, const Q100USpeed *two)
{
    return one->ini_had == two->ini_had && lstrcmpA(one->ini, two->ini) == 0 &&
           one->reg_had == two->reg_had && lstrcmpA(one->reg, two->reg) == 0;
}

static void q100u_run_spi(void)
{
    Q100USpeed before;
    Q100USpeed after;
    UINT original = GetDoubleClickTime();
    BOOL answer;
    HKEY handle;
    int restored;

    probe_phase("spi");
    q100u_speed_read(&before);
    q100u_speed_line("pre", TRUE);
    answer = SetDoubleClickTime(0);
    q100u_speed_line("sdt0", answer);
    answer = SetDoubleClickTime(1234);
    q100u_speed_line("sdt1234", answer);
    answer = SystemParametersInfoA(SPI_SETDOUBLECLICKTIME, 0, NULL, 0);
    q100u_speed_line("spi0", answer);
    answer = SystemParametersInfoA(SPI_SETDOUBLECLICKTIME, 700, NULL, SPIF_UPDATEINIFILE);
    q100u_speed_line("spi700u", answer);
    answer = SystemParametersInfoA(SPI_SETDOUBLECLICKTIME, 800, NULL,
                                   SPIF_UPDATEINIFILE | SPIF_SENDWININICHANGE);
    q100u_speed_line("spi800us", answer);
    answer = SystemParametersInfoA(SPI_SETDOUBLECLICKTIME, 0, NULL, SPIF_UPDATEINIFILE);
    q100u_speed_line("spi0u", answer);

    /* Back as found: the time, WIN.INI's line and the registry's value. */
    SystemParametersInfoA(SPI_SETDOUBLECLICKTIME, original, NULL, 0);
    SetDoubleClickTime(original);
    WriteProfileStringA("windows", Q100U_SPEED, before.ini_had ? before.ini : NULL);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q100U_MOUSE_KEY, 0, KEY_ALL_ACCESS, &handle) ==
        ERROR_SUCCESS) {
        if (before.reg_had) {
            RegSetValueExA(handle, Q100U_SPEED, 0, REG_SZ, (const BYTE *) before.reg,
                           (DWORD) lstrlenA(before.reg) + 1);
        } else {
            RegDeleteValueA(handle, Q100U_SPEED);
        }
        RegCloseKey(handle);
    }
    q100u_speed_read(&after);
    restored = q100u_same_speed(&before, &after) && GetDoubleClickTime() == original;
    q100u_speed_line("post", TRUE);
    probe_start("restore");
    probe_u32("dbl", (DWORD) GetDoubleClickTime());
    probe_u32("same", (DWORD) (after.crc == before.crc && after.size == before.size));
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ---- Q100USRX: a rectangle 16-bit USER cannot read ------------------------------------------ */

static void q100u_clip_kid(void)
{
    BYTE *reserved;
    BYTE *committed;
    RECT *straddle;

    q100u_share = (Q100UShare *) q100u_map(Q100U_SHARE_NAME, Q100U_SHARE_SIZE);
    if (q100u_share == NULL) {
        ExitProcess(Q100U_CODE | 0x10);
    }
    q100u_share->stage = 1;
    if (q100u_get_clip != NULL) {
        q100u_share->clip_had = (DWORD) q100u_get_clip(&q100u_share->before);
    }
    /* A page reserved and never committed, and a rectangle whose end runs into one. */
    reserved = (BYTE *) VirtualAlloc(NULL, 8192, MEM_RESERVE, PAGE_NOACCESS);
    committed =
        reserved != NULL ? (BYTE *) VirtualAlloc(reserved, 4096, MEM_COMMIT, PAGE_READWRITE) : NULL;
    if (reserved == NULL || committed == NULL) {
        ExitProcess(Q100U_CODE | 0x11);
    }
    q100u_share->stage = 2;
    SetLastError(Q100U_SENTINEL);
    q100u_share->answer[0] = (DWORD) ClipCursor((const RECT *) (reserved + 4096));
    q100u_share->error[0] = GetLastError();
    if (q100u_get_clip != NULL) {
        q100u_get_clip(&q100u_share->after[0]);
    }
    q100u_share->stage = 3;
    straddle = (RECT *) (committed + 4096 - 8);
    straddle->left = 100;
    straddle->top = 100;
    SetLastError(Q100U_SENTINEL);
    q100u_share->answer[1] = (DWORD) ClipCursor(straddle);
    q100u_share->error[1] = GetLastError();
    if (q100u_get_clip != NULL) {
        q100u_get_clip(&q100u_share->after[1]);
    }
    q100u_share->stage = 4;
    ClipCursor(NULL);
    q100u_share->stage = 5;
    ExitProcess(Q100U_CODE | 0x01);
}

static int q100u_wait_process(HANDLE process, DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    for (;;) {
        if (MsgWaitForMultipleObjects(1, &process, FALSE, 50, QS_ALLINPUT) == WAIT_OBJECT_0) {
            return 1;
        }
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            return 0;
        }
    }
}

static void q100u_run_risky(void)
{
    PROCESS_INFORMATION process;
    DWORD code = 0xFFFFFFFFUL;
    DWORD index;

    probe_phase("uclip");
    probe_zero(q100u_share, sizeof(*q100u_share));
    if (probe_spawn_self(Q100U_KID_CLIP, &process)) {
        if (!q100u_wait_process(process.hProcess, 8000)) {
            TerminateProcess(process.hProcess, Q100U_CODE | 0xDE);
            WaitForSingleObject(process.hProcess, 2000);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    ClipCursor(NULL);
    probe_start("uclip");
    probe_hex("code", code);
    probe_u32("stage", q100u_share->stage);
    probe_u32("had", q100u_share->clip_had);
    probe_end();
    probe_start("uclipb");
    probe_rect("before", &q100u_share->before);
    probe_end();
    for (index = 0; index < 2; index++) {
        probe_start("uclipc");
        probe_str("c", index == 0 ? "reserved" : "straddle");
        probe_u32("r", q100u_share->answer[index]);
        q100u_error("e", q100u_share->error[index]);
        probe_rect("after", &q100u_share->after[index]);
        probe_end();
    }
}

/* ---- the entry ------------------------------------------------------------------------ */

void w95t_entry(void)
{
    char depth[8];
    HMODULE user;
    const char *id = Q100U_ID;
    int mode = 0;

    probe_no_fault_box();
    q100u_instance = GetModuleHandleA(NULL);
    user = GetModuleHandleA("USER32.DLL");
    q100u_get_clip = user != NULL ? (Q100UGetClip) GetProcAddress(user, "GetClipCursor") : NULL;
    if (probe_has_argument(Q100U_KID_CLIP)) {
        q100u_clip_kid();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q100U_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q100U_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q100U_DEPTH, "1");
    /* "/usrx" holds "/usr": asked first. */
    if (probe_has_argument("/usrx")) {
        id = Q100U_X_ID;
        mode = 2;
    } else if (probe_has_argument("/spi")) {
        id = Q100U_SPI_ID;
        mode = 1;
    }
    probe_begin(id);
    probe_in_init(id);
    probe_env("start");
    q100u_class(Q100U_CLASS);
    q100u_share = (Q100UShare *) q100u_map(Q100U_SHARE_NAME, Q100U_SHARE_SIZE);
    probe_check(q100u_share != NULL, "shared block");
    probe_start("bind");
    probe_u32("getclip", (DWORD) (q100u_get_clip != NULL));
    probe_end();
    if (q100u_share != NULL) {
        if (mode == 2) {
            q100u_run_risky();
        } else if (mode == 1) {
            q100u_run_spi();
        } else {
            q100u_run_usr();
        }
    }
    probe_env("end");
    probe_finish();
}
