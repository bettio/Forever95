/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the scroll bar and combo box need of the rest of the window system,
 * which no Windows 95 trace can show, in two processes. The first (ROLE 1)
 * shows a dialog, which keeps the pixels under it, and ends with it still
 * up. The second (ROLE 2) then shows a dialog of its own over its window and
 * hides it: the pixels come back and its window owes no paint, so the first
 * process gave its slot back as it ended. It makes six list boxes at once,
 * more than there used to be room for; makes a dialog from a template whose
 * items name the scroll bar and the combo box by their ordinals, and an icon
 * static its icon by number; moves the
 * bar through SB_CTL, which a window that is no bar answers as
 * DefWindowProcA does (Q32SBAR, notbar); fills the sorted combo box, whose
 * field shows the item chosen; and focuses a check box, which draws a focus
 * rectangle and takes it away again. One bit per rule that held, with the
 * app_checks signature (ADR-029).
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define LBS_NOTIFY 0x0001UL
#define CBS_DROPDOWNLIST 0x0003UL
#define WS_VSCROLL_LIST 0x00200000UL
/* More combo boxes and list boxes at once than the sixteen of each the kernel once kept. */
#define MANY_BOXES 24
#define SW_SHOW 5
#define SW_HIDE 0
#define COLOR_WINDOW 5
#define WM_INITDIALOG 0x0110U
#define SB_CTL 2
#define CB_ADDSTRING 0x0143U
#define CB_SETCURSEL 0x014EU
#define STM_GETICON 0x0171U
#define WS_VSCROLL 0x00200000UL
#define WS_HSCROLL 0x00100000UL
#define WM_NCHITTEST 0x0084U
#define HTBOTTOMRIGHT 17
#define BS_AUTOCHECKBOX 0x0003UL
#define CHECK_WIDTH 100
#define CHECK_HEIGHT 20
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_BORDER 0x00800000UL
#define WS_POPUP 0x80000000UL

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
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);
__declspec(dllimport) void *__stdcall CreateDialogIndirectParamA(void *hInstance,
                                                                const void *lpTemplate,
                                                                void *hWndParent,
                                                                void *lpDialogFunc,
                                                                long dwInitParam);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall SetScrollRange(void *hWnd, int nBar, int nMinPos,
                                                  int nMaxPos, int bRedraw);
__declspec(dllimport) int __stdcall SetScrollPos(void *hWnd, int nBar, int nPos, int bRedraw);
__declspec(dllimport) int __stdcall GetScrollPos(void *hWnd, int nBar);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetWindowDC(void *hWnd);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall CheckRadioButton(void *hDlg, int nIDFirstButton,
                                                    int nIDLastButton, int nIDCheckButton);
__declspec(dllimport) unsigned int __stdcall IsDlgButtonChecked(void *hDlg, int nIDButton);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) int __stdcall MoveWindow(void *hWnd, int X, int Y, int nWidth, int nHeight,
                                              int bRepaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);

/* A dialog with no items, shown as it is made, at 20,20 dialog units, 80 by 40. */
__attribute__((aligned(4))) static const unsigned short shown_dialog[] = {
    0x0000, 0x9000, 0x0000, 0x0000, 0, 20, 20, 80, 40, 0, 0, 0,
};

/*
 * A hidden dialog with a scroll bar (SBS_HORZ, id 301), a sorted drop-down
 * list (CBS_DROPDOWNLIST | CBS_SORT | WS_VSCROLL, id 302) and an icon static
 * (SS_ICON, id 303) titled by number, IDI_ASTERISK's 32516, each class an
 * ordinal, 0x84, 0x85 and 0x82; every item starts on a DWORD.
 */
__attribute__((aligned(4))) static const unsigned short items_dialog[] = {
    0x0000, 0x8000, 0x0000, 0x0000, 3, 10, 10, 100, 80, 0, 0, 0,
    0x0000, 0x5000, 0x0000, 0x0000, 4, 4, 80, 10, 301, 0xFFFF, 0x0084, 0, 0, 0,
    0x0103, 0x5020, 0x0000, 0x0000, 4, 20, 80, 60, 302, 0xFFFF, 0x0085, 0, 0, 0,
    0x0003, 0x5000, 0x0000, 0x0000, 4, 50, 20, 20, 303, 0xFFFF, 0x0082, 0xFFFF, 0x7F04, 0,
};

/*
 * A hidden dialog with two radio buttons (BS_RADIOBUTTON), the first
 * WS_TABSTOP | WS_GROUP, ids 401 and 402, class 0x80.
 */
__attribute__((aligned(4))) static const unsigned short radio_dialog[] = {
    0x0000, 0x8000, 0x0000, 0x0000, 2, 10, 10, 100, 60, 0, 0, 0,
    0x0004, 0x5003, 0x0000, 0x0000, 4, 4, 60, 10, 401, 0xFFFF, 0x0080, 0, 0, 0,
    0x0004, 0x5000, 0x0000, 0x0000, 4, 20, 60, 10, 402, 0xFFFF, 0x0080, 0, 0, 0,
};

/* The same two radio buttons on a page: a child dialog, as a property sheet's pages are. */
__attribute__((aligned(4))) static const unsigned short page_dialog[] = {
    0x0000, 0x5000, 0x0000, 0x0000, 2, 10, 10, 100, 60, 0, 0, 0,
    0x0004, 0x5003, 0x0000, 0x0000, 4, 4, 60, 10, 401, 0xFFFF, 0x0080, 0, 0, 0,
    0x0004, 0x5000, 0x0000, 0x0000, 4, 20, 60, 10, 402, 0xFFFF, 0x0080, 0, 0, 0,
};

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static int __stdcall dialog_proc(void *dialog, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    (void) dialog;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG;
}

/* Checks the second radio button, which makes it its group's tab stop. */
static int __stdcall radio_proc(void *dialog, unsigned int message, unsigned int wparam,
                                long lparam)
{
    (void) wparam;
    (void) lparam;
    if (message == WM_INITDIALOG) {
        CheckRadioButton(dialog, 401, 402, 402);
        return 1;
    }
    return 0;
}

static int same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* Read at run time, so that both roles' calls stay in the image and match the .def. */
static volatile int role = ROLE;

static void leave_one_up(void)
{
    void *dialog = CreateDialogIndirectParamA(GetModuleHandleA(0), shown_dialog, 0,
                                              (void *) dialog_proc, 0);

    ExitProcess(APP_CHECKS_STATUS(dialog != 0 ? APP_GUI_CONTROLS_LEFT_UP : 0));
}

/* A dialog over the window, hidden again: what it covered comes back, and nothing is owed. */
static unsigned long check_bits(void *window)
{
    RECT update;
    void *dialog = CreateDialogIndirectParamA(GetModuleHandleA(0), shown_dialog, window,
                                              (void *) dialog_proc, 0);
    int owed;

    if (dialog == 0) {
        return 0;
    }
    ShowWindow(dialog, SW_HIDE);
    owed = GetUpdateRect(window, &update, 0);
    DestroyWindow(dialog);

    return !owed ? APP_GUI_CONTROLS_BITS : 0;
}

static unsigned long check_lists(void *window)
{
    void *lists[6];
    int made = 0;
    int index;

    for (index = 0; index < 6; index++) {
        lists[index] = CreateWindowExA(0, "ListBox", "", WS_CHILD | WS_VISIBLE | LBS_NOTIFY, 10,
                                       10 + index * 20, 100, 60, window, (void *) (100 + index),
                                       GetModuleHandleA(0), 0);
        made += lists[index] != 0;
    }
    for (index = 0; index < 6; index++) {
        if (lists[index] != 0) {
            DestroyWindow(lists[index]);
        }
    }

    return made == 6 ? APP_GUI_CONTROLS_LISTS : 0;
}

/*
 * Many combo boxes and list boxes alive at once: seventeen folder windows
 * hold an address box each, a combo box and its list (SHOTSV5).
 */
static unsigned long check_many(void *window)
{
    static void *made[2 * MANY_BOXES];
    int count = 0;
    int index;

    for (index = 0; index < MANY_BOXES; index++) {
        made[2 * index] =
            CreateWindowExA(0, "ComboBox", "", WS_CHILD | WS_VSCROLL_LIST | CBS_DROPDOWNLIST, 120,
                            10, 100, 80, window, (void *) (200 + index), GetModuleHandleA(0), 0);
        made[2 * index + 1] =
            CreateWindowExA(0, "ListBox", "", WS_CHILD | LBS_NOTIFY, 10, 10, 100, 60, window,
                            (void *) (300 + index), GetModuleHandleA(0), 0);
        count += (made[2 * index] != 0) + (made[2 * index + 1] != 0);
    }
    for (index = 0; index < 2 * MANY_BOXES; index++) {
        if (made[index] != 0) {
            DestroyWindow(made[index]);
        }
    }

    return count == 2 * MANY_BOXES ? APP_GUI_CONTROLS_MANY : 0;
}

static unsigned long check_template(void *window)
{
    unsigned long bits = 0;
    char name[16];
    char text[16];
    void *dialog = CreateDialogIndirectParamA(GetModuleHandleA(0), items_dialog, window,
                                              (void *) dialog_proc, 0);
    void *bar = dialog != 0 ? GetDlgItem(dialog, 301) : 0;
    void *combo = dialog != 0 ? GetDlgItem(dialog, 302) : 0;

    if (bar == 0 || combo == 0) {
        return 0;
    }

    GetClassNameA(bar, name, sizeof(name));
    if (same_text(name, "ScrollBar")) {
        GetClassNameA(combo, name, sizeof(name));
        bits |= same_text(name, "ComboBox") ? APP_GUI_CONTROLS_TEMPLATE : 0;
    }

    SetScrollRange(bar, SB_CTL, 0, 10, 0);
    SetScrollPos(bar, SB_CTL, 7, 0);
    if (GetScrollPos(bar, SB_CTL) == 7 && SetScrollPos(bar, SB_CTL, 12, 0) == 7 &&
        GetScrollPos(bar, SB_CTL) == 10 && GetScrollPos(window, SB_CTL) == 0 &&
        SetScrollRange(window, SB_CTL, 0, 10, 0)) {
        bits |= APP_GUI_CONTROLS_SB_CTL;
    }

    text[0] = '\0';
    if (SendMessageA(combo, CB_ADDSTRING, 0, (long) "beta") == 0 &&
        SendMessageA(combo, CB_ADDSTRING, 0, (long) "alpha") == 0 &&
        SendMessageA(combo, CB_SETCURSEL, 1, 0) == 1 && GetWindowTextA(combo, text, 16) == 4 &&
        same_text(text, "beta")) {
        bits |= APP_GUI_CONTROLS_COMBO;
    }

    /*
     * The icon static found the icon its number names: the system's, where
     * the program has none. Its text is 0xFF and the number's two bytes, as
     * Windows 95 hands a template's control its number (SHOTSPA2's PA15).
     */
    if (SendMessageA(GetDlgItem(dialog, 303), STM_GETICON, 0, 0) != 0) {
        bits |= APP_GUI_CONTROLS_ICON;
    }
    if (GetWindowTextA(GetDlgItem(dialog, 303), text, 16) == 3 && (unsigned char) text[0] == 0xFF &&
        (unsigned char) text[1] == 0x04 && (unsigned char) text[2] == 0x7F) {
        bits |= APP_GUI_CONTROLS_ICON_NAMED;
    }

    DestroyWindow(dialog);

    return bits;
}

/* How many of a check box's pixels differ from what @p seen holds, which it then takes. */
/* How many of the pixels changed last became black. */
static int changed_black;

static int changed_pixels(void *box, unsigned long *seen)
{
    void *dc = GetDC(box);
    int changed = 0;
    int x;
    int y;

    for (y = 0; y < CHECK_HEIGHT; y++) {
        for (x = 0; x < CHECK_WIDTH; x++) {
            unsigned long pixel = GetPixel(dc, x, y);

            if (pixel != seen[y * CHECK_WIDTH + x]) {
                changed++;
                changed_black += pixel == 0;
            }
            seen[y * CHECK_WIDTH + x] = pixel;
        }
    }
    ReleaseDC(box, dc);

    return changed;
}

/*
 * A check box draws a focus rectangle round its label as it takes the focus
 * and takes it away as it loses it: pixels change both times, and only a
 * rectangle's dots, so not the whole label. The dots are DrawFocusRect's
 * halftone in the DC's colours, and DefWindowProcA's WM_CTLCOLORSTATIC gave
 * it the button face's background, so on the face they come out black
 * (Solitaire's Options box, run 4's shot L07).
 */
static unsigned long check_focus(void *window)
{
    static unsigned long seen[CHECK_WIDTH * CHECK_HEIGHT];
    void *box = CreateWindowExA(0, "Button", "Check", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 10,
                                150, CHECK_WIDTH, CHECK_HEIGHT, window, (void *) 200,
                                GetModuleHandleA(0), 0);
    int shown;
    int hidden;
    int black;

    if (box == 0) {
        return 0;
    }
    UpdateWindow(box);
    (void) changed_pixels(box, seen);
    SetFocus(box);
    changed_black = 0;
    shown = changed_pixels(box, seen);
    black = changed_black;
    SetFocus(window);
    hidden = changed_pixels(box, seen);
    DestroyWindow(box);

    return shown > 4 && shown < CHECK_WIDTH * 2 && hidden == shown && black == shown
               ? APP_GUI_CONTROLS_FOCUS
               : 0;
}

/*
 * A child with both scroll bars filling a sizable window's client: where its
 * bars meet, its size box answers as the window's bottom right corner and
 * shows the size grip, a shadow line near its bottom right and a white one
 * at its right edge, where a plain box is face grey (Windows 95 shot N01).
 */
static unsigned long check_grip(void)
{
    unsigned long bits = 0;
    RECT client;
    RECT outer;
    void *frame = CreateWindowExA(0, "F95_CONTROLS", "grip", WS_OVERLAPPEDWINDOW, 100, 100, 200,
                                  150, 0, 0, GetModuleHandleA(0), 0);
    void *child;
    void *dc;
    long width;
    long height;

    if (frame == 0) {
        return 0;
    }
    GetClientRect(frame, &client);
    child = CreateWindowExA(0, "F95_CONTROLS", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL,
                            0, 0, client.right, client.bottom, frame, (void *) 9,
                            GetModuleHandleA(0), 0);
    ShowWindow(frame, SW_SHOW);
    UpdateWindow(frame);
    GetWindowRect(child, &outer);
    width = outer.right - outer.left;
    height = outer.bottom - outer.top;
    dc = GetWindowDC(child);
    if (SendMessageA(child, WM_NCHITTEST, 0,
                     (long) ((outer.right - 8) & 0xFFFF) | ((outer.bottom - 8) << 16)) ==
            HTBOTTOMRIGHT &&
        GetPixel(dc, width - 2, height - 1) == 0x808080UL &&
        GetPixel(dc, width - 1, height - 12) == 0xFFFFFFUL) {
        bits = APP_GUI_CONTROLS_GRIP;
    }
    ReleaseDC(child, dc);
    DestroyWindow(frame);

    return bits;
}

/*
 * A check box disabled while it shows draws itself again at once, grayed:
 * its box is the button face's colour inside, not white (Solitaire's Keep
 * score and CALC's buttons in its error state, run 4's shots L07 and C15).
 */
static unsigned long check_disabled(void *window)
{
    void *box = CreateWindowExA(0, "Button", "Off", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 10,
                                180, CHECK_WIDTH, CHECK_HEIGHT, window, (void *) 201,
                                GetModuleHandleA(0), 0);
    void *dc;
    unsigned long before;
    unsigned long after;

    if (box == 0) {
        return 0;
    }
    UpdateWindow(box);
    dc = GetDC(box);
    before = GetPixel(dc, 3, (CHECK_HEIGHT - 13) / 2 + 3);
    EnableWindow(box, 0);
    after = GetPixel(dc, 3, (CHECK_HEIGHT - 13) / 2 + 3);
    ReleaseDC(box, dc);
    DestroyWindow(box);

    return before == 0xFFFFFFUL && after == 0xC0C0C0UL ? APP_GUI_CONTROLS_DISABLED : 0;
}

/*
 * The dialog manager gives the focus to the first tab stop as WM_INITDIALOG
 * leaves it: the checked radio button, so no radio button is clicked by its
 * focus (Solitaire's Options box, run 4's shot L07).
 */
static unsigned long check_initial_focus(void *window)
{
    void *dialog = CreateDialogIndirectParamA(GetModuleHandleA(0), radio_dialog, window,
                                              (void *) radio_proc, 0);
    unsigned long bits = 0;

    if (dialog == 0) {
        return 0;
    }
    if (GetFocus() == GetDlgItem(dialog, 402) && IsDlgButtonChecked(dialog, 402) == 1 &&
        IsDlgButtonChecked(dialog, 401) == 0) {
        bits = APP_GUI_CONTROLS_INITIAL_FOCUS;
    }
    DestroyWindow(dialog);

    return bits;
}

/*
 * A page given the focus, with no control of its own to give it back to,
 * gives it to its first tab stop, the checked radio button, as Windows 95's
 * dialog manager does: MFC 3.0's sheet gives WordPad's Options page the focus
 * as the box opens, and its checked radio button shows the dotted frame
 * (run 12's WP19).
 */
static unsigned long check_page_focus(void *window)
{
    void *page = CreateDialogIndirectParamA(GetModuleHandleA(0), page_dialog, window,
                                            (void *) radio_proc, 0);
    unsigned long bits = 0;

    if (page == 0) {
        return 0;
    }
    SetFocus(window);
    SetFocus(page);
    if (GetFocus() == GetDlgItem(page, 402)) {
        bits = APP_GUI_CONTROLS_PAGE_FOCUS;
    }
    DestroyWindow(page);

    return bits;
}

#define BS_AUTORADIOBUTTON 0x00000009UL
/* Past a radio button's circle: where its label's letters are. */
#define LABEL_FROM 18

/* The first row of a window, counted from its top, with a black pixel right of its circle. */
static int first_ink_row(void *screen, void *radio)
{
    RECT place;

    GetWindowRect(radio, &place);
    for (int y = place.top; y < place.bottom; y++) {
        for (int x = place.left + LABEL_FROM; x < place.right; x++) {
            if (GetPixel(screen, x, y) == 0x000000UL) {
                return y - place.top;
            }
        }
    }

    return -1;
}

/*
 * A radio button's label is centred as if its text were a pixel taller than
 * its font: in a button 16 high it sits a row lower than in one 15 high,
 * where it starts on the button's first row (Paint's Flip and Rotate box,
 * run 12's PA13; its Attributes and Stretch and Skew boxes, 16 high, PA11 and
 * PA15). The rows are compared, not the font's letters.
 */
static unsigned long check_label_row(void *window)
{
    void *odd = CreateWindowExA(0, "Button", "Ww", WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON, 10,
                                120, 80, 15, window, 0, GetModuleHandleA(0), 0);
    void *even = CreateWindowExA(0, "Button", "Ww", WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON,
                                 100, 120, 80, 16, window, 0, GetModuleHandleA(0), 0);
    unsigned long bits = 0;
    void *screen;

    UpdateWindow(window);
    screen = GetDC(0);
    if (odd != 0 && even != 0) {
        int odd_row = first_ink_row(screen, odd);
        int even_row = first_ink_row(screen, even);

        if (odd_row >= 0 && even_row == odd_row + 1) {
            bits = APP_GUI_CONTROLS_LABEL_ROW;
        }
    }
    ReleaseDC(0, screen);
    DestroyWindow(odd);
    DestroyWindow(even);

    return bits;
}

#define CARRY_LEFT 300
#define CARRY_TOP 150
#define CARRY_WIDTH 200
#define CARRY_HEIGHT 150
#define CARRY_SHIFT 40
#define CARRY_STEP 2

static unsigned long carried[(CARRY_WIDTH / CARRY_STEP) * (CARRY_HEIGHT / CARRY_STEP)];

static int under(int x, int y, const RECT *cover)
{
    return x >= cover->left && x < cover->right && y >= cover->top && y < cover->bottom;
}

/*
 * A window that clips its children, its client striped, a bordered child
 * one pixel past the client on each side and below it as Solitaire's status
 * bar is, and another window over its middle: moved 40 down and right, it
 * shows every pixel it showed before where it shows both times (run 4's
 * shots L01 to L04). @p compare 0 takes the pixels, 1 compares with them.
 */
static int carry_pass(void *screen, const RECT *window_rect, const RECT *cover, int compare)
{
    int x;
    int y;
    int same = 1;

    for (y = 0; y < CARRY_HEIGHT; y += CARRY_STEP) {
        for (x = 0; x < CARRY_WIDTH; x += CARRY_STEP) {
            unsigned long *kept =
                &carried[(y / CARRY_STEP) * (CARRY_WIDTH / CARRY_STEP) + x / CARRY_STEP];
            int sx = window_rect->left + x;
            int sy = window_rect->top + y;

            if (!compare) {
                *kept = under(sx, sy, cover) ? 0xFFFFFFFFUL : GetPixel(screen, sx, sy);
            } else if (*kept != 0xFFFFFFFFUL && !under(sx, sy, cover) &&
                       GetPixel(screen, sx, sy) != *kept) {
                same = 0;
            }
        }
    }

    return same;
}

static unsigned long check_carry(void)
{
    RECT client;
    RECT stripe;
    RECT cover = {CARRY_LEFT + 60, CARRY_TOP + 70, CARRY_LEFT + 100, CARRY_TOP + 100};
    RECT window_rect;
    void *screen;
    void *dc;
    void *top;
    void *child;
    void *window = CreateWindowExA(0, "F95_CONTROLS", "carry",
                                   WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, CARRY_LEFT,
                                   CARRY_TOP, CARRY_WIDTH, CARRY_HEIGHT, 0, 0,
                                   GetModuleHandleA(0), 0);
    int same;

    if (window == 0) {
        return 0;
    }
    UpdateWindow(window);
    GetClientRect(window, &client);
    dc = GetDC(window);
    for (stripe.top = 0; stripe.top < client.bottom; stripe.top += 5) {
        stripe.left = 0;
        stripe.right = client.right;
        stripe.bottom = stripe.top + 5;
        FillRect(dc, &stripe, GetStockObject((stripe.top / 5) % 2 != 0 ? 4 : 0));
    }
    ReleaseDC(window, dc);
    child = CreateWindowExA(0, "Static", "", WS_CHILD | WS_VISIBLE | WS_BORDER, -1,
                            client.bottom - 20, client.right + 2, 21, window, (void *) 1,
                            GetModuleHandleA(0), 0);
    top = CreateWindowExA(0, "F95_CONTROLS", "", WS_POPUP | WS_VISIBLE, cover.left, cover.top,
                          cover.right - cover.left, cover.bottom - cover.top, 0, 0,
                          GetModuleHandleA(0), 0);
    if (child == 0 || top == 0) {
        DestroyWindow(window);
        return 0;
    }
    UpdateWindow(child);
    UpdateWindow(top);

    screen = GetDC(0);
    GetWindowRect(window, &window_rect);
    (void) carry_pass(screen, &window_rect, &cover, 0);
    MoveWindow(window, CARRY_LEFT + CARRY_SHIFT, CARRY_TOP + CARRY_SHIFT, CARRY_WIDTH,
               CARRY_HEIGHT, 1);
    GetWindowRect(window, &window_rect);
    same = carry_pass(screen, &window_rect, &cover, 1);
    ReleaseDC(0, screen);
    DestroyWindow(top);
    DestroyWindow(window);

    return same && window_rect.left == CARRY_LEFT + CARRY_SHIFT ? APP_GUI_CONTROLS_CARRY : 0;
}

/*
 * Paints @p window's client in stripes, white and black, five rows each, or
 * compares its pixels with the ones taken before (@p compare 1), over the
 * part of the client a window of CARRY_WIDTH by CARRY_HEIGHT has.
 */
static int keep_pass(void *window, const RECT *client, int compare)
{
    void *dc = GetDC(window);
    int x;
    int y;
    int same = 1;

    for (y = 0; y < client->bottom; y += CARRY_STEP) {
        for (x = 0; x < client->right; x += CARRY_STEP) {
            unsigned long *kept =
                &carried[(y / CARRY_STEP) * (CARRY_WIDTH / CARRY_STEP) + x / CARRY_STEP];

            if (!compare) {
                *kept = GetPixel(dc, x, y);
            } else if (GetPixel(dc, x, y) != *kept) {
                same = 0;
            }
        }
    }
    ReleaseDC(window, dc);

    return same;
}

/*
 * A window whose class asks for no redraw, its client striped, moved and
 * widened, then moved and narrowed back, as a maximize and a restore place
 * FreeCell's window: its client's pixels go with it both times, it owes a
 * paint only for the strip it gained, and nothing once that strip is gone;
 * then moved again from under a window over its client.
 */
static unsigned long check_keep(void)
{
    RECT client;
    RECT stripe;
    RECT owed;
    void *dc;
    void *window = CreateWindowExA(0, "F95_CONTROLS", "keep", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                   CARRY_LEFT, CARRY_TOP, CARRY_WIDTH, CARRY_HEIGHT, 0, 0,
                                   GetModuleHandleA(0), 0);
    void *cover;
    int same;
    int widened;
    int narrowed;
    int uncovered = 0;

    if (window == 0) {
        return 0;
    }
    UpdateWindow(window);
    GetClientRect(window, &client);
    dc = GetDC(window);
    for (stripe.top = 0; stripe.top < client.bottom; stripe.top += 5) {
        stripe.left = 0;
        stripe.right = client.right;
        stripe.bottom = stripe.top + 5;
        FillRect(dc, &stripe, GetStockObject((stripe.top / 5) % 2 != 0 ? 4 : 0));
    }
    ReleaseDC(window, dc);
    (void) keep_pass(window, &client, 0);

    MoveWindow(window, CARRY_LEFT - CARRY_SHIFT, CARRY_TOP - CARRY_SHIFT,
               CARRY_WIDTH + CARRY_SHIFT, CARRY_HEIGHT, 1);
    same = keep_pass(window, &client, 1);
    widened = GetUpdateRect(window, &owed, 0) && owed.left == client.right && owed.top == 0 &&
              owed.right == client.right + CARRY_SHIFT && owed.bottom == client.bottom;

    MoveWindow(window, CARRY_LEFT, CARRY_TOP, CARRY_WIDTH, CARRY_HEIGHT, 1);
    same = same && keep_pass(window, &client, 1);
    narrowed = !GetUpdateRect(window, &owed, 0);

    /*
     * What another window hid of the old client cannot be carried: moved
     * out from under it, it is owed a paint too, left of the strip gained.
     */
    cover = CreateWindowExA(0, "F95_CONTROLS", "", WS_POPUP | WS_VISIBLE, CARRY_LEFT + 80,
                            CARRY_TOP + 70, 40, 40, 0, 0, GetModuleHandleA(0), 0);
    if (cover != 0) {
        UpdateWindow(cover);
        MoveWindow(window, CARRY_LEFT - CARRY_SHIFT, CARRY_TOP - CARRY_SHIFT,
                   CARRY_WIDTH + CARRY_SHIFT, CARRY_HEIGHT, 1);
        uncovered = GetUpdateRect(window, &owed, 0) && owed.left < client.right &&
                    owed.right == client.right + CARRY_SHIFT;
        DestroyWindow(cover);
    }
    DestroyWindow(window);

    return same && widened && narrowed && uncovered ? APP_GUI_CONTROLS_KEEP : 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;
    void *window;

    if (role == 1) {
        leave_one_up();
    }

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_CONTROLS";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_CONTROLS", "controls", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240,
                             0, 0, GetModuleHandleA(0), 0);
    if (window != 0) {
        ShowWindow(window, SW_SHOW);
        UpdateWindow(window);
        bits |= check_bits(window);
        bits |= check_lists(window);
        bits |= check_many(window);
        bits |= check_template(window);
        bits |= check_focus(window);
        bits |= check_grip();
        bits |= check_disabled(window);
        bits |= check_initial_focus(window);
        bits |= check_page_focus(window);
        bits |= check_label_row(window);
        bits |= check_carry();
        bits |= check_keep();
        DestroyWindow(window);
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
