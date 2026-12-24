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
 * SysListView32 in large icons, as Explorer's desktop showed My Computer and
 * the Recycle Bin (run 9's SHOTSD, pictures D01 to D03) and its folder
 * windows their files (SV4, SW9): the items laid out by icon_layout, down
 * then across on the desktop (LVS_ALIGNLEFT), across then down in a folder,
 * where a vertical scroll bar comes when the rows pass the client's height;
 * the selected item's label filled with the highlight colour
 * and its icon's opaque pixels half the highlight while the list has the
 * focus, nothing of either without it; the focused item's label inside a
 * dotted rectangle while the list has the focus. A press selects and focuses
 * the item under it, or clears the selection on the background; the list
 * tells its parent the rest by WM_NOTIFY.
 */

#include "views.h"

#include "icon_layout.h"
#include "wheel.h"

#define SM_CXVSCROLL 2
#define VK_END 0x23
#define VK_HOME 0x24
/* Items are kept in the process heap, grown this many at a time. */
#define LIST_GROWTH 32
#define LIST_TEXT 64
/* Details' columns past the first, and each one's text. */
#define LIST_SUBITEMS 4
#define LIST_SUBTEXT 32
/* Details (SW2:76-187; SW13:225-240): rows 17 high under a header 17 high, the
 * small icon at x 2 and the name from 18; a column's text inset as the
 * header's (PROVISIONAL: 6, unmeasured); a double-clicked divider fits the
 * widest text and 24 (SW4:390-394: 148 for 124). */
#define REPORT_ROW 17
#define REPORT_ICON_X 2
#define REPORT_LABEL_X 18
#define REPORT_INSET 6
#define REPORT_FIT 24
#define DT_END_ELLIPSIS 0x8000U
/*
 * The label's edit (SW15:12-16; SW16:11; SW7:75): 0x540000C5, at first on the
 * label box grown 2, 1, 4, 1; from the first key the text wrapped like a
 * label, its widest line and 10 wide, at least 28, 13 a line and 8 high, its
 * top 3 above the label's and centred on the item a pixel right ("T" at 24
 * and "Typed name" at 4 for a cell from 13 to 61: SW15:13-16). Its id is
 * its item's place and 1 (SHOTSW15's W37 and W38: 1 and 2; PROVISIONAL, a
 * count of the list's edits would answer the same).
 */
#define EDIT_STYLE 0x540000C5UL
#define WM_MOUSEMOVE 0x0200U
#define WM_LBUTTONUP 0x0202U
/*
 * Type-ahead (SW8:8-19): keys within this many milliseconds make one search;
 * Windows 95's lies between 531 and 1082 (PROVISIONAL).
 */
#define TYPE_AHEAD_MS 1000UL
#define TYPE_AHEAD_TEXT 16
#define EDIT_PAD 10
#define EDIT_MIN_WIDTH 28
#define EDIT_LINE 13
#define EDIT_EXTRA 8
#define EDIT_ABOVE 3
/* The edit wraps at 59: its widest, two lines and four, was 69 (SW15:13-16). */
#define EDIT_TEXT_MAX 59
#define SW_SHOWNA 8
/* How far a line of the scroll bar moves the items (PROVISIONAL: unmeasured). */
#define LIST_LINE 15
#define WINDOW_LIST_STATE 0

#define COLOR_BACKGROUND 1
#define WHITE_BRUSH 0
#define DT_WORDBREAK 0x0010U
#define DT_NOPREFIX 0x0800U

#define WM_CREATE 0x0001U
#define WM_STYLECHANGED 0x007DU
#define WM_HSCROLL 0x0114U
#define WS_HSCROLL 0x00100000UL
#define DT_SINGLELINE 0x0020U
#define DT_VCENTER 0x0004U
#define WM_ERASEBKGND 0x0014U
#define WM_GETDLGCODE 0x0087U
#define WM_LBUTTONDBLCLK 0x0203U
#define WM_RBUTTONDOWN 0x0204U
#define WM_RBUTTONUP 0x0205U
#define DLGC_WANTARROWS 0x0001U
#define DLGC_WANTCHARS 0x0080U
#define VK_LEFT 0x25U
#define VK_UP 0x26U
#define VK_RIGHT 0x27U
#define VK_DOWN 0x28U

typedef struct
{
    char text[LIST_TEXT];
    HICON icon;
    LPARAM data;
    UINT state;
    int text_width;
    /* The label's width on one line, which small icons and list show it on. */
    int line_width;
    int lines;
    IconLayoutLine wrapped[ICON_LAYOUT_LINES];
    IconLayoutPlace place;
    char sub[LIST_SUBITEMS][LIST_SUBTEXT];
    /* In large icons, a place of its own once given one, as its grid cell's corner. */
    BOOL placed;
    int at_x;
    int at_y;
} ListItem;

typedef struct
{
    HWND window;
    int count;
    int capacity;
    int focused;
    /* How far the items are scrolled up, and how high they reach. */
    int scroll;
    int height;
    /* In list and details, how far they are scrolled left, and how wide they reach. */
    int scroll_x;
    int width;
    /* The client's width the items last flowed across. */
    int flow_width;
    ListItem *items;
    /* The header details shows, hidden in the other views (SD:24-25). */
    HWND header;
    /*
     * The label's edit while one is open, its item and the EDIT class's own
     * procedure; and an edit being closed, kept while its owner answers.
     */
    HWND edit;
    int editing;
    WNDPROC edit_procedure;
    HWND ending;
    /* A rubber band being dragged: where it began, where it reaches, and Ctrl held at the press. */
    BOOL banding;
    BOOL band_keeps;
    POINT band_from;
    RECT band;
    /* The type-ahead search so far, and when its last key came. */
    char typed[TYPE_AHEAD_TEXT];
    int typed_length;
    DWORD typed_at;
    /* List view's narrowest column, 0 for none. */
    int list_minimum;
} ListView;

/*
 * Each list's state is its own, in the process heap and found through its
 * window, so lists on several threads, each a folder window's, never share
 * anything (ADR-219).
 */
static ListView *list_of(HWND window)
{
    ListView *list = (ListView *) GetWindowLongA(window, WINDOW_LIST_STATE);

    return list != 0 && list->window == window ? list : 0;
}

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static void copy_text(char *to, const char *from, int size)
{
    int index = 0;

    for (; from[index] != '\0' && index < size - 1; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static int text_width(HDC dc, const char *text, int length)
{
    SIZE size;

    size.cx = 0;
    size.cy = 0;
    GetTextExtentPoint32A(dc, text, length, &size);

    return (int) size.cx;
}

/*
 * A label too wide for a line breaks at its last space that leaves the
 * first line short enough, into two lines (PROVISIONAL: no measured name
 * was that long, and a third line was not seen).
 */
static int32_t dc_width(const char *text, uint32_t length, void *context)
{
    return text_width((HDC) context, text, (int) length);
}

/* The label's lines as large icons wrap it, and its width on one line for the other views. */
static void measure(ListView *list, ListItem *item)
{
    HDC dc = GetDC(list->window);
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    int32_t widest = 0;

    item->line_width = text_width(dc, item->text, text_length(item->text));
    item->lines =
        (int) icon_layout_wrap(item->text, dc_width, dc, item->wrapped, ICON_LAYOUT_LINES, &widest);
    item->text_width = widest;
    SelectObject(dc, old);
    ReleaseDC(list->window, dc);
}

static UINT view_of(const ListView *list)
{
    return (UINT) (GetWindowLongA(list->window, -16) & LVS_TYPEMASK);
}

/* A list's column: its widest name and 28 (SW4:110-124: FOLD 152, W95t 69). */
static int list_column(const ListView *list)
{
    int widest = 0;

    for (int index = 0; index < list->count; index++) {
        if (list->items[index].line_width > widest) {
            widest = list->items[index].line_width;
        }
    }

    return widest + ICON_LAYOUT_LIST_EXTRA > list->list_minimum ? widest + ICON_LAYOUT_LIST_EXTRA
                                                                : list->list_minimum;
}

/* Details' column @p column: its left, its width, and how its text is aligned. */
static int column_of(const ListView *list, int column, int *left, int *format)
{
    HD_ITEM read;
    int at = 0;

    for (int index = 0; index <= column; index++) {
        read.mask = HDI_WIDTH | HDI_FORMAT;
        read.cxy = 0;
        read.fmt = 0;
        if (!SendMessageA(list->header, HDM_GETITEMA, (WPARAM) index, (LPARAM) &read)) {
            return -1;
        }
        if (index < column) {
            at += read.cxy;
        }
    }
    if (left != 0) {
        *left = at;
    }
    if (format != 0) {
        *format = read.fmt;
    }

    return read.cxy;
}

static int columns_wide(const ListView *list)
{
    int count = (int) SendMessageA(list->header, HDM_GETITEMCOUNT, 0, 0);
    int left = 0;
    int width = count > 0 ? column_of(list, count - 1, &left, 0) : 0;

    return count > 0 ? left + width : 0;
}

/* How far the header reaches past the client: under the vertical scroll bar while it shows. */
static int header_overhang(const ListView *list)
{
    return (GetWindowLongA(list->window, -16) & WS_VSCROLL) != 0 ? GetSystemMetrics(SM_CXVSCROLL)
                                                                  : 0;
}

/* The header over the details' rows, or hidden in the other views. */
static void place_header(ListView *list, const RECT *client)
{
    RECT area = *client;
    HEADER_WINDOWPOS place;
    HD_LAYOUT layout;

    if (view_of(list) != LVS_REPORT) {
        ShowWindow(list->header, SW_HIDE);
        return;
    }
    /* As wide as the list inside its edge, under the vertical bar too (SHOTSW13 W21: 403). */
    area.right += header_overhang(list);
    layout.prc = &area;
    layout.pwpos = &place;
    if (SendMessageA(list->header, HDM_LAYOUT, 0, (LPARAM) &layout)) {
        SetWindowPos(list->header, 0, place.x, place.y, place.cx, place.cy, SWP_NOZORDER);
        ShowWindow(list->header, SW_SHOWNA);
    }
}

static BOOL scrolls(const ListView *list)
{
    return (GetWindowLongA(list->window, -16) & LVS_NOSCROLL) == 0;
}

/* The scroll bar over the items' height: shown while they pass the client's, else hidden. */
static void update_scroll(ListView *list, int client_height)
{
    SCROLLINFO info;
    int most = list->height - client_height;

    if (!scrolls(list)) {
        return;
    }
    if (most < 0) {
        most = 0;
    }
    if (list->scroll > most) {
        list->scroll = most;
    }
    info.cbSize = sizeof(info);
    info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    info.nMin = 0;
    info.nMax = list->height > client_height ? list->height - 1 : 0;
    info.nPage = list->height > client_height ? (UINT) client_height : 0;
    info.nPos = list->scroll;
    info.nTrackPos = 0;
    SetScrollInfo(list->window, SB_VERT, &info, TRUE);
}

/*
 * List and details scroll across too, the columns or the row past the
 * client's width, and so do small icons, their columns 112 wide past it
 * (SHOTSW13 W19, SHOTSW10 W48: WS_HSCROLL with two columns in 198).
 */
static BOOL scrolls_across(const ListView *list)
{
    UINT view = view_of(list);

    return scrolls(list) && (view == LVS_LIST || view == LVS_REPORT || view == LVS_SMALLICON);
}

static void update_scroll_across(ListView *list, int client_width)
{
    SCROLLINFO info;
    BOOL across = scrolls_across(list);
    int most = list->width - client_width;

    if (!scrolls(list)) {
        return;
    }
    if (!across || most < 0) {
        most = 0;
    }
    if (list->scroll_x > most) {
        list->scroll_x = most;
    }
    info.cbSize = sizeof(info);
    info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    info.nMin = 0;
    info.nMax = across && list->width > client_width ? list->width - 1 : 0;
    info.nPage = across && list->width > client_width ? (UINT) client_width : 0;
    info.nPos = list->scroll_x;
    info.nTrackPos = 0;
    SetScrollInfo(list->window, SB_HORZ, &info, TRUE);
}

/*
 * Each item's cell: down then across, as many a column as the client's
 * height holds, with LVS_ALIGNLEFT (the desktop); across then down, as many
 * a row as its width holds, without it (a folder: style 0x52200240, SV4:29),
 * moved up by the scroll.
 */
/*
 * Whether @p a comes before @p b in screen order, the one LVM_ARRANGE goes by:
 * by the grid's row each one's icon is in, then from the left; by column, then
 * from the top, when they are lined up by columns. An item with no place yet
 * comes after those with one, in list order.
 */
static BOOL screen_before(const ListItem *a, const ListItem *b, BOOL columns)
{
    int band_a;
    int band_b;

    if (!a->placed || !b->placed) {
        return a->placed && !b->placed;
    }
    band_a = columns ? (a->at_x + ICON_LAYOUT_SLOT_X) / ICON_LAYOUT_GRID
                     : (a->at_y + ICON_LAYOUT_SLOT_Y) / ICON_LAYOUT_GRID;
    band_b = columns ? (b->at_x + ICON_LAYOUT_SLOT_X) / ICON_LAYOUT_GRID
                     : (b->at_y + ICON_LAYOUT_SLOT_Y) / ICON_LAYOUT_GRID;
    if (band_a != band_b) {
        return band_a < band_b;
    }

    return columns ? a->at_y < b->at_y : a->at_x < b->at_x;
}

/*
 * Every item to a cell of the grid in screen order: Auto Arrange took
 * Echo, Bravo, Charlie, Alpha and Delta as they stood, and put an item made
 * after them last (SW17:21-36).
 */
static void arrange_in_screen_order(ListView *list, const RECT *client)
{
    BOOL columns = (GetWindowLongA(list->window, -16) & LVS_ALIGNLEFT) != 0;
    int *order = list->count > 0 ? HeapAlloc(GetProcessHeap(), 0, list->count * sizeof(*order)) : 0;

    if (order == 0) {
        return;
    }
    for (int index = 0; index < list->count; index++) {
        int at = index;

        while (at > 0 && screen_before(&list->items[index], &list->items[order[at - 1]], columns)) {
            order[at] = order[at - 1];
            at--;
        }
        order[at] = index;
    }
    for (int rank = 0; rank < list->count; rank++) {
        ListItem *item = &list->items[order[rank]];
        int32_t x;
        int32_t y;

        if (columns) {
            icon_layout_grid((DWORD) rank, client->bottom - client->top, &x, &y);
        } else {
            icon_layout_rows((DWORD) rank, client->right - client->left, &x, &y);
        }
        item->placed = TRUE;
        item->at_x = x;
        item->at_y = y;
    }
    HeapFree(GetProcessHeap(), 0, order);
}

static void lay_out(ListView *list)
{
    RECT client;
    BOOL columns = (GetWindowLongA(list->window, -16) & LVS_ALIGNLEFT) != 0;
    UINT view = view_of(list);
    int column = view == LVS_LIST ? list_column(list) : 0;

    GetClientRect(list->window, &client);
    place_header(list, &client);
    list->height = 0;
    list->width = 0;
    list->flow_width = client.right - client.left;
    /* Auto Arrange keeps the icons arranged, in screen order, through every change. */
    if ((view == LVS_ICON || view == LVS_SMALLICON) &&
        (GetWindowLongA(list->window, -16) & LVS_AUTOARRANGE) != 0) {
        arrange_in_screen_order(list, &client);
    }
    for (int index = 0; index < list->count; index++) {
        ListItem *item = &list->items[index];
        int x;
        int y;

        if (view == LVS_REPORT) {
            int top = REPORT_ROW + index * REPORT_ROW;
            int first = column_of(list, 0, 0, 0);
            IconLayoutPlace *place = &item->place;

            place->cell = (IconLayoutRect) {REPORT_ICON_X, top, REPORT_LABEL_X, top + REPORT_ROW};
            place->icon = (IconLayoutRect) {REPORT_ICON_X, top, REPORT_ICON_X + 16, top + 16};
            place->label = (IconLayoutRect) {REPORT_LABEL_X, top,
                                             first > REPORT_LABEL_X ? first : REPORT_LABEL_X,
                                             top + REPORT_ROW};
            place->bounds = (IconLayoutRect) {0, top, columns_wide(list), top + REPORT_ROW};
        } else if (view == LVS_SMALLICON) {
            /* Small icons sit in the large icons' places, scaled (SW4:10, 49-64). */
            if (item->placed) {
                x = item->at_x / ICON_LAYOUT_GRID * ICON_LAYOUT_SMALL_COLUMN;
                y = item->at_y / ICON_LAYOUT_GRID * ICON_LAYOUT_SMALL_ROW;
            } else {
                icon_layout_small_grid((DWORD) index, client.right - client.left, &x, &y);
            }
            icon_layout_place_small(x, y, item->line_width, &item->place);
        } else if (view == LVS_LIST) {
            icon_layout_list_grid((DWORD) index, client.bottom - client.top, column, &x, &y);
            icon_layout_place_small(x, y, item->line_width, &item->place);
        } else {
            if (item->placed) {
                x = item->at_x;
                y = item->at_y;
            } else if (columns) {
                icon_layout_grid((DWORD) index, client.bottom - client.top, &x, &y);
            } else {
                icon_layout_rows((DWORD) index, client.right - client.left, &x, &y);
            }
            icon_layout_place(x, y, item->text_width, (DWORD) item->lines, &item->place);
        }
        if (item->place.bounds.bottom > list->height) {
            list->height = item->place.bounds.bottom;
        }
        if (item->place.bounds.right > list->width) {
            list->width = item->place.bounds.right;
        }
        if (view == LVS_SMALLICON && item->place.cell.left + ICON_LAYOUT_SMALL_COLUMN > list->width) {
            list->width = item->place.cell.left + ICON_LAYOUT_SMALL_COLUMN;
        }
    }
    if (view == LVS_REPORT && columns_wide(list) > list->width) {
        list->width = columns_wide(list);
    }
    update_scroll(list, client.bottom - client.top);
    update_scroll_across(list, client.right - client.left);
    if (view == LVS_REPORT && list->scroll_x != 0) {
        RECT header;

        GetWindowRect(list->header, &header);
        SetWindowPos(list->header, 0, -list->scroll_x, 0,
                     client.right + list->scroll_x + header_overhang(list),
                     header.bottom - header.top, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    for (int index = 0; index < list->count; index++) {
        IconLayoutPlace *place = &list->items[index].place;
        int across = scrolls_across(list) ? list->scroll_x : 0;

        place->cell.left -= across;
        place->cell.right -= across;
        place->icon.left -= across;
        place->icon.right -= across;
        place->label.left -= across;
        place->label.right -= across;
        place->bounds.left -= across;
        place->bounds.right -= across;
        place->cell.top -= list->scroll;
        place->cell.bottom -= list->scroll;
        place->icon.top -= list->scroll;
        place->icon.bottom -= list->scroll;
        place->label.top -= list->scroll;
        place->label.bottom -= list->scroll;
        place->bounds.top -= list->scroll;
        place->bounds.bottom -= list->scroll;
    }
}

/* The items scrolled to @p to, kept within their height. */
static void scroll_to(ListView *list, int to)
{
    RECT client;

    GetClientRect(list->window, &client);
    if (to > list->height - (client.bottom - client.top)) {
        to = list->height - (client.bottom - client.top);
    }
    if (to < 0) {
        to = 0;
    }
    if (to != list->scroll) {
        list->scroll = to;
        lay_out(list);
        InvalidateRect(list->window, 0, TRUE);
    }
}

static void scroll_by_bar(ListView *list, UINT code)
{
    RECT client;
    SCROLLINFO info;
    int page;

    GetClientRect(list->window, &client);
    page = client.bottom - client.top;
    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    GetScrollInfo(list->window, SB_VERT, &info);
    switch (code) {
    case SB_LINEUP:
        scroll_to(list, list->scroll - LIST_LINE);
        break;
    case SB_LINEDOWN:
        scroll_to(list, list->scroll + LIST_LINE);
        break;
    case SB_PAGEUP:
        scroll_to(list, list->scroll - page);
        break;
    case SB_PAGEDOWN:
        scroll_to(list, list->scroll + page);
        break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
        scroll_to(list, info.nTrackPos);
        break;
    case SB_TOP:
        scroll_to(list, 0);
        break;
    case SB_BOTTOM:
        scroll_to(list, list->height);
        break;
    default:
        break;
    }
}

/* The items scrolled left to @p to, kept within their width. */
static void scroll_across_to(ListView *list, int to)
{
    RECT client;

    GetClientRect(list->window, &client);
    if (to > list->width - (client.right - client.left)) {
        to = list->width - (client.right - client.left);
    }
    if (to < 0) {
        to = 0;
    }
    if (to != list->scroll_x) {
        list->scroll_x = to;
        lay_out(list);
        InvalidateRect(list->window, 0, TRUE);
    }
}

static void scroll_across_by_bar(ListView *list, UINT code)
{
    RECT client;
    SCROLLINFO info;
    int page;

    GetClientRect(list->window, &client);
    page = client.right - client.left;
    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    GetScrollInfo(list->window, SB_HORZ, &info);
    switch (code) {
    case SB_LINEUP:
        scroll_across_to(list, list->scroll_x - LIST_LINE);
        break;
    case SB_LINEDOWN:
        scroll_across_to(list, list->scroll_x + LIST_LINE);
        break;
    case SB_PAGEUP:
        scroll_across_to(list, list->scroll_x - page);
        break;
    case SB_PAGEDOWN:
        scroll_across_to(list, list->scroll_x + page);
        break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
        scroll_across_to(list, info.nTrackPos);
        break;
    case SB_TOP:
        scroll_across_to(list, 0);
        break;
    case SB_BOTTOM:
        scroll_across_to(list, list->width);
        break;
    default:
        break;
    }
}

/*
 * The wheel moves the view and leaves the selection where it is: by rows in
 * details, by half a cell of the grid in the icon views, and across, by
 * columns, in a list, which has no bar to go down by. A notch is as many of
 * those as SystemParametersInfoA says, but one of the ones in sight stays; a
 * view with no bar stays too. The answer is 1 whatever moved, so no parent
 * hears of it (PROVISIONAL).
 * Introduced in Windows NT 4.0; not in Windows 95.
 */
static LRESULT turn(ListView *list, WPARAM wparam, LPARAM lparam)
{
    static int left;
    LONG style = GetWindowLongA(list->window, -16);
    BOOL down = (style & WS_VSCROLL) != 0;
    UINT lines = 0;
    RECT client;
    int page;
    int step;
    int most;
    int by;

    if (wheel_is_the_parents(wparam)) {
        return DefWindowProcA(list->window, WM_MOUSEWHEEL, wparam, lparam);
    }

    GetClientRect(list->window, &client);
    page = down ? client.bottom : client.right;
    step = ICON_LAYOUT_GRID / 2;
    if (view_of(list) == LVS_REPORT) {
        page = down ? client.bottom - REPORT_ROW : client.right;
        step = down ? REPORT_ROW : LIST_LINE;
    } else if (view_of(list) == LVS_LIST) {
        step = list_column(list);
    }
    most = page / step > 2 ? page / step - 1 : 1;
    SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    by = wheel_notches(wparam, &left) * (lines < (UINT) most ? (int) lines : most) * step;
    if (down) {
        scroll_to(list, list->scroll + by);
    } else if ((style & WS_HSCROLL) != 0) {
        scroll_across_to(list, list->scroll_x + by);
    }

    return 1;
}

/* Scrolled just enough for an item to be wholly in sight, as LVM_ENSUREVISIBLE asks. */
static void ensure_visible(ListView *list, int index)
{
    RECT client;
    const IconLayoutRect *bounds = &list->items[index].place.bounds;

    GetClientRect(list->window, &client);
    if (bounds->top < 0) {
        scroll_to(list, list->scroll + bounds->top);
    } else if (bounds->bottom > client.bottom) {
        scroll_to(list, list->scroll + bounds->bottom - client.bottom);
    }
}

static RECT rect_of(IconLayoutRect rect)
{
    RECT out;

    out.left = rect.left;
    out.top = rect.top;
    out.right = rect.right;
    out.bottom = rect.bottom;

    return out;
}

static void redraw_item(ListView *list, int index)
{
    if (index >= 0 && index < list->count) {
        RECT bounds = rect_of(list->items[index].place.bounds);

        InvalidateRect(list->window, &bounds, TRUE);
    }
}

static void notify(ListView *list, UINT code)
{
    NMHDR header;

    header.hwndFrom = list->window;
    header.idFrom = (UINT) GetDlgCtrlID(list->window);
    header.code = code;
    SendMessageA(GetParent(list->window), WM_NOTIFY, header.idFrom, (LPARAM) &header);
}

static void set_state(ListView *list, int index, UINT state, UINT mask)
{
    ListItem *item = &list->items[index];
    UINT changed = (item->state ^ state) & mask;

    if (changed == 0) {
        return;
    }
    item->state = (item->state & ~mask) | (state & mask);
    if ((changed & LVIS_FOCUSED) != 0 && (state & LVIS_FOCUSED) != 0) {
        if (list->focused >= 0 && list->focused != index) {
            list->items[list->focused].state &= ~LVIS_FOCUSED;
            redraw_item(list, list->focused);
        }
        list->focused = index;
    } else if ((changed & LVIS_FOCUSED) != 0 && list->focused == index) {
        list->focused = -1;
    }
    redraw_item(list, index);

    /* LVN_ITEMCHANGED says which item and its states before and after (LVIF_STATE). */
    NM_LISTVIEW changed_notice;
    char *fill = (char *) &changed_notice;

    for (unsigned at = 0; at < sizeof(changed_notice); at++) {
        fill[at] = 0;
    }
    changed_notice.hdr.hwndFrom = list->window;
    changed_notice.hdr.idFrom = (UINT) GetDlgCtrlID(list->window);
    changed_notice.hdr.code = LVN_ITEMCHANGED;
    changed_notice.iItem = index;
    changed_notice.uNewState = item->state;
    changed_notice.uOldState = item->state ^ changed;
    changed_notice.uChanged = LVIF_STATE;
    changed_notice.lParam = item->data;
    SendMessageA(GetParent(list->window), WM_NOTIFY, changed_notice.hdr.idFrom,
                 (LPARAM) &changed_notice);
}

static void clear_selection(ListView *list)
{
    for (int index = 0; index < list->count; index++) {
        set_state(list, index, 0, LVIS_SELECTED);
    }
}

static void choose(ListView *list, int index)
{
    for (int other = 0; other < list->count; other++) {
        if (other != index) {
            set_state(list, other, 0, LVIS_SELECTED);
        }
    }
    if (index >= 0 && index < list->count) {
        set_state(list, index, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
}

static int hit(ListView *list, int x, int y)
{
    for (int index = 0; index < list->count; index++) {
        const IconLayoutPlace *place = &list->items[index].place;
        BOOL in_cell = x >= place->cell.left && x < place->cell.right && y >= place->cell.top &&
                       y < place->cell.bottom;
        BOOL in_label = x >= place->label.left && x < place->label.right && y >= place->label.top &&
                        y < place->label.bottom;

        if (in_cell || in_label) {
            return index;
        }
    }

    return -1;
}

/* The selected icon's opaque pixels, each channel halfway to the highlight colour (SD:56). */
static void draw_blended(HDC dc, int x, int y, HICON icon)
{
    HDC on_black = CreateCompatibleDC(dc);
    HDC on_white = CreateCompatibleDC(dc);
    HGDIOBJ black = CreateCompatibleBitmap(dc, ICON_LAYOUT_ICON_SIZE, ICON_LAYOUT_ICON_SIZE);
    HGDIOBJ white = CreateCompatibleBitmap(dc, ICON_LAYOUT_ICON_SIZE, ICON_LAYOUT_ICON_SIZE);
    HGDIOBJ old_black = SelectObject(on_black, black);
    HGDIOBJ old_white = SelectObject(on_white, white);
    RECT square;
    DWORD highlight = GetSysColor(COLOR_HIGHLIGHT);

    square.left = 0;
    square.top = 0;
    square.right = ICON_LAYOUT_ICON_SIZE;
    square.bottom = ICON_LAYOUT_ICON_SIZE;
    FillRect(on_black, &square, (HBRUSH) GetStockObject(BLACK_BRUSH));
    FillRect(on_white, &square, (HBRUSH) GetStockObject(WHITE_BRUSH));
    DrawIconEx(on_black, 0, 0, icon, ICON_LAYOUT_ICON_SIZE, ICON_LAYOUT_ICON_SIZE, 0, 0, DI_NORMAL);
    DrawIconEx(on_white, 0, 0, icon, ICON_LAYOUT_ICON_SIZE, ICON_LAYOUT_ICON_SIZE, 0, 0, DI_NORMAL);
    for (int row = 0; row < ICON_LAYOUT_ICON_SIZE; row++) {
        for (int column = 0; column < ICON_LAYOUT_ICON_SIZE; column++) {
            DWORD a = GetPixel(on_black, column, row);

            if (a != GetPixel(on_white, column, row)) {
                continue;
            }

            DWORD red = ((a & 0xFFUL) + (highlight & 0xFFUL)) / 2UL;
            DWORD green = (((a >> 8) & 0xFFUL) + ((highlight >> 8) & 0xFFUL)) / 2UL;
            DWORD blue = (((a >> 16) & 0xFFUL) + ((highlight >> 16) & 0xFFUL)) / 2UL;

            SetPixel(dc, x + column, y + row, red | (green << 8) | (blue << 16));
        }
    }
    SelectObject(on_black, old_black);
    SelectObject(on_white, old_white);
    DeleteObject(black);
    DeleteObject(white);
    DeleteDC(on_black);
    DeleteDC(on_white);
}

/*
 * A small icon or a list item: the icon's 16x16 at the corner, the label on
 * one line from 16, filled with the highlight while selected and focused,
 * never cut (SW4:49-64; pix W13).
 */
static void paint_small(ListView *list, HDC dc, ListItem *item, BOOL lit, BOOL focus)
{
    RECT label = rect_of(item->place.label);
    RECT text = label;

    (void) list;
    DrawIconEx(dc, item->place.icon.left, item->place.icon.top, item->icon, ICON_LAYOUT_SMALL_ICON,
               ICON_LAYOUT_SMALL_ICON, 0, 0, DI_NORMAL);
    if (lit) {
        FillRect(dc, &label, GetSysColorBrush(COLOR_HIGHLIGHT));
        SetTextColor(dc, GetSysColor(COLOR_HIGHLIGHTTEXT));
    } else {
        SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    }
    text.left += ICON_LAYOUT_LABEL_PAD;
    DrawTextA(dc, item->text, -1, &text, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    if (focus) {
        DrawFocusRect(dc, &label);
    }
}

/* A details row: its icon, its name, and each column's text, cut with "..." (pix W15). */
static void paint_row(ListView *list, HDC dc, ListItem *item, BOOL lit, BOOL focus)
{
    RECT label = rect_of(item->place.label);
    RECT text = label;
    int count = (int) SendMessageA(list->header, HDM_GETITEMCOUNT, 0, 0);

    DrawIconEx(dc, item->place.icon.left, item->place.icon.top, item->icon, 16, 16, 0, 0,
               DI_NORMAL);
    if (lit) {
        FillRect(dc, &label, GetSysColorBrush(COLOR_HIGHLIGHT));
        SetTextColor(dc, GetSysColor(COLOR_HIGHLIGHTTEXT));
    } else {
        SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    }
    text.left += ICON_LAYOUT_LABEL_PAD;
    DrawTextA(dc, item->text, -1, &text,
              DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    if (focus) {
        DrawFocusRect(dc, &label);
    }
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    for (int column = 1; column < count && column <= LIST_SUBITEMS; column++) {
        int left = 0;
        int format = 0;
        int width = column_of(list, column, &left, &format);
        RECT cell;

        cell.left = left + REPORT_INSET;
        cell.right = left + width - REPORT_INSET;
        cell.top = item->place.bounds.top;
        cell.bottom = item->place.bounds.bottom;
        DrawTextA(dc, item->sub[column - 1], -1, &cell,
                  (UINT) ((format & HDF_JUSTIFYMASK) == HDF_RIGHT ? DT_RIGHT : DT_LEFT) |
                      DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
}

static void paint(ListView *list)
{
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(list->window, &paint);
    BOOL focused = GetFocus() == list->window;
    LONG style = GetWindowLongA(list->window, -16);
    BOOL desktop = (style & LVS_NOSCROLL) != 0;
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));

    /*
     * The desktop's list shows the desktop under it, its colour and its
     * wallpaper, each label's box over them (ADR-254; Q100WLAB).
     */
    if (desktop) {
        PaintDesktop(dc);
    } else {
        FillRect(dc, &paint.rcPaint, GetSysColorBrush(COLOR_WINDOW));
    }
    SetBkMode(dc, TRANSPARENT);
    for (int index = 0; index < list->count; index++) {
        ListItem *item = &list->items[index];
        BOOL lit = focused && (item->state & LVIS_SELECTED) != 0;
        RECT label = rect_of(item->place.label);
        RECT text = label;

        if (view_of(list) == LVS_REPORT) {
            paint_row(list, dc, item, lit, focused && index == list->focused);
            continue;
        }
        if (view_of(list) == LVS_SMALLICON || view_of(list) == LVS_LIST) {
            paint_small(list, dc, item, lit, focused && index == list->focused);
            continue;
        }
        if (lit) {
            draw_blended(dc, item->place.icon.left, item->place.icon.top, item->icon);
            FillRect(dc, &label, GetSysColorBrush(COLOR_HIGHLIGHT));
            SetTextColor(dc, GetSysColor(COLOR_HIGHLIGHTTEXT));
        } else {
            DrawIconEx(dc, item->place.icon.left, item->place.icon.top, item->icon,
                       ICON_LAYOUT_ICON_SIZE, ICON_LAYOUT_ICON_SIZE, 0, 0, DI_NORMAL);
            /*
             * The desktop's labels are white on its colour (D01), a box of it over a
             * wallpaper too, as Windows 95 without its Plus! pack draws them
             * (Q100WLAB); a folder's are the window's text.
             */
            if (desktop) {
                FillRect(dc, &label, GetSysColorBrush(COLOR_BACKGROUND));
            }
            SetTextColor(dc, desktop ? 0x00FFFFFFUL : GetSysColor(COLOR_WINDOWTEXT));
        }
        text.left += ICON_LAYOUT_LABEL_PAD;
        text.right -= ICON_LAYOUT_LABEL_PAD;
        /*
         * Each line centred from the label's top (run 11's W22: F02's ink at
         * rows 178-186 in Windows 95's font), a word wider than one cut with
         * "..." (R11 §8: "Supercalifrag...").
         */
        for (int line = 0; line < item->lines; line++) {
            text.bottom = text.top + ICON_LAYOUT_LINE_HEIGHT;
            DrawTextA(dc, item->text + item->wrapped[line].start, (int) item->wrapped[line].length,
                      &text, DT_CENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            text.top += ICON_LAYOUT_LINE_HEIGHT;
        }
        if (focused && index == list->focused) {
            /*
             * Its dots invert every other pixel and leave the rest, as black
             * text on white makes them: in the desktop's white they would
             * invert every pixel (Q100WLAB's focused label).
             */
            SetTextColor(dc, 0);
            SetBkColor(dc, 0x00FFFFFFUL);
            DrawFocusRect(dc, &label);
        }
    }
    SelectObject(dc, old);
    EndPaint(list->window, &paint);
}

/*
 * Down the column then across on the desktop: up and down an item, left and
 * right a column; across the row then down in a folder: left and right an
 * item, up and down a row.
 */
static void step(ListView *list, UINT key)
{
    RECT client;
    BOOL list_view = view_of(list) == LVS_LIST;
    BOOL columns = list_view || (GetWindowLongA(list->window, -16) & LVS_ALIGNLEFT) != 0;
    int line;
    int to = list->focused;

    GetClientRect(list->window, &client);
    line = list_view ? (client.bottom - client.top) / ICON_LAYOUT_SMALL_ROW
           : columns ? (client.bottom - client.top) / ICON_LAYOUT_GRID
                     : (client.right - client.left) / ICON_LAYOUT_GRID;
    if (line < 1) {
        line = 1;
    }
    if (to < 0) {
        to = 0;
    } else if (key == (columns ? VK_UP : VK_LEFT)) {
        to--;
    } else if (key == (columns ? VK_DOWN : VK_RIGHT)) {
        to++;
    } else if (key == (columns ? VK_LEFT : VK_UP)) {
        to -= line;
    } else {
        to += line;
    }
    if (to >= 0 && to < list->count) {
        choose(list, to);
    }
}

static BOOL meets(const IconLayoutRect *part, const RECT *band)
{
    return part->left < band->right && band->left < part->right && part->top < band->bottom &&
           band->top < part->bottom;
}

/*
 * The band's items selected while it is dragged, those it no longer touches
 * cleared unless Ctrl kept them; an item counts by its icon or its label, in
 * details its icon or its name's text alone, not the rest of its Name column
 * or its row (SW10:7-9, 238-296; SHOTSW10's W51).
 */
static void band_select(ListView *list)
{
    for (int index = 0; index < list->count; index++) {
        const ListItem *item = &list->items[index];
        const IconLayoutPlace *place = &item->place;
        IconLayoutRect label = place->label;

        if (view_of(list) == LVS_REPORT &&
            label.left + item->line_width + ICON_LAYOUT_SMALL_LABEL_PAD < label.right) {
            label.right = label.left + item->line_width + ICON_LAYOUT_SMALL_LABEL_PAD;
        }
        BOOL touched = meets(&place->cell, &list->band) || meets(&label, &list->band);

        if (touched) {
            set_state(list, index, LVIS_SELECTED, LVIS_SELECTED);
        } else if (!list->band_keeps) {
            set_state(list, index, 0, LVIS_SELECTED);
        }
    }
}

/* The band from its press to @p x, @p y, kept inside the list, its dotted frame drawn again. */
static void band_to(ListView *list, int x, int y)
{
    RECT client;
    HDC dc = GetDC(list->window);

    GetClientRect(list->window, &client);
    if (list->banding) {
        DrawFocusRect(dc, &list->band);
    }
    x = x < client.left ? client.left : x >= client.right ? client.right - 1 : x;
    y = y < client.top ? client.top : y >= client.bottom ? client.bottom - 1 : y;
    list->band.left = list->band_from.x < x ? list->band_from.x : x;
    list->band.right = list->band_from.x < x ? x : list->band_from.x;
    list->band.top = list->band_from.y < y ? list->band_from.y : y;
    list->band.bottom = list->band_from.y < y ? y : list->band_from.y;
    DrawFocusRect(dc, &list->band);
    ReleaseDC(list->window, dc);
    band_select(list);
}

static char folded(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

static BOOL starts_with(const char *text, const char *start, int length)
{
    for (int index = 0; index < length; index++) {
        if (folded(text[index]) != folded(start[index])) {
            return FALSE;
        }
    }

    return TRUE;
}

/*
 * A typed key: a first one finds the next item after the focused one that
 * starts with it ("F" from F01 to F02); one within the time-out extends the
 * search from the focused item ("F2" to F20); one that finds nothing leaves
 * the selection where it is (SW8:8-19). The same letter again within the
 * time-out goes on to the next item it starts (99K:244-252: "l", "l" from
 * Lock to Long File Name).
 */
static void type_ahead(ListView *list, char key)
{
    DWORD now = GetTickCount();
    BOOL extending = list->typed_length > 0 && now - list->typed_at < TYPE_AHEAD_MS &&
                     list->typed_length < TYPE_AHEAD_TEXT - 1;
    BOOL repeated = TRUE;
    int length;
    int from;

    if (!extending) {
        list->typed_length = 0;
    }
    list->typed[list->typed_length++] = key;
    list->typed[list->typed_length] = '\0';
    list->typed_at = now;
    for (int at = 1; at < list->typed_length; at++) {
        repeated = repeated && (list->typed[at] | 0x20) == (list->typed[0] | 0x20);
    }
    length = extending && repeated ? 1 : list->typed_length;
    from = list->focused < 0 ? 0 : extending && !repeated ? list->focused : list->focused + 1;
    for (int step = 0; step < list->count; step++) {
        int index = (from + step) % list->count;

        if (starts_with(list->items[index].text, list->typed, length)) {
            choose(list, index);
            ensure_visible(list, index);
            return;
        }
    }
}

/*
 * A folder's icons keep the places they flowed into when the window grows
 * or shrinks: FOLD, first opened three a row, is still three a row 600 wide,
 * in small icons too (SW4:10, 49-64; SW5's F03). The desktop's, lined up by
 * columns, and an auto-arranged list flow again; so does a list resized in
 * another view (PROVISIONAL).
 */
static void keep_places(ListView *list)
{
    LONG style = GetWindowLongA(list->window, -16);
    UINT view = view_of(list);
    RECT client;

    GetClientRect(list->window, &client);
    if ((view != LVS_ICON && view != LVS_SMALLICON) ||
        (style & (LVS_ALIGNLEFT | LVS_AUTOARRANGE)) != 0 || list->flow_width <= 0 ||
        client.right - client.left == list->flow_width) {
        return;
    }
    for (int index = 0; index < list->count; index++) {
        ListItem *item = &list->items[index];

        if (!item->placed) {
            int x;
            int y;

            icon_layout_rows((DWORD) index, list->flow_width, &x, &y);
            item->placed = TRUE;
            item->at_x = x;
            item->at_y = y;
        }
    }
}

static BOOL any_placed(const ListView *list)
{
    for (int index = 0; index < list->count; index++) {
        if (list->items[index].placed) {
            return TRUE;
        }
    }

    return FALSE;
}

/*
 * LVM_ARRANGE: every item to the grid in screen order (Auto Arrange: SW17;
 * Arrange Icons, after the owner's sort has laid them in its order:
 * SW9:12-23), or each snapped to its nearest slot (Line up Icons: SD5, SW17).
 */
static void arrange(ListView *list, UINT how)
{
    if (how == LVA_SNAPTOGRID && list->count > 0) {
        int count = list->count;
        IconLayoutPoint *corners = HeapAlloc(GetProcessHeap(), 0, 2 * count * sizeof(*corners));
        IconLayoutPoint *lined = corners + count;
        BOOL columns = (GetWindowLongA(list->window, -16) & LVS_ALIGNLEFT) != 0;

        if (corners == 0) {
            return;
        }
        for (int index = 0; index < count; index++) {
            corners[index].x = list->items[index].place.icon.left;
            corners[index].y = list->items[index].place.icon.top + list->scroll;
        }
        icon_layout_snap(corners, (DWORD) count, columns, lined);
        for (int index = 0; index < count; index++) {
            list->items[index].placed = TRUE;
            list->items[index].at_x = lined[index].x - ICON_LAYOUT_SLOT_X;
            list->items[index].at_y = lined[index].y - ICON_LAYOUT_SLOT_Y;
        }
        HeapFree(GetProcessHeap(), 0, corners);
    } else if (view_of(list) == LVS_ICON || view_of(list) == LVS_SMALLICON) {
        RECT client;

        GetClientRect(list->window, &client);
        arrange_in_screen_order(list, &client);
    } else {
        for (int index = 0; index < list->count; index++) {
            list->items[index].placed = FALSE;
        }
    }
    lay_out(list);
    InvalidateRect(list->window, 0, TRUE);
}

/*
 * An item added while others have places of their own takes the first free
 * cell in the view's fill order (SW17:81-87), and keeps it.
 */
static void place_new(ListView *list, ListItem *item)
{
    IconLayoutPoint *taken = HeapAlloc(GetProcessHeap(), 0, (list->count + 1) * sizeof(*taken));
    RECT client;
    BOOL columns = (GetWindowLongA(list->window, -16) & LVS_ALIGNLEFT) != 0;
    int count = 0;
    int x = 0;
    int y = 0;

    if (taken == 0) {
        return;
    }
    GetClientRect(list->window, &client);
    for (int index = 0; index < list->count; index++) {
        if (&list->items[index] != item) {
            taken[count].x = list->items[index].place.cell.left;
            taken[count].y = list->items[index].place.cell.top + list->scroll;
            count++;
        }
    }
    icon_layout_first_free(taken, (DWORD) count, columns,
                           columns ? client.bottom - client.top : client.right - client.left, &x,
                           &y);
    HeapFree(GetProcessHeap(), 0, taken);
    item->placed = TRUE;
    item->at_x = x;
    item->at_y = y;
}

static LRESULT label_notice(ListView *list, UINT code, int index, char *text)
{
    LV_DISPINFO told;

    told.hdr.hwndFrom = list->window;
    told.hdr.idFrom = (UINT) GetDlgCtrlID(list->window);
    told.hdr.code = code;
    told.item.mask = LVIF_TEXT | LVIF_PARAM;
    told.item.iItem = index;
    told.item.iSubItem = 0;
    told.item.state = list->items[index].state;
    told.item.stateMask = 0;
    told.item.pszText = text;
    told.item.cchTextMax = text != 0 ? LIST_TEXT : 0;
    told.item.iImage = 0;
    told.item.lParam = list->items[index].data;

    return SendMessageA(GetParent(list->window), WM_NOTIFY, told.hdr.idFrom, (LPARAM) &told);
}

/* The edit's text laid out as a label is: its lines' widest, and how many. */
static void wrap_text(ListView *list, const char *text, int *widest_out, int *lines_out)
{
    HDC dc = GetDC(list->window);
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    int start = 0;
    int widest = 0;
    int lines = 0;
    int length = text_length(text);

    while (start < length || lines == 0) {
        int end = length;
        int width = text_width(dc, text + start, end - start);

        /* Each line as far as its last space that keeps it within the label's width. */
        while (width > EDIT_TEXT_MAX && end > start) {
            int space = end - 1;

            while (space > start && text[space] != ' ') {
                space--;
            }
            if (space == start) {
                break;
            }
            end = space;
            width = text_width(dc, text + start, end - start);
        }
        if (width > widest) {
            widest = width;
        }
        lines++;
        start = end;
        while (start < length && text[start] == ' ') {
            start++;
        }
    }
    SelectObject(dc, old);
    ReleaseDC(list->window, dc);
    *widest_out = widest > EDIT_TEXT_MAX ? EDIT_TEXT_MAX : widest;
    *lines_out = lines;
}

/* The edit re-laid as the typed text wrapped like a label (SW15:13-16), in large icons. */
static void relay_edit(ListView *list)
{
    char text[LIST_TEXT];
    const IconLayoutPlace *place = &list->items[list->editing].place;
    int widest = 0;
    int lines = 1;
    int width;
    int middle = (place->cell.left + place->cell.right) / 2;

    if (view_of(list) != LVS_ICON) {
        return;
    }
    text[0] = '\0';
    GetWindowTextA(list->edit, text, LIST_TEXT);
    wrap_text(list, text, &widest, &lines);
    width = widest + EDIT_PAD > EDIT_MIN_WIDTH ? widest + EDIT_PAD : EDIT_MIN_WIDTH;
    MoveWindow(list->edit, middle - width / 2 + 1, place->label.top - EDIT_ABOVE, width,
               lines * EDIT_LINE + EDIT_EXTRA, TRUE);
}

/*
 * The edit closed: its text to the owner in LVN_ENDLABELEDITA, NULL when
 * cancelled, and the label taking it when the owner answers TRUE. The edit
 * stays on the screen until the owner has answered: a box the owner shows
 * meanwhile comes up over it (SHOTSW7's W34, a name already taken).
 */
static void end_edit(ListView *list, BOOL keep)
{
    char text[LIST_TEXT];
    int index = list->editing;
    HWND edit = list->edit;
    LRESULT answer = 0;

    if (edit == 0) {
        return;
    }
    text[0] = '\0';
    GetWindowTextA(edit, text, LIST_TEXT);
    list->edit = 0;
    list->editing = -1;
    list->ending = edit;
    if (index >= 0 && index < list->count) {
        answer = label_notice(list, LVN_ENDLABELEDITA, index, keep ? text : 0);
    }
    list->ending = 0;
    DestroyWindow(edit);
    if (index < 0 || index >= list->count) {
        return;
    }
    if (answer != 0 && keep) {
        copy_text(list->items[index].text, text, LIST_TEXT);
        measure(list, &list->items[index]);
        lay_out(list);
        InvalidateRect(list->window, 0, TRUE);
    }
}

/* The list whose label @p edit is, open or being closed: its parent's. */
static ListView *list_editing(HWND edit)
{
    ListView *list = list_of(GetParent(edit));

    return list != 0 && (list->edit == edit || list->ending == edit) ? list : 0;
}

/* The edit's keys: Enter keeps the text, Esc drops it; leaving it keeps it. */
static LRESULT WINAPI edit_procedure(HWND edit, UINT message, WPARAM wparam, LPARAM lparam)
{
    ListView *list = list_editing(edit);
    WNDPROC original = list != 0 ? list->edit_procedure : 0;
    LRESULT result;

    if (list == 0 || original == 0) {
        return DefWindowProcA(edit, message, wparam, lparam);
    }
    /*
     * Being closed, it is still an edit, but no key or focus of its ends it
     * again, and the character Enter or Esc made as it ended it, dispatched
     * by a box its owner shows meanwhile, is not typed into it.
     */
    if (list->edit != edit) {
        if (message == WM_CHAR && (wparam == VK_RETURN || wparam == VK_ESCAPE)) {
            return 0;
        }
        return CallWindowProcA(original, edit, message, wparam, lparam);
    }
    if (message == WM_KEYDOWN && (wparam == VK_RETURN || wparam == VK_ESCAPE)) {
        end_edit(list, wparam == VK_RETURN);
        return 0;
    }
    if (message == WM_CHAR && (wparam == VK_RETURN || wparam == VK_ESCAPE)) {
        return 0;
    }
    if (message == WM_KILLFOCUS) {
        result = CallWindowProcA(original, edit, message, wparam, lparam);
        end_edit(list, TRUE);
        return result;
    }
    return CallWindowProcA(original, edit, message, wparam, lparam);
}

/* LVM_EDITLABELA: the owner asked first, then the edit on the label box grown 2, 1, 4, 1. */
static HWND begin_edit(ListView *list, int index)
{
    RECT label;

    end_edit(list, TRUE);
    if (index < 0 || index >= list->count ||
        label_notice(list, LVN_BEGINLABELEDITA, index, list->items[index].text) != 0) {
        return 0;
    }
    label = rect_of(list->items[index].place.label);
    list->edit =
        CreateWindowExA(0, "EDIT", list->items[index].text, EDIT_STYLE, label.left - 2,
                        label.top - 1, label.right - label.left + 6, label.bottom - label.top + 2,
                        list->window, (HMENU) (DWORD) (index + 1),
                        (HINSTANCE) GetWindowLongA(list->window, -6), 0);
    if (list->edit == 0) {
        return 0;
    }
    list->editing = index;
    SendMessageA(list->edit, WM_SETFONT, (WPARAM) GetStockObject(DEFAULT_GUI_FONT), 0);
    list->edit_procedure = (WNDPROC) GetWindowLongA(list->edit, GWL_WNDPROC);
    SetWindowLongA(list->edit, GWL_WNDPROC, (LONG) edit_procedure);
    SendMessageA(list->edit, EM_SETSEL, 0, -1);
    SetFocus(list->edit);

    return list->edit;
}

/* The widest text column @p column holds, its name's for the first. */
static int widest_in(ListView *list, int column)
{
    HDC dc = GetDC(list->window);
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    int widest = 0;

    for (int index = 0; index < list->count; index++) {
        const char *text =
            column == 0 ? list->items[index].text : list->items[index].sub[column - 1];
        int width = text_width(dc, text, text_length(text));

        if (width > widest) {
            widest = width;
        }
    }
    SelectObject(dc, old);
    ReleaseDC(list->window, dc);

    return widest;
}

/*
 * The header's notices: a column clicked is the owner's LVN_COLUMNCLICK,
 * which sorts by it (SW4:233-241); a column's new width lays the rows out
 * again; a divider double-clicked fits its column (SW4:390-394).
 */
static LRESULT header_told(ListView *list, const NMHEADER *told)
{
    NM_LISTVIEW column;

    switch (told->hdr.code) {
    case HDN_ITEMCLICKA:
        column.hdr.hwndFrom = list->window;
        column.hdr.idFrom = (UINT) GetDlgCtrlID(list->window);
        column.hdr.code = LVN_COLUMNCLICK;
        column.iItem = -1;
        column.iSubItem = told->iItem;
        column.uNewState = 0;
        column.uOldState = 0;
        column.uChanged = 0;
        column.ptAction.x = 0;
        column.ptAction.y = 0;
        column.lParam = 0;
        SendMessageA(GetParent(list->window), WM_NOTIFY, column.hdr.idFrom, (LPARAM) &column);
        return 0;
    case HDN_ITEMCHANGEDA:
    case HDN_TRACKA:
        lay_out(list);
        InvalidateRect(list->window, 0, TRUE);
        return 0;
    case HDN_DIVIDERDBLCLICKA:
        /*
         * The widest text and 24, as "148 for a 124-pixel one" reads
         * (PROVISIONAL: whether the 124 counted the name's icon is unmeasured).
         */
        header_set_width(list->header, told->iItem, widest_in(list, told->iItem) + REPORT_FIT);
        return 0;
    default:
        return 0;
    }
}

/* An item moved byte by byte: a whole one's assignment would be memcpy, which no program links. */
static void move_item(ListItem *to, const ListItem *from)
{
    char *out = (char *) to;
    const char *in = (const char *) from;

    for (unsigned index = 0; index < sizeof(ListItem); index++) {
        out[index] = in[index];
    }
}

/* Items in the order @p compare puts their values in, the focus with its item (LVM_SORTITEMS). */
static void sort_items(ListView *list, LPARAM sort, PFNLVCOMPARE compare)
{
    ListItem moving;

    for (int index = 1; index < list->count; index++) {
        int at = index;

        move_item(&moving, &list->items[index]);
        while (at > 0 && compare(list->items[at - 1].data, moving.data, sort) > 0) {
            move_item(&list->items[at], &list->items[at - 1]);
            at--;
        }
        move_item(&list->items[at], &moving);
    }
    list->focused = -1;
    for (int index = 0; index < list->count; index++) {
        if ((list->items[index].state & LVIS_FOCUSED) != 0) {
            list->focused = index;
        }
        /* As COMCTL32 does, a sort lays the icon views out again in its order. */
        if (view_of(list) == LVS_ICON || view_of(list) == LVS_SMALLICON) {
            list->items[index].placed = FALSE;
        }
    }
    lay_out(list);
    InvalidateRect(list->window, 0, TRUE);
}

static LRESULT answer(ListView *list, UINT message, WPARAM wparam, LPARAM lparam)
{
    int item = (int) wparam;

    switch (message) {
    case LVM_GETITEMCOUNT:
        return list->count;
    case LVM_GETNEXTITEM:
        for (int index = (int) wparam + 1; index < list->count; index++) {
            UINT state = list->items[index].state;

            if (((lparam & LVNI_FOCUSED) == 0 || (state & LVIS_FOCUSED) != 0) &&
                ((lparam & LVNI_SELECTED) == 0 || (state & LVIS_SELECTED) != 0)) {
                return index;
            }
        }
        return -1;
    case LVM_GETITEMRECT: {
        RECT *rect = (RECT *) lparam;

        if (item < 0 || item >= list->count || rect == 0) {
            return FALSE;
        }

        const IconLayoutPlace *place = &list->items[item].place;
        LONG code = rect->left;

        *rect = code == LVIR_ICON    ? rect_of(place->cell)
                : code == LVIR_LABEL ? rect_of(place->label)
                                     : rect_of(place->bounds);
        /* In list view an item's bounds and label run to its column's right (SW13 W20). */
        if (view_of(list) == LVS_LIST && code != LVIR_ICON) {
            rect->right = place->bounds.left + list_column(list);
        }
        return TRUE;
    }
    case LVM_GETITEMPOSITION: {
        POINT *point = (POINT *) lparam;

        if (item < 0 || item >= list->count || point == 0) {
            return FALSE;
        }
        /* The icon's corner, the cell + (8, 2) (SV4:29-58). */
        point->x = list->items[item].place.icon.left;
        point->y = list->items[item].place.icon.top;
        return TRUE;
    }
    case LVM_DELETEALLITEMS:
        end_edit(list, FALSE);
        list->count = 0;
        list->focused = -1;
        lay_out(list);
        InvalidateRect(list->window, 0, TRUE);
        return TRUE;
    case LVM_DELETEITEM:
        if (item < 0 || item >= list->count) {
            return FALSE;
        }
        end_edit(list, FALSE);
        for (int index = item; index + 1 < list->count; index++) {
            move_item(&list->items[index], &list->items[index + 1]);
        }
        list->count--;
        if (list->focused == item) {
            list->focused = -1;
        } else if (list->focused > item) {
            list->focused--;
        }
        lay_out(list);
        InvalidateRect(list->window, 0, TRUE);
        return TRUE;
    case LVM_SETITEMPOSITION:
        if (item < 0 || item >= list->count) {
            return FALSE;
        }
        /* A corner given for the icon: its cell is 21 left and 2 up. */
        list->items[item].placed = TRUE;
        list->items[item].at_x = (short) (lparam & 0xFFFF) - ICON_LAYOUT_SLOT_X;
        list->items[item].at_y =
            (short) ((lparam >> 16) & 0xFFFF) - ICON_LAYOUT_SLOT_Y + list->scroll;
        lay_out(list);
        InvalidateRect(list->window, 0, TRUE);
        return TRUE;
    case LVM_ARRANGE:
        arrange(list, (UINT) wparam);
        return TRUE;
    case LVM_EDITLABELA:
        return (LRESULT) begin_edit(list, item);
    case LVM_GETEDITCONTROL:
        return (LRESULT) list->edit;
    case LVM_ENSUREVISIBLE:
        if (item < 0 || item >= list->count) {
            return FALSE;
        }
        ensure_visible(list, item);
        return TRUE;
    case LVM_INSERTCOLUMNA: {
        const LV_COLUMN *given = (const LV_COLUMN *) lparam;
        HD_ITEM column;

        if (given == 0) {
            return -1;
        }
        column.mask = HDI_FORMAT | HDI_WIDTH | HDI_TEXT;
        column.fmt =
            HDF_STRING | ((given->mask & LVCF_FMT) != 0 ? given->fmt & HDF_JUSTIFYMASK : 0);
        column.cxy = (given->mask & LVCF_WIDTH) != 0 ? given->cx : 0;
        column.pszText = (given->mask & LVCF_TEXT) != 0 ? given->pszText : (char *) "";
        column.cchTextMax = 0;
        column.hbm = 0;
        column.lParam = 0;
        return SendMessageA(list->header, HDM_INSERTITEMA, wparam, (LPARAM) &column);
    }
    case LVM_GETCOLUMNWIDTH:
        return column_of(list, item, 0, 0) < 0 ? 0 : column_of(list, item, 0, 0);
    case LVM_SETCOLUMNWIDTH:
        header_set_width(list->header, item, (int) lparam);
        return TRUE;
    case LVM_SETITEMTEXTA: {
        /* LV_ITEM: iSubItem at 8, pszText at 20. */
        const DWORD *words = (const DWORD *) lparam;
        const char *text = words != 0 ? (const char *) words[5] : 0;
        int sub = words != 0 ? (int) words[2] : -1;

        if (item < 0 || item >= list->count || text == 0 || sub < 0 || sub > LIST_SUBITEMS) {
            return FALSE;
        }
        if (sub == 0) {
            copy_text(list->items[item].text, text, LIST_TEXT);
            measure(list, &list->items[item]);
        } else {
            copy_text(list->items[item].sub[sub - 1], text, LIST_SUBTEXT);
        }
        lay_out(list);
        InvalidateRect(list->window, 0, TRUE);
        return TRUE;
    }
    case LVM_SORTITEMS:
        if (lparam == 0) {
            return FALSE;
        }
        sort_items(list, (LPARAM) wparam, (PFNLVCOMPARE) lparam);
        return TRUE;
    case LVM_GETITEMSTATE:
        return item >= 0 && item < list->count ? (LRESULT) (list->items[item].state & lparam) : 0;
    case LVM_GETSELECTEDCOUNT: {
        int selected = 0;

        for (int index = 0; index < list->count; index++) {
            selected += (list->items[index].state & LVIS_SELECTED) != 0 ? 1 : 0;
        }
        return selected;
    }
    case LVM_SETITEMSTATE: {
        /* LV_ITEM: mask, iItem, iSubItem, state at 12, stateMask at 16. */
        const DWORD *words = (const DWORD *) lparam;

        if (words == 0) {
            return FALSE;
        }
        for (int index = 0; index < list->count; index++) {
            if (item == -1 || index == item) {
                set_state(list, index, (UINT) words[3], (UINT) words[4]);
            }
        }
        return TRUE;
    }
    case LVM_GETITEMTEXTA: {
        /* LV_ITEM: pszText at 20, cchTextMax at 24. */
        DWORD *words = (DWORD *) lparam;
        char *to = words != 0 ? (char *) words[5] : 0;
        int size = words != 0 ? (int) words[6] : 0;

        if (item < 0 || item >= list->count || to == 0 || size <= 0) {
            return 0;
        }
        if (words[2] > 0 && words[2] <= LIST_SUBITEMS) {
            copy_text(to, list->items[item].sub[words[2] - 1], size);
        } else {
            copy_text(to, list->items[item].text, size);
        }
        return text_length(to);
    }
    default:
        return -1;
    }
}

static LRESULT WINAPI list_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    ListView *list = list_of(window);

    if (message == WM_CREATE) {
        ListView *made = HeapAlloc(GetProcessHeap(), 0, sizeof(ListView));
        char *fill = (char *) made;

        if (made == 0) {
            return -1;
        }
        for (unsigned index = 0; index < sizeof(ListView); index++) {
            fill[index] = 0;
        }
        made->window = window;
        made->focused = -1;
        made->editing = -1;
        SetWindowLongA(window, WINDOW_LIST_STATE, (LONG) made);
        /* Explorer's list keeps a hidden header beside it (SD:24-25). */
        made->header = CreateWindowExA(0, "SysHeader32", "", 0x400000C2UL, 0, 0, 0, 0, window, 0,
                                       (HINSTANCE) GetWindowLongA(window, -6), 0);
        return 0;
    }
    if (list == 0) {
        return DefWindowProcA(window, message, wparam, lparam);
    }

    switch (message) {
    case WM_DESTROY:
        if (list->items != 0) {
            HeapFree(GetProcessHeap(), 0, list->items);
        }
        SetWindowLongA(window, WINDOW_LIST_STATE, 0);
        HeapFree(GetProcessHeap(), 0, list);
        return 0;
    case WM_SIZE:
        keep_places(list);
        lay_out(list);
        return 0;
    case WM_STYLECHANGED:
        list->scroll = 0;
        lay_out(list);
        InvalidateRect(window, 0, TRUE);
        return 0;
    case WM_VSCROLL:
        scroll_by_bar(list, (UINT) (wparam & 0xFFFF));
        return 0;
    case WM_HSCROLL:
        scroll_across_by_bar(list, (UINT) (wparam & 0xFFFF));
        return 0;
    case WM_MOUSEWHEEL:
        return turn(list, wparam, lparam);
    case WM_NOTIFY:
        if (((const NMHDR *) lparam)->hwndFrom == list->header) {
            return header_told(list, (const NMHEADER *) lparam);
        }
        return 0;
    case WM_PAINT:
        paint(list);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        for (int index = 0; index < list->count; index++) {
            if ((list->items[index].state & (LVIS_SELECTED | LVIS_FOCUSED)) != 0) {
                redraw_item(list, index);
            }
        }
        return 0;
    /* Typed letters too, for the type-ahead, inside a dialog (99K:229-252: the Open box's list). */
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN: {
        int x = (short) (lparam & 0xFFFF);
        int y = (short) ((lparam >> 16) & 0xFFFF);
        int index = hit(list, x, y);
        BOOL control = message == WM_LBUTTONDOWN && (wparam & MK_CONTROL) != 0;

        SetFocus(window);
        if (index >= 0 && control) {
            /* Ctrl toggles the item and focuses it, the others left as they are. */
            set_state(list, index, (list->items[index].state & LVIS_SELECTED) ^ LVIS_SELECTED,
                      LVIS_SELECTED);
            set_state(list, index, LVIS_FOCUSED, LVIS_FOCUSED);
        } else if (index >= 0 && message == WM_RBUTTONDOWN &&
                   (list->items[index].state & LVIS_SELECTED) != 0) {
            /*
             * A right press on a selected item keeps the selection, the item
             * focused, for a menu of them all (SHOTSW18's W57; SHOTSB5's
             * Restore of four).
             */
            set_state(list, index, LVIS_FOCUSED, LVIS_FOCUSED);
        } else if (index >= 0) {
            choose(list, index);
        } else {
            if (!control) {
                clear_selection(list);
            }
            if (message == WM_LBUTTONDOWN) {
                list->band_from.x = x;
                list->band_from.y = y;
                list->band_keeps = control;
                list->banding = FALSE;
                band_to(list, x, y);
                list->banding = TRUE;
                SetCapture(window);
            }
        }
        if (message == WM_LBUTTONDOWN) {
            notify(list, NM_CLICK);
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (list->banding) {
            band_to(list, (short) (lparam & 0xFFFF), (short) ((lparam >> 16) & 0xFFFF));
        }
        return 0;
    case WM_LBUTTONUP:
        if (list->banding) {
            HDC dc = GetDC(window);

            DrawFocusRect(dc, &list->band);
            ReleaseDC(window, dc);
            list->banding = FALSE;
            if (GetCapture() == window) {
                ReleaseCapture();
            }
        }
        return 0;
    case WM_CHAR:
        if (wparam > ' ' && wparam < 0x7F && list->count > 0) {
            type_ahead(list, (char) wparam);
        }
        return 0;
    case WM_RBUTTONUP:
        notify(list, NM_RCLICK);
        return 0;
    case WM_LBUTTONDBLCLK:
        if (hit(list, (short) (lparam & 0xFFFF), (short) ((lparam >> 16) & 0xFFFF)) >= 0) {
            notify(list, NM_DBLCLK);
        }
        return 0;
    case WM_COMMAND:
        /* Every change to the label's text lays its edit out again, a deletion's too (SW15 W38). */
        if (list->edit != 0 && (HWND) lparam == list->edit && (wparam >> 16) == EN_CHANGE) {
            relay_edit(list);
        }
        return 0;
    case WM_KEYDOWN:
        if (wparam == VK_UP || wparam == VK_DOWN || wparam == VK_LEFT || wparam == VK_RIGHT) {
            step(list, (UINT) wparam);
            if (list->focused >= 0) {
                ensure_visible(list, list->focused);
            }
        } else if ((wparam == VK_HOME || wparam == VK_END) && list->count > 0) {
            /* The first item and the last, chosen as an arrow chooses (SW8 starts each try with Home). */
            choose(list, wparam == VK_HOME ? 0 : list->count - 1);
            ensure_visible(list, list->focused);
        } else if (wparam == VK_RETURN) {
            notify(list, NM_RETURN);
        } else {
            LV_KEYDOWN key;

            key.hdr.hwndFrom = window;
            key.hdr.idFrom = (UINT) GetDlgCtrlID(window);
            key.hdr.code = LVN_KEYDOWN;
            key.wVKey = (WORD) wparam;
            key.flags = 0;
            SendMessageA(GetParent(window), WM_NOTIFY, key.hdr.idFrom, (LPARAM) &key);
        }
        return 0;
    default:
        if (message >= LVM_GETITEMCOUNT && message <= LVM_GETSELECTEDCOUNT) {
            LRESULT answered = answer(list, message, wparam, lparam);

            if (answered != -1 || message == LVM_GETNEXTITEM) {
                return answered;
            }
        }
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

BOOL views_register_lists(HINSTANCE instance)
{
    WNDCLASSA list_class;
    char *fill = (char *) &list_class;

    for (unsigned index = 0; index < sizeof(list_class); index++) {
        fill[index] = 0;
    }
    list_class.style = 0x0008U; /* CS_DBLCLKS */
    list_class.lpfnWndProc = list_procedure;
    list_class.cbWndExtra = 4;
    list_class.hInstance = instance;
    list_class.hCursor = LoadCursorA(0, IDC_ARROW);
    list_class.lpszClassName = "SysListView32";

    return RegisterClassA(&list_class) != 0;
}

int listview_add(HWND window, const char *text, HICON icon, LPARAM data)
{
    ListView *list = list_of(window);

    if (list == 0) {
        return -1;
    }
    if (list->count == list->capacity) {
        int capacity = list->capacity + LIST_GROWTH;
        DWORD bytes = (DWORD) capacity * sizeof(ListItem);
        ListItem *grown = list->items == 0 ? HeapAlloc(GetProcessHeap(), 0, bytes)
                                           : HeapReAlloc(GetProcessHeap(), 0, list->items, bytes);

        if (grown == 0) {
            return -1;
        }
        list->items = grown;
        list->capacity = capacity;
    }

    ListItem *item = &list->items[list->count];

    copy_text(item->text, text, LIST_TEXT);
    item->icon = icon;
    item->data = data;
    item->state = 0;
    for (int sub = 0; sub < LIST_SUBITEMS; sub++) {
        item->sub[sub][0] = '\0';
    }
    item->placed = FALSE;
    list->count++;
    measure(list, item);
    if (any_placed(list) && (GetWindowLongA(list->window, -16) & LVS_AUTOARRANGE) == 0) {
        place_new(list, item);
    }
    lay_out(list);
    redraw_item(list, list->count - 1);

    return list->count - 1;
}

LPARAM listview_data(HWND window, int item)
{
    ListView *list = list_of(window);

    return list != 0 && item >= 0 && item < list->count ? list->items[item].data : 0;
}

int listview_focused(HWND window)
{
    ListView *list = list_of(window);

    return list != 0 ? list->focused : -1;
}

int listview_hit(HWND window, int x, int y)
{
    ListView *list = list_of(window);

    return list != 0 ? hit(list, x, y) : -1;
}

void listview_choose(HWND window, int item)
{
    ListView *list = list_of(window);

    if (list != 0) {
        choose(list, item);
    }
}

void listview_set_text(HWND window, int item, const char *text)
{
    ListView *list = list_of(window);

    if (list == 0 || item < 0 || item >= list->count) {
        return;
    }
    redraw_item(list, item);
    copy_text(list->items[item].text, text, LIST_TEXT);
    measure(list, &list->items[item]);
    lay_out(list);
    redraw_item(list, item);
}

void listview_set_icon(HWND window, int item, HICON icon)
{
    ListView *list = list_of(window);

    if (list == 0 || item < 0 || item >= list->count) {
        return;
    }
    list->items[item].icon = icon;
    redraw_item(list, item);
}

/*
 * The label's edit opened again on @p text, as after a refused name: on the
 * label box that text would have under the item, grown as at the start, not
 * yet wrapped as typing wraps it (SW7:73, 137; SHOTSW7: "Alpha" 37 wide,
 * "Bad:name" 58).
 */
HWND listview_edit_with(HWND window, int index, const char *text)
{
    ListView *list = list_of(window);
    HWND edit = list != 0 ? begin_edit(list, index) : 0;

    if (edit == 0) {
        return 0;
    }

    static ListItem probe;
    const ListItem *item = &list->items[index];
    UINT view = view_of(list);
    RECT label = rect_of(item->place.label);

    copy_text(probe.text, text, LIST_TEXT);
    measure(list, &probe);
    if (view == LVS_ICON) {
        icon_layout_place(item->place.cell.left - ICON_LAYOUT_CELL_LEFT, item->place.cell.top,
                          probe.text_width, (DWORD) probe.lines, &probe.place);
        label = rect_of(probe.place.label);
    } else if (view == LVS_SMALLICON || view == LVS_LIST) {
        icon_layout_place_small(item->place.cell.left, item->place.cell.top, probe.line_width,
                                &probe.place);
        label = rect_of(probe.place.label);
    }
    MoveWindow(edit, label.left - 2, label.top - 1, label.right - label.left + 6,
               label.bottom - label.top + 2, TRUE);
    SetWindowTextA(edit, text);
    SendMessageA(edit, EM_SETSEL, 0, -1);

    return edit;
}

void listview_set_list_minimum(HWND window, int width)
{
    ListView *list = list_of(window);

    if (list != 0) {
        list->list_minimum = width;
        lay_out(list);
        InvalidateRect(window, 0, TRUE);
    }
}

BOOL listview_label_rect(HWND window, int item, RECT *rect)
{
    ListView *list = list_of(window);

    if (list == 0 || item < 0 || item >= list->count) {
        return FALSE;
    }
    *rect = rect_of(list->items[item].place.label);

    return TRUE;
}
