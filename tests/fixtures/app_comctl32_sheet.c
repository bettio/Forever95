/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our COMCTL32's property sheet, tabs, trackbar and up-down (ADR-407): a
 * modeless sheet of two pages laid out as Windows 95's Display Properties is
 * (V1), its pages told as they come and go, Apply enabled by PSM_CHANGED and
 * pressed; the trackbar's thumb and channel where Windows 95 put them on an
 * 87 by 24 bar; the up-down at its buddy's right edge; a modal sheet that OK
 * ends. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    void *hwndFrom;
    unsigned int idFrom;
    unsigned int code;
} NMHDR;

typedef struct
{
    unsigned long dwSize;
    unsigned long dwFlags;
    void *hInstance;
    const void *pResource;
    void *hIcon;
    const char *pszTitle;
    void *pfnDlgProc;
    long lParam;
    void *pfnCallback;
    unsigned int *pcRefParent;
} PROPSHEETPAGEA;

typedef struct
{
    unsigned long dwSize;
    unsigned long dwFlags;
    void *hwndParent;
    void *hInstance;
    void *hIcon;
    const char *pszCaption;
    unsigned int nPages;
    unsigned int nStartPage;
    const PROPSHEETPAGEA *ppsp;
    void *pfnCallback;
} PROPSHEETHEADERA;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall InitCommonControls(void);
__declspec(dllimport) int __stdcall PropertySheetA(const PROPSHEETHEADERA *header);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall MapDialogRect(void *hDlg, RECT *lpRect);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void *__stdcall GetParent(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(void *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const void *lpMsg);
__declspec(dllimport) void *__stdcall CreatePropertySheetPageA(const PROPSHEETPAGEA *page);

#define WM_INITDIALOG 0x0110U
#define WM_NOTIFY 0x004EU
#define WM_HSCROLL 0x0114U
#define WM_MOUSEWHEEL 0x020AU
#define MK_SHIFT 0x0004U
#define TB_THUMBPOSITION 4U
/* WM_MOUSEWHEEL's wParam for a turn. */
#define TURN(by) ((unsigned int) (unsigned short) (by) << 16)
#define WM_TIMER 0x0113U
#define WM_USER 0x0400U
#define PSP_DLGINDIRECT 0x0001UL
#define PSH_PROPTITLE 0x0001UL
#define PSH_PROPSHEETPAGE 0x0008UL
#define PSH_MODELESS 0x0400UL
#define PSN_SETACTIVE ((unsigned int) -200)
#define PSN_KILLACTIVE ((unsigned int) -201)
#define PSN_APPLY ((unsigned int) -202)
#define PSN_RESET ((unsigned int) -203)
#define WM_KEYDOWN 0x0100U
#define VK_LEFT 0x25U
#define VK_RIGHT 0x27U
#define PSBTN_CANCEL 5
#define PSM_SETCURSEL (WM_USER + 101)
#define PSM_CHANGED (WM_USER + 104)
#define PSM_PRESSBUTTON (WM_USER + 113)
#define PSM_GETTABCONTROL (WM_USER + 116)
#define PSM_GETCURRENTPAGEHWND (WM_USER + 118)
#define PSBTN_OK 3
#define PSBTN_APPLYNOW 4
#define TCM_GETITEMCOUNT (0x1300U + 4)
#define TCM_GETCURSEL (0x1300U + 11)
#define TBM_GETPOS (WM_USER)
#define TBM_SETPOS (WM_USER + 5)
#define TBM_SETRANGE (WM_USER + 6)
#define TBM_GETTHUMBRECT (WM_USER + 25)
#define TBM_GETCHANNELRECT (WM_USER + 26)
#define TBM_SETPAGESIZE (WM_USER + 21)
#define TBM_GETPAGESIZE (WM_USER + 22)
#define UDM_GETPOS (WM_USER + 104)
#define UDM_SETPOS (WM_USER + 103)
#define PM_REMOVE 1U
#define ID_APPLY 12321
#define ID_TABS 12320
#define PAGES 2

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/*
 * Two pages' templates, 252 by 218 dialog units as Display Properties' are,
 * in MS Sans Serif 8: the first with a trackbar 58 by 15 units (87 by 24
 * pixels), the second with an edit and an up-down its buddy.
 */
static const unsigned short first_template[] = {
    0x00C4, 0x0000, 0x0000, 0x0000, 1, 0, 0, 252, 218, 0, 0, 'O', 'n', 'e', 0, 8,
    'M', 'S', ' ', 'S', 'a', 'n', 's', ' ', 'S', 'e', 'r', 'i', 'f', 0,
    /* the trackbar, DWORD-aligned */
    0x0001, 0x5001, 0x0000, 0x0000, 156, 123, 58, 15, 1202,
    'm', 's', 'c', 't', 'l', 's', '_', 't', 'r', 'a', 'c', 'k', 'b', 'a', 'r', '3', '2', 0, 0, 0,
};

static const unsigned short second_template[] = {
    0x00C4, 0x0000, 0x0000, 0x0000, 2, 0, 0, 252, 218, 0, 0, 'T', 'w', 'o', 0, 8,
    'M', 'S', ' ', 'S', 'a', 'n', 's', ' ', 'S', 'e', 'r', 'i', 'f', 0,
    /* the edit, 30 units wide, padded to a DWORD, and the up-down after it, which takes its right */
    0x0000, 0x5081, 0x0000, 0x0000, 10, 10, 30, 12, 1006, 0xFFFF, 0x0081, 0, 0, 0,
    0x0036, 0x5002, 0x0000, 0x0000, 0, 0, 11, 12, 1007,
    'm', 's', 'c', 't', 'l', 's', '_', 'u', 'p', 'd', 'o', 'w', 'n', '3', '2', 0, 0, 0,
};

static int told[PAGES][4];
/* What a page answers PSN_KILLACTIVE: nonzero keeps it shown. */
static long refuse;
/* What its slider told a page: how often, and the last wParam. */
static int slid;
static unsigned int slid_to;
/* The turns of the wheel a slider left to its page. */
static int turned;
static void *page_windows[PAGES];

static long __stdcall page_procedure(void *window, unsigned int message, unsigned int wparam,
                                     long lparam)
{
    if (message == WM_INITDIALOG) {
        const PROPSHEETPAGEA *page = (const PROPSHEETPAGEA *) lparam;

        page_windows[page->lParam] = window;
        return 1;
    }
    if (message == WM_NOTIFY) {
        const NMHDR *header = (const NMHDR *) lparam;
        int which = page_windows[0] == window ? 0 : 1;

        if (header->code == PSN_SETACTIVE) {
            told[which][0]++;
        } else if (header->code == PSN_KILLACTIVE) {
            told[which][1]++;
        } else if (header->code == PSN_APPLY) {
            told[which][2]++;
        } else if (header->code == PSN_RESET) {
            told[which][3]++;
        }
        SetWindowLongA(window, 0, header->code == PSN_KILLACTIVE ? refuse : 0);
        return 1;
    }
    if (message == WM_TIMER) {
        KillTimer(window, wparam);
        PostMessageA(GetParent(window), PSM_PRESSBUTTON, PSBTN_OK, 0);
        return 1;
    }
    if (message == WM_HSCROLL) {
        slid++;
        slid_to = wparam;
    }
    if (message == WM_MOUSEWHEEL) {
        turned++;
    }

    return 0;
}

static long __stdcall modal_procedure(void *window, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_INITDIALOG) {
        SetTimer(window, 1, 50, 0);
        return 1;
    }

    return page_procedure(window, message, wparam, lparam);
}

static PROPSHEETPAGEA pages[PAGES];

static void make_pages(void *instance, void *procedure)
{
    int index;

    for (index = 0; index < PAGES; index++) {
        app_fill(&pages[index], 0, sizeof(pages[index]));
        pages[index].dwSize = sizeof(PROPSHEETPAGEA);
        pages[index].dwFlags = PSP_DLGINDIRECT;
        pages[index].hInstance = instance;
        pages[index].pResource = index == 0 ? (const void *) first_template
                                            : (const void *) second_template;
        pages[index].pfnDlgProc = procedure;
        pages[index].lParam = index;
    }
}

static int size_is(void *window, long width, long height)
{
    RECT rect;

    CALL(GetWindowRect(window, &rect));

    return rect.right - rect.left == width && rect.bottom - rect.top == height;
}

/* A rectangle relative to the sheet's client, which starts 3 pixels in and 22 down. */
static int placed(void *sheet, void *child, long left, long top, long width, long height)
{
    RECT outer;
    RECT inner;

    CALL(GetWindowRect(sheet, &outer));
    CALL(GetWindowRect(child, &inner));

    return inner.left - outer.left - 3 == left && inner.top - outer.top - 22 == top &&
           inner.right - inner.left == width && inner.bottom - inner.top == height;
}

/* The sheet at 20,20 dialog units, where Windows 95's comes up; here unowned. */
static int at_template_place(void *sheet)
{
    RECT outer;
    RECT place = {20, 20, 0, 0};

    CALL(GetWindowRect(sheet, &outer));
    CALL(MapDialogRect(sheet, &place));

    return outer.left == place.left && outer.top == place.top;
}

static void pump(void)
{
    unsigned char msg[28];

    while (PeekMessageA(msg, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(msg);
    }
}

void mainCRTStartup(void)
{
    static PROPSHEETHEADERA header;
    unsigned long checks = 0;
    void *instance;
    void *sheet;
    void *tabs;
    char title[64];
    long answer;

    CALL(InitCommonControls());
    CALL(instance = GetModuleHandleA(0));
    make_pages(instance, (void *) page_procedure);
    header.dwSize = sizeof(header);
    header.dwFlags = PSH_PROPSHEETPAGE | PSH_MODELESS | PSH_PROPTITLE;
    header.hInstance = instance;
    header.pszCaption = "Display";
    header.nPages = PAGES;
    header.ppsp = pages;
    CALL(sheet = (void *) PropertySheetA(&header));
    if (sheet == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    CALL(tabs = (void *) SendMessageA(sheet, PSM_GETTABCONTROL, 0, 0));
    CALL(GetWindowTextA(sheet, title, sizeof(title)));

    /* Windows 95's Display Properties: 404 by 448, the tabs, the page and the buttons placed so. */
    if (size_is(sheet, 404, 448) && at_template_place(sheet) &&
        app_text_equal(title, "Display Properties") &&
        tabs == GetDlgItem(sheet, ID_TABS) && placed(sheet, tabs, 6, 7, 386, 380) &&
        placed(sheet, page_windows[0], 10, 29, 378, 354) &&
        placed(sheet, GetDlgItem(sheet, 1), 155, 393, 75, 23) &&
        placed(sheet, GetDlgItem(sheet, 2), 236, 393, 75, 23) &&
        placed(sheet, GetDlgItem(sheet, ID_APPLY), 317, 393, 75, 23) &&
        !IsWindowEnabled(GetDlgItem(sheet, ID_APPLY)) && !IsWindowVisible(GetDlgItem(sheet, 9)) &&
        SendMessageA(tabs, TCM_GETITEMCOUNT, 0, 0) == PAGES) {
        checks |= APP_SHEET_LAID;
    }
    if (told[0][0] == 1 && page_windows[1] == 0) {
        checks |= APP_SHEET_FIRST;
    }

    /* The second page: the first let go, the second made and told, the tab moved. */
    CALL(SendMessageA(sheet, PSM_SETCURSEL, 1, 0));
    if (told[0][1] == 1 && told[1][0] == 1 && page_windows[1] != 0 &&
        SendMessageA(tabs, TCM_GETCURSEL, 0, 0) == 1 &&
        (void *) SendMessageA(sheet, PSM_GETCURRENTPAGEHWND, 0, 0) == page_windows[1] &&
        !IsWindowVisible(page_windows[0]) && IsWindowVisible(page_windows[1])) {
        checks |= APP_SHEET_PAGES;
    }

    /* Apply: enabled by a change, pressed, every page made told, disabled again. */
    CALL(SendMessageA(sheet, PSM_CHANGED, (unsigned int) page_windows[1], 0));
    {
        int enabled = IsWindowEnabled(GetDlgItem(sheet, ID_APPLY));

        CALL(SendMessageA(sheet, PSM_PRESSBUTTON, PSBTN_APPLYNOW, 0));
        pump();
        if (enabled && told[0][2] == 1 && told[1][2] == 1 &&
            !IsWindowEnabled(GetDlgItem(sheet, ID_APPLY))) {
            checks |= APP_SHEET_APPLY;
        }
    }

    /* The trackbar: Windows 95's thumb and channel on an 87 by 24 bar, its position kept. */
    {
        void *bar = GetDlgItem(page_windows[0], 1202);
        RECT thumb;
        RECT channel;

        CALL(SendMessageA(bar, TBM_SETRANGE, 1, 3L << 16));
        CALL(SendMessageA(bar, TBM_SETPOS, 1, 2));
        CALL(SendMessageA(bar, TBM_GETCHANNELRECT, 0, (long) &channel));
        CALL(SendMessageA(bar, TBM_SETPOS, 1, 0));
        CALL(SendMessageA(bar, TBM_GETTHUMBRECT, 0, (long) &thumb));
        CALL(SendMessageA(bar, TBM_SETPAGESIZE, 0, 5));
        if (size_is(bar, 87, 24) && thumb.left == 8 && thumb.top == 2 && thumb.right == 19 &&
            thumb.bottom == 23 && channel.left == 8 && channel.top == 9 && channel.right == 79 &&
            channel.bottom == 13 && SendMessageA(bar, TBM_GETPOS, 0, 0) == 0 &&
            SendMessageA(bar, TBM_GETPAGESIZE, 0, 0) == 5) {
            checks |= APP_SHEET_TRACKBAR;
        }
    }

    /*
     * The wheel over it (PROVISIONAL): a position a notch, two parts of one a notch, told
     * once; held at its ends, where nothing is told; the page's with Shift.
     */
    {
        void *bar = GetDlgItem(page_windows[0], 1202);
        int near;
        int parts;
        int away;

        slid = 0;
        near = SendMessageA(bar, WM_MOUSEWHEEL, TURN(-240), 0) == 1 && slid == 1 &&
               slid_to == (2U << 16 | TB_THUMBPOSITION) &&
               SendMessageA(bar, TBM_GETPOS, 0, 0) == 2;
        CALL(SendMessageA(bar, WM_MOUSEWHEEL, TURN(60), 0));
        parts = slid == 1 && SendMessageA(bar, WM_MOUSEWHEEL, TURN(60), 0) == 1 && slid == 2 &&
                slid_to == (1U << 16 | TB_THUMBPOSITION);
        CALL(SendMessageA(bar, WM_MOUSEWHEEL, TURN(360), 0));
        away = slid == 3 && SendMessageA(bar, TBM_GETPOS, 0, 0) == 0 &&
               SendMessageA(bar, WM_MOUSEWHEEL, TURN(120), 0) == 1 && slid == 3;
        turned = 0;
        CALL(SendMessageA(bar, WM_MOUSEWHEEL, TURN(-120) | MK_SHIFT, 0));
        if (near && parts && away && turned == 1 && SendMessageA(bar, TBM_GETPOS, 0, 0) == 0) {
            checks |= APP_SHEET_WHEEL;
        }
    }

    /* The up-down at its buddy's right, overlapping it by 2 pixels, its position the buddy's text. */
    {
        void *edit = GetDlgItem(page_windows[1], 1006);
        void *updown = GetDlgItem(page_windows[1], 1007);
        RECT edit_rect;
        RECT updown_rect;
        char text[8];

        CALL(SendMessageA(updown, UDM_SETPOS, 0, 7));
        CALL(GetWindowRect(edit, &edit_rect));
        CALL(GetWindowRect(updown, &updown_rect));
        CALL(GetWindowTextA(edit, text, sizeof(text)));
        if (updown_rect.left == edit_rect.right - 2 && updown_rect.top == edit_rect.top &&
            updown_rect.right == edit_rect.left + 45 && app_text_equal(text, "7") &&
            SendMessageA(updown, UDM_GETPOS, 0, 0) == 7) {
            checks |= APP_SHEET_UPDOWN;
        }
    }

    /*
     * The tabs' arrows: Left, which the shown page refuses, keeps it; Left
     * again goes to the first; Right to the second, the tab with the page.
     */
    {
        int kept;
        int left;

        refuse = 1;
        CALL(SendMessageA(tabs, WM_KEYDOWN, VK_LEFT, 0));
        kept = SendMessageA(tabs, TCM_GETCURSEL, 0, 0) == 1 &&
               (void *) SendMessageA(sheet, PSM_GETCURRENTPAGEHWND, 0, 0) == page_windows[1];
        refuse = 0;
        CALL(SendMessageA(tabs, WM_KEYDOWN, VK_LEFT, 0));
        left = SendMessageA(tabs, TCM_GETCURSEL, 0, 0) == 0 &&
               (void *) SendMessageA(sheet, PSM_GETCURRENTPAGEHWND, 0, 0) == page_windows[0];
        CALL(SendMessageA(tabs, WM_KEYDOWN, VK_RIGHT, 0));
        if (kept && left && SendMessageA(tabs, TCM_GETCURSEL, 0, 0) == 1 &&
            (void *) SendMessageA(sheet, PSM_GETCURRENTPAGEHWND, 0, 0) == page_windows[1]) {
            checks |= APP_SHEET_TABS;
        }
    }

    /* OK ends a modeless sheet: it names no page after (CX:934). */
    CALL(SendMessageA(sheet, PSM_PRESSBUTTON, PSBTN_OK, 0));
    pump();
    if (SendMessageA(sheet, PSM_GETCURRENTPAGEHWND, 0, 0) == 0) {
        checks |= APP_SHEET_ENDED;
    }
    CALL(DestroyWindow(sheet));

    /*
     * A sheet of pages made first, as handles: one is chosen by its handle;
     * Cancel tells every page made PSN_RESET and ends it.
     */
    {
        static void *handles[PAGES];
        void *made;
        int index;

        page_windows[0] = 0;
        page_windows[1] = 0;
        for (index = 0; index < PAGES; index++) {
            told[index][0] = 0;
            told[index][3] = 0;
            CALL(handles[index] = CreatePropertySheetPageA(&pages[index]));
        }
        header.dwFlags = PSH_MODELESS;
        header.ppsp = (const PROPSHEETPAGEA *) handles;
        CALL(made = (void *) PropertySheetA(&header));
        if (made != 0) {
            CALL(SendMessageA(made, PSM_SETCURSEL, 0, (long) handles[1]));
            if (page_windows[1] != 0 &&
                (void *) SendMessageA(made, PSM_GETCURRENTPAGEHWND, 0, 0) == page_windows[1]) {
                checks |= APP_SHEET_BY_HANDLE;
            }
            CALL(SendMessageA(made, PSM_PRESSBUTTON, PSBTN_CANCEL, 0));
            pump();
            if (told[0][3] == 1 && told[1][3] == 1 &&
                SendMessageA(made, PSM_GETCURRENTPAGEHWND, 0, 0) == 0) {
                checks |= APP_SHEET_CANCEL;
            }
            CALL(DestroyWindow(made));
        }
        header.ppsp = pages;
    }

    /* A modal sheet: its first page's timer presses OK, and PropertySheetA answers 1. */
    page_windows[0] = 0;
    page_windows[1] = 0;
    make_pages(instance, (void *) modal_procedure);
    header.dwFlags = PSH_PROPSHEETPAGE;
    CALL(answer = PropertySheetA(&header));
    if (answer == 1) {
        checks |= APP_SHEET_MODAL;
    }

    if (stack_balanced) {
        checks |= APP_SHEET_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
