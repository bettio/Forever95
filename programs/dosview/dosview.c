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
 *
 * Alt+Enter goes between the whole screen and a window (ADR-362), which
 * stands where the console's would and hands its place back to that one. It
 * is one window all the while, so that its button on the taskbar is one.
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

/* The window's timer: it draws the picture while a menu of the window's or a drag has the thread. */
#define TIMER 1U
#define TIMER_INTERVAL 55U

#define WM_SETCURSOR 0x0020U
#define SWP_FRAMECHANGED 0x0020U
#define HWND_NOTOPMOST ((HWND) (-2))
#define ALT_DOWN (1L << 29)
#define KEY_REPEATED (1L << 30)

/* The window's two shapes. */
#define WHOLE_STYLE (WS_POPUP | WS_SYSMENU)
#define FRAMED_STYLE (WS_OVERLAPPEDWINDOW | WS_CLIPSIBLINGS | WS_CLIPCHILDREN)

typedef enum
{
    /* The host's program shows text, in its console's window. */
    ScreenText,
    /* Its picture has the whole screen. */
    ScreenWhole,
    /* Its picture is in a window, or that window is an icon. */
    ScreenWindow,
    /* The user went from the whole screen to another window: the picture is an icon. */
    ScreenAway
} screen_t;

static DosViewBlock *block;
static HANDLE host;
static HWND window;
/* The host's console's window, hidden while the picture stands for it; 0 for none. */
static HWND console;
static screen_t screen;
/* Where the pointer was on the desktop, whose it is again afterwards. */
static POINT desktop_pointer;

/*
 * Where the window is, as long as the picture lasts, and whether maximized
 * from there; and where the console's was, which it took that from.
 */
static BOOL placed;
static RECT place;
static BOOL zoomed;
static RECT console_place;

void WinMainCRTStartup(void);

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
    DWORD now = records_buttons_in(wparam);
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
    if (at.x != middle.x || at.y != middle.y) {
        records_mouse(at.x - middle.x, at.y - middle.y, now, MOUSE_MOVED);
    } else if (now != records_buttons()) {
        records_mouse(0, 0, now, 0);
    }
}

/* Where the picture is on the whole screen: in its middle. */
static void picture_corner(int *left_out, int *top_out)
{
    RECT client;
    int width;
    int height;

    GetClientRect(window, &client);
    picture_extent(&width, &height);
    *left_out = client.right > width ? (client.right - width) / 2 : 0;
    *top_out = client.bottom > height ? (client.bottom - height) / 2 : 0;
}

static void paint(void)
{
    PAINTSTRUCT paint_info;
    HDC dc = BeginPaint(window, &paint_info);
    int left;
    int top;

    picture_corner(&left, &top);
    picture_paint(dc, left, top);
    EndPaint(window, &paint_info);
}

/* What changed, wherever the picture is seen. */
static void draw(void)
{
    int left;
    int top;
    HDC dc;

    if (screen == ScreenWindow && !IsIconic(window)) {
        frame_draw();
    } else if (screen == ScreenWhole) {
        picture_corner(&left, &top);
        dc = GetDC(window);
        picture_draw(dc, left, top);
        ReleaseDC(window, dc);
    }
}

static LRESULT WINAPI procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer;

    if (frame_message(hwnd, message, wparam, lparam, &answer)) {
        return answer;
    }
    switch (message) {
    case WM_PAINT:
        paint();
        return 0;
    case WM_TIMER:
        draw();
        return 0;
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
        if (records_buttons() != 0) {
            ReleaseCapture();
        }
        records_let_go();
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
                 GetSystemMetrics(SM_CYSCREEN), SWP_NOACTIVATE | SWP_FRAMECHANGED);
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

/* Hidden or shown, the window is so still. */
static void set_shape(DWORD shape)
{
    DWORD style = (DWORD) GetWindowLongA(window, GWL_STYLE);

    SetWindowLongA(window, GWL_STYLE, (LONG) ((style & WS_VISIBLE) | shape));
}

/* The window no window for now: where it was is where the next one is. */
static void leave_window(void)
{
    WINDOWPLACEMENT now;

    zoomed = IsZoomed(window);
    now.length = sizeof(now);
    if (!zoomed && !IsIconic(window)) {
        GetWindowRect(window, &place);
    } else if (GetWindowPlacement(window, &now)) {
        place = now.rcNormalPosition;
    }
    KillTimer(window, TIMER);
    frame_show(window, FALSE);
    block->windowed = FALSE;
}

/* Black over the old screen first, so that nobody sees the desktop take the new size. */
static void take_screen(void)
{
    if (screen == ScreenWindow) {
        leave_window();
        set_shape(WHOLE_STYLE);
    }
    screen = ScreenWhole;
    picture_lost();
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

/* The console's window has a place to give; without one all of the screen is as good as any. */
static void first_place(void)
{
    if (console == 0 || !GetWindowRect(console, &place)) {
        place.left = 0;
        place.top = 0;
        place.right = GetSystemMetrics(SM_CXSCREEN);
        place.bottom = GetSystemMetrics(SM_CYSCREEN);
    }
    console_place = place;
    zoomed = FALSE;
    placed = TRUE;
}

static void take_window(void)
{
    records_let_go();
    give_back_screen();
    if (!placed) {
        first_place();
    }
    screen = ScreenWindow;
    block->windowed = TRUE;
    set_shape(FRAMED_STYLE);
    frame_show(window, TRUE);
    SetWindowPos(window, HWND_NOTOPMOST, place.left, place.top, place.right - place.left,
                 place.bottom - place.top, SWP_FRAMECHANGED);
    if (zoomed) {
        ShowWindow(window, SW_SHOWMAXIMIZED);
    }
    frame_layout(window);
    InvalidateRect(window, 0, TRUE);
    SetTimer(window, TIMER, TIMER_INTERVAL, 0);
}

HWND console_box(void)
{
    HWND box = console != 0 ? GetLastActivePopup(console) : 0;

    return box != console && box != 0 && IsWindowVisible(box) ? box : 0;
}

/*
 * A box of the console's belongs to a window nobody sees. What brings the
 * picture to the front, a click or its button on the taskbar, is therefore
 * for the box, as it would be in the window that the box belongs to.
 */
static BOOL box_is_first(void)
{
    HWND box = console_box();

    if (box == 0) {
        return FALSE;
    }
    if (screen == ScreenAway) {
        ShowWindow(window, SW_SHOWMINNOACTIVE);
    }
    SetForegroundWindow(box);

    return TRUE;
}

/* Text's window is where the picture's was, if that is not where it came from. */
static void hand_place_back(void)
{
    if (placed && console != 0 &&
        (place.left != console_place.left || place.top != console_place.top ||
         place.right != console_place.right || place.bottom != console_place.bottom)) {
        SetWindowPos(console, 0, place.left, place.top, place.right - place.left,
                     place.bottom - place.top, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    placed = FALSE;
}

/* The picture an icon, the screen the other programs'. The window in front stays there. */
static void go_away(void)
{
    screen = ScreenAway;
    records_let_go();
    ShowWindow(window, SW_SHOWMINNOACTIVE);
    give_back_screen();
}

/* The picture is gone. @p console_stays unless the console went with it. */
static void leave_screen(BOOL console_stays)
{
    BOOL in_front = GetForegroundWindow() == window;
    BOOL had_screen = screen == ScreenWhole;
    BOOL had_window = screen == ScreenWindow;

    records_let_go();
    if (had_window) {
        leave_window();
    }
    screen = ScreenText;
    if (console_stays) {
        hand_place_back();
    }
    if (block->hidden && console_stays) {
        ShowWindow(console, in_front ? SW_SHOW : SW_SHOWNOACTIVATE);
    }
    block->hidden = FALSE;
    ShowWindow(window, SW_HIDE);
    if (had_window) {
        set_shape(WHOLE_STYLE);
    }
    if (had_screen) {
        give_back_screen();
    }
}

/* The window titled as the console's is by now, which the host says. */
static void follow_title(void)
{
    static DWORD titled;
    char title[DOS_VIEW_TITLE];
    DWORD now = block->titled;
    int length = 0;

    if (now == titled) {
        return;
    }
    titled = now;
    DOS_VIEW_FENCE();
    while (length < DOS_VIEW_TITLE - 1 && block->title[length] != '\0') {
        title[length] = block->title[length];
        length++;
    }
    title[length] = '\0';
    SetWindowTextA(window, title);
}

/* What the host's program shows by now, and whose the screen is. */
static void look(void)
{
    picture_t picture = picture_look();
    BOOL in_front;

    follow_title();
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
    } else if (screen == ScreenWindow && picture == PictureResized) {
        frame_layout(window);
        frame_refresh();
    }
    /* A program that ended as its picture left its window has the window all the same. */
    if (screen == ScreenWhole && picture_kind() == PictureFinished) {
        take_window();
    }
    in_front = GetForegroundWindow() == window && !IsIconic(window) && !box_is_first();
    if (screen == ScreenWhole && !in_front) {
        go_away();
    } else if (screen == ScreenAway && in_front) {
        take_screen();
    }
    draw();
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
    least = IDLE_INTERVAL;
    if (screen == ScreenWhole || (screen == ScreenWindow && !IsIconic(window))) {
        least = LOOK_INTERVAL;
    }
    rest = REST_TIMES * ((counts_now() - from) / COUNTS_A_MILLISECOND);

    return rest > least ? rest : least;
}

/*
 * Alt+Space, Alt+Enter and Print Screen are not the program's, as in its
 * console's window.
 */
static BOOL reserved(const MSG *message)
{
    return message->wParam == VK_SNAPSHOT ||
           ((message->lParam & ALT_DOWN) != 0 &&
            (message->wParam == VK_SPACE || message->wParam == VK_RETURN));
}

/* A key at a program that has ended is for its console's window, which says so at the first. */
static BOOL finished_key(const MSG *message)
{
    if (message->message == WM_KEYDOWN && console != 0) {
        PostMessageA(console, WM_KEYDOWN, message->wParam, message->lParam);
    }

    return message->message == WM_KEYDOWN || message->message == WM_KEYUP;
}

/* Whether a message was a key that went no further; the font list's keys are its own. */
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
    if (message->hwnd != window) {
        return FALSE;
    }
    if (screen != ScreenWhole && screen != ScreenWindow) {
        return TRUE;
    }
    if (screen == ScreenWindow && picture_kind() == PictureFinished) {
        return finished_key(message);
    }
    if (!reserved(message)) {
        held_keys_give(message, records_put);
        return TRUE;
    }
    held_keys_release(records_put);
    if (message->message == WM_SYSKEYDOWN && message->wParam == VK_RETURN) {
        if ((message->lParam & KEY_REPEATED) == 0) {
            if (screen == ScreenWhole) {
                take_window();
            } else {
                take_screen();
            }
        }
        return TRUE;
    }

    /* Alt+Space opens the window's menu, where there is one to see. */
    return screen == ScreenWhole;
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
    class_info.hCursor = LoadCursorA(0, IDC_ARROW);
    class_info.hbrBackground = GetStockObject(BLACK_BRUSH);
    class_info.lpszClassName = WINDOW_CLASS;
    if (RegisterClassA(&class_info) != 0) {
        window = CreateWindowExA(0, WINDOW_CLASS, block->title, WHOLE_STYLE, 0, 0,
                                 GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), 0, 0,
                                 instance, 0);
    }

    return window != 0 && frame_create(window, instance, console);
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
    records_start(block);
    picture_start(block);
    if (!make_window()) {
        ExitProcess(EXIT_NO_WINDOW);
    }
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
