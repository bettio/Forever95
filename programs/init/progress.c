/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * What init shows while Forever95 starts, and again while it shuts down
 * (ADR-800): a small window in the middle of the screen with the ribbon, the
 * step init is at, and a bar of the steps that are done. It stands for the
 * messages in init's console, which a boot shows when its command line asks
 * for them, and which Esc opens here.
 *
 * Init's own thread waits inside the kernel for a disk or for the shell, so
 * the window has a thread to itself, and init only posts to it: a window that
 * stands still never holds the boot, and a boot that stands still leaves a
 * window that can say so and open the messages. USER32 and GDI32 are loaded
 * only here, as in dialog.c.
 */

#include "init.h"

#include "step_time.h"

#define WM_ERASEBKGND 0x0014U
#define WM_DISPLAYCHANGE 0x007EU
#define WM_USER 0x0400U
#define WS_DLGFRAME 0x00400000UL
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define WHITE_BRUSH 0

/* What init posts: its step or its line has changed; the shell runs; the end. */
#define WM_BOOT_CHANGED (WM_USER + 1U)
#define WM_BOOT_LEAVE (WM_USER + 2U)
#define WM_BOOT_CLOSE (WM_USER + 3U)

#define WINDOW_CLASS "Forever95Boot"
#define WINDOW_READY_MILLISECONDS 5000U
#define SETTLE_TRIES 100
#define SETTLE_TRY_MS 10U

/* The client area: the ribbon and the name on white, then the step and the bar. */
#define CLIENT_WIDTH 394
#define CLIENT_HEIGHT 166
#define BAND_HEIGHT 96
#define RIBBON 1
#define RIBBON_X 18
#define RIBBON_Y 12
#define RIBBON_WIDTH 144
#define RIBBON_HEIGHT 72
#define NAME_X 184
/* The largest of the system font's own sizes. */
#define NAME_HEIGHT (-16)
#define MARGIN 16
#define LINE_Y 108
#define LINE_HEIGHT 13
#define BAR_Y 126
#define BAR_HEIGHT 14
#define BAR_INSET 2
#define SLOW_Y 146

/* A step that lasts longer says so, and how to see what goes on. */
#define TIMER_SLOW 1U
#define SLOW_MILLISECONDS 8000U
#define SLOW_TEXT "This is taking a while. Press Esc to see the messages."
/* Looked at while the messages' window comes up, or a shell that is not idle yet. */
#define TIMER_WATCH 2U
#define WATCH_MILLISECONDS 50U

/* Not read by the formatter: one name a line, as the DLLs' own lists have them. */
/* clang-format off */
#define WINDOW_CALLS(USER, GDI) \
    USER(AdjustWindowRectEx) \
    USER(BeginPaint) \
    USER(CreateWindowExA) \
    USER(DefWindowProcA) \
    USER(DestroyWindow) \
    USER(DispatchMessageA) \
    USER(DrawEdge) \
    USER(DrawTextA) \
    USER(EndPaint) \
    USER(FillRect) \
    USER(GetForegroundWindow) \
    USER(GetMessageA) \
    USER(GetSysColor) \
    USER(GetSysColorBrush) \
    USER(GetSystemMetrics) \
    USER(InvalidateRect) \
    USER(KillTimer) \
    USER(LoadBitmapA) \
    USER(LoadCursorA) \
    USER(PostMessageA) \
    USER(PostQuitMessage) \
    USER(RegisterClassA) \
    USER(SetForegroundWindow) \
    USER(SetTimer) \
    USER(SetWindowPos) \
    USER(ShowWindow) \
    USER(UpdateWindow) \
    GDI(BitBlt) \
    GDI(CreateCompatibleDC) \
    GDI(CreateFontA) \
    GDI(DeleteDC) \
    GDI(DeleteObject) \
    GDI(GetStockObject) \
    GDI(SelectObject) \
    GDI(SetBkMode) \
    GDI(SetTextColor)
/* clang-format on */

typedef struct
{
#define MEMBER(name) __typeof__(&name) name;
    WINDOW_CALLS(MEMBER, MEMBER)
#undef MEMBER
} WindowCalls;

static WindowCalls calls;

/* What the window shows; init's thread changes it, the window's own reads it. */
static CRITICAL_SECTION shown_lock;
static struct
{
    char line[INIT_LINE_SIZE];
    DWORD begun;
    DWORD total;
    /* How often init changed it, and how many of the changes have been painted. */
    DWORD changes;
    DWORD painted;
} shown;

/* The window as init's thread posts to it: 0 once it is closed, or never made. */
static HWND boot_window;
static HANDLE window_ready;
static HANDLE window_thread;

/* Init's thread's alone: how long a step stays at least, and when the last one began. */
static DWORD step_least;
static DWORD step_began;

/* The window's thread's alone. */
static HGDIOBJ ribbon;
static HGDIOBJ name_font;
static BOOL slow;
static BOOL messages_asked;

static BOOL find_calls(void)
{
    static BOOL found;
    HINSTANCE user32;
    HINSTANCE gdi32;

    if (found) {
        return TRUE;
    }
    user32 = LoadLibraryA("USER32.DLL");
    gdi32 = LoadLibraryA("GDI32.DLL");
    if (user32 == 0 || gdi32 == 0) {
        return FALSE;
    }
#define FIND(library, name)                                                                        \
    calls.name = (__typeof__(&name)) GetProcAddress(library, #name);                               \
    if (calls.name == 0) {                                                                         \
        return FALSE;                                                                              \
    }
#define FIND_USER(name) FIND(user32, name)
#define FIND_GDI(name) FIND(gdi32, name)
    WINDOW_CALLS(FIND_USER, FIND_GDI)
#undef FIND_GDI
#undef FIND_USER
#undef FIND
    found = TRUE;

    return TRUE;
}

static void fill(HDC dc, LONG left, LONG top, LONG right, LONG bottom, HBRUSH brush)
{
    RECT area = {left, top, right, bottom};

    calls.FillRect(dc, &area, brush);
}

static void write_line(HDC dc, LONG top, const char *text)
{
    RECT area = {MARGIN, top, CLIENT_WIDTH - MARGIN, top + LINE_HEIGHT};

    calls.DrawTextA(dc, text, -1, &area, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
}

/* The mark and the name beside it, in the system's own font. */
static void paint_band(HDC dc)
{
    HDC memory = calls.CreateCompatibleDC(dc);
    RECT name = {NAME_X, 0, CLIENT_WIDTH - MARGIN, BAND_HEIGHT};
    RECT edge = {0, BAND_HEIGHT, CLIENT_WIDTH, CLIENT_HEIGHT};
    HGDIOBJ before;

    fill(dc, 0, 0, CLIENT_WIDTH, BAND_HEIGHT, calls.GetStockObject(WHITE_BRUSH));
    before = calls.SelectObject(memory, ribbon);
    calls.BitBlt(dc, RIBBON_X, RIBBON_Y, RIBBON_WIDTH, RIBBON_HEIGHT, memory, 0, 0, SRCCOPY);
    calls.SelectObject(memory, before);
    calls.DeleteDC(memory);

    before = calls.SelectObject(dc, name_font);
    calls.SetTextColor(dc, 0);
    calls.DrawTextA(dc, "Forever95", -1, &name, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    calls.SelectObject(dc, before);
    calls.DrawEdge(dc, &edge, EDGE_ETCHED, BF_TOP);
}

/* A sunken frame filled from the left in one piece, as Setup's is (ADR-600). */
static void paint_bar(HDC dc, DWORD done, DWORD total)
{
    RECT frame = {MARGIN, BAR_Y, CLIENT_WIDTH - MARGIN, BAR_Y + BAR_HEIGHT};
    LONG room = frame.right - frame.left - 2 * BAR_INSET;
    LONG filled = total != 0 ? room * (LONG) done / (LONG) total : 0;

    calls.DrawEdge(dc, &frame, BDR_SUNKENOUTER, BF_RECT);
    if (filled > 0) {
        fill(dc, frame.left + BAR_INSET, frame.top + BAR_INSET, frame.left + BAR_INSET + filled,
             frame.bottom - BAR_INSET, calls.GetSysColorBrush(COLOR_HIGHLIGHT));
    }
}

static void paint(HWND window)
{
    static char line[INIT_LINE_SIZE];
    PAINTSTRUCT paint_info;
    HDC dc = calls.BeginPaint(window, &paint_info);
    DWORD begun;
    DWORD total;
    DWORD changes;

    EnterCriticalSection(&shown_lock);
    text_copy(line, shown.line, sizeof(line));
    begun = shown.begun;
    total = shown.total;
    changes = shown.changes;
    LeaveCriticalSection(&shown_lock);

    fill(dc, 0, BAND_HEIGHT, CLIENT_WIDTH, CLIENT_HEIGHT, calls.GetSysColorBrush(COLOR_3DFACE));
    calls.SetBkMode(dc, TRANSPARENT);
    paint_band(dc);
    calls.SelectObject(dc, calls.GetStockObject(DEFAULT_GUI_FONT));
    calls.SetTextColor(dc, calls.GetSysColor(COLOR_BTNTEXT));
    write_line(dc, LINE_Y, line);
    if (slow) {
        write_line(dc, SLOW_Y, SLOW_TEXT);
    }
    /* The step that has begun is not done. */
    paint_bar(dc, begun != 0 ? begun - 1 : 0, total);
    calls.EndPaint(window, &paint_info);
    EnterCriticalSection(&shown_lock);
    shown.painted = changes;
    LeaveCriticalSection(&shown_lock);
}

static void show_changes(HWND window)
{
    RECT below = {0, BAND_HEIGHT, CLIENT_WIDTH, CLIENT_HEIGHT};

    calls.InvalidateRect(window, &below, FALSE);
}

/* The window's own size, whatever its frame, in the middle of the screen as it is now. */
static void place(HWND window)
{
    RECT size = {0, 0, CLIENT_WIDTH, CLIENT_HEIGHT};
    int width;
    int height;

    calls.AdjustWindowRectEx(&size, WS_POPUP | WS_DLGFRAME, FALSE, WS_EX_TOOLWINDOW);
    width = size.right - size.left;
    height = size.bottom - size.top;
    calls.SetWindowPos(window, 0, (calls.GetSystemMetrics(SM_CXSCREEN) - width) / 2,
                       (calls.GetSystemMetrics(SM_CYSCREEN) - height) / 2, width, height,
                       SWP_NOZORDER | SWP_NOACTIVATE);
}

static void hear_timer(HWND window, WPARAM timer)
{
    if (timer == TIMER_SLOW) {
        calls.KillTimer(window, TIMER_SLOW);
        slow = TRUE;
        show_changes(window);
        return;
    }
    /* The messages are asked for: nothing goes before their window is there to see. */
    if (messages_asked ? log_view_shown() : calls.GetForegroundWindow() != window) {
        calls.DestroyWindow(window);
    }
}

static LRESULT WINAPI boot_procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_BOOT_CHANGED:
        slow = FALSE;
        if (wParam != 0) {
            calls.SetTimer(window, TIMER_SLOW, SLOW_MILLISECONDS, 0);
        } else {
            calls.KillTimer(window, TIMER_SLOW);
        }
        show_changes(window);
        return 0;
    case WM_BOOT_LEAVE:
        calls.SetTimer(window, TIMER_WATCH, WATCH_MILLISECONDS, 0);
        return 0;
    case WM_BOOT_CLOSE:
        calls.DestroyWindow(window);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE && !messages_asked && log_view_open()) {
            messages_asked = TRUE;
            calls.SetTimer(window, TIMER_WATCH, WATCH_MILLISECONDS, 0);
        }
        return 0;
    case WM_TIMER:
        hear_timer(window, wParam);
        return 0;
    case WM_DISPLAYCHANGE:
        place(window);
        return 0;
    case WM_PAINT:
        paint(window);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_CLOSE:
        /* It is the boot's to end. */
        return 0;
    case WM_DESTROY:
        calls.PostQuitMessage(0);
        return 0;
    default:
        return calls.DefWindowProcA(window, message, wParam, lParam);
    }
}

static HWND make_window(void)
{
    /* Static, so it starts zeroed without a C runtime to zero it. */
    static WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(0);
    HWND window;

    if (window_class.lpfnWndProc == 0) {
        window_class.lpfnWndProc = boot_procedure;
        window_class.hInstance = instance;
        window_class.hCursor = calls.LoadCursorA(0, IDC_ARROW);
        window_class.lpszClassName = WINDOW_CLASS;
        calls.RegisterClassA(&window_class);
    }
    window =
        calls.CreateWindowExA(WS_EX_TOOLWINDOW, WINDOW_CLASS, "Forever95", WS_POPUP | WS_DLGFRAME,
                              0, 0, CLIENT_WIDTH, CLIENT_HEIGHT, 0, 0, instance, 0);
    if (window != 0) {
        place(window);
        calls.ShowWindow(window, SW_SHOW);
        calls.SetForegroundWindow(window);
        calls.UpdateWindow(window);
    }

    return window;
}

static DWORD WINAPI run_window(void *unused)
{
    MSG message;
    HWND window;

    (void) unused;
    slow = FALSE;
    messages_asked = FALSE;
    ribbon = calls.LoadBitmapA(GetModuleHandleA(0), MAKEINTRESOURCEA(RIBBON));
    name_font =
        calls.CreateFontA(NAME_HEIGHT, 0, 0, 0, FW_BOLD, 0, 0, 0, 0, 0, 0, 0, 0, "MS Sans Serif");
    window = make_window();
    boot_window = window;
    SetEvent(window_ready);
    if (window != 0) {
        while (calls.GetMessageA(&message, 0, 0, 0) > 0) {
            calls.DispatchMessageA(&message);
        }
        boot_window = 0;
    }
    calls.DeleteObject(name_font);
    calls.DeleteObject(ribbon);

    return 0;
}

/* The boot asks for a hidden console by the way any program is asked to start hidden. */
BOOL progress_wanted(void)
{
    static STARTUPINFOA startup;

    GetStartupInfoA(&startup);

    return (startup.dwFlags & STARTF_USESHOWWINDOW) != 0 && startup.wShowWindow == SW_HIDE;
}

/*
 * A shell that never waited for input may have left the last window there: it
 * goes first, and its thread with it, for what they draw with is the next one's.
 */
static void end_last_window(void)
{
    progress_leave(TRUE);
    if (window_thread != 0) {
        WaitForSingleObject(window_thread, WINDOW_READY_MILLISECONDS);
        CloseHandle(window_thread);
        window_thread = 0;
    }
}

void progress_open(DWORD steps, DWORD least)
{
    DWORD id;

    if (!progress_wanted() || log_view_shown()) {
        return;
    }
    if (window_ready == 0) {
        InitializeCriticalSection(&shown_lock);
        window_ready = CreateEventA(0, FALSE, FALSE, 0);
    }
    end_last_window();
    EnterCriticalSection(&shown_lock);
    shown.line[0] = '\0';
    shown.begun = 0;
    shown.total = steps;
    LeaveCriticalSection(&shown_lock);
    step_least = least;
    window_thread = find_calls() ? CreateThread(0, 0, run_window, 0, 0, &id) : 0;
    if (window_thread != 0) {
        WaitForSingleObject(window_ready, WINDOW_READY_MILLISECONDS);
    }
    /* A boot is never left with nothing to see. */
    if (boot_window == 0 && log_view_open()) {
        log_view_wait();
    }
}

static void change_line(const char *line, DWORD steps, BOOL timed)
{
    HWND window = boot_window;

    if (window == 0) {
        return;
    }
    EnterCriticalSection(&shown_lock);
    text_copy(shown.line, line, sizeof(shown.line));
    shown.begun += steps;
    shown.changes++;
    LeaveCriticalSection(&shown_lock);
    calls.PostMessageA(window, WM_BOOT_CHANGED, timed, 0);
}

/*
 * The step before this one is to be seen first. Init waits for that, and not
 * the window alone: it would tell of the drives in front of a desktop that is
 * up. Where there is no window, there is nothing to wait for.
 */
static void stay_on_step(void)
{
    DWORD left = step_time_left(step_least, step_began, GetTickCount());

    if (boot_window != 0 && shown.begun != 0 && left != 0) {
        Sleep(left);
    }
}

void progress_step(const char *line)
{
    stay_on_step();
    change_line(line, 1, TRUE);
    step_began = GetTickCount();
}

void progress_line(const char *line)
{
    change_line(line, 0, TRUE);
}

void progress_failed(const char *line)
{
    change_line(line, 0, FALSE);
}

HWND progress_window(void)
{
    return boot_window;
}

void progress_leave(BOOL shell_is_up)
{
    HWND window = boot_window;

    if (shell_is_up) {
        boot_window = 0;
    }
    if (window != 0) {
        calls.PostMessageA(window, shell_is_up ? WM_BOOT_CLOSE : WM_BOOT_LEAVE, 0, 0);
    }
}

static BOOL settled(void)
{
    BOOL all;

    EnterCriticalSection(&shown_lock);
    all = shown.painted == shown.changes;
    LeaveCriticalSection(&shown_lock);

    return all;
}

void progress_settle(void)
{
    for (int tries = 0; tries < SETTLE_TRIES && boot_window != 0 && !settled(); tries++) {
        Sleep(SETTLE_TRY_MS);
    }
}
