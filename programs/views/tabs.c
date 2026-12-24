/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's code, not kernel code. It is
 * built by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

/*
 * SysTabControl32 as Explorer's task band uses it (run 9's SHOTSA, A01-A05;
 * 0x5400A700: buttons, owner-drawn, fixed width, never the focus): a row of
 * buttons, floor(width / n) - 3 pixels wide and at most 160, 3 apart (511
 * wide: 6, 13 and 17 buttons in SHOTSA, 4 in run 11's SHOTSW20, at 124),
 * as high as the control, in the order they were inserted. The parent draws
 * each from WM_DRAWITEM, the current one selected. A press on a button makes
 * it the current one and says so with TCN_SELCHANGE, or with NM_CLICK when
 * it already was; a right press says NM_RCLICK. TCM_HITTEST finds the button
 * under a point.
 */

#include "views.h"

#define TAB_CONTROLS 4
#define TAB_ITEMS 32
#define TAB_TEXT 128
#define TAB_GAP 3
#define TAB_WIDTH_MAX 160
#define WINDOW_TAB_SLOT 0

#define WM_CREATE 0x0001U
#define WM_RBUTTONDOWN 0x0204U
#define WM_RBUTTONUP 0x0205U
#define ODT_TAB 101U
#define ODA_DRAWENTIRE 0x0001U

typedef struct
{
    char text[TAB_TEXT];
    LPARAM data;
} TabItem;

typedef struct
{
    HWND window;
    int count;
    int current;
    int pressed;
    TabItem items[TAB_ITEMS];
} TabControl;

static TabControl tabs[TAB_CONTROLS];

static TabControl *tabs_of(HWND window)
{
    LONG slot = GetWindowLongA(window, WINDOW_TAB_SLOT);

    return slot > 0 && slot <= TAB_CONTROLS && tabs[slot - 1].window == window ? &tabs[slot - 1]
                                                                               : 0;
}

static void copy_text(char *to, const char *from, int size)
{
    int index = 0;

    for (; from != 0 && from[index] != '\0' && index < size - 1; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

/* An item put in another's place field by field: copying it whole calls memcpy, which no program links. */
static void move_item(TabItem *to, const TabItem *from)
{
    copy_text(to->text, from->text, TAB_TEXT);
    to->data = from->data;
}

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

/* Every button the same width, as many as share the row, none wider than 160 (SHOTSA). */
static int button_width(const TabControl *control)
{
    RECT client;
    int width;

    GetClientRect(control->window, &client);
    if (control->count == 0) {
        return TAB_WIDTH_MAX;
    }
    width = (client.right - client.left) / control->count - TAB_GAP;

    return width < TAB_WIDTH_MAX ? width : TAB_WIDTH_MAX;
}

static RECT item_rect(const TabControl *control, int index)
{
    RECT client;
    RECT rect;
    int width = button_width(control);

    GetClientRect(control->window, &client);
    rect.left = index * (width + TAB_GAP);
    rect.top = 0;
    rect.right = rect.left + width;
    rect.bottom = client.bottom;

    return rect;
}

static int hit(const TabControl *control, int x, int y)
{
    for (int index = 0; index < control->count; index++) {
        RECT rect = item_rect(control, index);

        if (x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom) {
            return index;
        }
    }

    return -1;
}

static void notify(const TabControl *control, UINT code)
{
    NMHDR header;

    header.hwndFrom = control->window;
    header.idFrom = (UINT) GetDlgCtrlID(control->window);
    header.code = code;
    SendMessageA(GetParent(control->window), WM_NOTIFY, header.idFrom, (LPARAM) &header);
}

static void paint(TabControl *control)
{
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(control->window, &paint);
    HWND parent = GetParent(control->window);

    FillRect(dc, &paint.rcPaint, GetSysColorBrush(15));
    for (int index = 0; index < control->count; index++) {
        DRAWITEMSTRUCT draw;

        draw.CtlType = ODT_TAB;
        draw.CtlID = (UINT) GetDlgCtrlID(control->window);
        draw.itemID = (UINT) index;
        draw.itemAction = ODA_DRAWENTIRE;
        draw.itemState = index == control->current ? ODS_SELECTED : 0;
        draw.hwndItem = control->window;
        draw.hDC = dc;
        draw.rcItem = item_rect(control, index);
        draw.itemData = (DWORD) control->items[index].data;
        SendMessageA(parent, WM_DRAWITEM, draw.CtlID, (LPARAM) &draw);
    }
    EndPaint(control->window, &paint);
}

/* TC_ITEM: mask, two reserved words, pszText, cchTextMax, iImage, lParam. */
static void take_item(TabItem *item, const DWORD *words)
{
    if ((words[0] & TCIF_TEXT) != 0) {
        copy_text(item->text, (const char *) words[3], TAB_TEXT);
    }
    if ((words[0] & TCIF_PARAM) != 0) {
        item->data = (LPARAM) words[6];
    }
}

static LRESULT answer(TabControl *control, UINT message, WPARAM wparam, LPARAM lparam)
{
    int index = (int) wparam;
    DWORD *words = (DWORD *) lparam;

    switch (message) {
    case TCM_GETITEMCOUNT:
        return control->count;
    case TCM_GETITEMA:
        if (index < 0 || index >= control->count || words == 0) {
            return FALSE;
        }
        if ((words[0] & TCIF_TEXT) != 0 && words[3] != 0 && (int) words[4] > 0) {
            copy_text((char *) words[3], control->items[index].text, (int) words[4]);
        }
        if ((words[0] & TCIF_PARAM) != 0) {
            words[6] = (DWORD) control->items[index].data;
        }
        return TRUE;
    case TCM_SETITEMA:
        if (index < 0 || index >= control->count || words == 0) {
            return FALSE;
        }
        take_item(&control->items[index], words);
        InvalidateRect(control->window, 0, TRUE);
        return TRUE;
    case TCM_INSERTITEMA:
        if (control->count >= TAB_ITEMS || words == 0) {
            return -1;
        }
        if (index < 0 || index > control->count) {
            index = control->count;
        }
        for (int moved = control->count; moved > index; moved--) {
            move_item(&control->items[moved], &control->items[moved - 1]);
        }
        control->items[index].text[0] = '\0';
        control->items[index].data = 0;
        take_item(&control->items[index], words);
        control->count++;
        if (control->current >= index) {
            control->current++;
        }
        InvalidateRect(control->window, 0, TRUE);
        return index;
    case TCM_DELETEITEM:
        if (index < 0 || index >= control->count) {
            return FALSE;
        }
        for (int moved = index; moved < control->count - 1; moved++) {
            move_item(&control->items[moved], &control->items[moved + 1]);
        }
        control->count--;
        if (control->current == index) {
            control->current = -1;
        } else if (control->current > index) {
            control->current--;
        }
        InvalidateRect(control->window, 0, TRUE);
        return TRUE;
    case TCM_DELETEALLITEMS:
        control->count = 0;
        control->current = -1;
        InvalidateRect(control->window, 0, TRUE);
        return TRUE;
    case TCM_GETITEMRECT:
        if (index < 0 || index >= control->count || words == 0) {
            return FALSE;
        }
        *(RECT *) lparam = item_rect(control, index);
        return TRUE;
    case TCM_GETCURSEL:
        return control->current;
    case TCM_SETCURSEL: {
        int previous = control->current;

        control->current = index >= 0 && index < control->count ? index : -1;
        if (previous != control->current) {
            InvalidateRect(control->window, 0, TRUE);
        }
        return previous;
    }
    case TCM_HITTEST: {
        /* TC_HITTESTINFO: the point, then the flags written. */
        const POINT *point = (const POINT *) lparam;

        return point != 0 ? hit(control, (int) point->x, (int) point->y) : -1;
    }
    default:
        return DefWindowProcA(control->window, message, wparam, lparam);
    }
}

static LRESULT WINAPI tab_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    TabControl *control = tabs_of(window);

    if (message == WM_CREATE) {
        for (int slot = 0; slot < TAB_CONTROLS; slot++) {
            if (tabs[slot].window == 0) {
                tabs[slot].window = window;
                tabs[slot].count = 0;
                tabs[slot].current = -1;
                SetWindowLongA(window, WINDOW_TAB_SLOT, slot + 1);
                return 0;
            }
        }
        return -1;
    }
    if (control == 0) {
        return DefWindowProcA(window, message, wparam, lparam);
    }

    switch (message) {
    case WM_DESTROY:
        control->window = 0;
        return 0;
    case WM_SIZE:
        InvalidateRect(window, 0, TRUE);
        return 0;
    case WM_PAINT:
        paint(control);
        return 0;
    case WM_LBUTTONDOWN: {
        int index = hit(control, (short) (lparam & 0xFFFF), (short) ((lparam >> 16) & 0xFFFF));

        if (index < 0) {
            return 0;
        }
        if (index == control->current) {
            notify(control, NM_CLICK);
            return 0;
        }
        control->current = index;
        InvalidateRect(window, 0, TRUE);
        notify(control, TCN_SELCHANGE);
        return 0;
    }
    case WM_RBUTTONUP:
        notify(control, NM_RCLICK);
        return 0;
    default:
        if (message >= TCM_GETITEMCOUNT && message <= TCM_HITTEST) {
            return answer(control, message, wparam, lparam);
        }
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

BOOL views_register_tabs(HINSTANCE instance)
{
    WNDCLASSA tab_class;
    char *fill = (char *) &tab_class;

    for (unsigned index = 0; index < sizeof(tab_class); index++) {
        fill[index] = 0;
    }
    tab_class.lpfnWndProc = tab_procedure;
    tab_class.cbWndExtra = 4;
    tab_class.hInstance = instance;
    tab_class.hCursor = LoadCursorA(0, IDC_ARROW);
    tab_class.lpszClassName = "SysTabControl32";

    return RegisterClassA(&tab_class) != 0;
}

int tabs_item_text(HWND window, int item, char *text, int size)
{
    TabControl *control = tabs_of(window);

    if (control == 0 || item < 0 || item >= control->count || size <= 0) {
        return 0;
    }
    copy_text(text, control->items[item].text, size);

    return text_length(text);
}
