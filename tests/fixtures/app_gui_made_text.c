/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Text in a face that is made bold, slanted or both from the plain one. Such a
 * text is wider than its characters by the face's overhang, and that is
 * counted where it is centred, put at the right, measured and given room. The
 * columns below are those Windows 95 drew "&Quit" in, in MS Sans Serif 8, by
 * its underline, which no letter's shape changes. It reports through its exit
 * status (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) int __stdcall DrawTextA(void *hDC, const char *lpString, int nCount,
                                              RECT *lpRect, unsigned int uFormat);
__declspec(dllimport) int __stdcall DrawCaptionTempA(void *hWnd, void *hDC, const RECT *lprc,
                                                     void *hFont, void *hIcon, const char *lpString,
                                                     unsigned int uFlags);
__declspec(dllimport) void *__stdcall CreateFontA(int nHeight, int nWidth, int nEscapement,
                                                  int nOrientation, int fnWeight,
                                                  unsigned long fdwItalic,
                                                  unsigned long fdwUnderline,
                                                  unsigned long fdwStrikeOut,
                                                  unsigned long fdwCharSet,
                                                  unsigned long fdwOutputPrecision,
                                                  unsigned long fdwClipPrecision,
                                                  unsigned long fdwQuality,
                                                  unsigned long fdwPitchAndFamily,
                                                  const char *lpszFace);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int X, int Y);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_DISABLED 0x08000000UL
#define WS_EX_TOPMOST 0x00000008UL
#define WM_SETFONT 0x0030
#define BS_AUTOCHECKBOX 0x0003UL
#define BS_GROUPBOX 0x0007UL
#define BS_MULTILINE 0x2000UL
#define SS_CENTER 0x0001UL
#define SS_RIGHT 0x0002UL
#define COLOR_BTNFACE 15
#define COLOR_BTNSHADOW 16
#define DT_WORDBREAK 0x0010
#define DT_CALCRECT 0x0400
#define DC_SMALLCAP 0x0002
#define DC_TEXT 0x0008
/* What a small caption's words stand from its left. */
#define CAPTION_LEFT 2

#define HEIGHT 25
#define NARROW 65
/* Rows the underline lies in: on a button 25 high, and under a text at the top. */
#define BUTTON_UNDERLINE 17
#define TOP_UNDERLINE 12
/* A group box's line, through the middle of its label. */
#define GROUP_LINE 6
/* Past a check box's mark. */
#define PAST_MARK 14

/* For buttons 65 and 66 wide: where the underline starts in the middle and at the right. */
typedef struct
{
    int weight;
    unsigned long italic;
    int middle[2];
    int right[2];
    int underline;
    /* A check box's focus, and the gap in a group box's line. */
    int focus_left;
    int focus_right;
    int gap_right;
    /* DrawTextA: "Quit" measured, and "aaa bbb" on one line. */
    int quit;
    int two;
} Made;

static const Made faces[] = {
    {700, 0, {20, 21}, {41, 42}, 10, 18, 43, 34, 24, 47},
    {400, 1, {20, 20}, {40, 41}, 11, 20, 46, 35, 25, 45},
    {700, 1, {17, 18}, {35, 36}, 13, 21, 52, 40, 30, 53},
};

static void *parent;
static void *font;

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *control(const char *class_name, unsigned long style, int width)
{
    void *window = CreateWindowExA(0, class_name, "&Quit", WS_CHILD | WS_VISIBLE | style, 20, 20,
                                   width, HEIGHT, parent, 0, GetModuleHandleA(0), 0);

    (void) SendMessageA(window, WM_SETFONT, (unsigned int) font, 0);
    (void) UpdateWindow(parent);
    (void) UpdateWindow(window);

    return window;
}

/* The first and the last column of a colour in some rows, or of any other colour. */
static void columns(void *window, int from, int to, int top, int bottom, unsigned long color,
                    int other, int *first, int *last)
{
    void *dc = GetDC(window);
    int x;
    int y;

    *first = -1;
    *last = -1;
    for (y = top; y < bottom; y++) {
        for (x = from; x < to; x++) {
            if ((GetPixel(dc, x, y) == color) != other) {
                *first = *first < 0 || x < *first ? x : *first;
                *last = x > *last ? x : *last;
            }
        }
    }
    (void) ReleaseDC(window, dc);
}

/* Whether the text's underline lies in that row, from that column on, as long as the face has it. */
static int underlined(const char *class_name, unsigned long style, int width, int row, int from,
                      const Made *made)
{
    void *window = control(class_name, style, width);
    unsigned long ink = (style & WS_DISABLED) != 0 ? GetSysColor(COLOR_BTNSHADOW) : 0;
    int first;
    int last;

    columns(window, 4, width - 4, row, row + 1, ink, 0, &first, &last);
    if (from < 4) {
        columns(window, 0, width, row, row + 1, ink, 0, &first, &last);
    }
    (void) DestroyWindow(window);

    return first == from && last == from + made->underline - 1;
}

static int check_box(const Made *made)
{
    void *window = control("BUTTON", BS_AUTOCHECKBOX, NARROW);
    int first;
    int last;

    (void) SetFocus(window);
    (void) UpdateWindow(window);
    columns(window, PAST_MARK, NARROW, 0, HEIGHT, 0, 0, &first, &last);
    (void) SetFocus(parent);
    (void) DestroyWindow(window);

    return first == made->focus_left && last == made->focus_right;
}

static int group_box(const Made *made)
{
    void *window = control("BUTTON", BS_GROUPBOX, NARROW);
    int first;
    int last;

    columns(window, 3, NARROW - 3, GROUP_LINE, GROUP_LINE + 1, GetSysColor(COLOR_BTNSHADOW), 1,
            &first, &last);
    (void) DestroyWindow(window);

    return first == 7 && last == made->gap_right &&
           underlined("BUTTON", BS_GROUPBOX, NARROW, TOP_UNDERLINE, 9, made);
}

static int measured(const Made *made)
{
    void *dc = GetDC(parent);
    void *before = SelectObject(dc, font);
    RECT quit = {0, 0, 200, 50};
    RECT fits = {0, 0, made->two, 50};
    RECT short_of_it = {0, 0, made->two - 1, 50};
    RECT caption = {0, 0, CAPTION_LEFT + made->quit, 18};
    int right;

    (void) DrawTextA(dc, "&Quit", -1, &quit, DT_CALCRECT);
    right = quit.right == made->quit &&
            DrawTextA(dc, "aaa bbb", -1, &fits, DT_CALCRECT | DT_WORDBREAK) == 13 &&
            fits.right == made->two &&
            DrawTextA(dc, "aaa bbb", -1, &short_of_it, DT_CALCRECT | DT_WORDBREAK) == 26;

    /* It says whether a caption's words are whole. */
    right = right &&
            DrawCaptionTempA(parent, dc, &caption, font, 0, "Quit", DC_TEXT | DC_SMALLCAP) != 0;
    caption.right--;
    right = right &&
            DrawCaptionTempA(parent, dc, &caption, font, 0, "Quit", DC_TEXT | DC_SMALLCAP) == 0;
    (void) SelectObject(dc, before);
    (void) ReleaseDC(parent, dc);

    return right;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};
    unsigned long checks = APP_GUI_MADE_TEXT_PUSH | APP_GUI_MADE_TEXT_LINES |
                           APP_GUI_MADE_TEXT_GRAYED | APP_GUI_MADE_TEXT_CHECK |
                           APP_GUI_MADE_TEXT_GROUP | APP_GUI_MADE_TEXT_STATIC |
                           APP_GUI_MADE_TEXT_MEASURED;
    unsigned int face;
    int wider;

    window_class.lpfnWndProc = (void *) parent_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_BTNFACE + 1);
    window_class.lpszClassName = "F95_MADE_TEXT";
    (void) RegisterClassA(&window_class);
    parent = CreateWindowExA(WS_EX_TOPMOST, "F95_MADE_TEXT", "", WS_POPUP | WS_VISIBLE, 30, 30, 200,
                             100, 0, 0, GetModuleHandleA(0), 0);
    if (parent == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    for (face = 0; face < sizeof(faces) / sizeof(faces[0]); face++) {
        const Made *made = &faces[face];

        font = CreateFontA(-11, 0, 0, 0, made->weight, made->italic, 0, 0, 0, 0, 0, 0, 0,
                           "MS Sans Serif");
        for (wider = 0; wider < 2; wider++) {
            int width = NARROW + wider;
            int middle = made->middle[wider];

            if (!underlined("BUTTON", 0, width, BUTTON_UNDERLINE, middle, made)) {
                checks &= ~(unsigned long) APP_GUI_MADE_TEXT_PUSH;
            }
            if (!underlined("BUTTON", BS_MULTILINE, width, BUTTON_UNDERLINE, middle, made)) {
                checks &= ~(unsigned long) APP_GUI_MADE_TEXT_LINES;
            }
            if (!underlined("BUTTON", WS_DISABLED, width, BUTTON_UNDERLINE, middle, made) ||
                !underlined("BUTTON", WS_DISABLED | BS_MULTILINE, width, BUTTON_UNDERLINE, middle,
                            made)) {
                checks &= ~(unsigned long) APP_GUI_MADE_TEXT_GRAYED;
            }
            if (!underlined("STATIC", 0, width, TOP_UNDERLINE, 0, made) ||
                !underlined("STATIC", SS_CENTER, width, TOP_UNDERLINE, middle, made) ||
                !underlined("STATIC", SS_RIGHT, width, TOP_UNDERLINE, made->right[wider], made)) {
                checks &= ~(unsigned long) APP_GUI_MADE_TEXT_STATIC;
            }
        }
        if (!check_box(made)) {
            checks &= ~(unsigned long) APP_GUI_MADE_TEXT_CHECK;
        }
        if (!group_box(made)) {
            checks &= ~(unsigned long) APP_GUI_MADE_TEXT_GROUP;
        }
        if (!measured(made)) {
            checks &= ~(unsigned long) APP_GUI_MADE_TEXT_MEASURED;
        }
        (void) DeleteObject(font);
    }
    (void) DestroyWindow(parent);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
