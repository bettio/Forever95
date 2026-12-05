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
 * A window of another process or thread raised from under a window of this
 * program, or left behind by a parent that moved: what it is told and what
 * the screen shows afterwards. Our window system owes such a window its
 * covered part only by rules no probe has measured (window.c's gain_foreground
 * and owe_children_left). One entry, Q100RAIS (/raise):
 *
 *   rd, rh: c, the window of a child process (/q100rkid), is made active;
 *     this program's y is shown over c's top right corner, caption and client,
 *     without the activation; this program's a, clear of both, is made active.
 *     Then a is destroyed (rd) or hidden (rh), so that c, the window active
 *     before a, takes the activation back from under y. Is c raised over y,
 *     and is it told WM_NCPAINT, WM_ERASEBKGND and WM_PAINT for the part y
 *     covered? The screen is read where y lay over c, before and after;
 *   rs: the same raise by a plain SetForegroundWindow(c) while y is active,
 *     the activation by call our window system already repaints for;
 *   td, th: rd and rh with ct, a window of this program's second thread;
 *   mc, mn: m, this program's window, holding k, a child its second thread
 *     made, moved far with its pixels carried (mc) and with SWP_NOCOPYBITS
 *     (mn): what k is told, and k's pixels where it shows now;
 *   mg: d, m's child with WS_CLIPCHILDREN, grown from nothing high and moved
 *     in one SetWindowPos while k2, the second thread's child inside it,
 *     waits to be drawn (Paint's colour box in its dock).
 *
 * Lines: "cm" one message the target window was given (k=S sent, D
 * dispatched by its own loop; a region's or a clip box's type and box, a
 * paint's update rectangle before BeginPaint and rcPaint after, WINDOWPOS
 * flags and place), "cmn" how many, "st" the foreground window, "z" the
 * stack from the top (this program's windows and the target by letter, "+n"
 * other visible windows), "px" the screen sampled every fourth pixel on a
 * rectangle: how many pixels hold the target's brush (own), the cover's
 * (cov) or anything else (oth), and a CRC of them all; "kid", "thr" and
 * "made" the helpers' set-up.
 *
 * The target's procedure keeps what it is told in the shared block Q100RSHR,
 * whichever process or thread it runs in, and only this program's first
 * thread writes lines. The child never ends while its window is active:
 * Windows 95 would hand the activation to Program Manager, which would leave
 * its icon. The pointer is parked in the screen's corner, away from every
 * pixel read.
 */

#include "PROBEIN.H"
#include "PROBEPX.H"

#define RAIS_ID "Q100RAIS"
#define RAIS_W_MODE "/raise"
#define RAIS_W_KID "/q100rkid"
#define RAIS_DEPTH "Q100RDEPTH"
#define RAIS_CODE 0xA1000000UL

#define RAIS_SHARE_NAME "Q100RSHR"
#define RAIS_SHARE_SIZE 8192
#define RAIS_ENTRIES 64

#define RAIS_TARGET_CLASS "W95T_Q100RC"
#define RAIS_KID_CLASS "W95T_Q100RK"
#define RAIS_COVER_CLASS "W95T_Q100RY"
#define RAIS_PLAIN_CLASS "W95T_Q100RA"
#define RAIS_DOCK_CLASS "W95T_Q100RD"
#define RAIS_CONTROL_CLASS "W95T_Q100RT"

/* Brushes no frame, caption or system colour uses, so a pixel says whose it is. */
#define RAIS_OWN_RGB RGB(0x00, 0x80, 0x40)
#define RAIS_COVER_RGB RGB(0x80, 0x00, 0x40)
#define RAIS_KID_RGB RGB(0x40, 0x40, 0xC0)
#define RAIS_DOCK_RGB RGB(0xC0, 0xC0, 0x40)

/* The second thread's orders, sent from the first. */
#define RAIS_DO (WM_USER + 0x1A0)
#define RAIS_DO_TARGET 1
#define RAIS_DO_KID 2
#define RAIS_DO_DROP 3
#define RAIS_DO_QUIT 4

#define RAIS_LIFE_TIMER 0xA1
#define RAIS_LIFE_TICK_MS 250
#define RAIS_KID_LIFE_MS 40000
#define RAIS_READY_MS 5000
#define RAIS_SETTLE_MS 150
#define RAIS_STEP_MS 60
#define RAIS_AFTER_MS 500
#define RAIS_LATE_MS 27000

/* Where everything stands: c's and ct's window, y over c's top right, a clear of both. */
#define RAIS_TX 60
#define RAIS_TY 60
#define RAIS_TW 260
#define RAIS_TH 200
#define RAIS_YX 200
#define RAIS_YY 20
#define RAIS_YW 220
#define RAIS_YH 160

/* One message the target was given, as it saw it. */
typedef struct RaisEntry
{
    DWORD message;
    DWORD wparam;
    DWORD lparam;
    DWORD kind;
    DWORD info;
    DWORD has;
    RECT rect;
    RECT rect2;
} RaisEntry;

typedef struct RaisShare
{
    volatile LONG recording;
    volatile LONG count;
    volatile LONG lost;
    volatile DWORD ready;
    volatile DWORD stop;
    volatile DWORD window;
    volatile DWORD kid_tid;
    RaisEntry entries[RAIS_ENTRIES];
} RaisShare;

static HINSTANCE rais_instance;
static DWORD rais_started;
static RaisShare *rais_share;
static int rais_in_kid;
static int rais_depth;
static int rais_dispatching;
static DWORD rais_kid_started;

static HWND rais_c;
static HWND rais_ct;
static HWND rais_y;
static HWND rais_a;
static HWND rais_m;
static HWND rais_d;
static HWND rais_k;
static HWND rais_k2;
static HWND rais_control;
static HANDLE rais_thread;
static HANDLE rais_thread_ready;
static DWORD rais_thread_id;
static DWORD rais_main_tid;
static HANDLE rais_kid_process;
static DWORD rais_kid_pid;
static char rais_line[100];
static char rais_text[32];

/* ---- helpers ----------------------------------------------------------------------- */

static void rais_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static int rais_late(const char *what)
{
    if (GetTickCount() - rais_started < RAIS_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static RaisShare *rais_map(void)
{
    HANDLE mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0,
                                        RAIS_SHARE_SIZE, RAIS_SHARE_NAME);

    if (mapping == NULL) {
        return NULL;
    }
    return (RaisShare *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
}

static void rais_register(const char *name, WNDPROC proc, HBRUSH brush)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = rais_instance;
    wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = brush;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

/* ---- what the target is told ------------------------------------------------------------ */

static int rais_kept(UINT message)
{
    if (message == WM_NCHITTEST || message == WM_SETCURSOR || message == WM_MOUSEACTIVATE) {
        return 0;
    }
    if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) {
        return 0;
    }
    if (message >= WM_NCMOUSEMOVE && message <= 0x00A9) {
        return 0;
    }
    return message != WM_TIMER && message != 0x0118 && message != WM_ENTERIDLE;
}

/* A slot of the shared block, or NULL; it counts only once it is whole (rais_commit). */
static RaisEntry *rais_slot(UINT message, WPARAM wparam, LPARAM lparam, char kind)
{
    RaisEntry *entry;
    LONG index;

    if (rais_share == NULL || !rais_share->recording || !rais_kept(message)) {
        return NULL;
    }
    index = rais_share->count;
    if (index >= RAIS_ENTRIES) {
        rais_share->lost++;
        return NULL;
    }
    entry = &rais_share->entries[index];
    probe_zero(entry, sizeof(*entry));
    entry->message = message;
    entry->wparam = (DWORD) wparam;
    entry->lparam = (DWORD) lparam;
    entry->kind = (DWORD) (BYTE) kind;
    return entry;
}

static void rais_commit(RaisEntry *entry)
{
    if (entry != NULL && rais_share != NULL) {
        rais_share->count = (LONG) (entry - rais_share->entries) + 1;
    }
}

/*
 * The procedure of c, ct, k and k2: everything they are told is kept, with
 * a region's or a DC's box read before DefWindowProcA draws, and a paint's
 * update rectangle read before BeginPaint takes it.
 */
static LRESULT CALLBACK rais_target_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind;
    RaisEntry *entry;
    PAINTSTRUCT paint;
    RECT update;
    LRESULT result;
    int has_update;

    rais_depth++;
    kind = rais_dispatching && rais_depth == 1 ? 'D' : 'S';
    if (message == WM_TIMER && wparam == RAIS_LIFE_TIMER) {
        if (rais_in_kid && rais_share != NULL &&
            (rais_share->stop || GetTickCount() - rais_kid_started >= RAIS_KID_LIFE_MS)) {
            KillTimer(window, RAIS_LIFE_TIMER);
            DestroyWindow(window);
        }
        rais_depth--;
        return 0;
    }
    if (message == WM_PAINT) {
        /*
         * The paint's slot is taken before BeginPaint, so that the erase it
         * sends comes after it, as it came; rcPaint is filled in afterwards.
         */
        probe_zero(&update, sizeof(update));
        has_update = GetUpdateRect(window, &update, FALSE);
        entry = rais_slot(message, wparam, lparam, kind);
        if (entry != NULL) {
            entry->info = (DWORD) (has_update != 0);
            entry->rect = update;
            entry->has = 1;
            rais_commit(entry);
        }
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        if (entry != NULL) {
            entry->info |= paint.fErase ? 2UL : 0UL;
            entry->rect2 = paint.rcPaint;
            entry->has = 3;
        }
        rais_depth--;
        return 0;
    }
    entry = rais_slot(message, wparam, lparam, kind);
    if (entry != NULL) {
        if (message == WM_NCPAINT && wparam != 1) {
            entry->info = (DWORD) GetRgnBox((HRGN) wparam, &entry->rect);
            entry->has = 1;
        } else if (message == WM_ERASEBKGND) {
            entry->info = (DWORD) GetClipBox((HDC) wparam, &entry->rect);
            entry->has = 1;
        } else if ((message == WM_WINDOWPOSCHANGING || message == WM_WINDOWPOSCHANGED) &&
                   lparam != 0) {
            const WINDOWPOS *pos = (const WINDOWPOS *) lparam;

            entry->wparam = pos->flags;
            entry->lparam = (DWORD) pos->hwndInsertAfter;
            entry->rect.left = pos->x;
            entry->rect.top = pos->y;
            entry->rect.right = pos->cx;
            entry->rect.bottom = pos->cy;
            entry->has = 1;
        }
        rais_commit(entry);
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (message == WM_DESTROY && rais_in_kid) {
        PostQuitMessage(0);
    }
    rais_depth--;
    return result;
}

/* ---- the child process: c ------------------------------------------------------------------ */

static void rais_kid(void)
{
    MSG message;
    HWND window;

    rais_in_kid = 1;
    rais_kid_started = GetTickCount();
    rais_share = rais_map();
    if (rais_share == NULL) {
        ExitProcess(RAIS_CODE | 0xEF);
    }
    rais_register(RAIS_TARGET_CLASS, rais_target_proc, CreateSolidBrush(RAIS_OWN_RGB));
    window = CreateWindowA(RAIS_TARGET_CLASS, "Q100 c", WS_OVERLAPPEDWINDOW, RAIS_TX, RAIS_TY,
                           RAIS_TW, RAIS_TH, NULL, NULL, rais_instance, NULL);
    if (window == NULL) {
        ExitProcess(RAIS_CODE | 0xEE);
    }
    ShowWindow(window, SW_SHOWNOACTIVATE);
    UpdateWindow(window);
    SetTimer(window, RAIS_LIFE_TIMER, RAIS_LIFE_TICK_MS, NULL);
    rais_share->kid_tid = GetCurrentThreadId();
    rais_share->window = (DWORD) window;
    rais_share->ready = 1;
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        rais_dispatching = 1;
        DispatchMessageA(&message);
        rais_dispatching = 0;
    }
    ExitProcess(RAIS_CODE | 0x01);
}

/* ---- the second thread: ct, k and k2 ---------------------------------------------------- */

static LRESULT CALLBACK rais_control_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message != RAIS_DO) {
        return DefWindowProcA(window, message, wparam, lparam);
    }
    switch (wparam) {
    case RAIS_DO_TARGET:
        rais_ct = CreateWindowA(RAIS_TARGET_CLASS, "Q100 ct", WS_OVERLAPPEDWINDOW, RAIS_TX, RAIS_TY,
                                RAIS_TW, RAIS_TH, NULL, NULL, rais_instance, NULL);
        if (rais_ct != NULL) {
            ShowWindow(rais_ct, SW_SHOWNOACTIVATE);
            UpdateWindow(rais_ct);
        }
        return (LRESULT) rais_ct;
    case RAIS_DO_KID:
        /* lParam is the parent; k inside m, k2 inside d. */
        return (LRESULT) CreateWindowA(RAIS_KID_CLASS, "Q100 k", WS_CHILD | WS_VISIBLE | WS_BORDER,
                                       20, 10, 120, 70, (HWND) lparam, NULL, rais_instance, NULL);
    case RAIS_DO_DROP:
        if (lparam != 0 && IsWindow((HWND) lparam)) {
            DestroyWindow((HWND) lparam);
        }
        return 0;
    case RAIS_DO_QUIT:
        PostQuitMessage(0);
        return 0;
    default:
        return 0;
    }
}

static DWORD WINAPI rais_thread_main(LPVOID parameter)
{
    MSG message;

    (void) parameter;
    rais_control = CreateWindowA(RAIS_CONTROL_CLASS, "Q100 tc", WS_POPUP, 0, 0, 10, 10, NULL, NULL,
                                 rais_instance, NULL);
    SetEvent(rais_thread_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        rais_dispatching = 1;
        DispatchMessageA(&message);
        rais_dispatching = 0;
    }
    if (rais_control != NULL) {
        DestroyWindow(rais_control);
    }
    return 0;
}

static HWND rais_order(WPARAM what, HWND parameter)
{
    if (rais_control == NULL) {
        return NULL;
    }
    return (HWND) SendMessageA(rais_control, RAIS_DO, what, (LPARAM) parameter);
}

static void rais_thread_start(void)
{
    DWORD start;

    rais_thread_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    rais_thread = CreateThread(NULL, 0, rais_thread_main, NULL, 0, &rais_thread_id);
    start = GetTickCount();
    while (rais_thread != NULL && WaitForSingleObject(rais_thread_ready, 20) != WAIT_OBJECT_0 &&
           GetTickCount() - start < RAIS_READY_MS) {
        rais_pump(0);
    }
    probe_start("thr");
    probe_u32("made", (DWORD) (rais_thread != NULL));
    probe_u32("ready", (DWORD) (rais_control != NULL));
    probe_end();
}

static void rais_thread_end(void)
{
    DWORD start = GetTickCount();

    if (rais_control != NULL) {
        PostMessageA(rais_control, RAIS_DO, RAIS_DO_QUIT, 0);
    }
    while (rais_thread != NULL && WaitForSingleObject(rais_thread, 20) != WAIT_OBJECT_0 &&
           GetTickCount() - start < 5000) {
        rais_pump(0);
    }
    if (rais_thread != NULL) {
        CloseHandle(rais_thread);
        rais_thread = NULL;
    }
    if (rais_thread_ready != NULL) {
        CloseHandle(rais_thread_ready);
        rais_thread_ready = NULL;
    }
    rais_control = NULL;
}

/* ---- naming and reading back ---------------------------------------------------------- */

static char rais_letter(HWND window)
{
    if (window == NULL) {
        return '\0';
    }
    if (window == rais_c) {
        return 'c';
    }
    if (window == rais_ct) {
        return 't';
    }
    if (window == rais_y) {
        return 'y';
    }
    if (window == rais_a) {
        return 'a';
    }
    if (window == rais_m) {
        return 'm';
    }
    if (window == rais_d) {
        return 'd';
    }
    if (window == rais_k) {
        return 'k';
    }
    if (window == rais_k2) {
        return 'q';
    }
    return '\0';
}

/* A window value as text: null, a letter, a well-known class's token, top/bottom, or other. */
static void rais_who(const char *key, DWORD value)
{
    char letter = rais_letter((HWND) value);

    if (value == 0) {
        probe_str(key, "null");
        return;
    }
    if (value == 1) {
        probe_str(key, "bottom");
        return;
    }
    if (value == 0xFFFFFFFFUL || value == 0xFFFFFFFEUL) {
        probe_str(key, value == 0xFFFFFFFFUL ? "topmost" : "notopmost");
        return;
    }
    if (letter != '\0') {
        rais_text[0] = letter;
        rais_text[1] = '\0';
        probe_str(key, rais_text);
        return;
    }
    rais_text[0] = '\0';
    GetClassNameA((HWND) value, rais_text, sizeof(rais_text) - 1);
    if (lstrcmpA(rais_text, "Progman") == 0 || lstrcmpA(rais_text, "tty") == 0) {
        probe_str(key, rais_text);
        return;
    }
    probe_str(key, IsWindow((HWND) value) ? "other" : "gone");
}

static void rais_thread_value(const char *key, DWORD value)
{
    if (value == 0) {
        probe_str(key, "0");
    } else if (value == rais_main_tid) {
        probe_str(key, "main");
    } else if (value == rais_thread_id) {
        probe_str(key, "second");
    } else if (rais_share != NULL && value == rais_share->kid_tid) {
        probe_str(key, "kid");
    } else {
        probe_str(key, "other");
    }
}

/* Any other argument: small numbers as they are, a window by name, the rest as "set". */
static void rais_value(const char *key, DWORD value)
{
    if (value < 0x10000UL) {
        probe_hex(key, value);
    } else if (IsWindow((HWND) value)) {
        rais_who(key, value);
    } else {
        probe_str(key, "set");
    }
}

static void rais_record_start(void)
{
    if (rais_share != NULL) {
        rais_share->recording = 0;
        rais_share->count = 0;
        rais_share->lost = 0;
        rais_share->recording = 1;
    }
}

/* What the target was told since rais_record_start, as cm lines. */
static void rais_record_lines(const char *tag)
{
    LONG count;
    LONG index;
    const char *name;
    char kind[2];

    if (rais_share == NULL) {
        return;
    }
    rais_share->recording = 0;
    count = rais_share->count;
    for (index = 0; index < count && index < RAIS_ENTRIES; index++) {
        const RaisEntry *entry = &rais_share->entries[index];

        kind[0] = (char) entry->kind;
        kind[1] = '\0';
        probe_start("cm");
        probe_str("c", tag);
        probe_u32("i", (DWORD) index);
        probe_str("k", kind);
        name = probe_message_name(entry->message);
        if (name != NULL) {
            probe_str("m", name);
        } else {
            probe_hex("m", entry->message);
        }
        switch (entry->message) {
        case WM_NCPAINT:
            if (entry->wparam == 1) {
                probe_str("w", "1");
            } else {
                probe_u32("rt", entry->info);
                probe_rect("r", &entry->rect);
            }
            break;
        case WM_ERASEBKGND:
            probe_u32("rt", entry->info);
            probe_rect("r", &entry->rect);
            break;
        case WM_PAINT:
            probe_u32("u", entry->info & 1);
            probe_u32("er", (entry->info >> 1) & 1);
            probe_rect("r", &entry->rect);
            probe_rect("p", &entry->rect2);
            break;
        case WM_WINDOWPOSCHANGING:
        case WM_WINDOWPOSCHANGED:
            probe_hex("f", entry->wparam);
            rais_who("a", entry->lparam);
            probe_point("pos", entry->rect.left, entry->rect.top);
            probe_point("sz", entry->rect.right, entry->rect.bottom);
            break;
        case WM_ACTIVATE:
        case WM_NCACTIVATE:
            probe_hex("w", entry->wparam);
            rais_who("l", entry->lparam);
            break;
        case WM_ACTIVATEAPP:
            probe_hex("w", entry->wparam);
            rais_thread_value("l", entry->lparam);
            break;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            rais_who("w", entry->wparam);
            break;
        default:
            rais_value("w", entry->wparam);
            rais_value("l", entry->lparam);
            break;
        }
        probe_end();
    }
    probe_start("cmn");
    probe_str("c", tag);
    probe_u32("n", (DWORD) count);
    probe_u32("lost", (DWORD) rais_share->lost);
    probe_end();
}

/* A long text in up to three fields of 24 characters, key0 to key2; "more=1" past them. */
static void rais_fields(const char *key, const char *text)
{
    static const char *const suffix[] = {"0", "1", "2"};
    char piece[25];
    char name[8];
    DWORD length = (DWORD) lstrlenA(text);
    DWORD field;
    DWORD at;

    for (field = 0; field < 3; field++) {
        if (field != 0 && field * 24 >= length) {
            break;
        }
        for (at = 0; at < 24 && field * 24 + at < length; at++) {
            piece[at] = text[field * 24 + at];
        }
        piece[at] = '\0';
        lstrcpyA(name, key);
        lstrcatA(name, suffix[field]);
        probe_str(name, at != 0 ? piece : "-");
    }
    if (length > 72) {
        probe_u32("more", 1);
    }
}

static void rais_put(DWORD *length, const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && *length + 1 < sizeof(rais_line); index++) {
        rais_line[*length] = text[index];
        (*length)++;
    }
    rais_line[*length] = '\0';
}

/* The foreground window, and the stack from the top: letters, "-" hidden, "+n" others. */
static void rais_state(const char *tag, const char *when)
{
    HWND window = GetTopWindow(NULL);
    DWORD length = 0;
    DWORD others = 0;
    DWORD guard = 0;
    char token[3];
    char digits[4];

    probe_start("st");
    probe_str("c", tag);
    probe_str("w", when);
    rais_who("fg", (DWORD) GetForegroundWindow());
    probe_end();
    rais_line[0] = '\0';
    while (window != NULL && guard < 300) {
        char letter = rais_letter(window);

        guard++;
        if (letter == '\0') {
            if (IsWindowVisible(window)) {
                others++;
            }
        } else {
            if (others != 0) {
                digits[0] = '+';
                digits[1] = (char) ('0' + (others > 9 ? 9 : others));
                digits[2] = '.';
                digits[3] = '\0';
                rais_put(&length, digits);
                others = 0;
            }
            token[0] = letter;
            token[1] = IsWindowVisible(window) ? '\0' : '-';
            token[2] = '\0';
            rais_put(&length, token);
            rais_put(&length, ".");
        }
        window = GetWindow(window, GW_HWNDNEXT);
    }
    /* Other windows below the last named one, as "+n" at the end. */
    if (others != 0) {
        token[0] = '+';
        token[1] = (char) ('0' + (others > 9 ? 9 : others));
        token[2] = '\0';
        rais_put(&length, token);
    } else if (length != 0) {
        rais_line[length - 1] = '\0';
    }
    probe_start("z");
    probe_str("c", tag);
    probe_str("w", when);
    rais_fields("z", rais_line[0] != '\0' ? rais_line : "-");
    probe_end();
}

/* The screen every fourth pixel over @p rect: the target's brush, the cover's, or other. */
static void rais_pixels(const char *tag, const char *when, const RECT *rect, COLORREF own,
                        COLORREF cover)
{
    HDC screen = GetDC(NULL);
    long x;
    long y;
    DWORD seen = 0;
    DWORD mine = 0;
    DWORD theirs = 0;
    DWORD other = 0;
    DWORD crc = 0;
    COLORREF pixel;

    for (y = rect->top + 1; y < rect->bottom; y += 4) {
        for (x = rect->left + 1; x < rect->right; x += 4) {
            pixel = GetPixel(screen, (int) x, (int) y);
            seen++;
            if (pixel == own) {
                mine++;
            } else if (pixel == cover) {
                theirs++;
            } else {
                other++;
            }
            crc = probe_crc32(crc, &pixel, sizeof(pixel));
        }
    }
    ReleaseDC(NULL, screen);
    probe_start("px");
    probe_str("c", tag);
    probe_str("w", when);
    probe_rect("r", rect);
    probe_u32("n", seen);
    probe_u32("own", mine);
    probe_u32("cov", theirs);
    probe_u32("oth", other);
    probe_hex("crc", crc);
    probe_end();
}

/* Where the cover lies over @p target: the whole windows, and the target's client. */
static int rais_overlap(HWND target, RECT *whole, RECT *client)
{
    RECT target_rect;
    RECT cover_rect;
    RECT inside;
    POINT corner;

    if (target == NULL || rais_y == NULL) {
        return 0;
    }
    GetWindowRect(target, &target_rect);
    GetWindowRect(rais_y, &cover_rect);
    GetClientRect(target, &inside);
    corner.x = 0;
    corner.y = 0;
    ClientToScreen(target, &corner);
    OffsetRect(&inside, corner.x, corner.y);
    if (!IntersectRect(whole, &target_rect, &cover_rect)) {
        SetRect(whole, 0, 0, 0, 0);
    }
    if (!IntersectRect(client, &inside, &cover_rect)) {
        SetRect(client, 0, 0, 0, 0);
    }
    return 1;
}

/* ---- the raise cases ----------------------------------------------------------------------- */

#define RAIS_GO_DESTROY 0
#define RAIS_GO_HIDE 1
#define RAIS_GO_CALL 2

static void rais_overlap_lines(const char *tag, const char *when, HWND target)
{
    RECT whole;
    RECT client;
    char key[8];

    if (!rais_overlap(target, &whole, &client)) {
        return;
    }
    rais_pixels(tag, when, &whole, RAIS_OWN_RGB, RAIS_COVER_RGB);
    lstrcpyA(key, when);
    lstrcatA(key, "c");
    rais_pixels(tag, key, &client, RAIS_OWN_RGB, RAIS_COVER_RGB);
}

/*
 * The target active, y over it without the activation, then a active from
 * the target (or y, for the call); then a goes, or the target is called to
 * the front. What the target is told from then on is kept.
 */
static void rais_case(const char *tag, HWND target, int go)
{
    if (rais_late(tag)) {
        return;
    }
    if (target == NULL || !IsWindow(target)) {
        probe_start("case");
        probe_str("c", tag);
        probe_str("r", "notarget");
        probe_end();
        return;
    }
    /* The target first: y, perhaps active, goes only once it no longer holds the activation. */
    SetForegroundWindow(target);
    rais_pump(RAIS_SETTLE_MS);
    SetWindowPos(rais_y, HWND_BOTTOM, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_HIDEWINDOW);
    rais_pump(RAIS_STEP_MS);
    SetWindowPos(rais_y, HWND_TOP, RAIS_YX, RAIS_YY, RAIS_YW, RAIS_YH,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    UpdateWindow(rais_y);
    rais_pump(RAIS_SETTLE_MS);
    if (go == RAIS_GO_CALL) {
        SetForegroundWindow(rais_y);
    } else {
        rais_a = CreateWindowA(RAIS_PLAIN_CLASS, "Q100 a", WS_OVERLAPPEDWINDOW, 400, 300, 200, 140,
                               NULL, NULL, rais_instance, NULL);
        ShowWindow(rais_a, SW_SHOWNORMAL);
        UpdateWindow(rais_a);
        SetForegroundWindow(rais_a);
    }
    rais_pump(RAIS_SETTLE_MS);
    probe_start("case");
    probe_str("c", tag);
    probe_str("go", go == RAIS_GO_DESTROY ? "destroy" : go == RAIS_GO_HIDE ? "hide" : "call");
    rais_who("t", (DWORD) target);
    probe_end();
    rais_state(tag, "pre");
    rais_overlap_lines(tag, "pre", target);
    rais_record_start();
    switch (go) {
    case RAIS_GO_DESTROY:
        DestroyWindow(rais_a);
        rais_a = NULL;
        break;
    case RAIS_GO_HIDE:
        ShowWindow(rais_a, SW_HIDE);
        break;
    default:
        SetForegroundWindow(target);
        break;
    }
    rais_pump(RAIS_AFTER_MS);
    rais_record_lines(tag);
    rais_state(tag, "post");
    rais_overlap_lines(tag, "post", target);
    if (rais_a != NULL) {
        DestroyWindow(rais_a);
        rais_a = NULL;
    }
    rais_pump(RAIS_SETTLE_MS);
}

/* ---- the child process's c ---------------------------------------------------------------- */

static void rais_kid_start(void)
{
    PROCESS_INFORMATION process;
    DWORD start;
    BOOL spawned;

    rais_share->ready = 0;
    rais_share->stop = 0;
    rais_share->window = 0;
    spawned = probe_spawn_self(RAIS_W_KID, &process);
    start = GetTickCount();
    while (spawned && !rais_share->ready && GetTickCount() - start < RAIS_READY_MS) {
        rais_pump(20);
    }
    if (spawned) {
        rais_kid_process = process.hProcess;
        rais_kid_pid = process.dwProcessId;
        CloseHandle(process.hThread);
    }
    rais_c = rais_share->ready ? (HWND) rais_share->window : NULL;
    probe_start("kid");
    probe_u32("spawned", (DWORD) (spawned != 0));
    probe_u32("ready", (DWORD) rais_share->ready);
    probe_end();
}

/* The child goes only once its window has given the activation back. */
static void rais_kid_end(HWND fallback)
{
    DWORD start = GetTickCount();
    DWORD code = 0;
    int killed = 0;

    if (rais_c != NULL && GetForegroundWindow() == rais_c && fallback != NULL) {
        SetForegroundWindow(fallback);
        rais_pump(RAIS_SETTLE_MS);
    }
    rais_share->stop = 1;
    if (rais_kid_process != NULL) {
        while (WaitForSingleObject(rais_kid_process, 20) != WAIT_OBJECT_0) {
            rais_pump(0);
            if (GetTickCount() - start >= 3000) {
                TerminateProcess(rais_kid_process, 0xDEAD);
                WaitForSingleObject(rais_kid_process, 2000);
                killed = 1;
                break;
            }
        }
        GetExitCodeProcess(rais_kid_process, &code);
        CloseHandle(rais_kid_process);
        rais_kid_process = NULL;
    }
    probe_start("kidend");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
    rais_c = NULL;
}

/* ---- a parent moved or grown, its second thread's child inside ------------------------------ */

static void rais_kid_pixels(const char *tag, const char *when, HWND kid)
{
    RECT rect;

    if (kid == NULL || !IsWindow(kid)) {
        return;
    }
    GetWindowRect(kid, &rect);
    rais_pixels(tag, when, &rect, RAIS_KID_RGB, RAIS_DOCK_RGB);
}

static void rais_move_case(const char *tag, HWND kid, HWND moved, long x, long y, long width,
                           long height, UINT flags)
{
    if (rais_late(tag)) {
        return;
    }
    probe_start("case");
    probe_str("c", tag);
    rais_who("w", (DWORD) moved);
    probe_point("to", x, y);
    probe_point("sz", width, height);
    probe_hex("f", flags);
    probe_u32("kid", (DWORD) (kid != NULL));
    probe_end();
    if (kid == NULL || moved == NULL) {
        return;
    }
    rais_kid_pixels(tag, "pre", kid);
    rais_record_start();
    SetWindowPos(moved, NULL, (int) x, (int) y, (int) width, (int) height,
                 flags | SWP_NOZORDER | SWP_NOACTIVATE);
    rais_pump(RAIS_AFTER_MS);
    rais_record_lines(tag);
    rais_kid_pixels(tag, "post", kid);
}

static void rais_moves(void)
{
    RECT rect;

    rais_m = CreateWindowA(RAIS_PLAIN_CLASS, "Q100 m", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 20,
                           20, 300, 220, NULL, NULL, rais_instance, NULL);
    ShowWindow(rais_m, SW_SHOWNORMAL);
    UpdateWindow(rais_m);
    SetForegroundWindow(rais_m);
    /* y goes only once m holds the activation, which would otherwise fall to Program Manager. */
    ShowWindow(rais_y, SW_HIDE);
    rais_k = rais_order(RAIS_DO_KID, rais_m);
    rais_pump(RAIS_SETTLE_MS);
    GetWindowRect(rais_m, &rect);
    probe_start("made");
    probe_str("w", "m");
    probe_rect("rc", &rect);
    probe_u32("k", (DWORD) (rais_k != NULL));
    probe_u32("kthr",
              (DWORD) (rais_k != NULL && GetWindowThreadProcessId(rais_k, NULL) == rais_thread_id));
    probe_end();
    rais_move_case("mc", rais_k, rais_m, 320, 220, 300, 220, 0);
    rais_move_case("mn", rais_k, rais_m, 20, 20, 300, 220, SWP_NOCOPYBITS);
    rais_order(RAIS_DO_DROP, rais_k);
    rais_k = NULL;
    rais_d = CreateWindowA(RAIS_DOCK_CLASS, "Q100 d", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0,
                           280, 0, rais_m, NULL, rais_instance, NULL);
    rais_k2 = rais_order(RAIS_DO_KID, rais_d);
    rais_pump(RAIS_SETTLE_MS);
    probe_start("made");
    probe_str("w", "d");
    probe_u32("d", (DWORD) (rais_d != NULL));
    probe_u32("k2", (DWORD) (rais_k2 != NULL));
    probe_end();
    rais_move_case("mg", rais_k2, rais_d, 0, 100, 280, 90, 0);
    rais_order(RAIS_DO_DROP, rais_k2);
    rais_k2 = NULL;
    if (rais_d != NULL) {
        DestroyWindow(rais_d);
        rais_d = NULL;
    }
}

/* ---- the entry ---------------------------------------------------------------------------- */

static LRESULT CALLBACK rais_plain_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static void rais_entry(void)
{
    rais_share = rais_map();
    if (rais_share == NULL) {
        probe_start("share");
        probe_str("r", "none");
        probe_end();
        probe_check(0, "share");
        return;
    }
    rais_share->recording = 0;
    rais_register(RAIS_TARGET_CLASS, rais_target_proc, CreateSolidBrush(RAIS_OWN_RGB));
    rais_register(RAIS_KID_CLASS, rais_target_proc, CreateSolidBrush(RAIS_KID_RGB));
    rais_register(RAIS_COVER_CLASS, rais_plain_proc, CreateSolidBrush(RAIS_COVER_RGB));
    rais_register(RAIS_PLAIN_CLASS, rais_plain_proc, (HBRUSH) (COLOR_WINDOW + 1));
    rais_register(RAIS_DOCK_CLASS, rais_plain_proc, CreateSolidBrush(RAIS_DOCK_RGB));
    rais_register(RAIS_CONTROL_CLASS, rais_control_proc, NULL);
    probe_in_park();
    rais_y = CreateWindowA(RAIS_COVER_CLASS, "Q100 y", WS_OVERLAPPEDWINDOW, RAIS_YX, RAIS_YY,
                           RAIS_YW, RAIS_YH, NULL, NULL, rais_instance, NULL);
    probe_phase("kid");
    rais_kid_start();
    rais_case("rd", rais_c, RAIS_GO_DESTROY);
    rais_case("rh", rais_c, RAIS_GO_HIDE);
    rais_case("rs", rais_c, RAIS_GO_CALL);
    rais_kid_end(rais_y);
    probe_phase("thread");
    rais_thread_start();
    rais_order(RAIS_DO_TARGET, NULL);
    rais_pump(RAIS_SETTLE_MS);
    rais_case("td", rais_ct, RAIS_GO_DESTROY);
    rais_case("th", rais_ct, RAIS_GO_HIDE);
    if (rais_ct != NULL) {
        SetForegroundWindow(rais_y);
        rais_pump(RAIS_SETTLE_MS);
        rais_order(RAIS_DO_DROP, rais_ct);
        rais_ct = NULL;
    }
    probe_phase("moves");
    if (rais_control != NULL && !rais_late("moves")) {
        rais_moves();
    }
    rais_thread_end();
    if (rais_m != NULL) {
        DestroyWindow(rais_m);
        rais_m = NULL;
    }
    if (rais_y != NULL) {
        DestroyWindow(rais_y);
        rais_y = NULL;
    }
    rais_pump(RAIS_SETTLE_MS);
}

void w95t_entry(void)
{
    char depth[8];

    probe_no_fault_box();
    rais_instance = GetModuleHandleA(NULL);
    rais_main_tid = GetCurrentThreadId();
    rais_started = GetTickCount();
    if (probe_has_argument(RAIS_W_KID)) {
        rais_kid();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(RAIS_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(RAIS_CODE | 0xED);
    }
    SetEnvironmentVariableA(RAIS_DEPTH, "1");
    probe_begin(RAIS_ID);
    probe_in_init(RAIS_ID);
    probe_env("start");
    if (probe_has_argument(RAIS_W_MODE)) {
        rais_entry();
    } else {
        probe_start("mode");
        probe_str("r", "none");
        probe_end();
        probe_check(0, "mode");
    }
    probe_env("end");
    probe_finish();
}
