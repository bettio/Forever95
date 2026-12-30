/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Message boxes as Windows 95 laid them out on a screen of 640 by 480 when it
 * was asked for the same: their size, how far from the left they stand, where
 * their first button is and how large their text's control. Texts of widths
 * that round each way, with one to three buttons and with an icon; and texts
 * a pixel short of being broken and a pixel past it, of several lines, and
 * empty; and captions wider than what is under them. How far down a box stands follows the work area and is not looked
 * at. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hWndParent, void *hWndChildAfter,
                                                    const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);

#define MB_OK 0x0000
#define MB_OKCANCEL 0x0001
#define MB_YESNOCANCEL 0x0003
#define MB_ICONASTERISK 0x0040
#define WM_COMMAND 0x0111
#define IDCANCEL 2

#define CAPTION "Box layout"
/* From the box's corner to its client's. */
#define FRAME 3

typedef struct
{
    unsigned long check;
    const char *text;
    unsigned int type;
    long width;
    long height;
    long left;
    long button_left;
    long text_width;
    long text_height;
    /* CAPTION when there is none here. */
    const char *caption;
} Box;

/* A caption as long as needed: the first letters of these words. */
#define UP_TO_11 "Startup Log"
#define UP_TO_12 UP_TO_11 "o"
#define UP_TO_17 UP_TO_12 " Chan"
#define UP_TO_20 UP_TO_17 "ger"
#define UP_TO_52 UP_TO_20 " of the best kind for every PC t"
#define UP_TO_90 UP_TO_52 "hat starts with a picture of its own, "

/* clang-format off: one box a line. */
static const Box boxes[] = {
    {APP_GUI_BOX_LAYOUT_PLAIN, "The answer", MB_OK, 104, 100, 272, 11, 77, 15},
    {APP_GUI_BOX_LAYOUT_PLAIN, "What the box says", MB_OK, 116, 100, 266, 17, 90, 15},
    {APP_GUI_BOX_LAYOUT_PLAIN, "A box over the screen", MB_OK, 132, 100, 257, 26, 105, 15},
    {APP_GUI_BOX_LAYOUT_PLAIN, "Connection to host lost.", MB_OK, 140, 100, 254, 29, 113, 15},
    {APP_GUI_BOX_LAYOUT_PLAIN, "The quick brown fox", MB_OK, 125, 100, 260, 23, 99, 15},
    {APP_GUI_BOX_LAYOUT_PLAIN, "The quick brown fox jumps", MB_OK, 155, 100, 245, 38, 129, 15},
    {APP_GUI_BOX_LAYOUT_PLAIN, "Save changes to Untitled?", MB_OK, 155, 100, 246, 36, 128, 15},
    {APP_GUI_BOX_LAYOUT_PLAIN, "Could not open a connection to host", MB_OK, 200, 100, 224, 59, 174, 15},
    {APP_GUI_BOX_LAYOUT_PLAIN, "Save &this file or not?", MB_OK, 131, 100, 258, 24, 104, 15},
    {APP_GUI_BOX_LAYOUT_BUTTONS, "The quick br", MB_OKCANCEL, 185, 100, 231, 11, 158, 15},
    {APP_GUI_BOX_LAYOUT_BUTTONS, "The quick brown fox jumps over the lazy dog, t", MB_OKCANCEL, 248, 100, 200, 44, 222, 15},
    {APP_GUI_BOX_LAYOUT_BUTTONS, "The quick brown fox jump", MB_ICONASTERISK | MB_OKCANCEL, 197, 119, 224, 17, 123, 15},
    {APP_GUI_BOX_LAYOUT_BUTTONS, "The quick brown fox jumps over the lazy do", MB_ICONASTERISK | MB_OKCANCEL, 281, 119, 183, 59, 207, 15},
    {APP_GUI_BOX_LAYOUT_BUTTONS, "The quick brown fo", MB_YESNOCANCEL, 266, 100, 191, 11, 239, 15},
    {APP_GUI_BOX_LAYOUT_BUTTONS, "The quick brown fox jumps over the lazy dog, then sits d", MB_YESNOCANCEL, 293, 100, 176, 26, 267, 15},
    {APP_GUI_BOX_LAYOUT_BUTTONS, "The quick brown fox jumps over the lazy dog, t", MB_ICONASTERISK | MB_YESNOCANCEL, 296, 119, 176, 26, 222, 15},
    {APP_GUI_BOX_LAYOUT_ICON, "The quick bro", MB_ICONASTERISK, 141, 119, 252, 30, 68, 15},
    {APP_GUI_BOX_LAYOUT_ICON, "The quick brown fox jumps", MB_ICONASTERISK, 203, 119, 222, 60, 129, 15},
    {APP_GUI_BOX_LAYOUT_ICON, "The quick brown fox jumps over the l", MB_ICONASTERISK, 249, 119, 198, 84, 176, 15},
    {APP_GUI_BOX_LAYOUT_ICON, "The quick brown fox jumps over the lazy dog, then sits down by", MB_ICONASTERISK, 374, 119, 137, 146, 300, 15},
    {APP_GUI_BOX_LAYOUT_BROKEN, "mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm .iiiiiiiii", MB_OK, 401, 100, 123, 159, 374, 15},
    {APP_GUI_BOX_LAYOUT_BROKEN, "mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm iiiiiiiiiii", MB_OK, 380, 113, 134, 149, 353, 28},
    {APP_GUI_BOX_LAYOUT_BROKEN, "mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm iiiiiiiiiiiiii", MB_ICONASTERISK, 401, 119, 123, 159, 327, 15},
    {APP_GUI_BOX_LAYOUT_BROKEN, "mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm .iiiiiiiiiiiii", MB_ICONASTERISK, 372, 119, 137, 146, 299, 28},
    {APP_GUI_BOX_LAYOUT_BROKEN, "mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm iiiiiiiii mmm mmm mmm", MB_OK, 401, 113, 123, 159, 374, 28},
    {APP_GUI_BOX_LAYOUT_BROKEN, "mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm mmm .iiiiiiii mmm mmm mmm", MB_OK, 398, 113, 125, 158, 372, 28},
    {APP_GUI_BOX_LAYOUT_BROKEN, "Short\nA\nThird line of it", MB_OK, 104, 126, 272, 11, 77, 41},
    {APP_GUI_BOX_LAYOUT_BROKEN, "File saved.\n", MB_OK, 104, 100, 272, 11, 77, 15},
    {APP_GUI_BOX_LAYOUT_BROKEN, "File saved.\n\n", MB_OK, 104, 113, 272, 11, 77, 28},
    {APP_GUI_BOX_LAYOUT_BROKEN, "", MB_OK, 104, 88, 272, 11, 77, 3},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No.", MB_OK, 110, 100, 269, 14, 83, 15, UP_TO_11},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No.", MB_OK, 116, 100, 266, 17, 90, 15, UP_TO_12},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No startup logos found.", MB_OK, 138, 100, 254, 29, 111, 15, UP_TO_12},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No startup logos found.", MB_OK, 149, 100, 248, 35, 123, 15, UP_TO_17},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No startup logos found.", MB_OK, 167, 100, 239, 44, 141, 15, UP_TO_20},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No.", MB_ICONASTERISK, 149, 119, 248, 35, 75, 15, UP_TO_17},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No.", MB_ICONASTERISK, 167, 119, 239, 44, 93, 15, UP_TO_20},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No startup logos found, not one.", MB_OKCANCEL, 185, 100, 231, 11, 158, 15, UP_TO_20},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No startup logos found, not one.", MB_OKCANCEL, 342, 100, 152, 90, 315, 15, UP_TO_52},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No.", MB_OK, 401, 100, 123, 159, 374, 15, UP_TO_90},
    {APP_GUI_BOX_LAYOUT_CAPTION, "No.", MB_ICONASTERISK, 401, 119, 123, 159, 327, 15, UP_TO_90},
};
/* clang-format on */

#define BOXES (sizeof(boxes) / sizeof(boxes[0]))

static const Box *asked;
static int right;

static const char *caption_of(const Box *box)
{
    return box->caption != 0 ? box->caption : CAPTION;
}

/* The box's last static is its text, after its icon's. */
static void *text_of(void *window)
{
    void *found = FindWindowExA(window, 0, "STATIC", 0);
    void *next = FindWindowExA(window, found, "STATIC", 0);

    return next != 0 ? next : found;
}

static void __stdcall measured(void *hwnd, unsigned int message, unsigned int id,
                               unsigned long time)
{
    void *window = FindWindowA("#32770", caption_of(asked));
    RECT box = {0, 0, 0, 0};
    RECT button = {0, 0, 0, 0};
    RECT text = {0, 0, 0, 0};

    (void) hwnd;
    (void) message;
    (void) id;
    (void) time;
    if (window == 0) {
        return;
    }
    (void) GetWindowRect(window, &box);
    (void) GetWindowRect(FindWindowExA(window, 0, "BUTTON", 0), &button);
    (void) GetWindowRect(text_of(window), &text);
    right = box.right - box.left == asked->width && box.bottom - box.top == asked->height &&
            box.left == asked->left && button.left - box.left - FRAME == asked->button_left &&
            text.right - text.left == asked->text_width &&
            text.bottom - text.top == asked->text_height;
    (void) PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
}

void mainCRTStartup(void)
{
    unsigned long checks = APP_GUI_BOX_LAYOUT_PLAIN | APP_GUI_BOX_LAYOUT_BUTTONS |
                           APP_GUI_BOX_LAYOUT_ICON | APP_GUI_BOX_LAYOUT_BROKEN |
                           APP_GUI_BOX_LAYOUT_CAPTION;
    unsigned int timer = SetTimer(0, 0, 10, (void *) measured);
    unsigned int index;

    for (index = 0; index < BOXES; index++) {
        asked = &boxes[index];
        right = 0;
        (void) MessageBoxA(0, asked->text, caption_of(asked), asked->type);
        if (!right) {
            checks &= ~asked->check;
        }
    }
    (void) KillTimer(0, timer);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
