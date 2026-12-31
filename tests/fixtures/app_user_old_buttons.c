/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the Windows a program was made for changes in its buttons: the colours
 * of a push button's edges, and where the words beside a check box's or an
 * option button's mark begin. The program is linked twice, for 4.0 and for
 * 3.10, and Windows 95 prints the same lines for both. A corner is told by its
 * pixels: # the darkest edge, d the shadow, g the face, l the light, W the
 * highlight; the words by the columns of their first and last black pixel.
 * Then the check boxes and option buttons that look like push buttons
 * (BS_PUSHLIKE), in each of their states: their corners, a piece of their
 * face, and where their words are, black or in shadow.
 */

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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) int __stdcall DrawFrameControl(void *hdc, RECT *lprc, unsigned int uType,
                                                    unsigned int uState);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) void *__stdcall CreateFontA(int cHeight, int cWidth, int cEscapement,
                                                 int cOrientation, int cWeight,
                                                 unsigned long bItalic, unsigned long bUnderline,
                                                 unsigned long bStrikeOut, unsigned long iCharSet,
                                                 unsigned long iOutPrecision,
                                                 unsigned long iClipPrecision,
                                                 unsigned long iQuality,
                                                 unsigned long iPitchAndFamily,
                                                 const char *pszFaceName);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);

#define WM_SETFONT 0x0030U
#define BM_SETCHECK 0x00F1U
#define BM_SETSTATE 0x00F3U
#define WM_CTLCOLORBTN 0x0135U
#define WM_CTLCOLORSTATIC 0x0138U
#define WS_CHILD_VISIBLE 0x50000000UL
#define WS_POPUP_VISIBLE 0x90000000UL
#define BS_PUSHBUTTON 0x0000UL
#define BS_DEFPUSHBUTTON 0x0001UL
#define BS_CHECKBOX 0x0002UL
#define BS_AUTORADIOBUTTON 0x0009UL
#define BS_3STATE 0x0005UL
#define BS_LEFTTEXT 0x0020UL
#define BS_LEFT 0x0100UL
#define BS_RIGHT 0x0200UL
#define BS_CENTER 0x0300UL
#define BS_PUSHLIKE 0x1000UL
#define BS_MULTILINE 0x2000UL
#define COLOR_BTNFACE 15
#define COLOR_BTNSHADOW 16
#define COLOR_BTNHIGHLIGHT 20
#define COLOR_3DDKSHADOW 21
#define COLOR_3DLIGHT 22
#define DFC_BUTTON 4U
#define DFCS_BUTTONPUSH 0x0010U
#define DFCS_PUSHED 0x0200U
#define MARK 13
#define WIDTH 90
#define HEIGHT 40
#define CORNER 4

/* A dot of the focus over a white pixel: the face's colour taken from it. */
#define FOCUS_ON_WHITE 0x003F3F3FUL

static void *owner;
/* The last colour message a button's parent got. */
static unsigned int asked;
static char line[180];
static unsigned int line_length;

static void add(const char *text)
{
    while (*text != '\0' && line_length + 3 < sizeof(line)) {
        line[line_length++] = *text++;
    }
}

static void add_number(int value)
{
    char digits[3] = {(char) ('0' + value / 10 % 10), (char) ('0' + value % 10), '\0'};

    add(value < 0 ? "-" : digits);
}

static void end_line(void)
{
    unsigned long written;

    line[line_length++] = '\r';
    line[line_length++] = '\n';
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, line_length, &written, 0);
    line_length = 0;
}

static char named(unsigned long color)
{
    return color == GetSysColor(COLOR_BTNFACE)        ? 'g'
           : color == GetSysColor(COLOR_BTNHIGHLIGHT) ? 'W'
           : color == GetSysColor(COLOR_3DLIGHT)      ? 'l'
           : color == GetSysColor(COLOR_BTNSHADOW)    ? 'd'
           : color == GetSysColor(COLOR_3DDKSHADOW)   ? '#'
                                                      : '?';
}

static void add_corner(void *hdc, int left, int top)
{
    int y;

    add(" ");
    for (y = 0; y < CORNER; y++) {
        char row[CORNER + 2];
        int x;

        for (x = 0; x < CORNER; x++) {
            row[x] = named(GetPixel(hdc, left + x, top + y));
        }
        row[CORNER] = y + 1 < CORNER ? '/' : '\0';
        row[CORNER + 1] = '\0';
        add(row);
    }
}

static void *make(const char *text, unsigned long style)
{
    return CreateWindowExA(0, "BUTTON", text, style | WS_CHILD_VISIBLE, 10, 10, WIDTH, HEIGHT,
                           owner, (void *) 7, GetModuleHandleA(0), 0);
}

static void edges(const char *what, unsigned long style, int down)
{
    void *button = make("", style);
    void *hdc;

    SendMessageA(button, BM_SETSTATE, (unsigned int) down, 0);
    UpdateWindow(button);
    hdc = GetDC(button);
    add(what);
    add(":");
    add_corner(hdc, 0, 0);
    add_corner(hdc, WIDTH - CORNER, HEIGHT - CORNER);
    end_line();
    ReleaseDC(button, hdc);
    DestroyWindow(button);
}

/* The same drawn by the program itself, which no Windows it was made for changes. */
static void frame_control(const char *what, unsigned int state)
{
    void *hdc = GetDC(owner);
    RECT place = {10, 10, 10 + WIDTH, 10 + HEIGHT};

    DrawFrameControl(hdc, &place, DFC_BUTTON, DFCS_BUTTONPUSH | state);
    add(what);
    add(":");
    add_corner(hdc, 10, 10);
    add_corner(hdc, 10 + WIDTH - CORNER, 10 + HEIGHT - CORNER);
    end_line();
    ReleaseDC(owner, hdc);
}

/* The words' columns, the mark's own left out. */
static void add_words(const char *what, unsigned long style, void *font, const char *text)
{
    void *button = make(text, style);
    int from = (style & BS_LEFTTEXT) != 0 ? 0 : MARK;
    int first = -1;
    int last = -1;
    void *hdc;
    int x;

    SendMessageA(button, WM_SETFONT, (unsigned int) font, 0);
    UpdateWindow(button);
    hdc = GetDC(button);
    for (x = from; x < from + WIDTH - MARK; x++) {
        int y;

        for (y = 0; y < HEIGHT; y++) {
            if (GetPixel(hdc, x, y) == 0) {
                first = first < 0 ? x : first;
                last = x;
            }
        }
    }
    ReleaseDC(button, hdc);
    DestroyWindow(button);
    add(what);
    add_number(first);
    add("-");
    add_number(last);
}

static void words(const char *what, unsigned long style, void *font)
{
    add(what);
    add_words(": ", style, font, "HHH");
    add_words(", left ", style | BS_LEFT, font, "HHH");
    add_words(", middle ", style | BS_CENTER, font, "HHH");
    add_words(", right ", style | BS_RIGHT, font, "HHH");
    add_words(", lines ", style | BS_MULTILINE, font, "HHHH HHHH HHH");
    add_words(", long ", style, font, "HHHHHHHHHHHHHHH");
    end_line();
}

/* The columns and rows that hold a pixel of that colour inside the edges and the focus. */
static void add_area(void *hdc, const char *what, unsigned long color)
{
    int left = -1;
    int right = -1;
    int top = -1;
    int bottom = -1;
    int y;

    for (y = 5; y < HEIGHT - 5; y++) {
        int x;

        for (x = 5; x < WIDTH - 5; x++) {
            if (GetPixel(hdc, x, y) == color) {
                left = left < 0 || x < left ? x : left;
                right = x > right ? x : right;
                top = top < 0 ? y : top;
                bottom = y;
            }
        }
    }
    if (left >= 0) {
        add(what);
        add_number(left);
        add("-");
        add_number(right);
        add(" by ");
        add_number(top);
        add("-");
        add_number(bottom);
    }
}

#define CHECKED 1
#define THIRD 2
#define DOWN 0x10
#define GRAY 0x20
#define FOCUSED 0x40

static void like_push(const char *what, unsigned long style, int state)
{
    void *button = make("HHH", style | BS_PUSHLIKE);
    void *hdc;
    int dots = 0;
    int x;

    SendMessageA(button, BM_SETCHECK, (unsigned int) (state & 3), 0);
    SendMessageA(button, BM_SETSTATE, (state & DOWN) != 0, 0);
    EnableWindow(button, (state & GRAY) == 0);
    if ((state & FOCUSED) != 0) {
        SetFocus(button);
    }
    asked = 0;
    UpdateWindow(button);
    hdc = GetDC(button);
    add(what);
    add(asked == WM_CTLCOLORBTN ? " (btn):" : asked == WM_CTLCOLORSTATIC ? " (static):" : ":");
    add_corner(hdc, 0, 0);
    add_corner(hdc, WIDTH - CORNER, HEIGHT - CORNER);
    add_corner(hdc, 10, 10);
    add_area(hdc, ", words ", 0);
    add_area(hdc, ", in shadow ", GetSysColor(COLOR_BTNSHADOW));
    for (x = 0; x < WIDTH; x++) {
        unsigned long color = GetPixel(hdc, x, 3);

        dots += x > 3 && x < WIDTH - 3 && (color == 0 || color == FOCUS_ON_WHITE) ? 1 : 0;
    }
    add(dots != 0 ? GetPixel(hdc, 4, 3) == 0 ? ", dots" : ", dots on white" : "");
    end_line();
    ReleaseDC(button, hdc);
    DestroyWindow(button);
}

static long __stdcall owner_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_CTLCOLORBTN || message == WM_CTLCOLORSTATIC) {
        asked = message;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    void *small;

    wc.lpfnWndProc = (void *) owner_procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) (COLOR_BTNFACE + 1);
    wc.lpszClassName = "ButtonOwner";
    (void) RegisterClassA(&wc);
    owner = CreateWindowExA(0, "ButtonOwner", "", WS_POPUP_VISIBLE, 20, 20, 200, 100, 0, 0,
                            GetModuleHandleA(0), 0);
    UpdateWindow(owner);
    small = CreateFontA(-11, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, "MS Sans Serif");

    edges("a push button", BS_PUSHBUTTON, 0);
    edges("down", BS_PUSHBUTTON, 1);
    edges("the default one", BS_DEFPUSHBUTTON, 0);
    edges("down", BS_DEFPUSHBUTTON, 1);
    frame_control("DrawFrameControl's", 0);
    frame_control("down", DFCS_PUSHED);
    words("a check box", BS_CHECKBOX, small);
    words("an option button", BS_AUTORADIOBUTTON, small);
    words("of three states", BS_3STATE, small);
    words("the words at the left", BS_CHECKBOX | BS_LEFTTEXT, small);
    words("a check box in the system font", BS_CHECKBOX, 0);
    words("the words at the left", BS_CHECKBOX | BS_LEFTTEXT, 0);
    like_push("like a push button", BS_CHECKBOX, 0);
    like_push("down", BS_CHECKBOX, DOWN);
    like_push("checked", BS_CHECKBOX, CHECKED);
    like_push("checked and down", BS_CHECKBOX, CHECKED | DOWN);
    like_push("gray", BS_CHECKBOX, GRAY);
    like_push("checked and gray", BS_CHECKBOX, CHECKED | GRAY);
    like_push("focus", BS_CHECKBOX, FOCUSED);
    like_push("checked, focus", BS_CHECKBOX, CHECKED | FOCUSED);
    like_push("the third state", BS_3STATE, THIRD);
    like_push("the third state, down", BS_3STATE, THIRD | DOWN);
    like_push("an option button checked", BS_AUTORADIOBUTTON, CHECKED);
    like_push("words at the left", BS_CHECKBOX | BS_LEFTTEXT, 0);
    like_push("aligned to the right", BS_CHECKBOX | BS_RIGHT, 0);
    DeleteObject(small);
    DestroyWindow(owner);
    ExitProcess(0);
}
