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
 * SysHeader32, as a folder window's details view showed it (SW4:134-138,
 * 233-241, 324-328, 390-394; SW13:182-185): a row 17 high of columns side by
 * side, each a raised face with its text; a click on a column tells its
 * owner HDN_ITEMCLICKA, which sorts by it; a press on a divider drags the
 * column on its left to a new width, told as HDN_BEGINTRACKA, HDN_TRACKA and
 * HDN_ENDTRACKA, and a double click there HDN_DIVIDERDBLCLICKA, which the
 * owner answers by fitting the column. Nothing on the header shows a sort.
 */

#include "views.h"

#define HEADER_ITEMS 8
#define HEADER_TEXT 32
#define WINDOW_HEADER_STATE 0
/* Its height (SW13:225: the first row at 17). */
#define HEADER_HEIGHT 17
/* How near a divider a press takes it rather than the column (PROVISIONAL: unmeasured). */
#define DIVIDER_REACH 4
/* The text's inset from a column's left (PROVISIONAL: unmeasured). */
#define TEXT_INSET 6

#define COLOR_BTNFACE 15
#define WM_CREATE 0x0001U
#define WM_ERASEBKGND 0x0014U
#define WM_LBUTTONDBLCLK 0x0203U
#define WM_MOUSEMOVE 0x0200U
#define WM_SETCURSOR 0x0020U
#define HTCLIENT 1
#define IDC_SIZEWE MAKEINTRESOURCEA(32644)
#define WM_LBUTTONUP 0x0202U
#define WM_CAPTURECHANGED 0x0215U
#define DT_SINGLELINE 0x0020U
#define DT_VCENTER 0x0004U
#define DT_END_ELLIPSIS 0x8000U
#define DT_NOPREFIX 0x0800U

typedef struct
{
    int width;
    int format;
    LPARAM data;
    char text[HEADER_TEXT];
} HeaderItem;

typedef struct
{
    HWND window;
    int count;
    HeaderItem items[HEADER_ITEMS];
    /* The column whose right divider is held, or -1, and where the press was. */
    int tracking;
    int track_from;
    int width_from;
    /* The column pressed, or -1. */
    int pressed;
} Header;

/* Each header's state is its own, in the process heap, found through its window. */
static Header *header_of(HWND window)
{
    Header *header = (Header *) GetWindowLongA(window, WINDOW_HEADER_STATE);

    return header != 0 && header->window == window ? header : 0;
}

static void copy_text(char *to, const char *from, int size)
{
    int index = 0;

    for (; from != 0 && from[index] != '\0' && index < size - 1; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

/* The left of column @p index. */
static int left_of(const Header *header, int index)
{
    int left = 0;

    for (int column = 0; column < index; column++) {
        left += header->items[column].width;
    }

    return left;
}

static int notify(Header *header, UINT code, int item, int button, HD_ITEM *changed)
{
    NMHEADER told;

    told.hdr.hwndFrom = header->window;
    told.hdr.idFrom = (UINT) GetDlgCtrlID(header->window);
    told.hdr.code = code;
    told.iItem = item;
    told.iButton = button;
    told.pitem = changed;

    return (int) SendMessageA(GetParent(header->window), WM_NOTIFY, told.hdr.idFrom,
                              (LPARAM) &told);
}

/* The column whose right divider is within reach of @p x, -1 for none. */
static int divider_at(const Header *header, int x)
{
    int right = 0;

    for (int index = 0; index < header->count; index++) {
        right += header->items[index].width;
        if (x >= right - DIVIDER_REACH && x < right + DIVIDER_REACH) {
            return index;
        }
    }

    return -1;
}

static int column_at(const Header *header, int x)
{
    int left = 0;

    for (int index = 0; index < header->count; index++) {
        if (x >= left && x < left + header->items[index].width) {
            return index;
        }
        left += header->items[index].width;
    }

    return -1;
}

static void paint(Header *header)
{
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(header->window, &paint);
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    RECT client;
    int left = 0;

    GetClientRect(header->window, &client);
    FillRect(dc, &client, GetSysColorBrush(COLOR_BTNFACE));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    for (int index = 0; index < header->count; index++) {
        const HeaderItem *item = &header->items[index];
        RECT face;
        RECT text;

        face.left = left;
        face.top = 0;
        face.right = left + item->width;
        face.bottom = HEADER_HEIGHT;
        DrawEdge(dc, &face, EDGE_RAISED, BF_RECT | BF_SOFT);
        text = face;
        text.left += TEXT_INSET;
        text.right -= TEXT_INSET;
        DrawTextA(dc, item->text, -1, &text,
                  (UINT) ((item->format & HDF_JUSTIFYMASK) == HDF_RIGHT    ? DT_RIGHT
                          : (item->format & HDF_JUSTIFYMASK) == HDF_CENTER ? DT_CENTER
                                                                           : DT_LEFT) |
                      DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        left += item->width;
    }
    SelectObject(dc, old);
    EndPaint(header->window, &paint);
}

static void read_item(const HeaderItem *item, HD_ITEM *out)
{
    if ((out->mask & HDI_WIDTH) != 0) {
        out->cxy = item->width;
    }
    if ((out->mask & HDI_FORMAT) != 0) {
        out->fmt = item->format;
    }
    if ((out->mask & HDI_LPARAM) != 0) {
        out->lParam = item->data;
    }
    if ((out->mask & HDI_TEXT) != 0 && out->pszText != 0 && out->cchTextMax > 0) {
        copy_text(out->pszText, item->text, out->cchTextMax);
    }
}

static void write_item(HeaderItem *item, const HD_ITEM *in)
{
    if ((in->mask & HDI_WIDTH) != 0) {
        item->width = in->cxy > 0 ? in->cxy : 0;
    }
    if ((in->mask & HDI_FORMAT) != 0) {
        item->format = in->fmt;
    }
    if ((in->mask & HDI_LPARAM) != 0) {
        item->data = in->lParam;
    }
    if ((in->mask & HDI_TEXT) != 0) {
        copy_text(item->text, in->pszText, HEADER_TEXT);
    }
}

/* A column's new width, told before and after (HDN_ITEMCHANGINGA, HDN_ITEMCHANGEDA). */
static void set_width(Header *header, int index, int width)
{
    HD_ITEM changed;

    changed.mask = HDI_WIDTH;
    changed.cxy = width < 0 ? 0 : width;
    if (notify(header, HDN_ITEMCHANGINGA, index, 0, &changed) != 0) {
        return;
    }
    header->items[index].width = changed.cxy;
    InvalidateRect(header->window, 0, TRUE);
    notify(header, HDN_ITEMCHANGEDA, index, 0, &changed);
}

static LRESULT answer(Header *header, UINT message, WPARAM wparam, LPARAM lparam)
{
    int index = (int) wparam;

    switch (message) {
    case HDM_GETITEMCOUNT:
        return header->count;
    case HDM_INSERTITEMA: {
        const HD_ITEM *given = (const HD_ITEM *) lparam;

        if (given == 0 || header->count >= HEADER_ITEMS) {
            return -1;
        }
        if (index < 0 || index > header->count) {
            index = header->count;
        }
        for (int column = header->count; column > index; column--) {
            header->items[column] = header->items[column - 1];
        }
        header->items[index].width = 0;
        header->items[index].format = 0;
        header->items[index].data = 0;
        header->items[index].text[0] = '\0';
        write_item(&header->items[index], given);
        header->count++;
        InvalidateRect(header->window, 0, TRUE);
        return index;
    }
    case HDM_DELETEITEM:
        if (index < 0 || index >= header->count) {
            return FALSE;
        }
        for (int column = index; column + 1 < header->count; column++) {
            header->items[column] = header->items[column + 1];
        }
        header->count--;
        InvalidateRect(header->window, 0, TRUE);
        return TRUE;
    case HDM_GETITEMA:
        if (index < 0 || index >= header->count || lparam == 0) {
            return FALSE;
        }
        read_item(&header->items[index], (HD_ITEM *) lparam);
        return TRUE;
    case HDM_SETITEMA:
        if (index < 0 || index >= header->count || lparam == 0) {
            return FALSE;
        }
        write_item(&header->items[index], (const HD_ITEM *) lparam);
        InvalidateRect(header->window, 0, TRUE);
        return TRUE;
    case HDM_LAYOUT: {
        /* The header takes 17 off the top of the rectangle it is given. */
        HD_LAYOUT *layout = (HD_LAYOUT *) lparam;

        if (layout == 0 || layout->prc == 0 || layout->pwpos == 0) {
            return FALSE;
        }
        layout->pwpos->hwnd = header->window;
        layout->pwpos->hwndInsertAfter = 0;
        layout->pwpos->x = layout->prc->left;
        layout->pwpos->y = layout->prc->top;
        layout->pwpos->cx = layout->prc->right - layout->prc->left;
        layout->pwpos->cy = HEADER_HEIGHT;
        layout->pwpos->flags = 0;
        layout->prc->top += HEADER_HEIGHT;
        return TRUE;
    }
    default:
        return -1;
    }
}

static LRESULT WINAPI header_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    Header *header = header_of(window);
    int x = (short) (lparam & 0xFFFF);

    if (message == WM_CREATE) {
        Header *made = HeapAlloc(GetProcessHeap(), 0, sizeof(Header));
        char *fill = (char *) made;

        if (made == 0) {
            return -1;
        }
        for (unsigned index = 0; index < sizeof(Header); index++) {
            fill[index] = 0;
        }
        made->window = window;
        made->tracking = -1;
        made->pressed = -1;
        SetWindowLongA(window, WINDOW_HEADER_STATE, (LONG) made);
        return 0;
    }
    if (header == 0) {
        return DefWindowProcA(window, message, wparam, lparam);
    }

    switch (message) {
    case WM_DESTROY:
        SetWindowLongA(window, WINDOW_HEADER_STATE, 0);
        HeapFree(GetProcessHeap(), 0, header);
        return 0;
    case WM_PAINT:
        paint(header);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_LBUTTONDOWN: {
        int divider = divider_at(header, x);

        if (divider >= 0 && notify(header, HDN_BEGINTRACKA, divider, 0, 0) == 0) {
            header->tracking = divider;
            header->track_from = x;
            header->width_from = header->items[divider].width;
        } else {
            header->pressed = column_at(header, x);
        }
        SetCapture(window);
        return 0;
    }
    /*
     * Its class has no cursor (Q48CCA), so that it can show where a press would
     * move a divider (STAND-IN until COMCTL32's own pointer for that is drawn:
     * USER32's horizontal arrows).
     */
    case WM_SETCURSOR: {
        POINT pointer;

        if (LOWORD(lparam) != HTCLIENT) {
            return DefWindowProcA(window, message, wparam, lparam);
        }
        GetCursorPos(&pointer);
        ScreenToClient(window, &pointer);
        SetCursor(LoadCursorA(0, divider_at(header, pointer.x) >= 0 ? IDC_SIZEWE : IDC_ARROW));
        return TRUE;
    }
    case WM_MOUSEMOVE:
        if (header->tracking >= 0) {
            HD_ITEM moved;

            moved.mask = HDI_WIDTH;
            moved.cxy = header->width_from + x - header->track_from;
            if (moved.cxy < 0) {
                moved.cxy = 0;
            }
            notify(header, HDN_TRACKA, header->tracking, 0, &moved);
            header->items[header->tracking].width = moved.cxy;
            InvalidateRect(window, 0, TRUE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (header->tracking >= 0) {
            int column = header->tracking;
            HD_ITEM ended;

            header->tracking = -1;
            ended.mask = HDI_WIDTH;
            ended.cxy = header->items[column].width;
            notify(header, HDN_ENDTRACKA, column, 0, &ended);
            set_width(header, column, ended.cxy);
        } else if (header->pressed >= 0 && column_at(header, x) == header->pressed) {
            notify(header, HDN_ITEMCLICKA, header->pressed, 0, 0);
        }
        header->pressed = -1;
        if (GetCapture() == window) {
            ReleaseCapture();
        }
        return 0;
    case WM_LBUTTONDBLCLK: {
        int divider = divider_at(header, x);

        if (divider >= 0) {
            notify(header, HDN_DIVIDERDBLCLICKA, divider, 0, 0);
        } else {
            header->pressed = column_at(header, x);
            SetCapture(window);
        }
        return 0;
    }
    default:
        if (message >= HDM_GETITEMCOUNT && message <= HDM_LAYOUT) {
            LRESULT answered = answer(header, message, wparam, lparam);

            if (answered != -1 || message == HDM_INSERTITEMA) {
                return answered;
            }
        }
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

BOOL views_register_headers(HINSTANCE instance)
{
    WNDCLASSA header_class;
    char *fill = (char *) &header_class;

    for (unsigned index = 0; index < sizeof(header_class); index++) {
        fill[index] = 0;
    }
    header_class.style = 0x0008U; /* CS_DBLCLKS */
    header_class.lpfnWndProc = header_procedure;
    header_class.cbWndExtra = 4;
    header_class.hInstance = instance;
    header_class.lpszClassName = "SysHeader32";

    return RegisterClassA(&header_class) != 0;
}

void header_set_width(HWND window, int item, int width)
{
    Header *header = header_of(window);

    if (header != 0 && item >= 0 && item < header->count) {
        set_width(header, item, width);
    }
}
