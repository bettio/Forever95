/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The about box and message boxes, answered from the keyboard: each key is
 * queued before its box is up, and reaches the box's button once the box has
 * the focus. ShellAboutA answers TRUE once closed, its box laid out as Windows
 * 95's: where and how big, its title, the program's name and words in their
 * places, and, given no icon, its icon's control hidden and empty with the
 * system's logo painted there (run 11's SHOTSW12 W62); Esc ends it too. A
 * message box's Esc answers IDCANCEL, Enter the default button, and the owner
 * has the foreground back afterwards. The boxes' class, #32770, answers to its
 * atom, 32770, as Windows 95's does. A text longer than a window title, one
 * line as Notepad's are, is laid out over several lines: the owner's timer,
 * which the box's loop dispatches, measures the box's text control while it is
 * up, reads its last line's pixels for ink and its icon's middle and corner,
 * and its controls, the button, the icon a static of its own and the text, in
 * Windows 95's order and styles (Q86BARE), and then answers it. A message box
 * shows its text's ampersands as they are, with no mnemonic underlined, and a
 * text too long for one line is broken at Windows 95's widest line: the box
 * made for the longest text SHOTSU showed has the very rectangle Windows 95
 * gave it, and so has Notepad's save prompt, whose three buttons are as wide
 * as its text. With no help engine, WinHelpA closes and places its help
 * quietly and TRUE, and for a command that would show something puts up a box
 * over the caller instead, TRUE once it is answered. One bit per rule that
 * held, with the app_checks signature (ADR-029).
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

#define GW_HWNDNEXT 2
#define GW_CHILD 5
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GW_OWNER 4U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define MB_OK 0x0000U
#define MB_OKCANCEL 0x0001U
#define MB_YESNO 0x0004U
#define MB_YESNOCANCEL 0x0003U
#define IDCANCEL 2
#define IDYES 6
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define SCAN_RETURN 0x1C
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002U
#define DIALOG_ATOM 32770UL
#define WM_TIMER 0x0113U
#define MESSAGE_BOX_TEXT_ID 0xFFFF
#define LONG_TEXT_TIMER 1U
#define HELP_TIMER 2U
#define PREFIX_TIMER 3U
#define WIDEST_TIMER 4U
#define SAVE_TIMER 5U
#define ABOUT_TIMER 6U
#define ABOUT_ESCAPE_TIMER 7U
#define ABOUT_STUCK_TIMER 8U
#define STM_GETICON 0x0171U
#define IDOK 1
/* The about box's controls, by their ids. */
#define ID_ICON 12297
#define ID_PRODUCT 13568
#define ID_OTHER 13581
/*
 * Where Windows 95 put its about box from its owner's client (run 3's shots
 * N13 and C09: 30,33 from Notepad's and the Calculator's), and how big.
 */
#define ABOUT_FROM_CLIENT_X 30
#define ABOUT_FROM_CLIENT_Y 33
#define ABOUT_WIDTH 348
#define ABOUT_HEIGHT 283
#define WM_GETFONT 0x0031U
#define HELP_QUIT 0x0002U
#define HELP_CONTENTS 0x0003U
#define HELP_SETWINPOS 0x0203U
/* Three lines of 13 pixels and two over, as the text's control is made. */
#define LONG_TEXT_MIN_HEIGHT 41
#define LINE_HEIGHT 13
/* The text's background: COLOR_BTNFACE, as GetPixel answers it. */
#define FACE_COLOR 0x00C0C0C0UL
#define MB_ICONEXCLAMATION 0x0030U
/* The icon's place in the box's client (Q21MBOX), and its size. */
#define ICON_LEFT 11
#define ICON_TOP 11
#define ICON_SIZE 32
/*
 * Where Windows 95 put the box for SHOTSU's longest text, the fifth of its
 * boxes (SHOTSU shotw f=U0E): 393 by 113, its lines broken at the widest a
 * box's text may be.
 */
#define WIDEST_LEFT 126
#define WIDEST_TOP 205
#define WIDEST_RIGHT 519
#define WIDEST_BOTTOM 318
#define MB_ICONSTOP 0x0010U
/* Where Windows 95 put Notepad's save prompt (shot N12): 266 by 126. */
#define SAVE_LEFT 191
#define SAVE_TOP 198
#define SAVE_RIGHT 457
#define SAVE_BOTTOM 324

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    long cx;
    long cy;
} SIZE;

typedef struct
{
    long x;
    long y;
} POINT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) int __stdcall GetClassInfoA(void *hInstance, const char *lpClassName,
                                                  WNDCLASSA *lpWndClass);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall GetDlgCtrlID(void *hWnd);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall GetTextExtentPoint32A(void *hdc, const char *lpString, int c,
                                                         SIZE *psizl);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall WinHelpA(void *hWndMain, const char *lpszHelp,
                                             unsigned int uCommand, unsigned long dwData);
__declspec(dllimport) int __stdcall ShellAboutA(void *hWnd, const char *szApp,
                                                const char *szOtherStuff, void *hIcon);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);

static const char long_text[] =
    "This text is longer than a window title can hold, and it is one line, as a program's "
    "own messages often are: the box has to lay it out over several lines of its own and "
    "show all of it, the last words included, rather than leave its text control empty.";

/* SHOTSU's longest message box text (w95tests/GUEST/SRC/APPS/SHOTSU.C). */
static const char widest_text[] =
    "This message is long enough to be broken over several lines by the message box, "
    "which chooses where each line ends and how wide the box becomes.";

/*
 * Broken texts beside an icon, as Explorer's boxes showed them: a name
 * already taken (run 11's W34) and Select All's warning (SHOTSB3's B13).
 * Each box's left, width and height, and its text control's place in it and
 * size: the widest line and the space it broke at, the limit the two bound,
 * two lines 2 units below the margin and four at it.
 */
static const char taken_text[] = "Cannot rename Beta: A file with the name you specified already "
                                 "exists. Specify a different filename.";
static const char hidden_text[] =
    "This folder contains 1 hidden file(s).\nIf you want to select these files as well,\nuse "
    "the Options command on the View menu to turn on the Show All Files option.";

typedef struct
{
    long left;
    long width;
    long height;
    long text_x;
    long text_y;
    long text_width;
    long text_height;
} BoxShape;

static const BoxShape broken_shapes[2] = {
    {135, 375, 119, 62, 37, 302, 28},
    {123, 399, 139, 62, 33, 326, 54},
};

static const char ampersands[] = "&&&&";

/* Notepad's own question before New drops changed text. */
static const char save_text[] = "The text in the Untitled file has changed.\n\nDo you want to save the changes?";

static volatile unsigned long long_text_height;
static volatile unsigned long long_text_last_ink;
static volatile int icon_drawn;
static volatile int long_box_owned;
static volatile int long_box_whole;
static volatile int help_box_up;
static volatile int ampersands_drawn;
static volatile int widest_placed;
static volatile int broken_placed;
static int broken_step;
static volatile int save_placed;
static volatile int about_laid_out;
static volatile int about_stuck;

static const char about_name[] = "Fixture#The first line";
static const char first_line[] = "The first line";

/* The long text whole, past what a window title holds. */
static int whole_text(void *control)
{
    static char got[sizeof(long_text) + 8];

    got[0] = '\0';

    if (control == 0 || GetWindowTextA(control, got, sizeof(got)) != (int) sizeof(long_text) - 1) {
        return 0;
    }
    for (unsigned index = 0; index < sizeof(long_text); index++) {
        if (got[index] != long_text[index]) {
            return 0;
        }
    }

    return 1;
}

static int same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* Whether a control's text ends with @p tail: the system may put words of its own before it. */
static int text_ends_with(void *control, const char *tail, int tail_length)
{
    char text[64];
    int length = control != 0 ? GetWindowTextA(control, text, sizeof(text)) : 0;

    return length >= tail_length && same(text + length - tail_length, tail);
}

/*
 * Its controls as Windows 95's (Q86BARE, SHOTSB3's B13): OK first, starting a
 * group; the icon a static of its own, id 10; then the text; the box a
 * dialog with DS_ styles 0x1C5 and WS_EX_CONTROLPARENT.
 */
static int controls_right(void *box)
{
    void *button = GetWindow(box, GW_CHILD);
    void *icon = button != 0 ? GetWindow(button, GW_HWNDNEXT) : 0;
    void *text = icon != 0 ? GetWindow(icon, GW_HWNDNEXT) : 0;

    return button != 0 && GetDlgCtrlID(button) == 2 &&
           (GetWindowLongA(button, GWL_STYLE) & 0x00030001UL) == 0x00030001UL && icon != 0 &&
           GetDlgCtrlID(icon) == 10 && (GetWindowLongA(icon, GWL_STYLE) & 0x0FUL) == 0x03UL &&
           text != 0 && GetDlgCtrlID(text) == 0xFFFF &&
           (GetWindowLongA(text, GWL_STYLE) & 0x2080UL) == 0x2080UL &&
           (GetWindowLongA(box, GWL_STYLE) & 0x3FFUL) == 0x1C5UL &&
           (GetWindowLongA(box, GWL_EXSTYLE) & 0x10000UL) != 0;
}

/*
 * The icon is drawn y pixels down its middle and its corner shows the box
 * through it. Windows 95's exclamation mark has the box's own gray halfway
 * down, and the ribbon nothing below its crossing, so each names its place.
 */
static int icon_shown(void *box, int y)
{
    void *hdc = GetDC(box);
    int shown;

    if (hdc == 0) {
        return 0;
    }
    shown = GetPixel(hdc, ICON_LEFT + ICON_SIZE / 2, ICON_TOP + y) != FACE_COLOR &&
            GetPixel(hdc, ICON_LEFT, ICON_TOP) == FACE_COLOR;
    ReleaseDC(box, hdc);

    return shown;
}

/* How many pixels of the last line's band are not the background. */
static unsigned long last_line_ink(void *text, long width, long height)
{
    void *hdc = GetDC(text);
    unsigned long ink = 0;
    long x;
    long y;

    if (hdc == 0) {
        return 0;
    }
    for (y = height - LINE_HEIGHT - 2; y < height; y++) {
        for (x = 0; x < width; x++) {
            if (GetPixel(hdc, (int) x, (int) y) != FACE_COLOR) {
                ink++;
            }
        }
    }
    ReleaseDC(text, hdc);

    return ink;
}

/*
 * Whether all four ampersands are drawn: shown as they are, the last one's
 * ink lies past the first three's extent in the text's font, while read as
 * mnemonic prefixes they would be two ampersands and end before it.
 */
static int ampersands_shown(void *text)
{
    void *font = (void *) SendMessageA(text, WM_GETFONT, 0, 0);
    void *hdc = GetDC(text);
    SIZE three;
    RECT rect;
    long last = -1;
    long x;
    long y;

    if (hdc == 0) {
        return 0;
    }
    SelectObject(hdc, font);
    if (GetWindowRect(text, &rect) == 0 || GetTextExtentPoint32A(hdc, ampersands, 3, &three) == 0) {
        ReleaseDC(text, hdc);
        return 0;
    }
    for (y = 0; y < rect.bottom - rect.top; y++) {
        for (x = last + 1; x < rect.right - rect.left; x++) {
            if (GetPixel(hdc, (int) x, (int) y) != FACE_COLOR) {
                last = x;
            }
        }
    }
    ReleaseDC(text, hdc);

    return last >= three.cx;
}

static int broken_box(void *box, const BoxShape *shape)
{
    RECT rect;
    RECT text;

    return GetWindowRect(box, &rect) != 0 &&
           GetWindowRect(GetDlgItem(box, MESSAGE_BOX_TEXT_ID), &text) != 0 &&
           rect.left == shape->left && rect.right - rect.left == shape->width &&
           rect.bottom - rect.top == shape->height && text.left - rect.left == shape->text_x &&
           text.top - rect.top == shape->text_y && text.right - text.left == shape->text_width &&
           text.bottom - text.top == shape->text_height;
}

static int widest_box(void *box)
{
    RECT rect;

    return GetWindowRect(box, &rect) != 0 && rect.left == WIDEST_LEFT &&
           rect.top == WIDEST_TOP && rect.right == WIDEST_RIGHT && rect.bottom == WIDEST_BOTTOM;
}

static int save_box(void *box)
{
    RECT rect;

    return GetWindowRect(box, &rect) != 0 && rect.left == SAVE_LEFT && rect.top == SAVE_TOP &&
           rect.right == SAVE_RIGHT && rect.bottom == SAVE_BOTTOM;
}

static int about_box(void *owner, void *box)
{
    POINT origin = {0, 0};
    RECT rect;
    RECT icon_rect;
    char text[32];
    void *icon = GetDlgItem(box, ID_ICON);

    if (!ClientToScreen(owner, &origin) || !GetWindowRect(box, &rect) ||
        rect.left != origin.x + ABOUT_FROM_CLIENT_X || rect.top != origin.y + ABOUT_FROM_CLIENT_Y ||
        rect.right - rect.left != ABOUT_WIDTH || rect.bottom - rect.top != ABOUT_HEIGHT) {
        return 0;
    }
    if (GetWindowTextA(box, text, sizeof(text)) == 0 || !same(text, "About Fixture")) {
        return 0;
    }
    if (icon == 0 || IsWindowVisible(icon) || SendMessageA(icon, STM_GETICON, 0, 0) != 0 ||
        !GetWindowRect(icon, &icon_rect) || icon_rect.right != icon_rect.left ||
        icon_rect.bottom != icon_rect.top || !icon_shown(box, ICON_SIZE / 2)) {
        return 0;
    }

    return text_ends_with(GetDlgItem(box, ID_PRODUCT), first_line, sizeof(first_line) - 1) &&
           GetWindowTextA(GetDlgItem(box, ID_OTHER), text, sizeof(text)) != 0 &&
           same(text, "and more") && GetDlgItem(box, IDOK) != 0;
}

static void press(unsigned char vk, unsigned char scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_TIMER && wparam == LONG_TEXT_TIMER) {
        void *box = GetActiveWindow();
        void *text = GetDlgItem(box, MESSAGE_BOX_TEXT_ID);
        RECT rect;

        KillTimer(hwnd, LONG_TEXT_TIMER);
        if (text != 0 && GetWindowRect(text, &rect) != 0) {
            long_text_height = (unsigned long) (rect.bottom - rect.top);
            long_text_last_ink =
                last_line_ink(text, rect.right - rect.left, rect.bottom - rect.top);
        }
        icon_drawn = icon_shown(box, ICON_SIZE * 3 / 4) && controls_right(box);
        /* Owned by the window it was asked for, its text control answering all of its text. */
        long_box_owned = GetWindow(box, GW_OWNER) == hwnd;
        long_box_whole = whole_text(text);
        press(VK_RETURN, SCAN_RETURN);
        return 0;
    }

    if (message == WM_TIMER && wparam == PREFIX_TIMER) {
        void *text = GetDlgItem(GetActiveWindow(), MESSAGE_BOX_TEXT_ID);

        KillTimer(hwnd, PREFIX_TIMER);
        ampersands_drawn = text != 0 && ampersands_shown(text);
        press(VK_RETURN, SCAN_RETURN);
        return 0;
    }

    if (message == WM_TIMER && wparam == WIDEST_TIMER) {
        KillTimer(hwnd, WIDEST_TIMER);
        if (broken_step == 0) {
            widest_placed = widest_box(GetActiveWindow());
        } else {
            broken_placed += broken_box(GetActiveWindow(), &broken_shapes[broken_step - 1]);
        }
        press(VK_RETURN, SCAN_RETURN);
        return 0;
    }

    if (message == WM_TIMER && wparam == ABOUT_TIMER) {
        KillTimer(hwnd, ABOUT_TIMER);
        about_laid_out = about_box(hwnd, GetActiveWindow());
        press(VK_RETURN, SCAN_RETURN);
        return 0;
    }

    if (message == WM_TIMER && wparam == ABOUT_ESCAPE_TIMER) {
        KillTimer(hwnd, ABOUT_ESCAPE_TIMER);
        press(VK_ESCAPE, SCAN_ESCAPE);
        SetTimer(hwnd, ABOUT_STUCK_TIMER, 500, 0);
        return 0;
    }

    /* Esc left the about box up: it is ended with Enter, and the rule failed. */
    if (message == WM_TIMER && wparam == ABOUT_STUCK_TIMER) {
        KillTimer(hwnd, ABOUT_STUCK_TIMER);
        about_stuck = 1;
        press(VK_RETURN, SCAN_RETURN);
        return 0;
    }

    if (message == WM_TIMER && wparam == SAVE_TIMER) {
        KillTimer(hwnd, SAVE_TIMER);
        save_placed = save_box(GetActiveWindow());
        press(VK_ESCAPE, SCAN_ESCAPE);
        return 0;
    }

    if (message == WM_TIMER && wparam == HELP_TIMER) {
        void *active = GetActiveWindow();

        KillTimer(hwnd, HELP_TIMER);
        help_box_up = active != 0 && active != hwnd;
        press(VK_RETURN, SCAN_RETURN);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;
    void *window;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_ABOUT";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_ABOUT", "about", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, 0,
                             0, GetModuleHandleA(0), 0);

    if (window != 0) {
        ShowWindow(window, SW_SHOW);

        SetTimer(window, ABOUT_TIMER, 10, 0);
        if (ShellAboutA(window, about_name, "and more", 0) == 1) {
            bits |= APP_GUI_ABOUT_ANSWER;
            if (about_laid_out) {
                bits |= APP_GUI_ABOUT_SHELL_BOX;
            }
        }

        SetTimer(window, ABOUT_ESCAPE_TIMER, 10, 0);
        if (ShellAboutA(window, about_name, "and more", 0) == 1) {
            KillTimer(window, ABOUT_STUCK_TIMER);
            if (!about_stuck) {
                bits |= APP_GUI_ABOUT_SHELL_ESCAPE;
            }
        }

        press(VK_ESCAPE, SCAN_ESCAPE);
        if (MessageBoxA(window, "Cancel me", "Box", MB_OKCANCEL) == IDCANCEL) {
            bits |= APP_GUI_ABOUT_ESCAPE;
        }

        press(VK_RETURN, SCAN_RETURN);
        if (MessageBoxA(window, "Two\nlines", 0, MB_YESNO) == IDYES) {
            bits |= APP_GUI_ABOUT_ENTER;
        }

        SetTimer(window, LONG_TEXT_TIMER, 10, 0);
        if (MessageBoxA(window, long_text, "Long", MB_ICONEXCLAMATION) == 1) {
            if (long_text_height >= LONG_TEXT_MIN_HEIGHT && long_text_last_ink != 0) {
                bits |= APP_GUI_ABOUT_LONG_TEXT;
            }
            if (icon_drawn) {
                bits |= APP_GUI_ABOUT_ICON;
            }
            if (long_box_owned) {
                bits |= APP_GUI_ABOUT_BOX_OWNED;
            }
            if (long_box_whole) {
                bits |= APP_GUI_ABOUT_BOX_TEXT;
            }
        }

        SetTimer(window, PREFIX_TIMER, 10, 0);
        if (MessageBoxA(window, ampersands, "Prefix", MB_OK) == 1 && ampersands_drawn) {
            bits |= APP_GUI_ABOUT_PREFIX;
        }

        SetTimer(window, WIDEST_TIMER, 10, 0);
        broken_step = 0;
        if (MessageBoxA(window, widest_text, "Box 5", MB_OK) == 1 && widest_placed) {
            broken_step = 1;
            SetTimer(window, WIDEST_TIMER, 10, 0);
            MessageBoxA(window, taken_text, "Error Renaming File", MB_OK | MB_ICONSTOP);
            broken_step = 2;
            SetTimer(window, WIDEST_TIMER, 10, 0);
            MessageBoxA(window, hidden_text, "Select All", MB_OKCANCEL | MB_ICONEXCLAMATION);
            if (broken_placed == 2) {
                bits |= APP_GUI_ABOUT_WIDEST;
            }
        }

        SetTimer(window, SAVE_TIMER, 10, 0);
        if (MessageBoxA(window, save_text, "Notepad", MB_YESNOCANCEL | MB_ICONEXCLAMATION) ==
                IDCANCEL &&
            save_placed) {
            bits |= APP_GUI_ABOUT_SAVE_PROMPT;
        }

        if (WinHelpA(window, "FIXTURE.HLP", HELP_QUIT, 0) == 1 &&
            WinHelpA(window, "FIXTURE.HLP", HELP_SETWINPOS, 0) == 1 &&
            GetActiveWindow() == window) {
            bits |= APP_GUI_ABOUT_HELP_QUIET;
        }
        SetTimer(window, HELP_TIMER, 10, 0);
        if (WinHelpA(window, "FIXTURE.HLP", HELP_CONTENTS, 0) == 1 && help_box_up) {
            bits |= APP_GUI_ABOUT_HELP_SHOWN;
        }

        if (GetActiveWindow() == window) {
            bits |= APP_GUI_ABOUT_OWNER;
        }
        if (GetClassInfoA(0, (const char *) DIALOG_ATOM, &window_class) != 0 &&
            window_class.lpfnWndProc != 0) {
            bits |= APP_GUI_ABOUT_DIALOG_CLASS;
        }
        DestroyWindow(window);
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
