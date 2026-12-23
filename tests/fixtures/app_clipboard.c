/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The clipboard between two processes, built twice from this source (ROLE).
 *
 * The first puts text there as Q22MEMO did on Windows 95 and holds every
 * answer to that trace: another handle back than the one it gave, a block of
 * 32 bytes, the formats 1, 16 and 7, the owner told WM_DESTROYCLIPBOARD by
 * an emptying and WM_RENDERALLFORMATS when it is destroyed. Then it leaves
 * its text there with the clipboard open, and waits.
 *
 * The second finds the clipboard held, asks the owner to let go, reads the
 * first one's text into its own memory, and empties it, which tells the
 * first one's window from another process. The first then ends, and what
 * the second put there stays. Then a single-line EDIT cuts, copies and
 * pastes through it, as the Calculator's hidden box does, and copies the text
 * it has once the emptying is told. Last, the second ends owning the clipboard
 * and holding it open, which the kernel has to let go of.
 * One bit per rule that held, with the app_checks signature (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    POINT pt;
} MSG;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WM_SETTEXT 0x000CU
#define EM_SETSEL 0x00B1U
#define WM_CUT 0x0300U
#define WM_COPY 0x0301U
#define WM_PASTE 0x0302U
#define WM_CLEAR 0x0303U
#define COLOR_WINDOW 5
#define WM_USER 0x0400U
#define WM_RENDERALLFORMATS 0x0306U
#define WM_DESTROYCLIPBOARD 0x0307U
#define CF_TEXT 1U
#define CF_BITMAP 2U
#define CF_OEMTEXT 7U
#define CF_UNICODETEXT 13U
#define CF_LOCALE 16U
#define GMEM_MOVEABLE 0x0002U
#define GMEM_DDESHARE 0x2000U
#define WAIT_ROUNDS 300

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) unsigned long __stdcall GlobalSize(void *hMem);
__declspec(dllimport) unsigned int __stdcall GlobalFlags(void *hMem);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                               unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) int __stdcall OpenClipboard(void *hWndNewOwner);
__declspec(dllimport) int __stdcall CloseClipboard(void);
__declspec(dllimport) int __stdcall EmptyClipboard(void);
__declspec(dllimport) void *__stdcall SetClipboardData(unsigned int uFormat, void *hMem);
__declspec(dllimport) void *__stdcall GetClipboardData(unsigned int uFormat);
__declspec(dllimport) int __stdcall IsClipboardFormatAvailable(unsigned int format);
__declspec(dllimport) int __stdcall CountClipboardFormats(void);
__declspec(dllimport) unsigned int __stdcall EnumClipboardFormats(unsigned int format);
__declspec(dllimport) void *__stdcall GetClipboardOwner(void);

/* Read at run time, so both builds import the same names their one .def lists. */
static volatile int role = ROLE;

static void *one;
static void *two;
static int destroyed_one;
static int destroyed_two;
static int rendered_one;
static int rendered_two;
static int released;
/* The box whose text the next emptying makes shorter. */
static void *shortened;

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_DESTROYCLIPBOARD) {
        if (shortened != 0) {
            SendMessageA(shortened, WM_SETTEXT, 0, (long) "xy");
            shortened = 0;
        }
        if (window == one) {
            destroyed_one++;
        } else if (window == two) {
            destroyed_two++;
        }
        /* The first process ends once another one has emptied the clipboard. */
        if (role == 1 && window == one && released) {
            DestroyWindow(window);
            PostQuitMessage(0);
        }
        return 0;
    }
    if (message == WM_RENDERALLFORMATS) {
        if (window == one) {
            rendered_one++;
        } else if (window == two) {
            rendered_two++;
        }
        return 0;
    }
    if (message == WM_USER) {
        released = CloseClipboard();
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void *make_window(const char *title)
{
    return CreateWindowExA(0, "F95_CLIP", title, WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, 0, 0,
                           GetModuleHandleA(0), 0);
}

static void *make_text(const char *text)
{
    unsigned long length = 0;
    void *block;
    char *bytes;
    unsigned long index;

    while (text[length] != '\0') {
        length++;
    }
    block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, length + 1);
    bytes = (char *) GlobalLock(block);
    if (bytes == 0) {
        return 0;
    }
    for (index = 0; index <= length; index++) {
        bytes[index] = text[index];
    }
    GlobalUnlock(block);

    return block;
}

/* Whether a block reads as text, NUL included. */
static int holds(void *block, const char *text)
{
    const char *bytes = (const char *) GlobalLock(block);
    int same = bytes != 0;
    unsigned long index = 0;

    while (same && text[index] != '\0') {
        same = bytes[index] == text[index];
        index++;
    }
    same = same && bytes[index] == '\0';
    if (bytes != 0) {
        GlobalUnlock(block);
    }

    return same;
}

/* Closed, the clipboard refuses all but the questions; open, it takes only text. */
static unsigned long check_rules(void)
{
    void *block = make_text("x");
    int ok = block != 0;

    ok = ok && !EmptyClipboard() && SetClipboardData(CF_TEXT, block) == 0 &&
         GetClipboardData(CF_TEXT) == 0 && EnumClipboardFormats(0) == 0 && !CloseClipboard();
    ok = ok && OpenClipboard(one) && SetClipboardData(CF_BITMAP, block) == 0 &&
         SetClipboardData(CF_TEXT, 0) == 0 && CloseClipboard();
    ok = ok && GetClipboardOwner() == 0 && CountClipboardFormats() == 0 &&
         !IsClipboardFormatAvailable(CF_TEXT);

    return ok ? APP_GUI_CLIP_RULES : 0;
}

/* Q22MEMO's own_text: given one block, another back, of 32 bytes, in 1, 16, 7. */
static unsigned long check_set(void)
{
    void *block = make_text("Hi \xE9 there");
    void *got;
    int ok = block != 0;

    ok = ok && OpenClipboard(one) && EmptyClipboard() && SetClipboardData(CF_TEXT, block) == block;
    got = GetClipboardData(CF_TEXT);
    ok = ok && got != 0 && got != block && GlobalSize(got) == 32 && holds(got, "Hi \xE9 there");
    /* The same block again, not a new one in its place: a lock on it holds. */
    ok = ok && GlobalLock(got) != 0 && GetClipboardData(CF_TEXT) == got &&
         (GlobalFlags(got) & 0xFF) == 1;
    GlobalUnlock(got);
    ok = ok && CountClipboardFormats() == 3 && EnumClipboardFormats(0) == CF_TEXT &&
         EnumClipboardFormats(CF_TEXT) == CF_LOCALE &&
         EnumClipboardFormats(CF_LOCALE) == CF_OEMTEXT && EnumClipboardFormats(CF_OEMTEXT) == 0;
    ok = ok && IsClipboardFormatAvailable(CF_TEXT) && IsClipboardFormatAvailable(CF_OEMTEXT) &&
         IsClipboardFormatAvailable(CF_LOCALE) && !IsClipboardFormatAvailable(CF_UNICODETEXT);
    ok = ok && GetClipboardOwner() == one && destroyed_one == 0 && CloseClipboard();
    ok = ok && GetClipboardData(CF_TEXT) == 0;

    return ok ? APP_GUI_CLIP_SET : 0;
}

static unsigned long check_made(void)
{
    void *oem;
    void *locale;
    const unsigned long *value;
    int ok = OpenClipboard(one);

    oem = GetClipboardData(CF_OEMTEXT);
    ok = ok && oem != 0 && holds(oem, "Hi \x82 there");
    locale = GetClipboardData(CF_LOCALE);
    value = locale != 0 ? (const unsigned long *) GlobalLock(locale) : 0;
    ok = ok && value != 0 && *value == 0x0409;
    if (value != 0) {
        GlobalUnlock(locale);
    }
    ok = ok && GetClipboardData(CF_UNICODETEXT) == 0 && CloseClipboard();

    return ok ? APP_GUI_CLIP_MADE : 0;
}

/* The owner hears of an emptying at once, and of its own destruction. */
static unsigned long check_owner(void)
{
    void *block = make_text("two");
    int ok = block != 0;

    ok = ok && OpenClipboard(two) && EmptyClipboard() && destroyed_one == 1;
    ok = ok && SetClipboardData(CF_TEXT, block) == block && CloseClipboard();
    ok = ok && GetClipboardOwner() == two && DestroyWindow(two);
    ok = ok && rendered_two == 1 && rendered_one == 0 && GetClipboardOwner() == 0 &&
         IsClipboardFormatAvailable(CF_TEXT);

    return ok ? APP_GUI_CLIP_OWNER : 0;
}

static unsigned long run_first(void)
{
    unsigned long bits = 0;
    void *block;
    MSG message;

    two = make_window("two");
    bits |= check_rules();
    bits |= check_set();
    bits |= check_made();
    bits |= check_owner();

    /* An owner that is gone is told nothing. */
    block = make_text("from A");
    if (block != 0 && OpenClipboard(one) && EmptyClipboard() && destroyed_one == 1 &&
        SetClipboardData(CF_TEXT, block) == block) {
        while (GetMessageA(&message, 0, 0, 0) > 0) {
            DispatchMessageA(&message);
        }
        /* Destroyed once another process owned it: nothing to render. */
        if (released && destroyed_one == 2 && rendered_one == 0) {
            bits |= APP_GUI_CLIP_TOLD;
        }
    }

    return bits;
}

/* Whether a window's text is exactly @p text. */
static int titled(void *window, const char *text)
{
    char got[32];
    int index = 0;

    GetWindowTextA(window, got, sizeof(got));
    while (text[index] != '\0' && got[index] == text[index]) {
        index++;
    }

    return text[index] == '\0' && got[index] == '\0';
}

/* Whether the clipboard holds @p text, read as another program would. */
static int clipped(const char *text)
{
    void *got;
    int same;

    if (!OpenClipboard(0)) {
        return 0;
    }
    got = GetClipboardData(CF_TEXT);
    same = got != 0 && holds(got, text);
    CloseClipboard();

    return same;
}

static unsigned long check_box(void)
{
    void *parent = make_window("box");
    void *box = parent != 0 ? CreateWindowExA(0, "EDIT", "42", WS_CHILD, 0, 0, 120, 20, parent,
                                              (void *) 7, GetModuleHandleA(0), 0)
                            : 0;
    void *block = make_text("a\r\nb");
    int ok = box != 0 && block != 0;

    SendMessageA(box, EM_SETSEL, 0, 2);
    SendMessageA(box, WM_CUT, 0, 0);
    ok = ok && titled(box, "") && GetClipboardOwner() == box && clipped("42");
    SendMessageA(box, WM_PASTE, 0, 0);
    SendMessageA(box, WM_PASTE, 0, 0);
    ok = ok && titled(box, "4242");
    SendMessageA(box, EM_SETSEL, 1, 3);
    SendMessageA(box, WM_COPY, 0, 0);
    ok = ok && titled(box, "4242") && clipped("24");

    /* Only the first line of what another program put there. */
    ok = ok && OpenClipboard(0) && EmptyClipboard() && SetClipboardData(CF_TEXT, block) == block &&
         CloseClipboard();
    SendMessageA(box, EM_SETSEL, 4, 4);
    SendMessageA(box, WM_PASTE, 0, 0);
    ok = ok && titled(box, "4242a");
    SendMessageA(box, EM_SETSEL, 0, 1);
    SendMessageA(box, WM_CLEAR, 0, 0);
    ok = ok && titled(box, "242a") && clipped("a\r\nb");

    /* The owner hears of the emptying before the copy is made. */
    SendMessageA(box, WM_SETTEXT, 0, (long) "a text of forty characters, two are left");
    ok = ok && OpenClipboard(parent) && EmptyClipboard() && CloseClipboard();
    SendMessageA(box, EM_SETSEL, 0, -1);
    shortened = box;
    SendMessageA(box, WM_COPY, 0, 0);
    ok = ok && shortened == 0 && titled(box, "xy") && OpenClipboard(0) &&
         GlobalSize(GetClipboardData(CF_TEXT)) == 32 && CloseClipboard();

    DestroyWindow(parent);
    ok = ok && GetClipboardOwner() == 0 && IsClipboardFormatAvailable(CF_TEXT);

    return ok ? APP_GUI_CLIP_BOX : 0;
}

static unsigned long run_second(void)
{
    unsigned long bits = 0;
    void *first = GetClipboardOwner();
    void *last;
    void *block;
    void *got;
    int rounds;
    int ok;

    ok = first != 0 && first != one && IsWindow(first) && !OpenClipboard(one) &&
         IsClipboardFormatAvailable(CF_TEXT) && CountClipboardFormats() == 3;
    if (ok) {
        bits |= APP_GUI_CLIP_HELD;
    }

    PostMessageA(first, WM_USER, 0, 0);
    for (rounds = 0; rounds < WAIT_ROUNDS && !OpenClipboard(one); rounds++) {
        Sleep(10);
    }
    got = GetClipboardData(CF_TEXT);
    if (got != 0 && GlobalSize(got) == 32 && holds(got, "from A") && GetClipboardOwner() == first) {
        bits |= APP_GUI_CLIP_READ;
    }

    block = make_text("from B");
    ok = EmptyClipboard() && GetClipboardOwner() == one && CountClipboardFormats() == 0 &&
         SetClipboardData(CF_TEXT, block) == block && CloseClipboard();
    for (rounds = 0; rounds < WAIT_ROUNDS && IsWindow(first); rounds++) {
        Sleep(10);
    }
    if (ok && !IsWindow(first) && GetClipboardOwner() == one) {
        bits |= APP_GUI_CLIP_EMPTIED;
    }

    DestroyWindow(one);
    ok = OpenClipboard(0);
    got = GetClipboardData(CF_TEXT);
    if (ok && rendered_one == 1 && GetClipboardOwner() == 0 && got != 0 && holds(got, "from B") &&
        CloseClipboard()) {
        bits |= APP_GUI_CLIP_KEPT;
    }
    bits |= check_box();

    /* Ends owning it and holding it open: the kernel lets go of both. */
    last = make_window("last");
    block = make_text("last");
    if (last != 0 && block != 0 && OpenClipboard(last) && EmptyClipboard() &&
        SetClipboardData(CF_TEXT, block) == block && GetClipboardOwner() == last) {
        bits |= APP_GUI_CLIP_LEFT;
    }

    return bits;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_CLIP";

    RegisterClassA(&window_class);
    one = make_window("one");
    if (one != 0) {
        bits = role == 1 ? run_first() : run_second();
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
