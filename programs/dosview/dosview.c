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
 * DOSVIEW.EXE, the pictures a DOS program draws (ADR-360). DOSHOST.EXE starts
 * it when its program first asks for a mode of pixels, and shares a block of
 * memory with it: the picture, what colour each byte is, and a ring for the
 * keys and the mouse. This program knows nothing of DOS or of graphics cards.
 *
 * As on Windows 95 a picture takes the whole screen by itself, whatever the
 * program's window was (D3), and the console's window is hidden meanwhile.
 * Any window that comes in front, by Ctrl+Esc or Alt+Tab, gives the screen
 * back, and this program is an icon until it is chosen again. When the
 * program goes back to text its console's window is shown (PROVISIONAL:
 * whether Windows 95 kept the whole screen was not measured).
 */
#include "dosview.h"

#include "held_keys.h"

#define WINDOW_CLASS "DosView"
/* The class of a console's window. */
#define CONSOLE_CLASS "tty"

#define EXIT_NO_BLOCK 1U
#define EXIT_NO_WINDOW 2U

/*
 * How often the picture is looked at, in milliseconds: more often than a
 * screen shows one. With none, or as an icon, only what the host says is.
 */
#define LOOK_INTERVAL 10U
#define IDLE_INTERVAL 50U
/*
 * A look at a large picture takes a while, and the program that draws it
 * shares the processor: it has it for twice as long, at least, after each.
 */
#define REST_TIMES 2U
#define COUNTS_A_MILLISECOND 1193U
/* How long the console's window is looked for: it may not have been made yet. */
#define FIND_TRIES 200
#define FIND_INTERVAL 10U

#define WM_SETCURSOR 0x0020U
#define ALT_DOWN (1L << 29)

typedef enum
{
    /* The host's program shows text, in its console's window. */
    ScreenText,
    /* Its picture has the whole screen. */
    ScreenWhole,
    /* The user went to another window: the picture is an icon. */
    ScreenAway
} screen_t;

static DosViewBlock *block;
static HANDLE host;
static HWND window;
/* The host's console's window, hidden while the picture stands for it; 0 for none. */
static HWND console;
static screen_t screen;
/* The buttons the host's program was last told of. */
static DWORD buttons;
/* Where the pointer was on the desktop, whose it is again afterwards. */
static POINT desktop_pointer;

void WinMainCRTStartup(void);

/* A record for the host. One that finds the ring full is lost, as a full keyboard's key is. */
static BOOL put_record(const INPUT_RECORD *record)
{
    DWORD put = block->put;

    if (put - block->taken >= DOS_VIEW_RECORDS) {
        return FALSE;
    }
    block->records[put % DOS_VIEW_RECORDS] = *record;
    DOS_VIEW_FENCE();
    block->put = put + 1U;

    return TRUE;
}

static void put_mouse(int across, int down, DWORD now)
{
    INPUT_RECORD record;

    record.EventType = MOUSE_EVENT;
    record.Event.MouseEvent.dwMousePosition.X = (SHORT) across;
    record.Event.MouseEvent.dwMousePosition.Y = (SHORT) down;
    record.Event.MouseEvent.dwButtonState = now;
    record.Event.MouseEvent.dwControlKeyState = held_keys_state(FALSE);
    record.Event.MouseEvent.dwEventFlags = across != 0 || down != 0 ? MOUSE_MOVED : 0;
    buttons = now;
    (void) put_record(&record);
}

static void screen_middle(POINT *middle)
{
    middle->x = GetSystemMetrics(SM_CXSCREEN) / 2;
    middle->y = GetSystemMetrics(SM_CYSCREEN) / 2;
}

/*
 * A DOS program on the whole screen has the mouse's movements, not a place on
 * the desktop: the pointer, which is not seen, is put back in the middle
 * after each, so that no edge ever stops it.
 */
static void mouse_message(WPARAM wparam)
{
    DWORD now = ((wparam & MK_LBUTTON) != 0 ? FROM_LEFT_1ST_BUTTON_PRESSED : 0) |
                ((wparam & MK_RBUTTON) != 0 ? RIGHTMOST_BUTTON_PRESSED : 0);
    POINT middle;
    POINT at;

    if (screen != ScreenWhole) {
        return;
    }
    screen_middle(&middle);
    GetCursorPos(&at);
    if (at.x != middle.x || at.y != middle.y) {
        SetCursorPos(middle.x, middle.y);
    }
    if (at.x != middle.x || at.y != middle.y || now != buttons) {
        put_mouse(at.x - middle.x, at.y - middle.y, now);
    }
}

/*
 * Alt+Space, Alt+Enter and Print Screen are not the program's, as in its
 * console's window; the first two do nothing here yet.
 */
static BOOL reserved(const MSG *message)
{
    return message->wParam == VK_SNAPSHOT ||
           ((message->lParam & ALT_DOWN) != 0 &&
            (message->wParam == VK_SPACE || message->wParam == VK_RETURN));
}

static BOOL key_message(const MSG *message)
{
    switch (message->message) {
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
        break;
    default:
        return FALSE;
    }
    if (screen == ScreenWhole) {
        if (reserved(message)) {
            held_keys_release(put_record);
        } else {
            held_keys_give(message, put_record);
        }
    }

    return TRUE;
}

static void let_go(void)
{
    held_keys_release(put_record);
    if (buttons != 0) {
        put_mouse(0, 0, 0);
    }
}

static LRESULT WINAPI procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);

        picture_draw(hwnd, dc, TRUE);
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_SETCURSOR:
        if (screen == ScreenWhole) {
            SetCursor(0);
            return TRUE;
        }
        return DefWindowProcA(hwnd, message, wparam, lparam);
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        mouse_message(wparam);
        return 0;
    case WM_KILLFOCUS:
        let_go();
        return 0;
    case WM_CLOSE:
        /* The program's window is the console's, which knows whether to ask. */
        if (console != 0) {
            PostMessageA(console, WM_CLOSE, 0, 0);
        }
        return 0;
    default:
        return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

/* The window over all of the screen, whatever its size is by now. */
static void cover_screen(void)
{
    SetWindowPos(window, HWND_TOPMOST, 0, 0, GetSystemMetrics(SM_CXSCREEN),
                 GetSystemMetrics(SM_CYSCREEN), SWP_NOACTIVATE);
    InvalidateRect(window, 0, TRUE);
}

/* The screen as small as holds the picture, which it then shows as large as it can. */
static void fit_screen(void)
{
    POINT middle;
    int width;
    int height;

    picture_extent(&width, &height);
    screen_take(width, height);
    cover_screen();
    screen_middle(&middle);
    SetCursorPos(middle.x, middle.y);
}

/* Black over the old screen first, so that nobody sees the desktop take the new size. */
static void take_screen(void)
{
    screen = ScreenWhole;
    GetCursorPos(&desktop_pointer);
    ShowWindow(window, IsIconic(window) ? SW_RESTORE : SW_SHOW);
    cover_screen();
    SetForegroundWindow(window);
    UpdateWindow(window);
    if (console != 0 && !block->hidden && IsWindowVisible(console)) {
        block->hidden = TRUE;
        ShowWindow(console, SW_HIDE);
    }
    fit_screen();
}

static void give_back_screen(void)
{
    screen_give_back();
    SetCursorPos(desktop_pointer.x, desktop_pointer.y);
}

/* The picture an icon, the screen the other programs'. The window in front stays there. */
static void go_away(void)
{
    screen = ScreenAway;
    let_go();
    ShowWindow(window, SW_SHOWMINNOACTIVE);
    give_back_screen();
}

/* The picture is gone. @p console_stays unless the console went with it. */
static void leave_screen(BOOL console_stays)
{
    BOOL in_front = GetForegroundWindow() == window;
    BOOL had_screen = screen == ScreenWhole;

    screen = ScreenText;
    let_go();
    if (block->hidden && console_stays) {
        ShowWindow(console, in_front ? SW_SHOW : SW_SHOWNOACTIVATE);
    }
    block->hidden = FALSE;
    ShowWindow(window, SW_HIDE);
    if (had_screen) {
        give_back_screen();
    }
}

/* What the host's program shows by now, and whose the screen is. */
static void look(void)
{
    picture_t picture = picture_look();
    BOOL in_front;

    if (picture == PictureNone) {
        if (screen != ScreenText) {
            leave_screen(TRUE);
        }
        return;
    }
    if (screen == ScreenText) {
        take_screen();
    } else if (screen == ScreenWhole && picture == PictureResized) {
        fit_screen();
    }
    in_front = GetForegroundWindow() == window && !IsIconic(window);
    if (screen == ScreenWhole && !in_front) {
        go_away();
    } else if (screen == ScreenAway && in_front) {
        take_screen();
    }
    if (screen == ScreenWhole) {
        HDC dc = GetDC(window);

        picture_draw(window, dc, FALSE);
        ReleaseDC(window, dc);
    }
}

static DWORD counts_now(void)
{
    DWORD count[2] = {0, 0};

    (void) QueryPerformanceCounter(count);

    return count[0];
}

/* A look, and how long after it the next one may be, in milliseconds. */
static DWORD look_and_rest(void)
{
    DWORD from = counts_now();
    DWORD least;
    DWORD rest;

    look();
    least = screen == ScreenWhole ? LOOK_INTERVAL : IDLE_INTERVAL;
    rest = REST_TIMES * ((counts_now() - from) / COUNTS_A_MILLISECOND);

    return rest > least ? rest : least;
}

/* The window of the host's console, by the title it has for as long as this looks for it. */
static HWND find_console(void)
{
    char marked[DOS_VIEW_TITLE];
    HWND found = 0;

    dos_view_mark(marked, block->title, block->host);
    for (int tries = 0; found == 0 && tries < FIND_TRIES; tries++) {
        if (WaitForSingleObject(host, tries == 0 ? 0 : FIND_INTERVAL) == WAIT_OBJECT_0) {
            break;
        }
        found = FindWindowA(CONSOLE_CLASS, marked);
    }

    return found;
}

/* The block the last word of the command line names; FALSE for a start by anyone else. */
static BOOL open_block(void)
{
    const char *line = GetCommandLineA();
    char name[sizeof(DOS_VIEW_NAME) + DOS_VIEW_DIGITS];
    int length = lstrlenA(line);
    HANDLE mapping;

    if (length < DOS_VIEW_DIGITS) {
        return FALSE;
    }
    lstrcpyA(name, DOS_VIEW_NAME);
    lstrcatA(name, line + length - DOS_VIEW_DIGITS);
    mapping = OpenFileMappingA(FILE_MAP_WRITE, FALSE, name);
    if (mapping == 0) {
        return FALSE;
    }
    block = MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
    if (block == 0 || block->version != DOS_VIEW_VERSION) {
        return FALSE;
    }
    host = OpenProcess(SYNCHRONIZE, FALSE, block->host);

    return host != 0;
}

static BOOL make_window(void)
{
    WNDCLASSA class_info = {0};
    HINSTANCE instance = GetModuleHandleA(0);

    class_info.lpfnWndProc = procedure;
    class_info.hInstance = instance;
    class_info.hIcon = LoadIconA(instance, MAKEINTRESOURCEA(1));
    class_info.hbrBackground = GetStockObject(BLACK_BRUSH);
    class_info.lpszClassName = WINDOW_CLASS;
    if (RegisterClassA(&class_info) != 0) {
        window = CreateWindowExA(0, WINDOW_CLASS, block->title, WS_POPUP | WS_SYSMENU, 0, 0,
                                 GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), 0, 0,
                                 instance, 0);
    }

    return window != 0;
}

void WinMainCRTStartup(void)
{
    MSG message;
    DWORD ended = WAIT_TIMEOUT;
    /* When the next look is due, whatever messages come before it. */
    DWORD due;

    if (!open_block()) {
        ExitProcess(EXIT_NO_BLOCK);
    }
    if (!block->looked) {
        console = find_console();
        block->looked = TRUE;
    }
    if (!make_window()) {
        ExitProcess(EXIT_NO_WINDOW);
    }
    picture_start(block);
    due = GetTickCount();
    while (ended != WAIT_OBJECT_0) {
        LONG left;

        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            if (!key_message(&message)) {
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
        }
        if ((LONG) (GetTickCount() - due) >= 0) {
            DWORD rest = look_and_rest();

            due = GetTickCount() + rest;
        }
        left = (LONG) (due - GetTickCount());
        ended = MsgWaitForMultipleObjects(1, &host, FALSE, left > 0 ? (DWORD) left : 0,
                                          QS_ALLINPUT);
    }
    /* A host that ended without a word leaves its console, if anyone's, to be seen again. */
    if (screen != ScreenText) {
        leave_screen(!block->console_ends);
    }
    DestroyWindow(window);
    ExitProcess(0);
}
