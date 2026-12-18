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
 * SysTabControl32 as a property sheet shows it (ADR-407; V1's DP01, its
 * pixels): one row of tabs from 2 pixels in, each as wide as its text and 6
 * pixels either side, from 2 pixels down to the display area's border 20
 * pixels down; the current tab 2 pixels wider either side and taller, drawn
 * last over its neighbours and open into the area below, its text 2 pixels
 * higher; white and light edges at the left and top, the corners cut, grey
 * and black at the right; the area raised the same way. A press on a tab
 * asks the parent with TCN_SELCHANGING, then says TCN_SELCHANGE; the arrow
 * keys move the same way. The images, buttons and several rows of
 * Windows 95's control are not built (PROVISIONAL: nothing of ours uses them).
 */

#include "comctl32.h"

#define TAB_ITEMS 16
#define TAB_TEXT 64
#define TAB_LEFT 2
#define TAB_TOP 2
#define TAB_PADDING 6
#define TAB_GROW 2
/* From the row's top to the display area's border, for MS Sans Serif 8: 13 pixels of text. */
#define TAB_ROW_MORE 5
#define TAB_TEXT_DOWN 3
#define TAB_AREA_INSET 4
#define TAB_AREA_BELOW 2

#define TCM_FIRST 0x1300U
#define TCM_GETITEMCOUNT (TCM_FIRST + 4)
#define TCM_GETITEMA (TCM_FIRST + 5)
#define TCM_SETITEMA (TCM_FIRST + 6)
#define TCM_INSERTITEMA (TCM_FIRST + 7)
#define TCM_DELETEITEM (TCM_FIRST + 8)
#define TCM_DELETEALLITEMS (TCM_FIRST + 9)
#define TCM_GETITEMRECT (TCM_FIRST + 10)
#define TCM_GETCURSEL (TCM_FIRST + 11)
#define TCM_SETCURSEL (TCM_FIRST + 12)
#define TCM_HITTEST (TCM_FIRST + 13)
#define TCM_ADJUSTRECT (TCM_FIRST + 40)
#define TCM_GETROWCOUNT (TCM_FIRST + 44)
#define TCM_GETCURFOCUS (TCM_FIRST + 47)
#define TCM_SETCURFOCUS (TCM_FIRST + 48)
#define TCIF_TEXT 0x0001U
#define TCIF_PARAM 0x0008U
#define TCN_SELCHANGE ((UINT) - 551)
#define TCN_SELCHANGING ((UINT) - 552)
#define WM_CREATE 0x0001U
#define WM_DESTROY 0x0002U
#define WM_SETFOCUS 0x0007U
#define WM_KILLFOCUS 0x0008U
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_GETDLGCODE 0x0087U
#define WM_KEYDOWN 0x0100U
#define WM_LBUTTONDOWN 0x0201U
#define DLGC_WANTARROWS 0x0001U
#define VK_LEFT 0x25
#define VK_RIGHT 0x27
#define TRANSPARENT 1

typedef struct
{
    UINT mask;
    DWORD lpReserved1;
    DWORD lpReserved2;
    char *pszText;
    int cchTextMax;
    int iImage;
    LPARAM lParam;
} TCITEMA;

typedef struct
{
    POINT pt;
    UINT flags;
} TCHITTESTINFO;

typedef struct
{
    char text[TAB_TEXT];
    LPARAM data;
} TabItem;

typedef struct
{
    HWND window;
    HGDIOBJ font;
    int count;
    int current;
    BOOL focused;
    TabItem items[TAB_ITEMS];
} Tabs;

static Tabs *tabs_of(HWND window)
{
    return (Tabs *) GetWindowLongA(window, 0);
}

static void copy_text(char *to, const char *from, int size)
{
    int index = 0;

    for (; from != 0 && from[index] != '\0' && index < size - 1; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

/* The font's text height and an item's text width, in the control's own font. */
static SIZE text_size(const Tabs *tabs, const char *text)
{
    HDC dc = GetDC(tabs->window);
    HGDIOBJ old = SelectObject(dc, tabs->font != 0 ? tabs->font : GetStockObject(17));
    SIZE size = {0, 0};

    GetTextExtentPoint32A(dc, text[0] != '\0' ? text : " ", text[0] != '\0' ? text_length(text) : 1,
                          &size);
    if (text[0] == '\0') {
        size.cx = 0;
    }
    SelectObject(dc, old);
    ReleaseDC(tabs->window, dc);

    return size;
}

static int row_bottom(const Tabs *tabs)
{
    return TAB_TOP + text_size(tabs, "").cy + TAB_ROW_MORE;
}

/* An item's own place, not grown for being the current one: they touch end to end. */
static RECT item_rect(const Tabs *tabs, int index)
{
    RECT rect;
    int left = TAB_LEFT;

    for (int before = 0; before < index; before++) {
        left += text_size(tabs, tabs->items[before].text).cx + 2 * TAB_PADDING;
    }
    rect.left = left;
    rect.top = TAB_TOP;
    rect.right = left + text_size(tabs, tabs->items[index].text).cx + 2 * TAB_PADDING;
    rect.bottom = row_bottom(tabs);

    return rect;
}

static int hit(const Tabs *tabs, int x, int y)
{
    for (int index = 0; index < tabs->count; index++) {
        RECT rect = item_rect(tabs, index);

        if (index == tabs->current) {
            rect.left -= TAB_GROW;
            rect.right += TAB_GROW;
            rect.top -= TAB_GROW;
        }
        if (x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom) {
            return index;
        }
    }

    return -1;
}

/*
 * One tab from @p left to @p right (both drawn) and from @p top down to
 * @p bottom (drawn): a white then a light line at its left and top, the
 * corners cut by a pixel, a grey then a black line at its right.
 */
static void draw_tab(HDC dc, int left, int right, int top, int bottom)
{
    comctl32_fill(dc, left + 2, top + 2, right - 1, bottom + 1, COLOR_3DFACE);
    comctl32_fill(dc, left + 2, top, right - 1, top + 1, COLOR_3DHILIGHT);
    comctl32_fill(dc, left + 1, top + 1, left + 2, top + 2, COLOR_3DHILIGHT);
    comctl32_fill(dc, left + 2, top + 1, right - 1, top + 2, COLOR_3DLIGHT);
    comctl32_fill(dc, right - 1, top + 1, right, top + 2, COLOR_3DDKSHADOW);
    comctl32_fill(dc, left, top + 2, left + 1, bottom + 1, COLOR_3DHILIGHT);
    comctl32_fill(dc, left + 1, top + 2, left + 2, bottom + 1, COLOR_3DLIGHT);
    comctl32_fill(dc, right - 1, top + 2, right, bottom + 1, COLOR_3DSHADOW);
    comctl32_fill(dc, right, top + 2, right + 1, bottom + 1, COLOR_3DDKSHADOW);
}

static void draw_text(const Tabs *tabs, HDC dc, int index, int top)
{
    RECT rect = item_rect(tabs, index);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    TextOutA(dc, rect.left + TAB_PADDING, top + TAB_TEXT_DOWN, tabs->items[index].text,
             text_length(tabs->items[index].text));
}

static void paint(Tabs *tabs)
{
    PAINTSTRUCT ps;
    RECT client;
    HDC dc = BeginPaint(tabs->window, &ps);
    HGDIOBJ old = SelectObject(dc, tabs->font != 0 ? tabs->font : GetStockObject(17));
    int area = row_bottom(tabs);

    GetClientRect(tabs->window, &client);
    comctl32_fill(dc, client.left, client.top, client.right, area, COLOR_3DFACE);

    /* The display area, raised: white and light at its top and left, grey and black at the others.
     */
    comctl32_fill(dc, 0, area, client.right - 1, area + 1, COLOR_3DHILIGHT);
    comctl32_fill(dc, 0, area, 1, client.bottom - 1, COLOR_3DHILIGHT);
    comctl32_fill(dc, 1, area + 1, client.right - 2, area + 2, COLOR_3DLIGHT);
    comctl32_fill(dc, 1, area + 1, 2, client.bottom - 2, COLOR_3DLIGHT);
    comctl32_fill(dc, client.right - 2, area + 1, client.right - 1, client.bottom - 1,
                  COLOR_3DSHADOW);
    comctl32_fill(dc, 1, client.bottom - 2, client.right - 1, client.bottom - 1, COLOR_3DSHADOW);
    comctl32_fill(dc, client.right - 1, area, client.right, client.bottom, COLOR_3DDKSHADOW);
    comctl32_fill(dc, 0, client.bottom - 1, client.right, client.bottom, COLOR_3DDKSHADOW);

    for (int index = 0; index < tabs->count; index++) {
        RECT rect = item_rect(tabs, index);

        if (index == tabs->current) {
            continue;
        }
        draw_tab(dc, rect.left, rect.right - 1, rect.top, area - 1);
        draw_text(tabs, dc, index, rect.top);
    }
    if (tabs->current >= 0 && tabs->current < tabs->count) {
        RECT rect = item_rect(tabs, tabs->current);
        int left = rect.left - TAB_GROW;
        int right = rect.right - 1 + TAB_GROW;

        /* Open into the area: its sides through the area's border, its face over the light line. */
        draw_tab(dc, left, right, rect.top - TAB_GROW, area);
        comctl32_fill(dc, left + 2, area + 1, right + 1, area + 2, COLOR_3DFACE);
        draw_text(tabs, dc, tabs->current, rect.top - TAB_GROW);
        if (tabs->focused) {
            RECT focus = {rect.left + TAB_PADDING - 2, rect.top - TAB_GROW + 2,
                          rect.right - TAB_PADDING + 2, area - 2};

            DrawFocusRect(dc, &focus);
        }
    }
    SelectObject(dc, old);
    EndPaint(tabs->window, &ps);
}

/* The current tab moved to @p index, the parent asked first and told after. */
static void choose(Tabs *tabs, int index)
{
    if (index < 0 || index >= tabs->count || index == tabs->current) {
        return;
    }
    if (comctl32_notify(tabs->window, TCN_SELCHANGING) != 0) {
        return;
    }
    tabs->current = index;
    InvalidateRect(tabs->window, 0, TRUE);
    comctl32_notify(tabs->window, TCN_SELCHANGE);
}

static LRESULT item_message(Tabs *tabs, UINT message, WPARAM wparam, LPARAM lparam)
{
    int index = (int) wparam;
    TCITEMA *item = (TCITEMA *) lparam;

    switch (message) {
    case TCM_GETITEMCOUNT:
        return tabs->count;
    case TCM_GETITEMA:
        if (index < 0 || index >= tabs->count || item == 0) {
            return FALSE;
        }
        if ((item->mask & TCIF_TEXT) != 0 && item->pszText != 0 && item->cchTextMax > 0) {
            copy_text(item->pszText, tabs->items[index].text, item->cchTextMax);
        }
        if ((item->mask & TCIF_PARAM) != 0) {
            item->lParam = tabs->items[index].data;
        }
        return TRUE;
    case TCM_SETITEMA:
        if (index < 0 || index >= tabs->count || item == 0) {
            return FALSE;
        }
        if ((item->mask & TCIF_TEXT) != 0) {
            copy_text(tabs->items[index].text, item->pszText, TAB_TEXT);
        }
        if ((item->mask & TCIF_PARAM) != 0) {
            tabs->items[index].data = item->lParam;
        }
        InvalidateRect(tabs->window, 0, TRUE);
        return TRUE;
    case TCM_INSERTITEMA:
        if (item == 0 || tabs->count == TAB_ITEMS || index < 0) {
            return -1;
        }
        if (index > tabs->count) {
            index = tabs->count;
        }
        for (int at = tabs->count; at > index; at--) {
            copy_text(tabs->items[at].text, tabs->items[at - 1].text, TAB_TEXT);
            tabs->items[at].data = tabs->items[at - 1].data;
        }
        copy_text(tabs->items[index].text, (item->mask & TCIF_TEXT) != 0 ? item->pszText : "",
                  TAB_TEXT);
        tabs->items[index].data = (item->mask & TCIF_PARAM) != 0 ? item->lParam : 0;
        tabs->count++;
        if (tabs->current < 0) {
            tabs->current = 0;
        } else if (index <= tabs->current) {
            tabs->current++;
        }
        InvalidateRect(tabs->window, 0, TRUE);
        return index;
    case TCM_DELETEITEM:
        if (index < 0 || index >= tabs->count) {
            return FALSE;
        }
        for (int at = index; at + 1 < tabs->count; at++) {
            copy_text(tabs->items[at].text, tabs->items[at + 1].text, TAB_TEXT);
            tabs->items[at].data = tabs->items[at + 1].data;
        }
        tabs->count--;
        if (tabs->current >= tabs->count || (index < tabs->current)) {
            tabs->current = tabs->current > 0 ? tabs->current - 1 : (tabs->count > 0 ? 0 : -1);
        }
        InvalidateRect(tabs->window, 0, TRUE);
        return TRUE;
    case TCM_DELETEALLITEMS:
        tabs->count = 0;
        tabs->current = -1;
        InvalidateRect(tabs->window, 0, TRUE);
        return TRUE;
    }

    return 0;
}

static LRESULT place_message(Tabs *tabs, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case TCM_GETITEMRECT: {
        RECT *rect = (RECT *) lparam;

        if ((int) wparam < 0 || (int) wparam >= tabs->count || rect == 0) {
            return FALSE;
        }
        *rect = item_rect(tabs, (int) wparam);
        return TRUE;
    }
    case TCM_GETCURSEL:
        return tabs->current;
    case TCM_SETCURSEL: {
        int was = tabs->current;

        if ((int) wparam < 0 || (int) wparam >= tabs->count) {
            return -1;
        }
        tabs->current = (int) wparam;
        if (was != tabs->current) {
            InvalidateRect(tabs->window, 0, TRUE);
            UpdateWindow(tabs->window);
        }
        return was;
    }
    case TCM_HITTEST: {
        TCHITTESTINFO *info = (TCHITTESTINFO *) lparam;

        return info != 0 ? hit(tabs, info->pt.x, info->pt.y) : -1;
    }
    case TCM_ADJUSTRECT: {
        /* The display area inside the control's rectangle, or the control's around an area. */
        RECT *rect = (RECT *) lparam;
        int below = row_bottom(tabs) + TAB_AREA_BELOW;

        if (rect == 0) {
            return 0;
        }
        if (wparam != 0) {
            rect->left -= TAB_AREA_INSET;
            rect->top -= below;
            rect->right += TAB_AREA_INSET;
            rect->bottom += TAB_AREA_INSET;
        } else {
            rect->left += TAB_AREA_INSET;
            rect->top += below;
            rect->right -= TAB_AREA_INSET;
            rect->bottom -= TAB_AREA_INSET;
        }
        return 0;
    }
    case TCM_GETROWCOUNT:
        return 1;
    case TCM_GETCURFOCUS:
        return tabs->current;
    case TCM_SETCURFOCUS:
        choose(tabs, (int) wparam);
        return 0;
    }

    return 0;
}

static LRESULT WINAPI tab_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    Tabs *tabs = tabs_of(window);

    if (message == WM_CREATE) {
        tabs = (Tabs *) comctl32_alloc(sizeof(Tabs));
        if (tabs == 0) {
            return -1;
        }
        tabs->window = window;
        tabs->current = -1;
        SetWindowLongA(window, 0, (LONG) tabs);
        return 0;
    }
    if (tabs == 0) {
        return DefWindowProcA(window, message, wparam, lparam);
    }
    if (message >= TCM_GETITEMCOUNT && message <= TCM_DELETEALLITEMS) {
        return item_message(tabs, message, wparam, lparam);
    }
    if ((message >= TCM_GETITEMRECT && message <= TCM_HITTEST) || message == TCM_ADJUSTRECT ||
        message == TCM_GETROWCOUNT || message == TCM_GETCURFOCUS || message == TCM_SETCURFOCUS) {
        return place_message(tabs, message, wparam, lparam);
    }

    switch (message) {
    case WM_DESTROY:
        SetWindowLongA(window, 0, 0);
        comctl32_free(tabs);
        return 0;
    case WM_SETFONT:
        tabs->font = (HGDIOBJ) wparam;
        if (lparam != 0) {
            InvalidateRect(window, 0, TRUE);
        }
        return 0;
    case WM_GETFONT:
        return (LRESULT) tabs->font;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(tabs);
        return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        tabs->focused = message == WM_SETFOCUS;
        InvalidateRect(window, 0, FALSE);
        return 0;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_KEYDOWN:
        if (wparam == VK_LEFT) {
            choose(tabs, tabs->current - 1);
        } else if (wparam == VK_RIGHT) {
            choose(tabs, tabs->current + 1);
        }
        return 0;
    case WM_LBUTTONDOWN:
        choose(tabs, hit(tabs, (short) LOWORD(lparam), (short) HIWORD(lparam)));
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

BOOL comctl32_register_tabs(void)
{
    WNDCLASSA tab_class;

    for (unsigned long at = 0; at < sizeof(tab_class); at++) {
        ((char *) &tab_class)[at] = 0;
    }
    tab_class.style = CS_GLOBALCLASS;
    tab_class.lpfnWndProc = tab_procedure;
    tab_class.cbWndExtra = sizeof(LONG);
    tab_class.hInstance = comctl32_instance;
    tab_class.hCursor = LoadCursorA(0, IDC_ARROW);
    tab_class.lpszClassName = "SysTabControl32";

    return RegisterClassA(&tab_class) != 0;
}
