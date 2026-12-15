/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console font program: a windowed program that makes itself a console
 * and chooses every item of its window's font list in turn, as D2's helper
 * did on Windows 95, on the work area Windows 95's taskbar leaves and from
 * the place its window had there. The list holds Windows 95's fifteen items
 * with their data; each choice makes the window the size of 80 by 25 of its
 * cells and moves it only as far as the work area asks, a size past the
 * largest window cut to it; a selection set without the pointer or keys
 * changes nothing; Auto chosen keeps the window, and from then on the
 * window's size takes the cell; the keys are the console's again once the
 * list is up; and a window of a chosen cell is never larger than its text,
 * maximized too, though it can be made smaller. It reports what it found in
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_console_pick.h"
#include "app_support.h"

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    short X;
    short Y;
} COORD;

typedef struct
{
    int bKeyDown;
    unsigned short wRepeatCount;
    unsigned short wVirtualKeyCode;
    unsigned short wVirtualScanCode;
    unsigned short uChar;
    unsigned long dwControlKeyState;
} KEY_EVENT_RECORD;

/* An input record, as large as its largest event; only a key's is read here. */
typedef struct
{
    unsigned short EventType;
    unsigned short pad;
    KEY_EVENT_RECORD Key;
} INPUT_RECORD;

__declspec(dllimport) int __stdcall AllocConsole(void);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall FlushConsoleInputBuffer(void *hConsoleInput);
__declspec(dllimport) int __stdcall GetNumberOfConsoleInputEvents(void *hConsoleInput,
                                                                 unsigned long *lpcNumberOfEvents);
__declspec(dllimport) int __stdcall ReadConsoleInputA(void *hConsoleInput, INPUT_RECORD *lpBuffer,
                                                     unsigned long nLength,
                                                     unsigned long *lpNumberOfEventsRead);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                         unsigned int uiParam, void *pvParam,
                                                         unsigned int fWinIni);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall GetDlgCtrlID(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                long lParam);
__declspec(dllimport) int __stdcall GetCursorPos(POINT *lpPoint);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x00000001UL
#define FILE_SHARE_WRITE 0x00000002UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define KEY_EVENT 0x0001

#define SPI_SETWORKAREA 47U
#define SWP_NOSIZE 0x0001
#define SWP_NOMOVE 0x0002
#define SWP_NOZORDER 0x0004
#define GWL_STYLE (-16)
#define WM_COMMAND 0x0111U
#define WM_SYSCOMMAND 0x0112U
#define SC_SIZE 0xF000U
#define SC_MAXIMIZE 0xF030U
#define SC_RESTORE 0xF120U
#define VK_RIGHT 0x27
#define CB_GETCOUNT 0x0146U
#define CB_GETLBTEXT 0x0148U
#define CB_GETLBTEXTLEN 0x0149U
#define CB_SETCURSEL 0x014EU
#define CB_GETITEMDATA 0x0150U
#define CB_GETITEMHEIGHT 0x0154U
#define CBN_SELCHANGE 1U

/* A drop-down list its owner draws, sorted, that keeps its strings (D2: style 50000313). */
#define LIST_STYLE 0x0313UL

/* The window once shown: an overlapped window that clips its siblings and children (D2). */
#define WINDOW_STYLE 0x16CF0000UL

/* The work area Windows 95's taskbar leaves of 640 by 480, D2's. */
#define WORK_WIDTH 640
#define WORK_HEIGHT 452

/* Where D2's window was: the second place of the cascade. */
#define PLACE 22

/* The list in its band, in the window's client: 92 by 19 at 0,5 (K01, D2). */
#define LIST_LEFT 0
#define LIST_TOP 5
#define LIST_WIDTH 92
#define LIST_HEIGHT 19
/* Its items' height and its field's (D2). */
#define ITEM_HEIGHT 13
/* The list down: eleven items under the box (D2: 26,69,118,214 with the window at 22,22). */
#define DROPPED_HEIGHT 145

#define ITEM_COUNT 15
#define ITEM_AUTO 0
#define ITEM_6X8 3
#define ITEM_6X12 4
#define ITEM_TEXT_SIZE 32

/* The key typed once the list is up, which the console must then be given. */
#define TYPED_KEY 'A'

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Windows 95's list: each item's text, its fields under tabs, and its data (D2). */
static const struct
{
    const char *text;
    unsigned long data;
} items[ITEM_COUNT] = {
    {"\001Auto", 0x0000FFFEUL},       {"\t 4\tx\t 6", 0x00000008UL}, {"\t 5\tx\t12", 0x00000010UL},
    {"\t 6\tx\t 8", 0x00000018UL},    {"\t 6\tx\t12", 0x000D0048UL}, {"\t 7\tx\t12", 0x00000020UL},
    {"\t 7\tx\t14", 0x000E0050UL},    {"\t 7\tx\t15", 0x000F0058UL}, {"\t 8\tx\t 8", 0x00000038UL},
    {"\t 8\tx\t12", 0x00000000UL},    {"\t 8\tx\t16", 0x00100060UL}, {"\t10\tx\t18", 0x00000028UL},
    {"\t10\tx\t20", 0x00140070UL},    {"\t12\tx\t16", 0x00000030UL}, {"\t12\tx\t22", 0x00160078UL},
};

/*
 * The window after each item is chosen in turn, from 22,22 (D2's FP00 to
 * FP14, w3.LOG). Auto, chosen first, keeps the window the start gave it:
 * 6 x 8's, under the taskbar.
 */
static const RECT chosen[ITEM_COUNT] = {
    {22, 22, 514, 281},  {22, 22, 354, 231},  {22, 22, 434, 381},  {22, 22, 514, 281},
    {22, 22, 514, 381},  {22, 22, 594, 381},  {22, 22, 594, 431},  {22, 22, 594, 456},
    {-6, 22, 646, 281},  {-6, 22, 646, 381},  {-6, -1, 646, 458},  {-6, -6, 646, 458},
    {-6, -6, 646, 458},  {-6, -6, 646, 458},  {-6, -6, 646, 458},
};

static int list_right(void *list)
{
    long count;
    int item;

    CALL(count = SendMessageA(list, CB_GETCOUNT, 0, 0));
    if (count != ITEM_COUNT) {
        return 0;
    }
    for (item = 0; item < ITEM_COUNT; item++) {
        char text[ITEM_TEXT_SIZE];
        long length;
        long data;

        app_fill(text, 0, sizeof(text));
        CALL(length = SendMessageA(list, CB_GETLBTEXTLEN, (unsigned int) item, 0));
        if (length != (long) app_strlen(items[item].text)) {
            return 0;
        }
        CALL(length = SendMessageA(list, CB_GETLBTEXT, (unsigned int) item, (long) text));
        CALL(data = SendMessageA(list, CB_GETITEMDATA, (unsigned int) item, 0));
        if (length != (long) app_strlen(items[item].text) ||
            !app_text_equal(text, items[item].text) || (unsigned long) data != items[item].data) {
            return 0;
        }
    }
    CALL(count = SendMessageA(list, CB_GETCURSEL, 0, 0));

    return count == ITEM_AUTO;
}

static int rect_is(void *window, long left, long top, long right, long bottom)
{
    RECT rect = {0, 0, 0, 0};
    int ok;

    CALL(ok = GetWindowRect(window, &rect));

    return ok && rect.left == left && rect.top == top && rect.right == right &&
           rect.bottom == bottom;
}

/* The window's style, the box in the band, and what the box says of its items. */
static int box_right(void *window, void *list)
{
    POINT origin = {0, 0};
    long owner;
    long style;
    long field;
    long row;
    int ok;

    CALL(ok = ClientToScreen(window, &origin));
    CALL(owner = GetWindowLongA(window, GWL_STYLE));
    CALL(style = GetWindowLongA(list, GWL_STYLE));
    CALL(field = SendMessageA(list, CB_GETITEMHEIGHT, (unsigned int) -1, 0));
    CALL(row = SendMessageA(list, CB_GETITEMHEIGHT, 0, 0));

    return ok && (unsigned long) owner == WINDOW_STYLE &&
           ((unsigned long) style & 0xFFFFUL) == LIST_STYLE && field == ITEM_HEIGHT &&
           row == ITEM_HEIGHT &&
           rect_is(list, origin.x + LIST_LEFT, origin.y + LIST_TOP,
                   origin.x + LIST_LEFT + LIST_WIDTH, origin.y + LIST_TOP + LIST_HEIGHT);
}

/* The list down: as wide as the box, under it, eleven items high. */
static int dropped_right(void *list)
{
    RECT box = {0, 0, 0, 0};
    void *dropped;
    int ok;

    CALL(ok = GetWindowRect(list, &box));
    CALL(dropped = FindWindowA("ComboLBox", 0));

    return ok && dropped != 0 &&
           rect_is(dropped, box.left, box.bottom, box.right, box.bottom + DROPPED_HEIGHT);
}

/* A selection set and its notice posted, by neither the pointer nor keys, changes nothing (FT). */
static int set_is_inert(void *window, void *list, const RECT *kept)
{
    long set;
    int id;
    int ok;

    CALL(set = SendMessageA(list, CB_SETCURSEL, ITEM_6X8, 0));
    CALL(id = GetDlgCtrlID(list));
    CALL(ok = PostMessageA(window, WM_COMMAND,
                           ((unsigned int) CBN_SELCHANGE << 16) | (unsigned int) id, (long) list));
    /* The window has the notice once it has answered a later question. */
    CALL(SendMessageA(list, CB_GETCURSEL, 0, 0));
    CALL(Sleep(10 * CONSOLE_PICK_TRY_MS));

    return set == ITEM_6X8 && ok &&
           rect_is(window, kept->left, kept->top, kept->right, kept->bottom);
}

/*
 * Under Auto the window's size takes the cell, as D2 saw from where the
 * choices leave the window (FM, FR and FS1 to FS3, w3.LOG): 12 x 22's
 * window, cut to the largest, is maximized as any window is; restored, it
 * is in the last cell whose text it holds, 8 x 16; asked 400 by 200, which
 * holds no cell's text, it takes 4 x 6 and is a scroll bar wider than that
 * text; asked 600 by 400 it takes 7 x 12, and asked 492 by 259, 6 x 8. Each
 * time it is then that cell's own window.
 */
static int auto_follows(void *window)
{
    static const RECT maximized = {-4, -4, 644, 456};
    static const RECT restored = {-6, -6, 646, 453};
    static const struct
    {
        int width;
        int height;
        RECT becomes;
    } asked[] = {
        {400, 200, {-6, -6, 342, 194}},
        {600, 400, {-6, -6, 566, 353}},
        {492, 259, {-6, -6, 486, 253}},
    };
    unsigned int index;
    int ok;

    CALL(PostMessageA(window, WM_SYSCOMMAND, SC_MAXIMIZE, 0));
    ok = console_pick_comes_to(window, &maximized);
    CALL(PostMessageA(window, WM_SYSCOMMAND, SC_RESTORE, 0));
    ok = ok && console_pick_comes_to(window, &restored);
    for (index = 0; index < sizeof(asked) / sizeof(asked[0]); index++) {
        CALL(SetWindowPos(window, 0, 0, 0, asked[index].width, asked[index].height,
                          SWP_NOMOVE | SWP_NOZORDER));
        ok = ok && console_pick_comes_to(window, &asked[index].becomes);
    }

    return ok;
}

/* A key typed now is the console's: its record comes within two seconds. */
static int keys_are_consoles(void)
{
    void *input;
    int tries;

    CALL(input = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0));
    if (input == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(FlushConsoleInputBuffer(input));
    console_pick_key(TYPED_KEY, 0);
    for (tries = 0; tries < CONSOLE_PICK_TRIES; tries++) {
        unsigned long waiting = 0;
        int ok;

        CALL(ok = GetNumberOfConsoleInputEvents(input, &waiting));
        while (ok && waiting > 0) {
            INPUT_RECORD record;
            unsigned long read = 0;

            app_fill(&record, 0, sizeof(record));
            CALL(ok = ReadConsoleInputA(input, &record, 1, &read));
            if (ok && read == 1 && record.EventType == KEY_EVENT && record.Key.bKeyDown &&
                record.Key.wVirtualKeyCode == TYPED_KEY) {
                return 1;
            }
            waiting--;
        }
        CALL(Sleep(CONSOLE_PICK_TRY_MS));
    }

    return 0;
}

/* Whether the pointer comes to a place within two seconds. */
static int pointer_comes_to(long x, long y)
{
    int tries;

    for (tries = 0; tries < CONSOLE_PICK_TRIES; tries++) {
        POINT at = {0, 0};

        if (GetCursorPos(&at) && at.x == x && at.y == y) {
            return 1;
        }
        Sleep(CONSOLE_PICK_TRY_MS);
    }

    return 0;
}

/*
 * The presses that grow a window being sized: an arrow takes its side, and
 * each press after it moves that side nine pixels.
 */
#define GROW_ACROSS_PRESSES 12
#define GROW_DOWN_PRESSES 20

/*
 * A window of a chosen cell, 6 x 12's from where the choices left it, at its
 * own commands, as D2 gave them: Maximize leaves it its own size at the
 * maximized place (492 by 359 at -4,-4) and Restore brings it back; made
 * smaller it stays so (400 by 200 asked and kept). Sized by the keys from
 * there, past its text both ways, it stops at its text's size: the limit
 * the maximized size shows (D2 sized no chosen cell's window larger). The
 * Size command puts the pointer in the window's middle as its loop starts,
 * which is when the keys can be its.
 */
static int sizes_right(void *window, void *list)
{
    static const RECT own = {-6, -6, 486, 353};
    static const RECT maximized = {-4, -4, 488, 355};
    static const RECT smaller = {-6, -6, 394, 194};
    int ok = console_pick_item(window, list, ITEM_6X12) && console_pick_comes_to(window, &own);
    int press;

    CALL(PostMessageA(window, WM_SYSCOMMAND, SC_MAXIMIZE, 0));
    ok = ok && console_pick_comes_to(window, &maximized);
    CALL(PostMessageA(window, WM_SYSCOMMAND, SC_RESTORE, 0));
    ok = ok && console_pick_comes_to(window, &own);
    CALL(SetWindowPos(window, 0, 0, 0, 400, 200, SWP_NOMOVE | SWP_NOZORDER));
    ok = ok && console_pick_comes_to(window, &smaller);
    if (!ok) {
        return 0;
    }

    CALL(PostMessageA(window, WM_SYSCOMMAND, SC_SIZE, 0));
    if (!pointer_comes_to((smaller.left + smaller.right) / 2, (smaller.top + smaller.bottom) / 2)) {
        return 0;
    }
    for (press = 0; press <= GROW_ACROSS_PRESSES; press++) {
        console_pick_key(VK_RIGHT, 1);
    }
    for (press = 0; press <= GROW_DOWN_PRESSES; press++) {
        console_pick_key(VK_DOWN, 1);
    }
    console_pick_key(VK_RETURN, 0);

    return console_pick_comes_to(window, &own);
}

/*
 * A window of a chosen cell, 6 x 12's as the sizing left it, that another
 * program makes larger than its text comes back to the text's size. And
 * Auto chosen in one made smaller leaves it as it is, cell and size (D2's
 * FX0): only the next sizing takes a cell.
 */
static int chosen_stays(void *window, void *list)
{
    static const RECT own = {-6, -6, 486, 353};
    static const RECT smaller = {-6, -6, 394, 194};
    int ok;

    CALL(SetWindowPos(window, 0, 0, 0, 600, 400, SWP_NOMOVE | SWP_NOZORDER));
    ok = console_pick_comes_to(window, &own);
    CALL(SetWindowPos(window, 0, 0, 0, 400, 200, SWP_NOMOVE | SWP_NOZORDER));
    ok = ok && console_pick_comes_to(window, &smaller);
    ok = ok && console_pick_item(window, list, ITEM_AUTO);
    /* The window has the choice once it has answered a later question. */
    CALL(SendMessageA(list, CB_GETCURSEL, 0, 0));
    CALL(Sleep(10 * CONSOLE_PICK_TRY_MS));

    return ok && rect_is(window, smaller.left, smaller.top, smaller.right, smaller.bottom);
}

/* A size another program asks for, larger than the screen both ways. */
#define LARGER_WIDTH 800
#define LARGER_HEIGHT 600

/*
 * The largest cell's window, which its choice cut to the most a window may
 * be (the work area and what a window may pass it by), comes back to that
 * when another program makes it larger still (ADR-318).
 */
static int largest_stays(void *window)
{
    CALL(SetWindowPos(window, 0, 0, 0, LARGER_WIDTH, LARGER_HEIGHT, SWP_NOMOVE | SWP_NOZORDER));

    return console_pick_comes_to(window, &chosen[ITEM_COUNT - 1]);
}

void mainCRTStartup(void)
{
    RECT work = {0, 0, WORK_WIDTH, WORK_HEIGHT};
    unsigned long checks = 0;
    int dropped = 1;
    int sized = 1;
    void *window;
    void *list = 0;
    int item;
    int ok;

    CALL(SystemParametersInfoA(SPI_SETWORKAREA, 0, &work, 0));
    CALL(ok = AllocConsole());
    window = ok ? console_pick_window("APP") : 0;
    if (window != 0) {
        CALL(ok = SetWindowPos(window, 0, PLACE, PLACE, 0, 0, SWP_NOZORDER | SWP_NOSIZE));
        list = ok ? console_pick_list(window) : 0;
    }
    if (list != 0) {
        checks |= APP_FONTS_FOUND;
        if (list_right(list)) {
            checks |= APP_FONTS_LIST;
        }
        if (box_right(window, list)) {
            checks |= APP_FONTS_BOX;
        }
        for (item = 0; item < ITEM_COUNT; item++) {
            if (!console_pick_drop(window, list)) {
                dropped = 0;
            }
            if (item == 0 && dropped_right(list)) {
                checks |= APP_FONTS_DROPPED;
            }
            if (!console_pick_choose(list, item) || !console_pick_comes_to(window, &chosen[item])) {
                sized = 0;
            }
        }
        if (dropped) {
            checks |= APP_FONTS_DROPS;
        }
        if (sized) {
            checks |= APP_FONTS_SIZED;
        }
        if (set_is_inert(window, list, &chosen[ITEM_COUNT - 1])) {
            checks |= APP_FONTS_SET_INERT;
        }
        if (largest_stays(window)) {
            checks |= APP_FONTS_LARGEST_STAYS;
        }
        /* D2's FQ: Auto chosen again in the largest window keeps it. */
        if (console_pick_item(window, list, ITEM_AUTO) &&
            console_pick_comes_to(window, &chosen[ITEM_COUNT - 1])) {
            checks |= APP_FONTS_AUTO_KEEPS;
        }
        if (auto_follows(window)) {
            checks |= APP_FONTS_AUTO_FOLLOWS;
        }
        if (keys_are_consoles()) {
            checks |= APP_FONTS_KEYS_BACK;
        }
        if (sizes_right(window, list)) {
            checks |= APP_FONTS_LIMITS;
            if (chosen_stays(window, list)) {
                checks |= APP_FONTS_CHOSEN_STAYS;
            }
        }
    }
    if (stack_balanced) {
        checks |= APP_FONTS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
