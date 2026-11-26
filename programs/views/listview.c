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

#define LIST_VIEWS 8
/* Items are kept in the process heap, grown this many at a time. */
#define LIST_GROWTH 32
#define LIST_TEXT 64
/* How far a line of the scroll bar moves the items (PROVISIONAL: unmeasured). */
#define LIST_LINE 15
#define WINDOW_LIST_SLOT 0

#define COLOR_BACKGROUND 1
#define WHITE_BRUSH 0
#define DT_WORDBREAK 0x0010U
#define DT_NOPREFIX 0x0800U

#define WM_CREATE 0x0001U
#define WM_STYLECHANGED 0x007DU
#define DT_SINGLELINE 0x0020U
#define DT_VCENTER 0x0004U
#define WM_ERASEBKGND 0x0014U
#define WM_GETDLGCODE 0x0087U
#define WM_LBUTTONDBLCLK 0x0203U
#define WM_RBUTTONDOWN 0x0204U
#define WM_RBUTTONUP 0x0205U
#define DLGC_WANTARROWS 0x0001U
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
    IconLayoutPlace place;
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
    ListItem *items;
} ListView;

static ListView lists[LIST_VIEWS];

static ListView *list_of(HWND window)
{
    LONG slot = GetWindowLongA(window, WINDOW_LIST_SLOT);

    return slot > 0 && slot <= LIST_VIEWS && lists[slot - 1].window == window ? &lists[slot - 1]
                                                                              : 0;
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
static void measure(ListView *list, ListItem *item)
{
    HDC dc = GetDC(list->window);
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    int length = text_length(item->text);
    int whole = text_width(dc, item->text, length);

    item->lines = 1;
    item->text_width = whole;
    item->line_width = whole;
    if (whole > ICON_LAYOUT_TEXT_MAX) {
        for (int split = length - 1; split > 0; split--) {
            if (item->text[split] != ' ') {
                continue;
            }

            int first = text_width(dc, item->text, split);

            if (first <= ICON_LAYOUT_TEXT_MAX) {
                int second = text_width(dc, item->text + split + 1, length - split - 1);

                item->lines = 2;
                item->text_width = first > second ? first : second;
                break;
            }
        }
        if (item->text_width > ICON_LAYOUT_TEXT_MAX) {
            item->text_width = ICON_LAYOUT_TEXT_MAX;
        }
    }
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

    return widest + ICON_LAYOUT_LIST_EXTRA;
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
 * Each item's cell: down then across, as many a column as the client's
 * height holds, with LVS_ALIGNLEFT (the desktop); across then down, as many
 * a row as its width holds, without it (a folder: style 0x52200240, SV4:29),
 * moved up by the scroll.
 */
static void lay_out(ListView *list)
{
    RECT client;
    BOOL columns = (GetWindowLongA(list->window, -16) & LVS_ALIGNLEFT) != 0;
    UINT view = view_of(list);
    int column = view == LVS_LIST ? list_column(list) : 0;

    GetClientRect(list->window, &client);
    list->height = 0;
    for (int index = 0; index < list->count; index++) {
        ListItem *item = &list->items[index];
        int x;
        int y;

        if (view == LVS_SMALLICON) {
            icon_layout_small_grid((DWORD) index, client.right - client.left, &x, &y);
            icon_layout_place_small(x, y, item->line_width, &item->place);
        } else if (view == LVS_LIST) {
            icon_layout_list_grid((DWORD) index, client.bottom - client.top, column, &x, &y);
            icon_layout_place_small(x, y, item->line_width, &item->place);
        } else {
            if (columns) {
                icon_layout_grid((DWORD) index, client.bottom - client.top, &x, &y);
            } else {
                icon_layout_rows((DWORD) index, client.right - client.left, &x, &y);
            }
            icon_layout_place(x, y, item->text_width, (DWORD) item->lines, &item->place);
        }
        if (item->place.bounds.bottom > list->height) {
            list->height = item->place.bounds.bottom;
        }
    }
    update_scroll(list, client.bottom - client.top);
    for (int index = 0; index < list->count; index++) {
        IconLayoutPlace *place = &list->items[index].place;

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
    notify(list, LVN_ITEMCHANGED);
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

static void paint(ListView *list)
{
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(list->window, &paint);
    BOOL focused = GetFocus() == list->window;
    LONG style = GetWindowLongA(list->window, -16);
    BOOL desktop = (style & LVS_NOSCROLL) != 0;
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));

    FillRect(dc, &paint.rcPaint, GetSysColorBrush(desktop ? COLOR_BACKGROUND : COLOR_WINDOW));
    SetBkMode(dc, TRANSPARENT);
    for (int index = 0; index < list->count; index++) {
        ListItem *item = &list->items[index];
        BOOL lit = focused && (item->state & LVIS_SELECTED) != 0;
        RECT label = rect_of(item->place.label);
        RECT text = label;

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
            /* The desktop's labels are white on its colour (D01); a folder's the window's text. */
            SetTextColor(dc, desktop ? 0x00FFFFFFUL : GetSysColor(COLOR_WINDOWTEXT));
        }
        text.left += ICON_LAYOUT_LABEL_PAD;
        text.right -= ICON_LAYOUT_LABEL_PAD;
        text.top += 1;
        DrawTextA(dc, item->text, -1, &text, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
        if (focused && index == list->focused) {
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

        *rect = rect->left == LVIR_ICON    ? rect_of(place->cell)
                : rect->left == LVIR_LABEL ? rect_of(place->label)
                                           : rect_of(place->bounds);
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
    case LVM_ENSUREVISIBLE:
        if (item < 0 || item >= list->count) {
            return FALSE;
        }
        ensure_visible(list, item);
        return TRUE;
    case LVM_GETITEMSTATE:
        return item >= 0 && item < list->count ? (LRESULT) (list->items[item].state & lparam) : 0;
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
        copy_text(to, list->items[item].text, size);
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
        for (int slot = 0; slot < LIST_VIEWS; slot++) {
            if (lists[slot].window == 0) {
                lists[slot].window = window;
                lists[slot].count = 0;
                lists[slot].capacity = 0;
                lists[slot].items = 0;
                lists[slot].scroll = 0;
                lists[slot].height = 0;
                lists[slot].focused = -1;
                SetWindowLongA(window, WINDOW_LIST_SLOT, slot + 1);
                /* Explorer's list keeps a hidden header beside it (SD:24-25). */
                CreateWindowExA(0, "SysHeader32", "", 0x400000C2UL, 0, 0, 0, 0, window, 0,
                                (HINSTANCE) GetWindowLongA(window, -6), 0);
                return 0;
            }
        }
        return -1;
    }
    if (list == 0) {
        return DefWindowProcA(window, message, wparam, lparam);
    }

    switch (message) {
    case WM_DESTROY:
        if (list->items != 0) {
            HeapFree(GetProcessHeap(), 0, list->items);
        }
        list->items = 0;
        list->window = 0;
        return 0;
    case WM_SIZE:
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
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN: {
        int index = hit(list, (short) (lparam & 0xFFFF), (short) ((lparam >> 16) & 0xFFFF));

        SetFocus(window);
        if (index >= 0) {
            choose(list, index);
        } else {
            clear_selection(list);
        }
        if (message == WM_LBUTTONDOWN) {
            notify(list, NM_CLICK);
        }
        return 0;
    }
    case WM_RBUTTONUP:
        notify(list, NM_RCLICK);
        return 0;
    case WM_LBUTTONDBLCLK:
        if (hit(list, (short) (lparam & 0xFFFF), (short) ((lparam >> 16) & 0xFFFF)) >= 0) {
            notify(list, NM_DBLCLK);
        }
        return 0;
    case WM_KEYDOWN:
        if (wparam == VK_UP || wparam == VK_DOWN || wparam == VK_LEFT || wparam == VK_RIGHT) {
            step(list, (UINT) wparam);
            if (list->focused >= 0) {
                ensure_visible(list, list->focused);
            }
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
        if (message >= LVM_GETITEMCOUNT && message <= LVM_GETITEMTEXTA) {
            LRESULT answered = answer(list, message, wparam, lparam);

            if (answered != -1 || message == LVM_GETNEXTITEM) {
                return answered;
            }
        }
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

static LRESULT WINAPI header_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

BOOL views_register_lists(HINSTANCE instance)
{
    WNDCLASSA list_class;
    WNDCLASSA header_class;
    char *fill = (char *) &list_class;

    for (unsigned index = 0; index < sizeof(list_class); index++) {
        fill[index] = 0;
    }
    header_class = list_class;
    list_class.style = 0x0008U; /* CS_DBLCLKS */
    list_class.lpfnWndProc = list_procedure;
    list_class.cbWndExtra = 4;
    list_class.hInstance = instance;
    list_class.lpszClassName = "SysListView32";
    header_class.lpfnWndProc = header_procedure;
    header_class.hInstance = instance;
    header_class.lpszClassName = "SysHeader32";

    return RegisterClassA(&list_class) != 0 && RegisterClassA(&header_class) != 0;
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
    list->count++;
    measure(list, item);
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

BOOL listview_label_rect(HWND window, int item, RECT *rect)
{
    ListView *list = list_of(window);

    if (list == 0 || item < 0 || item >= list->count) {
        return FALSE;
    }
    *rect = rect_of(list->items[item].place.label);

    return TRUE;
}
