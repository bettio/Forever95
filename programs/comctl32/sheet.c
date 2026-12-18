/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * Property sheets (ADR-407), as Windows 95's COMCTL32 lays them out and
 * drives them (V1's Display Properties, SHOTSDP; ADR-244):
 * - a #32770 in MS Sans Serif 8, styled as Windows 95's, as large as its
 *   largest page needs: the tab control 6 pixels in and 7 down, 8 wider and
 *   26 taller than the page, which is 10 in and 29 down; OK, Cancel and
 *   Apply along the bottom from the right, 75 by 23, 6 apart and 6 below the
 *   tabs, Help hidden in the next place to the right but with PSH_HASHELP;
 * - each page made the first time it is shown, its template's style made
 *   WS_CHILD | WS_TABSTOP | DS_CONTROL | DS_3DLOOK, WM_INITDIALOG's lParam its
 *   PROPSHEETPAGE;
 * - a page left is asked with PSN_KILLACTIVE first, a page shown told
 *   PSN_SETACTIVE; Apply and OK ask the current page to let go, then tell
 *   every page made PSN_APPLY, a page that answers PSNRET_INVALID shown and
 *   the rest not told; Cancel tells them PSN_RESET; Apply is enabled by
 *   PSM_CHANGED and disabled by PSM_UNCHANGED or once applied;
 * - modal, PropertySheetA answers 1 for OK, 0 for Cancel, or
 *   ID_PSRESTARTWINDOWS or ID_PSREBOOTSYSTEM when a page asked for them;
 *   PSH_MODELESS answers the sheet, which PSM_ISDIALOGMESSAGE serves.
 * Wizards are not built (PROVISIONAL: nothing of ours makes one; PSH_WIZARD
 * is refused with -1).
 */

#include "comctl32.h"

#define SHEET_PAGES 16
#define SHEET_TITLE 64

#define PSP_DLGINDIRECT 0x0001UL
#define PSP_USETITLE 0x0008UL
#define PSP_USEREFPARENT 0x0040UL
#define PSP_USECALLBACK 0x0080UL
#define PSH_PROPTITLE 0x0001UL
#define PSH_PROPSHEETPAGE 0x0008UL
#define PSH_WIZARD 0x0020UL
#define PSH_USEPSTARTPAGE 0x0040UL
#define PSH_NOAPPLYNOW 0x0080UL
#define PSH_USECALLBACK 0x0100UL
#define PSH_HASHELP 0x0200UL
#define PSH_MODELESS 0x0400UL
#define PSCB_INITIALIZED 1
#define PSPCB_RELEASE 1
#define PSPCB_CREATE 2

#define PSN_SETACTIVE ((UINT) - 200)
#define PSN_KILLACTIVE ((UINT) - 201)
#define PSN_APPLY ((UINT) - 202)
#define PSN_RESET ((UINT) - 203)
#define PSNRET_INVALID 1
#define PSNRET_INVALID_NOCHANGEPAGE 2
#define TCN_SELCHANGE ((UINT) - 551)
#define TCN_SELCHANGING ((UINT) - 552)

#define PSM_SETCURSEL (WM_USER_SHEET + 101)
#define PSM_CHANGED (WM_USER_SHEET + 104)
#define PSM_RESTARTWINDOWS (WM_USER_SHEET + 105)
#define PSM_REBOOTSYSTEM (WM_USER_SHEET + 106)
#define PSM_CANCELTOCLOSE (WM_USER_SHEET + 107)
#define PSM_QUERYSIBLINGS (WM_USER_SHEET + 108)
#define PSM_UNCHANGED (WM_USER_SHEET + 109)
#define PSM_APPLY (WM_USER_SHEET + 110)
#define PSM_SETTITLEA (WM_USER_SHEET + 111)
#define PSM_PRESSBUTTON (WM_USER_SHEET + 113)
#define PSM_GETTABCONTROL (WM_USER_SHEET + 116)
#define PSM_ISDIALOGMESSAGE (WM_USER_SHEET + 117)
#define PSM_GETCURRENTPAGEHWND (WM_USER_SHEET + 118)
#define WM_USER_SHEET 0x0400U
#define PSBTN_OK 3
#define PSBTN_APPLYNOW 4
#define PSBTN_CANCEL 5
#define ID_PSRESTARTWINDOWS 0x2
#define ID_PSREBOOTSYSTEM 0x3

#define TCM_INSERTITEMA (0x1300U + 7)
#define TCM_SETCURSEL (0x1300U + 12)
#define TCM_GETCURSEL (0x1300U + 11)
#define TCIF_TEXT 0x0001U

#define ID_TABS 12320
#define ID_APPLY 12321
#define ID_HELP 9
#define IDOK_SHEET 1
#define IDCANCEL_SHEET 2

/* Windows 95's sheet (SHOTSDP DP01: 0x94C820C4 less WS_VISIBLE until it is shown, 0x00010501). */
#define SHEET_STYLE 0x84C820C4UL
#define SHEET_EX_STYLE 0x00010501UL
#define PAGE_KEEP_STYLE 0x0000FFFFUL
#define PAGE_STYLE 0x40010404UL
#define TABS_STYLE 0x54030200UL
#define OK_STYLE 0x50030001UL
#define CANCEL_STYLE 0x50010000UL
#define APPLY_STYLE 0x58010000UL
#define HELP_STYLE 0x40030000UL
#define WS_VISIBLE_STYLE 0x10000000UL

#define TABS_LEFT 6
#define TABS_TOP 7
#define TABS_WIDER 8
#define TABS_TALLER 26
#define PAGE_LEFT 10
#define PAGE_TOP 29
#define BUTTON_WIDTH 75
#define BUTTON_HEIGHT 23
#define BUTTON_GAP 6
#define BUTTONS_BELOW 6
#define EDGE 6
#define BOTTOM_EDGE 7
/* The dialog frame and the caption Windows 95 gives a DS_MODALFRAME window. */
#define FRAME 3
#define CAPTION 19

#define WM_DESTROY 0x0002U
#define WM_CLOSE 0x0010U
#define WM_KEYDOWN 0x0100U
#define WM_INITDIALOG 0x0110U
#define WM_COMMAND 0x0111U
#define VK_TAB 0x09
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define DWL_MSGRESULT 0
#define DWL_USER 8
#define WS_EX_CONTROLPARENT 0x00010000UL
#define WS_EX_NOPARENTNOTIFY 0x00000004UL
#define SW_HIDE 0
#define SW_SHOW 5
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_NOSIZE 0x0001U
#define RT_DIALOG ((const char *) 5)
#define DLGTEMPLATEEX_SIGNATURE 0xFFFF0001UL

typedef struct
{
    DWORD dwSize;
    DWORD dwFlags;
    HINSTANCE hInstance;
    const char *pszTemplate;
    const char *pszIcon;
    const char *pszTitle;
    void *pfnDlgProc;
    LPARAM lParam;
    void *pfnCallback;
    UINT *pcRefParent;
} PROPSHEETPAGEA;

typedef struct
{
    DWORD dwSize;
    DWORD dwFlags;
    HWND hwndParent;
    HINSTANCE hInstance;
    const char *pszIcon;
    const char *pszCaption;
    UINT nPages;
    const char *pStartPage;
    const void *ppsp;
    void *pfnCallback;
} PROPSHEETHEADERA;

typedef struct
{
    NMHDR hdr;
    LPARAM lParam;
} PSHNOTIFY;

typedef UINT(WINAPI *PageCallback)(HWND hwnd, UINT message, PROPSHEETPAGEA *page);
typedef int(WINAPI *SheetCallback)(HWND hwnd, UINT message, LPARAM lparam);

typedef struct
{
    PROPSHEETPAGEA *page;
    HWND window;
    BOOL changed;
} SheetPage;

typedef struct
{
    HWND window;
    HWND tabs;
    HWND parent;
    DWORD flags;
    int count;
    int current;
    int start;
    BOOL ended;
    BOOL created_pages;
    int result;
    int restart;
    RECT page_rect;
    const char *caption;
    char title[SHEET_TITLE];
    SheetPage pages[SHEET_PAGES];
} Sheet;

/* A page's copy: its structure as given, its own size and at least Windows 95's 40 bytes. */
HANDLE WINAPI CreatePropertySheetPageA(const PROPSHEETPAGEA *given)
{
    DWORD size;
    PROPSHEETPAGEA *page;

    if (given == 0 || given->dwSize < sizeof(PROPSHEETPAGEA)) {
        return 0;
    }
    size = given->dwSize;
    page = (PROPSHEETPAGEA *) comctl32_alloc(size);
    if (page == 0) {
        return 0;
    }
    for (DWORD at = 0; at < size; at++) {
        ((char *) page)[at] = ((const char *) given)[at];
    }
    if ((page->dwFlags & PSP_USEREFPARENT) != 0 && page->pcRefParent != 0) {
        (*page->pcRefParent)++;
    }

    return (HANDLE) page;
}

HANDLE WINAPI CreatePropertySheetPage(const PROPSHEETPAGEA *given)
{
    return CreatePropertySheetPageA(given);
}

BOOL WINAPI DestroyPropertySheetPage(HANDLE handle)
{
    PROPSHEETPAGEA *page = (PROPSHEETPAGEA *) handle;

    if (page == 0) {
        return FALSE;
    }
    if ((page->dwFlags & PSP_USECALLBACK) != 0 && page->pfnCallback != 0) {
        ((PageCallback) page->pfnCallback)(0, PSPCB_RELEASE, page);
    }
    if ((page->dwFlags & PSP_USEREFPARENT) != 0 && page->pcRefParent != 0) {
        (*page->pcRefParent)--;
    }
    comctl32_free(page);

    return TRUE;
}

static void copy_text(char *to, const char *from, int size)
{
    int index = 0;

    for (; from != 0 && from[index] != '\0' && index < size - 1; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

/* The template a page's dialog is made from: given, or its module's dialog resource. */
static const BYTE *page_template(const PROPSHEETPAGEA *page)
{
    HANDLE found;
    HANDLE loaded;

    if ((page->dwFlags & PSP_DLGINDIRECT) != 0) {
        return (const BYTE *) page->pszTemplate;
    }
    found = FindResourceA(page->hInstance, page->pszTemplate, RT_DIALOG);
    loaded = found != 0 ? LoadResource(page->hInstance, found) : 0;

    return loaded != 0 ? (const BYTE *) LockResource(loaded) : 0;
}

/* A template's size and where its style is, for DLGTEMPLATE and DLGTEMPLATEEX alike. */
static int template_style_at(const BYTE *template)
{
    return *(const DWORD *) template == DLGTEMPLATEEX_SIGNATURE ? 12 : 0;
}

static void template_size(const BYTE *template, int *cx, int *cy)
{
    int at = *(const DWORD *) template == DLGTEMPLATEEX_SIGNATURE ? 22 : 14;

    *cx = *(const short *) (template + at);
    *cy = *(const short *) (template + at + 2);
}

/* After the class, the caption, in UTF-16, as a template keeps it: the page's title by default. */
static void template_caption(const BYTE *template, char *out, int size)
{
    const WORD *at =
        (const WORD *) (template +
                        (*(const DWORD *) template == DLGTEMPLATEEX_SIGNATURE ? 26 : 18));
    int length = 0;

    for (int field = 0; field < 2; field++) {
        if (*at == 0xFFFFU) {
            at += 2;
        } else {
            while (*at != 0) {
                at++;
            }
            at++;
        }
    }
    for (; *at != 0 && length < size - 1; at++) {
        out[length++] = *at < 0x80U ? (char) *at : '?';
    }
    out[length] = '\0';
}

static void page_title(const PROPSHEETPAGEA *page, const BYTE *template, char *out, int size)
{
    if ((page->dwFlags & PSP_USETITLE) != 0 && page->pszTitle != 0) {
        if (((DWORD) page->pszTitle >> 16) == 0) {
            out[0] = '\0';
            LoadStringA(page->hInstance, (UINT) (DWORD) page->pszTitle, out, size);
        } else {
            copy_text(out, page->pszTitle, size);
        }
        return;
    }
    if (template != 0) {
        template_caption(template, out, size);
    } else {
        out[0] = '\0';
    }
}

static Sheet *sheet_of(HWND window)
{
    return (Sheet *) GetWindowLongA(window, DWL_USER);
}

static LRESULT tell_page(const Sheet *sheet, int index, UINT code, LPARAM lparam)
{
    PSHNOTIFY notice;
    HWND page = sheet->pages[index].window;

    if (page == 0) {
        return 0;
    }
    notice.hdr.hwndFrom = sheet->window;
    notice.hdr.idFrom = 0;
    notice.hdr.code = code;
    notice.lParam = lparam;
    SetWindowLongA(page, DWL_MSGRESULT, 0);
    SendMessageA(page, WM_NOTIFY, 0, (LPARAM) &notice);

    return GetWindowLongA(page, DWL_MSGRESULT);
}

/* A page's dialog, made the first time it is shown, in the place every page has. */
static BOOL make_page(Sheet *sheet, int index)
{
    SheetPage *entry = &sheet->pages[index];
    PROPSHEETPAGEA *page = entry->page;
    const BYTE *template = page_template(page);
    BYTE *copy;
    DWORD size = 0;
    int style_at;

    if (entry->window != 0) {
        return TRUE;
    }
    if (template == 0) {
        return FALSE;
    }
    if ((page->dwFlags & PSP_USECALLBACK) != 0 && page->pfnCallback != 0 &&
        ((PageCallback) page->pfnCallback)(0, PSPCB_CREATE, page) == 0) {
        return FALSE;
    }
    /* The whole resource is copied: the style is rewritten in the copy. */
    if ((page->dwFlags & PSP_DLGINDIRECT) == 0) {
        HANDLE found = FindResourceA(page->hInstance, page->pszTemplate, RT_DIALOG);

        size = found != 0 ? SizeofResource(page->hInstance, found) : 0;
    }
    if (size == 0) {
        size = 4096;
    }
    copy = (BYTE *) comctl32_alloc(size);
    if (copy == 0) {
        return FALSE;
    }
    for (DWORD at = 0; at < size; at++) {
        copy[at] = template[at];
    }
    style_at = template_style_at(copy);
    *(DWORD *) (copy + style_at) =
        (*(const DWORD *) (copy + style_at) & PAGE_KEEP_STYLE & ~0x0080UL) | PAGE_STYLE;
    /* The sheet's own IsDialogMessageA goes through a page's controls and its buttons alike. */
    *(DWORD *) (copy + (style_at == 0 ? 4 : 8)) |= WS_EX_CONTROLPARENT;
    entry->window = CreateDialogIndirectParamA(page->hInstance, copy, sheet->window,
                                               (DLGPROC) page->pfnDlgProc, (LPARAM) page);
    comctl32_free(copy);
    if (entry->window == 0) {
        return FALSE;
    }
    /* On top of the sheet's other children, as Windows 95's pages are first among them. */
    SetWindowPos(entry->window, 0, sheet->page_rect.left, sheet->page_rect.top,
                 sheet->page_rect.right - sheet->page_rect.left,
                 sheet->page_rect.bottom - sheet->page_rect.top, SWP_NOACTIVATE);
    sheet->created_pages = TRUE;

    return TRUE;
}

static void show_page(Sheet *sheet, int index)
{
    int was = sheet->current;

    if (index < 0 || index >= sheet->count || !make_page(sheet, index)) {
        return;
    }
    sheet->current = index;
    SendMessageA(sheet->tabs, TCM_SETCURSEL, (WPARAM) index, 0);
    ShowWindow(sheet->pages[index].window, SW_SHOW);
    tell_page(sheet, index, PSN_SETACTIVE, 0);
    if (was >= 0 && was != index && sheet->pages[was].window != 0) {
        ShowWindow(sheet->pages[was].window, SW_HIDE);
    }
}

/* Leaving the current page: it may refuse, and the sheet stays. */
static BOOL page_lets_go(Sheet *sheet)
{
    return sheet->current < 0 || tell_page(sheet, sheet->current, PSN_KILLACTIVE, 0) == 0;
}

static void change_page(Sheet *sheet, int index)
{
    if (index == sheet->current || index < 0 || index >= sheet->count || !page_lets_go(sheet)) {
        return;
    }
    show_page(sheet, index);
}

static void update_apply(Sheet *sheet)
{
    BOOL any = FALSE;

    for (int index = 0; index < sheet->count; index++) {
        any = any || sheet->pages[index].changed;
    }
    EnableWindow(GetDlgItem(sheet->window, ID_APPLY), any);
}

/* Apply and OK: the current page lets go, then every page made applies; one may refuse. */
static BOOL apply_all(Sheet *sheet, BOOL closing)
{
    if (!page_lets_go(sheet)) {
        return FALSE;
    }
    for (int index = 0; index < sheet->count; index++) {
        LRESULT answer = tell_page(sheet, index, PSN_APPLY, closing);

        if (answer == PSNRET_INVALID_NOCHANGEPAGE) {
            return FALSE;
        }
        if (answer == PSNRET_INVALID) {
            show_page(sheet, index);
            return FALSE;
        }
    }
    for (int index = 0; index < sheet->count; index++) {
        sheet->pages[index].changed = FALSE;
    }
    update_apply(sheet);

    return TRUE;
}

static void end_sheet(Sheet *sheet, int result)
{
    sheet->ended = TRUE;
    sheet->result = result;
}

static int page_index(const Sheet *sheet, HWND window)
{
    for (int index = 0; index < sheet->count; index++) {
        if (sheet->pages[index].window == window) {
            return index;
        }
    }

    return -1;
}

static void place_controls(Sheet *sheet)
{
    int width = 0;
    int height = 0;
    RECT units;
    int client_width;
    int client_height;
    int tabs_height;
    int buttons_top;
    int right;
    int ids[4] = {ID_APPLY, IDCANCEL_SHEET, IDOK_SHEET, ID_HELP};

    for (int index = 0; index < sheet->count; index++) {
        const BYTE *template = page_template(sheet->pages[index].page);
        int cx = 0;
        int cy = 0;

        if (template != 0) {
            template_size(template, &cx, &cy);
        }
        width = cx > width ? cx : width;
        height = cy > height ? cy : height;
    }
    units.left = 0;
    units.top = 0;
    units.right = width;
    units.bottom = height;
    MapDialogRect(sheet->window, &units);
    tabs_height = units.bottom + TABS_TALLER;
    client_width = TABS_LEFT + units.right + TABS_WIDER + EDGE;
    client_height = TABS_TOP + tabs_height + BUTTONS_BELOW + BUTTON_HEIGHT + BOTTOM_EDGE;
    sheet->page_rect.left = PAGE_LEFT;
    sheet->page_rect.top = PAGE_TOP;
    sheet->page_rect.right = PAGE_LEFT + units.right;
    sheet->page_rect.bottom = PAGE_TOP + units.bottom;
    /* Its size alone: it stays where its template put it. */
    SetWindowPos(sheet->window, 0, 0, 0, client_width + 2 * FRAME,
                 client_height + 2 * FRAME + CAPTION, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
    SetWindowPos(sheet->tabs, 0, TABS_LEFT, TABS_TOP, units.right + TABS_WIDER, tabs_height,
                 SWP_NOZORDER | SWP_NOACTIVATE);

    /* From the right: Apply, Cancel, OK; Help in the next place, shown only with PSH_HASHELP. */
    buttons_top = TABS_TOP + tabs_height + BUTTONS_BELOW;
    right = client_width - EDGE;
    if ((sheet->flags & PSH_HASHELP) != 0) {
        right -= BUTTON_WIDTH + BUTTON_GAP;
    }
    for (int at = 0; at < 3; at++) {
        HWND button = GetDlgItem(sheet->window, ids[at]);

        if (ids[at] == ID_APPLY && (sheet->flags & PSH_NOAPPLYNOW) != 0) {
            ShowWindow(button, SW_HIDE);
            continue;
        }
        SetWindowPos(button, 0, right - BUTTON_WIDTH, buttons_top, BUTTON_WIDTH, BUTTON_HEIGHT,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        right -= BUTTON_WIDTH + BUTTON_GAP;
    }
    SetWindowPos(GetDlgItem(sheet->window, ID_HELP), 0,
                 (sheet->flags & PSH_HASHELP) != 0 ? client_width - EDGE - BUTTON_WIDTH
                                                   : client_width,
                 buttons_top, BUTTON_WIDTH, BUTTON_HEIGHT, SWP_NOZORDER | SWP_NOACTIVATE);
    if ((sheet->flags & PSH_HASHELP) != 0) {
        ShowWindow(GetDlgItem(sheet->window, ID_HELP), SW_SHOW);
    }
}

static HWND make_child(Sheet *sheet, const char *class_name, const char *text, DWORD style, int id)
{
    HWND child = CreateWindowExA(WS_EX_NOPARENTNOTIFY, class_name, text, style, 0, 0, 0, 0,
                                 sheet->window, (HMENU) id, comctl32_instance, 0);

    SendMessageA(child, WM_SETFONT, (WPARAM) SendMessageA(sheet->window, WM_GETFONT, 0, 0), FALSE);

    return child;
}

static void make_sheet(Sheet *sheet)
{
    char text[SHEET_TITLE];
    int length = 0;

    /* PSH_PROPTITLE names the thing the sheet is of, as Windows 95's "Display Properties". */
    sheet->title[0] = '\0';
    if (sheet->caption != 0 && ((DWORD) sheet->caption >> 16) != 0) {
        copy_text(sheet->title, sheet->caption, SHEET_TITLE);
    }
    while (sheet->title[length] != '\0') {
        length++;
    }
    if ((sheet->flags & PSH_PROPTITLE) != 0) {
        copy_text(sheet->title + length, " Properties", SHEET_TITLE - length);
    }
    SetWindowTextA(sheet->window, sheet->title);

    /* The order Windows 95's sheet has its children in: the buttons, then the tab control under
     * them. */
    make_child(sheet, "Button", "OK", OK_STYLE, IDOK_SHEET);
    make_child(sheet, "Button", "Cancel", CANCEL_STYLE, IDCANCEL_SHEET);
    make_child(sheet, "Button", "&Apply", APPLY_STYLE, ID_APPLY);
    make_child(sheet, "Button", "Help", HELP_STYLE, ID_HELP);
    sheet->tabs = make_child(sheet, "SysTabControl32", "", TABS_STYLE, ID_TABS);
    for (int index = 0; index < sheet->count; index++) {
        struct
        {
            UINT mask;
            DWORD reserved1;
            DWORD reserved2;
            char *text;
            int size;
            int image;
            LPARAM data;
        } item = {TCIF_TEXT, 0, 0, text, SHEET_TITLE, -1, 0};

        page_title(sheet->pages[index].page, page_template(sheet->pages[index].page), text,
                   SHEET_TITLE);
        SendMessageA(sheet->tabs, TCM_INSERTITEMA, (WPARAM) index, (LPARAM) &item);
    }
    place_controls(sheet);
}

static BOOL command(Sheet *sheet, int id)
{
    switch (id) {
    case IDOK_SHEET:
        if (apply_all(sheet, TRUE)) {
            end_sheet(sheet, sheet->restart != 0 ? sheet->restart : 1);
        }
        return TRUE;
    case IDCANCEL_SHEET:
        for (int index = 0; index < sheet->count; index++) {
            tell_page(sheet, index, PSN_RESET, 0);
        }
        end_sheet(sheet, sheet->restart != 0 ? sheet->restart : 0);
        return TRUE;
    case ID_APPLY:
        apply_all(sheet, FALSE);
        return TRUE;
    }

    return FALSE;
}

static BOOL page_key(Sheet *sheet, const MSG *msg);

static LRESULT sheet_message(Sheet *sheet, UINT message, WPARAM wparam, LPARAM lparam)
{
    int index;

    switch (message) {
    case PSM_SETCURSEL:
        index = (int) wparam;
        if (lparam != 0) {
            for (index = 0; index < sheet->count; index++) {
                if ((LPARAM) sheet->pages[index].page == lparam) {
                    break;
                }
            }
        }
        if (index < 0 || index >= sheet->count) {
            return FALSE;
        }
        change_page(sheet, index);
        return sheet->current == index;
    case PSM_CHANGED:
    case PSM_UNCHANGED:
        index = page_index(sheet, (HWND) wparam);
        if (index >= 0) {
            sheet->pages[index].changed = message == PSM_CHANGED;
            update_apply(sheet);
        }
        return 0;
    case PSM_RESTARTWINDOWS:
        sheet->restart =
            sheet->restart == ID_PSREBOOTSYSTEM ? ID_PSREBOOTSYSTEM : ID_PSRESTARTWINDOWS;
        return 0;
    case PSM_REBOOTSYSTEM:
        sheet->restart = ID_PSREBOOTSYSTEM;
        return 0;
    case PSM_CANCELTOCLOSE:
        EnableWindow(GetDlgItem(sheet->window, IDCANCEL_SHEET), FALSE);
        SetWindowTextA(GetDlgItem(sheet->window, IDOK_SHEET), "Close");
        return 0;
    case PSM_QUERYSIBLINGS:
        for (index = 0; index < sheet->count; index++) {
            LRESULT answer =
                sheet->pages[index].window != 0
                    ? SendMessageA(sheet->pages[index].window, PSM_QUERYSIBLINGS, wparam, lparam)
                    : 0;

            if (answer != 0) {
                return answer;
            }
        }
        return 0;
    case PSM_APPLY:
        return apply_all(sheet, FALSE);
    case PSM_SETTITLEA:
        sheet->caption = (const char *) lparam;
        if ((wparam & PSH_PROPTITLE) != 0) {
            sheet->flags |= PSH_PROPTITLE;
        }
        make_sheet(sheet);
        return 0;
    case PSM_PRESSBUTTON:
        if (wparam == PSBTN_OK || wparam == PSBTN_APPLYNOW || wparam == PSBTN_CANCEL) {
            PostMessageA(sheet->window, WM_COMMAND,
                         wparam == PSBTN_OK ? IDOK_SHEET
                                            : (wparam == PSBTN_CANCEL ? IDCANCEL_SHEET : ID_APPLY),
                         0);
        }
        return 0;
    case PSM_GETTABCONTROL:
        return (LRESULT) sheet->tabs;
    case PSM_ISDIALOGMESSAGE: {
        MSG *msg = (MSG *) lparam;

        return page_key(sheet, msg) || IsDialogMessageA(sheet->window, msg);
    }
    case PSM_GETCURRENTPAGEHWND:
        /* A modeless sheet's owner ends it: it says it is done by naming no page (CX:934). */
        return sheet->current >= 0 && !sheet->ended ? (LRESULT) sheet->pages[sheet->current].window
                                                    : 0;
    }

    return 0;
}

static BOOL WINAPI sheet_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    Sheet *sheet = sheet_of(window);

    if (message == WM_INITDIALOG) {
        sheet = (Sheet *) lparam;
        sheet->window = window;
        SetWindowLongA(window, DWL_USER, (LONG) sheet);
        make_sheet(sheet);
        show_page(sheet, sheet->start);
        if (sheet->current >= 0) {
            SetFocus(GetNextDlgTabItem(sheet->pages[sheet->current].window, 0, FALSE));
        }
        return FALSE;
    }
    if (sheet == 0) {
        return FALSE;
    }
    if (message >= PSM_SETCURSEL && message <= PSM_GETCURRENTPAGEHWND) {
        SetWindowLongA(window, DWL_MSGRESULT, (LONG) sheet_message(sheet, message, wparam, lparam));
        return TRUE;
    }
    switch (message) {
    case WM_COMMAND:
        return command(sheet, LOWORD(wparam));
    case WM_CLOSE:
        return command(sheet, IDCANCEL_SHEET);
    case WM_NOTIFY: {
        const NMHDR *header = (const NMHDR *) lparam;

        if (header->hwndFrom == sheet->tabs && header->code == TCN_SELCHANGING) {
            SetWindowLongA(window, DWL_MSGRESULT, page_lets_go(sheet) ? FALSE : TRUE);
            return TRUE;
        }
        if (header->hwndFrom == sheet->tabs && header->code == TCN_SELCHANGE) {
            show_page(sheet, (int) SendMessageA(sheet->tabs, TCM_GETCURSEL, 0, 0));
            return TRUE;
        }
        return FALSE;
    }
    case WM_DESTROY:
        SetWindowLongA(window, DWL_USER, 0);
        return FALSE;
    }

    return FALSE;
}

/*
 * The sheet's own template: nothing in it, the children made at WM_INITDIALOG;
 * at 20,20 from its owner's client, as Windows 95's sheets are.
 */
static const WORD sheet_template[] = {
    (WORD) (SHEET_STYLE & 0xFFFFU),
    (WORD) (SHEET_STYLE >> 16),
    (WORD) (SHEET_EX_STYLE & 0xFFFFU),
    (WORD) (SHEET_EX_STYLE >> 16),
    0,
    20,
    20,
    100,
    100,
    0,
    0,
    0,
    8,
    'M',
    'S',
    ' ',
    'S',
    'a',
    'n',
    's',
    ' ',
    'S',
    'e',
    'r',
    'i',
    'f',
    0,
};

/* Ctrl+Tab and Ctrl+Shift+Tab move between the pages from anywhere in the sheet. */
static BOOL page_key(Sheet *sheet, const MSG *msg)
{
    if (msg->message != WM_KEYDOWN || msg->wParam != VK_TAB || GetKeyState(VK_CONTROL) >= 0 ||
        sheet->count < 2) {
        return FALSE;
    }
    change_page(sheet, (sheet->current + (GetKeyState(VK_SHIFT) < 0 ? sheet->count - 1 : 1)) %
                           sheet->count);

    return TRUE;
}

static void release_pages(Sheet *sheet, BOOL made_here)
{
    for (int index = 0; index < sheet->count; index++) {
        if (made_here) {
            DestroyPropertySheetPage((HANDLE) sheet->pages[index].page);
        }
    }
}

int WINAPI PropertySheetA(const PROPSHEETHEADERA *header)
{
    Sheet *sheet;
    MSG msg;
    int result;
    BOOL made_here;

    if (header == 0 || header->dwSize < sizeof(PROPSHEETHEADERA) ||
        (header->dwFlags & PSH_WIZARD) != 0 || header->nPages == 0 ||
        header->nPages > SHEET_PAGES) {
        return -1;
    }
    sheet = (Sheet *) comctl32_alloc(sizeof(Sheet));
    if (sheet == 0) {
        return -1;
    }
    sheet->flags = header->dwFlags;
    sheet->parent = header->hwndParent;
    sheet->caption = header->pszCaption;
    sheet->current = -1;
    sheet->count = (int) header->nPages;
    made_here = (header->dwFlags & PSH_PROPSHEETPAGE) != 0;
    for (int index = 0; index < sheet->count; index++) {
        if (made_here) {
            /* An array of structures, each as long as its own dwSize says. */
            const BYTE *at = (const BYTE *) header->ppsp;

            for (int before = 0; before < index; before++) {
                at += ((const PROPSHEETPAGEA *) at)->dwSize;
            }
            sheet->pages[index].page =
                (PROPSHEETPAGEA *) CreatePropertySheetPageA((const PROPSHEETPAGEA *) at);
        } else {
            sheet->pages[index].page = ((PROPSHEETPAGEA **) header->ppsp)[index];
        }
        if (sheet->pages[index].page == 0) {
            sheet->count = index;
            release_pages(sheet, made_here);
            comctl32_free(sheet);
            return -1;
        }
    }
    sheet->start = (header->dwFlags & PSH_USEPSTARTPAGE) == 0 &&
                           (DWORD) header->pStartPage < (DWORD) sheet->count
                       ? (int) (DWORD) header->pStartPage
                       : 0;

    if (CreateDialogIndirectParamA(comctl32_instance, sheet_template, sheet->parent,
                                   (DLGPROC) sheet_procedure, (LPARAM) sheet) == 0) {
        release_pages(sheet, made_here);
        comctl32_free(sheet);
        return -1;
    }
    if ((header->dwFlags & PSH_USECALLBACK) != 0 && header->pfnCallback != 0) {
        ((SheetCallback) header->pfnCallback)(sheet->window, PSCB_INITIALIZED, 0);
    }
    if ((header->dwFlags & PSH_MODELESS) != 0) {
        ShowWindow(sheet->window, SW_SHOW);
        return (int) sheet->window;
    }

    if (sheet->parent != 0) {
        EnableWindow(sheet->parent, FALSE);
    }
    ShowWindow(sheet->window, SW_SHOW);
    while (!sheet->ended && GetMessageA(&msg, 0, 0, 0)) {
        if (page_key(sheet, &msg) || IsDialogMessageA(sheet->window, &msg)) {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    if (!sheet->ended) {
        PostQuitMessage((int) msg.wParam);
    }
    if (sheet->parent != 0) {
        EnableWindow(sheet->parent, TRUE);
    }
    result = sheet->result;
    DestroyWindow(sheet->window);
    release_pages(sheet, made_here);
    comctl32_free(sheet);

    return result;
}

int WINAPI PropertySheet(const PROPSHEETHEADERA *header)
{
    return PropertySheetA(header);
}
