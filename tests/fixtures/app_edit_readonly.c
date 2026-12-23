/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The read-only program: a single-line and a multi-line EDIT made with
 * ES_READONLY. Whatever a person can do to a box's text is done to each, by
 * the keyboard's messages and the clipboard's, with two characters selected
 * and with none, and changes nothing, nor what the clipboard holds, while
 * Ctrl+C still copies and the program itself puts in what it likes. Then
 * EM_SETREADONLY takes the style away, after which each of them changes the
 * text, and gives it back. The parent counts the changes the boxes tell it
 * of. Then the menus the boxes open, each item asked for by its letter: a
 * read-only box still undoes what its program did, and offers to copy but
 * not to cut, paste or delete; a password box offers none of the four.
 * Last, a cut while another thread has the clipboard open copies nothing and
 * so takes nothing out of either box. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define ES_MULTILINE 0x0004UL
#define ES_PASSWORD 0x0020UL
#define ES_READONLY 0x0800UL
#define GWL_STYLE (-16)
#define SW_SHOW 5
#define COLOR_WINDOW 5

#define WM_CONTEXTMENU 0x007BU
#define WM_KEYFIRST 0x0100U
#define WM_KEYDOWN 0x0100U
#define WM_CHAR 0x0102U
#define WM_KEYLAST 0x0108U
#define WM_COMMAND 0x0111U
#define WM_CUT 0x0300U
#define WM_COPY 0x0301U
#define WM_PASTE 0x0302U
#define WM_CLEAR 0x0303U
#define EM_SETSEL 0x00B1U
#define EM_REPLACESEL 0x00C2U
#define EM_SETREADONLY 0x00CFU
#define EN_CHANGE 0x0300U
#define VK_DELETE 0x2EU
#define VK_ESCAPE 0x1BU
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define PM_REMOVE 1U
#define INFINITE 0xFFFFFFFFUL

#define CTRL_C 0x03U
#define CTRL_V 0x16U
#define CTRL_X 0x18U
#define BACKSPACE 0x08U

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall OpenClipboard(void *hWndNewOwner);
__declspec(dllimport) int __stdcall CloseClipboard(void);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, void *lpRect, int bErase);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall SetCursorPos(int X, int Y);

typedef struct
{
    unsigned int message;
    unsigned int wparam;
} Attempt;

/* What a person can do to a text: each changes one with two characters selected. */
static const Attempt attempts[] = {{WM_CHAR, 'x'},         {WM_CHAR, BACKSPACE}, {WM_CHAR, CTRL_V},
                                   {WM_CHAR, CTRL_X},      {WM_CUT, 0},          {WM_PASTE, 0},
                                   {WM_KEYDOWN, VK_DELETE}, {WM_CLEAR, 0}};

#define ATTEMPTS ((int) (sizeof(attempts) / sizeof(attempts[0])))
/* The two cuts and the clear have nothing to take out where nothing is selected. */
#define CARET_ATTEMPTS (ATTEMPTS - 3)

static const char start[] = "abcdef";

static void *window;
/* A box that may be written in, for what the clipboard holds. */
static void *plain;
static int changes;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_COMMAND && (wparam >> 16) == EN_CHANGE) {
        changes++;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *make_box(unsigned long style, int y)
{
    return CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | style, 0, y, 200, 30, window, 0,
                           GetModuleHandleA(0), 0);
}

static int holds(void *box, const char *text)
{
    char held[32];
    int length = (int) app_strlen(text);

    return GetWindowTextA(box, held, sizeof(held)) == length &&
           app_bytes_equal(held, text, length + 1);
}

static void put_on_clipboard(const char *text)
{
    SetWindowTextA(plain, text);
    SendMessageA(plain, EM_SETSEL, 0, -1);
    SendMessageA(plain, WM_COPY, 0, 0);
}

static int clipboard_holds(const char *text)
{
    SetWindowTextA(plain, "");
    SendMessageA(plain, WM_PASTE, 0, 0);

    return holds(plain, text);
}

static int read_only(void *box)
{
    return (GetWindowLongA(box, GWL_STYLE) & ES_READONLY) != 0;
}

/*
 * How many of the attempts change a box's text, and tell its parent so, with
 * its characters from the third to @p end selected; -1 when one is told and
 * not done, or the other way, or when a read-only box is cut to the clipboard.
 */
static int taken(void *box, int end)
{
    int count = 0;
    int index;

    for (index = 0; index < ATTEMPTS; index++) {
        int told;

        put_on_clipboard("zz");
        SetWindowTextA(box, start);
        SendMessageA(box, EM_SETSEL, 2, end);
        changes = 0;
        SendMessageA(box, attempts[index].message, attempts[index].wparam, 0);
        told = changes;
        if (holds(box, start) != (told == 0) || (read_only(box) && !clipboard_holds("zz"))) {
            return -1;
        }
        count += told != 0;
    }

    return count;
}

static int copies(void *box)
{
    put_on_clipboard("zz");
    SetWindowTextA(box, start);
    SendMessageA(box, EM_SETSEL, 2, 4);
    SendMessageA(box, WM_CHAR, CTRL_C, 0);
    SetWindowTextA(plain, "");
    SendMessageA(plain, WM_PASTE, 0, 0);

    return holds(plain, "cd") && holds(box, start);
}

/* Whether a box refuses every attempt, or takes all that can change it. */
static int refuses(void *box)
{
    return taken(box, 4) == 0 && taken(box, 2) == 0;
}

static int takes(void *box)
{
    return taken(box, 4) == ATTEMPTS && taken(box, 2) == CARET_ATTEMPTS;
}

/* The style changed by the message, which draws the box again. */
static int set_read_only(void *box, unsigned int value)
{
    UpdateWindow(box);

    return GetUpdateRect(box, 0, 0) == 0 && SendMessageA(box, EM_SETREADONLY, value, 0) == 1 &&
           GetUpdateRect(box, 0, 0) != 0 && read_only(box) == (int) value;
}

static void type(unsigned int key)
{
    keybd_event((unsigned char) key, 0, 0, 0);
    keybd_event((unsigned char) key, 0, KEYEVENTF_KEYUP, 0);
}

#define MENU_X 100
#define MENU_Y 120

/*
 * The box's menu, open until the keys and clicks already waiting have been
 * through it. An Esc among them ends it when nothing else has: the answer is
 * whether something had, the Esc being left over.
 */
static int menu_ends_before_escape(void *box)
{
    MSG message;
    int left = 0;

    type(VK_ESCAPE);
    SendMessageA(box, WM_CONTEXTMENU, (unsigned int) box, MENU_X | ((long) MENU_Y << 16));
    while (PeekMessageA(&message, 0, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE)) {
        left = left || (message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE);
    }

    return left;
}

static void ask(void *box, unsigned int letter)
{
    type(letter);
    menu_ends_before_escape(box);
}

/* The menu's commands, from its top, and how far below it the middle of each is. */
#define OFFERS_UNDO 1
#define OFFERS_CUT 2
#define OFFERS_COPY 4
#define OFFERS_PASTE 8
#define OFFERS_DELETE 16
#define OFFERS_ALL 32

static const int rows[] = {11, 37, 54, 71, 88, 114};

/*
 * What a box with two of its characters selected offers while there is text
 * on the clipboard: a click on an item that is not grayed ends the menu, and
 * on one that is does nothing.
 */
static int offers(void *box)
{
    int offered = 0;
    unsigned int index;

    for (index = 0; index < sizeof(rows) / sizeof(rows[0]); index++) {
        put_on_clipboard("zz");
        SetFocus(box);
        SetWindowTextA(box, start);
        SendMessageA(box, EM_SETSEL, 2, 4);
        SetCursorPos(MENU_X + 30, MENU_Y + rows[index]);
        mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        offered |= menu_ends_before_escape(box) ? 1 << index : 0;
    }

    return offered;
}

static int undoes_by_menu(void *box)
{
    SetFocus(box);
    SetWindowTextA(box, start);
    SendMessageA(box, EM_SETSEL, 2, 4);
    SendMessageA(box, EM_REPLACESEL, 1, (long) "ZZ");
    if (!holds(box, "abZZef")) {
        return 0;
    }
    ask(box, 'U');

    return holds(box, start);
}

static int changes_by_menu(void *box, unsigned int letter)
{
    put_on_clipboard("zz");
    SetFocus(box);
    SetWindowTextA(box, start);
    SendMessageA(box, EM_SETSEL, 2, 4);
    ask(box, letter);

    return !holds(box, start);
}

static void *opened;
static void *done;

static unsigned long __stdcall keep_clipboard(void *unused)
{
    int has = OpenClipboard(0);

    (void) unused;
    SetEvent(opened);
    WaitForSingleObject(done, INFINITE);
    if (has) {
        CloseClipboard();
    }

    return has != 0;
}

/* The two characters selected cut out of a box: 1 taken out, 0 kept, -1 for anything else. */
static int cuts(void *box)
{
    SetWindowTextA(box, start);
    SendMessageA(box, EM_SETSEL, 2, 4);
    SendMessageA(box, WM_CUT, 0, 0);

    return holds(box, "abef") ? 1 : holds(box, start) ? 0 : -1;
}

static int cut_needs_copy(void *line, void *lines)
{
    unsigned long id;
    void *thread;
    int kept;

    opened = CreateEventA(0, 1, 0, 0);
    done = CreateEventA(0, 1, 0, 0);
    thread = CreateThread(0, 0, (void *) keep_clipboard, 0, 0, &id);
    if (opened == 0 || done == 0 || thread == 0) {
        return 0;
    }
    WaitForSingleObject(opened, INFINITE);
    kept = cuts(line) == 0 && cuts(lines) == 0 && SendMessageA(line, WM_COPY, 0, 0) == 0 &&
           SendMessageA(lines, WM_COPY, 0, 0) == 0;
    SetEvent(done);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    CloseHandle(opened);
    CloseHandle(done);

    return kept && cuts(line) == 1 && cuts(lines) == 1;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    void *line;
    void *lines;
    void *password;
    unsigned long bits = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_READONLY";
    RegisterClassA(&window_class);

    window = CreateWindowExA(0, "F95_READONLY", "read-only", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240,
                             0, 0, GetModuleHandleA(0), 0);
    line = make_box(ES_READONLY, 0);
    lines = make_box(ES_READONLY | ES_MULTILINE, 40);
    plain = make_box(0, 80);
    password = make_box(ES_PASSWORD, 120);
    if (window != 0 && line != 0 && lines != 0 && plain != 0 && password != 0) {
        ShowWindow(window, SW_SHOW);

        SetFocus(line);
        if (refuses(line) && copies(line)) {
            bits |= APP_EDIT_READONLY_LINE;
        }
        SetFocus(lines);
        if (refuses(lines) && copies(lines)) {
            bits |= APP_EDIT_READONLY_LINES;
        }

        SetWindowTextA(lines, start);
        SendMessageA(lines, EM_SETSEL, 2, 4);
        SendMessageA(lines, EM_REPLACESEL, 0, (long) "ZZZ");
        if (holds(lines, "abZZZef")) {
            bits |= APP_EDIT_READONLY_PROGRAM;
        }

        if (set_read_only(line, 0) && takes(line) && set_read_only(line, 1) && refuses(line)) {
            bits |= APP_EDIT_READONLY_LINE_SET;
        }
        if (set_read_only(lines, 0) && takes(lines) && set_read_only(lines, 1) && refuses(lines)) {
            bits |= APP_EDIT_READONLY_LINES_SET;
        }

        if (undoes_by_menu(lines) && !changes_by_menu(lines, 'P') && changes_by_menu(plain, 'P') &&
            changes_by_menu(plain, 'D') && !changes_by_menu(password, 'P') &&
            !changes_by_menu(password, 'D') &&
            offers(plain) == (OFFERS_CUT | OFFERS_COPY | OFFERS_PASTE | OFFERS_DELETE | OFFERS_ALL) &&
            offers(lines) == (OFFERS_COPY | OFFERS_ALL) &&
            offers(line) == (OFFERS_COPY | OFFERS_ALL) && offers(password) == OFFERS_ALL) {
            bits |= APP_EDIT_READONLY_MENU;
        }

        SendMessageA(line, EM_SETREADONLY, 0, 0);
        SendMessageA(lines, EM_SETREADONLY, 0, 0);
        if (cut_needs_copy(line, lines)) {
            bits |= APP_EDIT_READONLY_CUT;
        }
    }
    DestroyWindow(window);

    ExitProcess(APP_CHECKS_STATUS(bits));
}
