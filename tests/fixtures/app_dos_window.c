/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DOS program's picture in a window (ADR-362). C:\DOS\DRAW13.EXE takes the
 * screen, and Alt+Enter gives it back: the picture is in a window where its
 * console's is, as large as on the whole screen and with scroll bars for what
 * the window has no room for. The program reads the mouse where the arrow is.
 * Alt+Enter takes the screen again and gives it back to the same window. The
 * question at its close stays in front of it, whatever is clicked, and the
 * program hears nothing of that click. Made larger, the window shows all of
 * the picture; its text comes in the same place. When the program ends there
 * the window stays, empty, says so at the first key, and is closed by its box.
 *
 * It reports what it found in its exit status (ADR-029).
 */
#include "app_dos_window.h"

__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);

#define WM_HSCROLL 0x0114U
#define WM_VSCROLL 0x0115U
#define SB_BOTTOM 7U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 600
#define WHOLE_WIDTH 640
#define WHOLE_HEIGHT 480

/* The bar above DRAW13's picture on the whole screen. */
#define WHOLE_TOP 40
/* A pixel of the square of its colour 20h. */
#define COLOUR_X (2 * 32 + 8)
#define COLOUR_Y (2 * (36 + 8 * 2) + 8)
#define BLUE 0x00FF0000UL
#define FACE 0x00C0C0C0UL

/* Where the mouse is held, in the picture's own pixels, and what DRAW13 marks it with. */
#define MOUSE_X 250
#define MOUSE_Y 150
#define DARK_CYAN 0x00AAAA00UL
/* A pixel of the mark's that the arrow, whose point is on the mark's first, does not cover. */
#define MARK_X (2 * MOUSE_X + 7)
#define MARK_Y (2 * MOUSE_Y + 1)

/* Where the picture is clicked while the question is open: in a corner, clear of the box. */
#define CLICK 8

/* A window with room for all of the picture, and some. */
#define LARGE_X 100
#define LARGE_Y 40
#define LARGE_WIDTH 680
#define LARGE_HEIGHT 500
/* The picture's part of a window that shows it all, which has an edge of two pixels. */
#define PANE_WIDTH (PICTURE_WIDTH + 4)
#define PANE_HEIGHT (PICTURE_HEIGHT + 4)

/* A pixel of a title bar left of its buttons, and what an active window's has. */
#define CAPTION_X 80
#define CAPTION_Y 12
#define ACTIVE_CAPTION 0x00800000UL

#define EXIT_CODE 7UL

void mainCRTStartup(void);

static char command[] = "C:\\DOS\\DRAW13.EXE";

static int whole(void)
{
    return screen_is(WHOLE_WIDTH, WHOLE_HEIGHT) && turns(0, WHOLE_TOP - 1, BLACK) &&
           turns(0, WHOLE_TOP, WHITE);
}

/* The window's pixel for @p x, @p y of the picture, as it is scrolled to its last corner. */
static int last_corner_turns(long x, long y, unsigned long colour)
{
    return turns((int) (origin[0] + seen[2] - PICTURE_WIDTH + x),
                 (int) (origin[1] + seen[3] - PICTURE_HEIGHT + y), colour);
}

static int in_window(void)
{
    return screen_is(SCREEN_WIDTH, SCREEN_HEIGHT) && framed() && seen[2] < PICTURE_WIDTH &&
           seen[3] < PICTURE_HEIGHT;
}

static int first_corner_seen(void)
{
    int left = (int) origin[0];
    int top = (int) origin[1];

    return turns(left, top, WHITE) && turns(left + 1, top + 1, WHITE) &&
           turns(left + 2, top + 2, BLACK) && turns(left + COLOUR_X, top + COLOUR_Y, BLUE);
}

static int scrolls(void)
{
    CALL(PostMessageA(pane, WM_HSCROLL, SB_BOTTOM, 0));
    CALL(PostMessageA(pane, WM_VSCROLL, SB_BOTTOM, 0));

    return last_corner_turns(PICTURE_WIDTH - 1, PICTURE_HEIGHT - 1, WHITE) &&
           last_corner_turns(PICTURE_WIDTH - 2, PICTURE_HEIGHT - 2, WHITE) &&
           last_corner_turns(PICTURE_WIDTH - 3, PICTURE_HEIGHT - 3, BLACK);
}

/* The arrow onto the pixel by a movement, as a hand gets it there, and the button held. */
static int mouse_placed(void)
{
    int marked;

    CALL(SetCursorPos((int) (origin[0] + seen[2]) - PICTURE_WIDTH + 2 * MOUSE_X - 1,
                      (int) (origin[1] + seen[3]) - PICTURE_HEIGHT + 2 * MOUSE_Y));
    CALL(mouse_event(MOUSEEVENTF_MOVE, 1, 0, 0, 0));
    CALL(mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0));
    for (unsigned int passes = 0; passes < 10; passes++) {
        rest();
    }
    key('M', 0x32);
    marked = last_corner_turns(MARK_X, MARK_Y, DARK_CYAN);
    CALL(Sleep(HELD));
    CALL(mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0));

    return marked;
}

/* The whole screen and the same window again, scrolled as it was. */
static int goes_and_comes(void)
{
    int seen_whole;

    alt_enter();
    seen_whole = whole() && turns(MARK_X, WHOLE_TOP + MARK_Y, DARK_CYAN);
    alt_enter();

    return in_window() && last_corner_turns(MARK_X, MARK_Y, DARK_CYAN) && seen_whole;
}

/* The console's box, titled so, in front of the picture's window. */
static int box_in_front(const char *title)
{
    void *box = 0;
    void *front = view;

    for (unsigned long tries = 0; tries < TRIES && (box == 0 || front != box); tries++) {
        rest();
        CALL(box = FindWindowA("#32770", title));
        CALL(front = GetForegroundWindow());
    }

    return box != 0 && front == box;
}

static int view_in_front(void)
{
    void *front = 0;

    for (unsigned long tries = 0; tries < TRIES && front != view; tries++) {
        rest();
        CALL(front = GetForegroundWindow());
    }

    return front == view;
}

/* The question belongs to a window that is hidden, and is this one's to wait for all the same. */
static int asks(void)
{
    int asked;

    CALL(PostMessageA(view, WM_CLOSE, 0, 0));
    asked = box_in_front("DRAW13");
    CALL(SetForegroundWindow(view));
    asked = box_in_front("DRAW13") && asked;
    CALL(SetCursorPos((int) origin[0] + CLICK, (int) origin[1] + CLICK));
    CALL(mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0));
    CALL(mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0));
    for (unsigned int passes = 0; passes < 10; passes++) {
        rest();
    }
    asked = box_in_front("DRAW13") && asked;
    key(VK_RETURN, 0x1C);

    return window_is("#32770", 0) && view_in_front() && asked;
}

static int fits(void)
{
    unsigned long style = WS_HSCROLL;
    long place[4] = {0, 0, 0, 0};

    CALL(SetWindowPos(view, 0, LARGE_X, LARGE_Y, LARGE_WIDTH, LARGE_HEIGHT,
                      SWP_NOZORDER | SWP_NOACTIVATE));
    for (unsigned long tries = 0; tries < TRIES && style != 0; tries++) {
        rest();
        CALL(style = (unsigned long) GetWindowLongA(pane, GWL_STYLE) & (WS_HSCROLL | WS_VSCROLL));
    }
    CALL(GetWindowRect(pane, place));
    origin[0] = place[0] + 2;
    origin[1] = place[1] + 2;

    return style == 0 && place[2] - place[0] == PANE_WIDTH && place[3] - place[1] == PANE_HEIGHT &&
           first_corner_seen() &&
           turns((int) origin[0] + PICTURE_WIDTH - 1, (int) origin[1] + PICTURE_HEIGHT - 1,
                 WHITE) &&
           turns((int) place[2], (int) origin[1], FACE);
}

/*
 * Whether the console's window gets to be the active one, in the size of its
 * text, and @p place then. It is shown as large as the picture's window was
 * and takes its own size only afterwards (follow_size, programs/console/view.c),
 * so its place is asked at each look: what was its title bar before may be one
 * of its buttons after.
 */
static int console_active(long place[4])
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        unsigned long now;
        void *console;
        void *dc;

        CALL(console = FindWindowA("tty", 0));
        CALL(GetWindowRect(console, place));
        CALL(dc = GetDC(0));
        CALL(now = GetPixel(dc, (int) place[2] - CAPTION_X, (int) place[1] + CAPTION_Y));
        CALL(ReleaseDC(0, dc));
        if (now == ACTIVE_CAPTION && place[2] - place[0] < LARGE_WIDTH) {
            return 1;
        }
        rest();
    }

    return 0;
}

/* The text where the window was, active as that was, and from there the whole screen again. */
static int text_takes_place(void)
{
    long place[4] = {0, 0, 0, 0};
    int text;

    key('T', 0x14);
    text = window_is("tty", 1) && window_is("DosView", 0);
    text = console_active(place) && text;
    key('X', 0x2D);
    text = whole() && window_is("tty", 0) && text && place[0] == LARGE_X && place[1] == LARGE_Y;
    alt_enter();

    return screen_is(SCREEN_WIDTH, SCREEN_HEIGHT) && framed() && first_corner_seen() && text;
}

static int titled(void *window, const char *title)
{
    char now[64] = "";

    for (unsigned long tries = 0; tries < TRIES; tries++) {
        CALL(GetWindowTextA(window, now, sizeof(now)));
        if (app_text_equal(now, title)) {
            return 1;
        }
        rest();
    }

    return 0;
}

static int stays_finished(void *process)
{
    unsigned long waited;

    key(VK_ESCAPE, 0x01);
    if (!titled(view, "Finished - DRAW13") ||
        !turns((int) origin[0] + COLOUR_X, (int) origin[1] + COLOUR_Y, WHITE) ||
        !turns((int) origin[0] + 2, (int) origin[1] + 2, WHITE)) {
        return 0;
    }
    CALL(waited = WaitForSingleObject(process, 0));

    return waited != WAIT_OBJECT_0 && window_is("tty", 0) && window_is("DosView", 1);
}

/* The box the first key brings, in front, and gone at its button. */
static int says_so(void)
{
    key('A', 0x1E);
    if (!box_in_front("Finished - DRAW13")) {
        return 0;
    }
    key(VK_RETURN, 0x1C);

    return window_is("#32770", 0) && window_is("DosView", 1);
}

static int closes(void *process)
{
    unsigned long code = 0;
    unsigned long waited;

    CALL(PostMessageA(view, WM_CLOSE, 0, 0));
    CALL(waited = WaitForSingleObject(process, END_WAIT));
    CALL(GetExitCodeProcess(process, &code));

    return waited == WAIT_OBJECT_0 && code == EXIT_CODE && window_is("DosView", 0) &&
           window_is("tty", 0) && turns(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, DESKTOP);
}

void mainCRTStartup(void)
{
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    int started;

    CALL(FreeConsole());
    started = set_screen(SCREEN_WIDTH, SCREEN_HEIGHT) && start_program(command, &process);
    if (started && whole()) {
        alt_enter();
        checks |= in_window() && first_corner_seen() ? APP_DOS_WINDOW_FRAMED : 0;
    }
    if ((checks & APP_DOS_WINDOW_FRAMED) != 0) {
        checks |= scrolls() ? APP_DOS_WINDOW_SCROLLED : 0;
        checks |= mouse_placed() ? APP_DOS_WINDOW_MOUSE : 0;
        checks |= goes_and_comes() ? APP_DOS_WINDOW_WHOLE : 0;
        checks |= asks() ? APP_DOS_WINDOW_ASKED : 0;
        checks |= fits() ? APP_DOS_WINDOW_FITS : 0;
        checks |= text_takes_place() ? APP_DOS_WINDOW_TEXT : 0;
        checks |= stays_finished(process.hProcess) ? APP_DOS_WINDOW_FINISHED : 0;
        checks |= says_so() ? APP_DOS_WINDOW_SAID : 0;
        checks |= closes(process.hProcess) ? APP_DOS_WINDOW_CLOSED : 0;
    }
    if (started && (checks & APP_DOS_WINDOW_CLOSED) == 0) {
        /* It would wait for its keys for ever, and the suite for it. */
        CALL(TerminateProcess(process.hProcess, 0));
    }
    if (!set_screen(WHOLE_WIDTH, WHOLE_HEIGHT)) {
        checks = 0;
    }
    if (stack_balanced) {
        checks |= APP_DOS_WINDOW_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
