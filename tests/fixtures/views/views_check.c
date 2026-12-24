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
 * The views' own checks (ADR-219), a program compiled with programs/views
 * as SHELL.EXE is: a folder's list of a hundred items, laid out across then
 * down, with the scroll bar its rows need and LVM_ENSUREVISIBLE moving it;
 * the desktop's list, which never scrolls, beside it. It reports through its
 * exit status (ADR-029).
 */

#include "views.h"

#include "app_checks.h"
#include "wheel.h"

#define WM_NCHITTEST 0x0084U
#define HTBOTTOMRIGHT 17
#define WS_HSCROLL 0x00100000UL
#define SM_CXVSCROLL 2

/* A folder window's list (SV4:29) and the desktop's (SD:24). */
#define FOLDER_STYLE 0x52200240UL
#define DESKTOP_STYLE 0x52002A40UL
#define ITEMS 100
#define GW_CHILD 5
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define IDC_SIZEWE MAKEINTRESOURCEA(32644)
#define IDC_SIZENS MAKEINTRESOURCEA(32645)
#define WM_RBUTTONDOWN 0x0204U
#define WM_RBUTTONUP 0x0205U
#define MK_CONTROL 0x0008U
#define WM_MOUSEMOVE 0x0200U
#define WM_LBUTTONUP 0x0202U
#define WM_LBUTTONDBLCLK 0x0203U
/* A 312x271 client inside its scroll bar, as N13's (SV4:113): four icons a row. */
#define WIDTH 328
#define HEIGHT 271

__declspec(dllimport) void WINAPI mouse_event(DWORD dwFlags, DWORD dx, DWORD dy, DWORD dwData,
                                              DWORD dwExtraInfo);

/* The header's notices the frame heard: each code's count, and the last one's item. */
static int heard_click;
static int heard_click_item = -1;
static int heard_begin;
static int heard_track;
static int heard_end;
static int heard_changed;
static int heard_divider_item = -1;
static int heard_column = -1;
static int heard_begin_item = -1;
static int heard_end_null;
/* The edit being closed, and whether it was still shown while its owner was told. */
static HWND ending_edit;
/* The status bar the frame places as its size changes. */
static HWND placed_status;
static int heard_end_shown;
/* What the closing edit said once the messages posted to it were dispatched. */
static char heard_end_kept[16];
static char heard_end_text[16];

#define MK_LBUTTON 0x0001U
#define PM_REMOVE 0x0001U
#define WM_HSCROLL 0x0114U

static volatile int heard_item_changed = -1;
static volatile UINT heard_new_state;
static volatile UINT heard_old_state;
static volatile UINT heard_changed_kind;
static volatile int heard_command;
static volatile int heard_tips;
static volatile int heard_tip_command;
/* The turns of the wheel a list left to the frame. */
static volatile int heard_turns;

static LRESULT WINAPI frame_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_SIZE && placed_status != 0) {
        SendMessageA(placed_status, WM_SIZE, 0, 0);
    }
    if (message == WM_MOUSEWHEEL) {
        heard_turns++;
    }
    if (message == WM_COMMAND) {
        heard_command = (int) (wparam & 0xFFFF);
        return 0;
    }
    if (message == WM_NOTIFY && ((const NMHDR *) lparam)->code == TTN_NEEDTEXTA) {
        NMTTDISPINFOA *info = (NMTTDISPINFOA *) lparam;

        heard_tips++;
        heard_tip_command = (int) info->hdr.idFrom;
        info->lpszText = "Delete";
        return 0;
    }
    if (message == WM_NOTIFY) {
        const NMHEADER *told = (const NMHEADER *) lparam;

        switch (told->hdr.code) {
        case HDN_ITEMCLICKA:
            heard_click++;
            heard_click_item = told->iItem;
            break;
        case HDN_BEGINTRACKA:
            heard_begin++;
            break;
        case HDN_TRACKA:
            heard_track++;
            break;
        case HDN_ENDTRACKA:
            heard_end++;
            break;
        case HDN_ITEMCHANGEDA:
            heard_changed++;
            break;
        case HDN_DIVIDERDBLCLICKA:
            heard_divider_item = told->iItem;
            break;
        case LVN_COLUMNCLICK:
            heard_column = ((const NM_LISTVIEW *) lparam)->iSubItem;
            break;
        case LVN_ITEMCHANGED: {
            const NM_LISTVIEW *changed = (const NM_LISTVIEW *) lparam;

            heard_item_changed = changed->iItem;
            heard_new_state = changed->uNewState;
            heard_old_state = changed->uOldState;
            heard_changed_kind = changed->uChanged;
            break;
        }
        case LVN_BEGINLABELEDITA:
            heard_begin_item = ((const LV_DISPINFO *) lparam)->item.iItem;
            return 0;
        case LVN_ENDLABELEDITA: {
            const char *text = ((const LV_DISPINFO *) lparam)->item.pszText;
            int index = 0;

            heard_end_null = text == 0;
            heard_end_shown = ending_edit != 0 && IsWindowVisible(ending_edit);
            if (ending_edit != 0) {
                MSG posted;

                while (PeekMessageA(&posted, ending_edit, 0, 0, PM_REMOVE)) {
                    DispatchMessageA(&posted);
                }
                heard_end_kept[0] = '\0';
                GetWindowTextA(ending_edit, heard_end_kept, sizeof(heard_end_kept));
            }
            for (; text != 0 && text[index] != '\0' && index < 15; index++) {
                heard_end_text[index] = text[index];
            }
            heard_end_text[index] = '\0';
            return TRUE;
        }
        default:
            break;
        }
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static LPARAM at_point(int x, int y)
{
    return (LPARAM) ((DWORD) (x & 0xFFFF) | ((DWORD) (y & 0xFFFF) << 16));
}

static int column_width(HWND header, int item, int *format)
{
    HD_ITEM read;

    read.mask = HDI_WIDTH | HDI_FORMAT;
    read.cxy = -1;
    read.fmt = -1;
    SendMessageA(header, HDM_GETITEMA, (WPARAM) item, (LPARAM) &read);
    if (format != 0) {
        *format = read.fmt;
    }

    return read.cxy;
}

/*
 * SysHeader32 (SW4, SW13): 17 high in HDM_LAYOUT; a folder's four columns; a
 * click told as HDN_ITEMCLICKA; a divider dragged 40 to the right, told as a
 * track; a double click on a divider told as HDN_DIVIDERDBLCLICKA.
 */
static void headers_check(HINSTANCE instance, HWND frame)
{
    static const char *const titles[4] = {"Name", "Size", "Type", "Modified"};
    static const int widths[4] = {120, 60, 120, 120};
    unsigned long checks = 0;
    HWND header = CreateWindowExA(0, "SysHeader32", "", WS_CHILD | WS_VISIBLE, 0, 0, 400, 17, frame,
                                  (HMENU) 4, instance, 0);
    RECT area = {0, 0, 400, 300};
    HEADER_WINDOWPOS place;
    HD_LAYOUT layout = {&area, &place};
    HD_ITEM column;
    int format = 0;

    if (SendMessageA(header, HDM_LAYOUT, 0, (LPARAM) &layout) && place.cy == 17 &&
        place.cx == 400 && area.top == 17) {
        checks |= APP_VIEWS_HEADER_LAYOUT;
    }
    for (int index = 0; index < 4; index++) {
        column.mask = HDI_TEXT | HDI_WIDTH | HDI_FORMAT;
        column.cxy = widths[index];
        column.pszText = (char *) titles[index];
        column.cchTextMax = 0;
        column.fmt = HDF_STRING | (index == 1 ? HDF_RIGHT : HDF_LEFT);
        column.lParam = 0;
        SendMessageA(header, HDM_INSERTITEMA, (WPARAM) index, (LPARAM) &column);
    }
    if (SendMessageA(header, HDM_GETITEMCOUNT, 0, 0) == 4 &&
        column_width(header, 1, &format) == 60 && (format & HDF_JUSTIFYMASK) == HDF_RIGHT) {
        checks |= APP_VIEWS_HEADER_ITEMS;
    }
    SendMessageA(header, WM_LBUTTONDOWN, 1, at_point(50, 8));
    SendMessageA(header, WM_LBUTTONUP, 0, at_point(50, 8));
    if (heard_click == 1 && heard_click_item == 0) {
        checks |= APP_VIEWS_HEADER_CLICK;
    }
    SendMessageA(header, WM_LBUTTONDOWN, 1, at_point(120, 8));
    SendMessageA(header, WM_MOUSEMOVE, 1, at_point(160, 8));
    SendMessageA(header, WM_LBUTTONUP, 0, at_point(160, 8));
    if (column_width(header, 0, 0) == 160 && column_width(header, 1, 0) == 60 && heard_begin == 1 &&
        heard_track >= 1 && heard_end == 1 && heard_changed >= 1 && heard_click == 1) {
        checks |= APP_VIEWS_HEADER_DRAG;
    }
    SendMessageA(header, WM_LBUTTONDBLCLK, 1, at_point(220, 8));
    if (heard_divider_item == 1) {
        checks |= APP_VIEWS_HEADER_FIT;
    }

    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

static int has_word(const char *word)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        int i = 0;

        while (word[i] != '\0' && line[i] == word[i]) {
            i++;
        }
        if (word[i] == '\0') {
            return 1;
        }
    }

    return 0;
}

static int label_width(HWND list, const char *text)
{
    HDC dc = GetDC(list);
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    SIZE size;
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }
    size.cx = 0;
    size.cy = 0;
    GetTextExtentPoint32A(dc, text, length, &size);
    SelectObject(dc, old);
    ReleaseDC(list, dc);

    return (int) size.cx;
}

static BOOL rect_is(HWND list, int item, int part, int left, int top, int right, int bottom)
{
    RECT rect;

    rect.left = part;
    return SendMessageA(list, LVM_GETITEMRECT, (WPARAM) item, (LPARAM) &rect) &&
           rect.left == left && rect.top == top && rect.right == right && rect.bottom == bottom;
}

/*
 * The other views, by style as COMCTL32 4.00 changes them: small icons in the
 * large icons' places scaled to 112 by 17, those places the ones the items
 * took before the list grew (SHOTSW4), a list in columns as wide as the
 * widest name and 28, and back.
 */
static void modes(HINSTANCE instance, HWND frame)
{
    static const char *const names[5] = {"A", "Bb", "Item two", "Longer name four", "X"};
    unsigned long checks = 0;
    char name[16];
    HWND list = CreateWindowExA(0, "SysListView32", "", FOLDER_STYLE, 0, 0, WIDTH, HEIGHT, frame,
                                (HMENU) 3, instance, 0);
    HICON icon = LoadIconA(0, (const char *) 32512);
    int widest = label_width(list, names[3]);
    POINT at;

    for (int index = 0; index < 20; index++) {
        if (index < 5) {
            listview_add(list, names[index], icon, index);
        } else {
            wsprintfA(name, "N%d", index);
            listview_add(list, name, icon, index);
        }
    }

    /* Grown to 600, the icons stay four a row, as they flowed at 328 (SW4: FOLD at 600 wide). */
    MoveWindow(list, 0, 0, 600, HEIGHT, TRUE);
    SetWindowLongA(list, -16, (LONG) ((FOLDER_STYLE & ~LVS_TYPEMASK) | LVS_SMALLICON));
    if (rect_is(list, 1, LVIR_BOUNDS, 112, 0, 112 + 16 + label_width(list, names[1]) + 4, 17) &&
        rect_is(list, 4, LVIR_ICON, 0, 17, 16, 34) &&
        rect_is(list, 4, LVIR_LABEL, 16, 17, 16 + label_width(list, names[4]) + 4, 34)) {
        checks |= APP_VIEWS_MODES_SMALL;
    }
    SetWindowLongA(list, -16, (LONG) ((FOLDER_STYLE & ~LVS_TYPEMASK) | LVS_LIST));
    /*
     * 271 holds 15 rows: the 17th item heads the second column's second row. An item's bounds
     * and label run to its column's right (SW13 W20).
     */
    if (rect_is(list, 4, LVIR_ICON, 0, 68, 16, 85) &&
        rect_is(list, 4, LVIR_BOUNDS, 0, 68, widest + 28, 85) &&
        rect_is(list, 4, LVIR_LABEL, 16, 68, widest + 28, 85) &&
        rect_is(list, 16, LVIR_ICON, widest + 28, 17, widest + 28 + 16, 34) &&
        rect_is(list, 16, LVIR_BOUNDS, widest + 28, 17, 2 * (widest + 28), 34)) {
        checks |= APP_VIEWS_MODES_LIST;
    }
    SetWindowLongA(list, -16, (LONG) FOLDER_STYLE);
    if (SendMessageA(list, LVM_GETITEMPOSITION, 1, (LPARAM) &at) && at.x == 75 + 21 && at.y == 2) {
        checks |= APP_VIEWS_MODES_BACK;
    }

    /* Small icons in a list 200 wide: two columns of 112 pass it, and it scrolls across (W48). */
    HWND narrow = CreateWindowExA(0, "SysListView32", "", (FOLDER_STYLE & ~LVS_TYPEMASK) | LVS_SMALLICON,
                                  0, 0, 200, HEIGHT, frame, (HMENU) 9, instance, 0);

    for (int index = 0; index < 5; index++) {
        listview_add(narrow, names[index], icon, index);
    }
    if ((GetWindowLongA(narrow, -16) & WS_HSCROLL) != 0) {
        checks |= APP_VIEWS_MODES_ACROSS;
    }

    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

static int WINAPI by_value_descending(LPARAM first, LPARAM second, LPARAM sort)
{
    (void) sort;
    return first < second ? 1 : first > second ? -1 : 0;
}

static int selected_count(HWND list)
{
    int count = 0;

    for (int index = (int) SendMessageA(list, LVM_GETNEXTITEM, (WPARAM) -1, LVNI_SELECTED);
         index >= 0;
         index = (int) SendMessageA(list, LVM_GETNEXTITEM, (WPARAM) index, LVNI_SELECTED)) {
        count++;
    }

    return count;
}

static BOOL selected(HWND list, int item)
{
    return (SendMessageA(list, LVM_GETITEMSTATE, (WPARAM) item, LVIS_SELECTED) & LVIS_SELECTED) !=
           0;
}

/*
 * Details (SW2, SW4, SW13): the header over rows 17 high, the icon at 2 and
 * the name from 18, a row's bounds the columns' sum; a column's width set;
 * a header click told to the owner as LVN_COLUMNCLICK; a divider double
 * clicked fitting the widest name and 24; LVM_SORTITEMS's order.
 */
static void details(HINSTANCE instance, HWND frame)
{
    static const char *const titles[4] = {"Name", "Size", "Type", "Modified"};
    static const int widths[4] = {120, 60, 120, 120};
    static const char *const names[5] = {"Alpha", "Beta", "A much longer name", "Delta", "E"};
    unsigned long checks = 0;
    HWND list = CreateWindowExA(0, "SysListView32", "", (FOLDER_STYLE & ~LVS_TYPEMASK) | LVS_REPORT,
                                0, 0, 500, HEIGHT, frame, (HMENU) 5, instance, 0);
    HICON icon = LoadIconA(0, (const char *) 32512);
    HWND header = GetWindow(list, GW_CHILD);
    LV_COLUMN column;
    RECT rect;
    DWORD item[8];
    char text[16];

    for (int index = 0; index < 4; index++) {
        column.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT;
        column.fmt = index == 1 ? LVCFMT_RIGHT : LVCFMT_LEFT;
        column.cx = widths[index];
        column.pszText = (char *) titles[index];
        column.cchTextMax = 0;
        column.iSubItem = index;
        SendMessageA(list, LVM_INSERTCOLUMNA, (WPARAM) index, (LPARAM) &column);
    }
    for (int index = 0; index < 5; index++) {
        listview_add(list, names[index], icon, index);
        wsprintfA(text, "%dKB", index + 1);
        for (int slot = 0; slot < 8; slot++) {
            item[slot] = 0;
        }
        item[1] = (DWORD) index;
        item[2] = 1;
        item[5] = (DWORD) text;
        SendMessageA(list, LVM_SETITEMTEXTA, (WPARAM) index, (LPARAM) item);
    }
    GetWindowRect(header, &rect);
    if (header != 0 && IsWindowVisible(header) && rect.bottom - rect.top == 17 &&
        rect_is(list, 0, LVIR_BOUNDS, 0, 17, 420, 34) &&
        rect_is(list, 2, LVIR_BOUNDS, 0, 51, 420, 68) &&
        rect_is(list, 2, LVIR_ICON, 2, 51, 18, 68) &&
        rect_is(list, 2, LVIR_LABEL, 18, 51, 120, 68)) {
        checks |= APP_VIEWS_DETAILS_ROWS;
    }
    item[2] = 1;
    item[5] = (DWORD) text;
    item[6] = sizeof(text);
    text[0] = '\0';
    if (SendMessageA(list, LVM_GETITEMTEXTA, 3, (LPARAM) item) == 3 && text[0] == '4' &&
        text[1] == 'K' && SendMessageA(list, LVM_SETCOLUMNWIDTH, 0, 150) &&
        SendMessageA(list, LVM_GETCOLUMNWIDTH, 0, 0) == 150 &&
        rect_is(list, 0, LVIR_BOUNDS, 0, 17, 450, 34)) {
        checks |= APP_VIEWS_DETAILS_WIDTH;
    }
    SendMessageA(header, WM_LBUTTONDOWN, 1, at_point(170, 8));
    SendMessageA(header, WM_LBUTTONUP, 0, at_point(170, 8));
    if (heard_column == 1) {
        checks |= APP_VIEWS_DETAILS_CLICK;
    }
    SendMessageA(header, WM_LBUTTONDBLCLK, 1, at_point(150, 8));
    if (SendMessageA(list, LVM_GETCOLUMNWIDTH, 0, 0) == label_width(list, names[2]) + 24) {
        checks |= APP_VIEWS_DETAILS_FIT;
    }
    listview_choose(list, 1);
    if (SendMessageA(list, LVM_SORTITEMS, 0, (LPARAM) by_value_descending) &&
        listview_data(list, 0) == 4 && listview_data(list, 4) == 0 && listview_focused(list) == 3) {
        checks |= APP_VIEWS_DETAILS_SORT;
    }

    /*
     * A band from below the rows up to the right of Delta's, Beta's and
     * Alpha's names takes only the row whose name's text it reaches, the rest
     * of the Name column not counting (SHOTSW10's W51).
     */
    int past = label_width(list, names[0]);

    past = label_width(list, names[1]) > past ? label_width(list, names[1]) : past;
    past = label_width(list, names[3]) > past ? label_width(list, names[3]) : past;
    past += 18 + 4 + 2;
    SendMessageA(list, WM_LBUTTONDOWN, 1, at_point(300, 110));
    SendMessageA(list, WM_MOUSEMOVE, 1, at_point(past, 40));
    if (past < 18 + label_width(list, names[2]) && selected(list, 2) && selected_count(list) == 1) {
        checks |= APP_VIEWS_DETAILS_BAND;
    }
    SendMessageA(list, WM_LBUTTONUP, 0, at_point(past, 40));

    /* Short enough for a vertical bar, the header still reaches under it (SHOTSW13 W21: 403). */
    RECT inner;
    RECT across;

    MoveWindow(list, 0, 0, 500, 90, TRUE);
    GetClientRect(list, &inner);
    if ((GetWindowLongA(list, -16) & WS_VSCROLL) != 0 && GetWindowRect(header, &across) &&
        across.right - across.left == inner.right + GetSystemMetrics(SM_CXVSCROLL)) {
        checks |= APP_VIEWS_DETAILS_OVERHANG;
    }

    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

static BOOL same_words(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static BOOL window_is(HWND window, int left, int top, int right, int bottom)
{
    RECT rect;

    return GetWindowRect(window, &rect) && rect.left == left && rect.top == top &&
           rect.right == right && rect.bottom == bottom;
}

/*
 * Label editing (SW15, SW16, SW7): the edit on the label box grown 2, 1, 4,
 * 1; from the first key the text wrapped like a label, 28 wide at least and
 * 21 high for a line, 3 above the label and centred on the item; Enter told
 * as LVN_ENDLABELEDITA with the text, the edit still shown, which the label
 * takes when the owner answers TRUE; Esc told with none.
 */
static void labels(HINSTANCE instance, HWND frame)
{
    unsigned long checks = 0;
    HWND list = CreateWindowExA(0, "SysListView32", "", FOLDER_STYLE, 0, 0, WIDTH, HEIGHT, frame,
                                (HMENU) 6, instance, 0);
    HICON icon = LoadIconA(0, (const char *) 32512);
    RECT label;
    char text[16];
    DWORD item[8];

    listview_add(list, "Alpha", icon, 0);
    listview_add(list, "Beta", icon, 1);
    label.left = LVIR_LABEL;
    SendMessageA(list, LVM_GETITEMRECT, 0, (LPARAM) &label);

    HWND edit = (HWND) SendMessageA(list, LVM_EDITLABELA, 0, 0);

    if (edit != 0 && heard_begin_item == 0 &&
        (HWND) SendMessageA(list, LVM_GETEDITCONTROL, 0, 0) == edit &&
        window_is(edit, label.left - 2, label.top - 1, label.right + 4, label.bottom + 1)) {
        checks |= APP_VIEWS_LABEL_BEGIN;
    }
    SendMessageA(edit, WM_CHAR, 'T', 1);
    /* Item 0's icon cell runs 13 to 61, its middle 37: the edit a pixel right of centre, id 1. */
    if (window_is(edit, 37 - 13, label.top - 3, 37 + 15, label.top - 3 + 21) &&
        GetDlgCtrlID(edit) == 1) {
        checks |= APP_VIEWS_LABEL_WRAP;
    }
    /* Every change lays it out again, a deletion's too: emptied, 28 by 21 (SHOTSW15 W38). */
    SetWindowTextA(edit, "A far wider name");
    SendMessageA(edit, WM_CHAR, 's', 1);
    SendMessageA(edit, EM_SETSEL, 0, -1);
    SendMessageA(edit, WM_KEYDOWN, VK_DELETE, 1);
    if (window_is(edit, 37 - 13, label.top - 3, 37 + 15, label.top - 3 + 21)) {
        checks |= APP_VIEWS_LABEL_EMPTIED;
    }
    SetWindowTextA(edit, "Gamma");
    ending_edit = edit;
    /* Enter's character, as TranslateMessage posts it before the key is dispatched. */
    PostMessageA(edit, WM_CHAR, VK_RETURN, 1);
    SendMessageA(edit, WM_KEYDOWN, VK_RETURN, 1);
    /*
     * Still shown while its owner was told, Enter's character kept out of it,
     * gone once the owner has answered (W34).
     */
    if (heard_end_shown && same_words(heard_end_kept, "Gamma") && !IsWindow(edit)) {
        checks |= APP_VIEWS_LABEL_KEPT;
    }
    ending_edit = 0;
    for (int slot = 0; slot < 8; slot++) {
        item[slot] = 0;
    }
    item[5] = (DWORD) text;
    item[6] = sizeof(text);
    text[0] = '\0';
    SendMessageA(list, LVM_GETITEMTEXTA, 0, (LPARAM) item);
    if (!heard_end_null && same_words(heard_end_text, "Gamma") && same_words(text, "Gamma") &&
        SendMessageA(list, LVM_GETEDITCONTROL, 0, 0) == 0) {
        checks |= APP_VIEWS_LABEL_ENTER;
    }
    edit = (HWND) SendMessageA(list, LVM_EDITLABELA, 1, 0);
    SendMessageA(edit, WM_KEYDOWN, VK_ESCAPE, 1);
    text[0] = '\0';
    SendMessageA(list, LVM_GETITEMTEXTA, 1, (LPARAM) item);
    if (edit != 0 && heard_end_null && same_words(text, "Beta") &&
        SendMessageA(list, LVM_GETEDITCONTROL, 0, 0) == 0) {
        checks |= APP_VIEWS_LABEL_ESCAPE;
    }

    /* Opened again on a typed name, the edit is on the label box that name would have (SW7). */
    static char typed[] = "Typed far wider";
    DWORD named[8] = {0};
    RECT wider;

    named[2] = 0;
    named[5] = (DWORD) typed;
    SendMessageA(list, LVM_SETITEMTEXTA, 1, (LPARAM) named);
    wider.left = LVIR_LABEL;
    SendMessageA(list, LVM_GETITEMRECT, 1, (LPARAM) &wider);
    named[5] = (DWORD) "Beta";
    SendMessageA(list, LVM_SETITEMTEXTA, 1, (LPARAM) named);
    edit = listview_edit_with(list, 1, typed);
    text[0] = '\0';
    if (edit != 0) {
        GetWindowTextA(edit, text, sizeof(text));
    }
    if (edit != 0 && same_words(text, typed) &&
        window_is(edit, wider.left - 2, wider.top - 1, wider.right + 4, wider.bottom + 1)) {
        checks |= APP_VIEWS_LABEL_AGAIN;
    }
    if (edit != 0) {
        SendMessageA(edit, WM_KEYDOWN, VK_ESCAPE, 1);
    }

    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

/*
 * Selection (SW8, SW10): Ctrl+click toggles an item and keeps the others; a
 * right press on a selected item keeps them all, on another selects it alone
 * (SHOTSW18 W57); a
 * band dragged from the background selects what it touches while it is
 * dragged; type-ahead moves to the next item starting with the key, extends
 * within the time-out, starts again after it, and stays put on a miss.
 */
static void selection(HINSTANCE instance, HWND frame)
{
    static const char *const names[5] = {"F01", "F02", "F20", "G1", "Apple"};
    unsigned long checks = 0;
    HWND list = CreateWindowExA(0, "SysListView32", "", FOLDER_STYLE, 0, 0, WIDTH, HEIGHT, frame,
                                (HMENU) 7, instance, 0);
    HICON icon = LoadIconA(0, (const char *) 32512);

    for (int index = 0; index < 5; index++) {
        listview_add(list, names[index], icon, index);
    }
    /* Four a row: items 0-3 across the first, the cells at 0, 75, 150, 225. */
    listview_choose(list, 0);
    SendMessageA(list, WM_LBUTTONDOWN, MK_CONTROL | 1, at_point(100, 20));
    SendMessageA(list, WM_LBUTTONUP, MK_CONTROL, at_point(100, 20));
    if (selected(list, 0) && selected(list, 1) && selected_count(list) == 2 &&
        listview_focused(list) == 1) {
        SendMessageA(list, WM_LBUTTONDOWN, MK_CONTROL | 1, at_point(30, 20));
        SendMessageA(list, WM_LBUTTONUP, MK_CONTROL, at_point(30, 20));
        if (!selected(list, 0) && selected(list, 1) && selected_count(list) == 1) {
            checks |= APP_VIEWS_SELECT_CONTROL;
        }
    }
    listview_choose(list, 0);
    SendMessageA(list, WM_LBUTTONDOWN, MK_CONTROL | 1, at_point(100, 20));
    SendMessageA(list, WM_LBUTTONUP, MK_CONTROL, at_point(100, 20));
    SendMessageA(list, WM_RBUTTONDOWN, 2, at_point(30, 20));
    SendMessageA(list, WM_RBUTTONUP, 0, at_point(30, 20));
    if (selected(list, 0) && selected(list, 1) && selected_count(list) == 2 &&
        listview_focused(list) == 0) {
        SendMessageA(list, WM_RBUTTONDOWN, 2, at_point(175, 20));
        SendMessageA(list, WM_RBUTTONUP, 0, at_point(175, 20));
        if (selected(list, 2) && selected_count(list) == 1 && listview_focused(list) == 2) {
            checks |= APP_VIEWS_SELECT_RIGHT;
        }
    }
    SendMessageA(list, WM_LBUTTONDOWN, 1, at_point(5, 70));
    SendMessageA(list, WM_MOUSEMOVE, 1, at_point(100, 10));
    if (selected(list, 0) && selected(list, 1) && !selected(list, 2) && selected_count(list) == 2) {
        checks |= APP_VIEWS_SELECT_BAND;
    }
    SendMessageA(list, WM_LBUTTONUP, 0, at_point(100, 10));
    listview_choose(list, 0);
    SendMessageA(list, WM_CHAR, 'f', 1);
    if (listview_focused(list) == 1) {
        SendMessageA(list, WM_CHAR, '2', 1);
        if (listview_focused(list) == 2 && selected(list, 2) && selected_count(list) == 1) {
            checks |= APP_VIEWS_SELECT_TYPED;
        }
    }
    Sleep(1200);
    SendMessageA(list, WM_CHAR, 'g', 1);
    if (listview_focused(list) == 3) {
        Sleep(1200);
        SendMessageA(list, WM_CHAR, 'z', 1);
        if (listview_focused(list) == 3 && selected(list, 3)) {
            checks |= APP_VIEWS_SELECT_AGAIN;
        }
    }

    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

static BOOL corner_is(HWND list, int item, int x, int y)
{
    POINT at;

    return SendMessageA(list, LVM_GETITEMPOSITION, (WPARAM) item, (LPARAM) &at) && at.x == x &&
           at.y == y;
}

/*
 * Arranging (SD5, SW9, SW17): icons put at the places SHOTSD5 moved them to,
 * lined up as Windows 95 lined them; an item made then taking the first free
 * cell; Arrange putting every item to the grid in screen order, by column in
 * a desktop's columns; Auto Arrange keeping them so, an item moved away
 * taking its new place in that order and an item made going last (SW17);
 * and a sort laying them out in its order.
 */
/*
 * A status bar as a folder window's (SHOTSW6): along its parent's bottom, 19
 * high, a size grip at its right end, which is no window, as COMCTL32's is
 * none, and answers HTBOTTOMRIGHT (run 11's SHOTS shotc); parts set and read
 * back, texts with
 * their lengths, SB_SIMPLE's one part, and each part's rectangle, the second
 * from the first's right and 2 on, ending at the grip.
 */
/*
 * The task band's buttons (SHOTSA, SHOTSW20): four in a band 511 wide are
 * floor(511 / 4) - 3 = 124 wide, 3 apart.
 */
static void tabs_check(HINSTANCE instance, HWND frame)
{
    unsigned long checks = 0;
    HWND tabs = CreateWindowExA(0, "SysTabControl32", "", 0x5400A700UL, 0, 0, 511, 22, frame,
                                (HMENU) 1, instance, 0);
    DWORD item[7] = {0};
    RECT first;
    RECT second;

    for (int index = 0; index < 4; index++) {
        SendMessageA(tabs, TCM_INSERTITEMA, (WPARAM) index, (LPARAM) item);
    }
    if (SendMessageA(tabs, TCM_GETITEMRECT, 0, (LPARAM) &first) &&
        SendMessageA(tabs, TCM_GETITEMRECT, 1, (LPARAM) &second) &&
        first.right - first.left == 124 && second.left == first.right + 3) {
        checks |= APP_VIEWS_TABS_WIDTH;
    }

    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

static void mouse_to(int x, int y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, ((DWORD) x * 65536UL + 32768UL) / 640UL,
                ((DWORD) y * 65536UL + 32768UL) / 480UL, 0, 0);
}

static void take_input(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* The window that has the pointer at (x, y) takes it, as from the mouse itself. */
static void point_at(int x, int y)
{
    mouse_to(x, y);
    take_input();
}

/*
 * The arrow comes back when the pointer goes from its window's edge, where it
 * is a sizing one, onto a list, the task band's buttons or a header; between
 * two columns of the header it shows that a press there moves them.
 */
static void cursor_check(HINSTANCE instance, HWND frame)
{
    static const char *const classes[3] = {"SysListView32", "SysTabControl32", "SysHeader32"};
    static const unsigned long found[3] = {APP_VIEWS_CURSOR_LIST, APP_VIEWS_CURSOR_TABS,
                                           APP_VIEWS_CURSOR_HEADER};
    const HCURSOR arrow = LoadCursorA(0, IDC_ARROW);
    const HCURSOR sizing = LoadCursorA(0, IDC_SIZENS);
    unsigned long checks = 0;
    HWND sized = CreateWindowExA(0, "ViewsCheck", "sized", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100,
                                 100, 300, 200, 0, 0, instance, 0);
    RECT edges;
    RECT client;
    HD_ITEM column;

    GetWindowRect(sized, &edges);
    GetClientRect(sized, &client);
    for (int index = 0; index < 3; index++) {
        HWND view = CreateWindowExA(0, classes[index], "", WS_CHILD | WS_VISIBLE, 0, 0,
                                    client.right, client.bottom, sized, (HMENU) 5, instance, 0);

        if (index == 2) {
            column.mask = HDI_TEXT | HDI_WIDTH | HDI_FORMAT;
            column.cxy = 100;
            column.pszText = "Name";
            column.cchTextMax = 0;
            column.fmt = HDF_STRING | HDF_LEFT;
            column.lParam = 0;
            SendMessageA(view, HDM_INSERTITEMA, 0, (LPARAM) &column);
        }
        point_at(150, edges.bottom - 2);
        BOOL was_sizing = GetCursor() == sizing;

        point_at(150, edges.bottom - 60);
        if (view != 0 && was_sizing && GetCursor() == arrow) {
            checks |= found[index];
        }
        if (index == 2) {
            POINT divider = {100, 20};

            ClientToScreen(view, &divider);
            point_at(divider.x, divider.y);
            if (GetCursor() == LoadCursorA(0, IDC_SIZEWE)) {
                checks |= APP_VIEWS_CURSOR_DIVIDER;
            }
        }
        DestroyWindow(view);
    }

    DestroyWindow(sized);
    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

#define BAR_WIDTH 640
#define BAR_HEIGHT 19

static COLORREF bar_pixels[BAR_WIDTH * BAR_HEIGHT];

/* What the bar shows is what drawing all of it again would show. */
static BOOL shown_as_drawn(HWND status)
{
    BOOL same = TRUE;
    RECT client;

    GetClientRect(status, &client);
    for (int pass = 0; pass < 2; pass++) {
        HDC dc = GetDC(status);

        for (int y = 0; y < client.bottom; y++) {
            for (int x = 0; x < client.right; x++) {
                COLORREF *kept = &bar_pixels[y * BAR_WIDTH + x];
                COLORREF color = GetPixel(dc, x, y);

                same = same && (pass == 0 || *kept == color);
                *kept = color;
            }
        }
        ReleaseDC(status, dc);
        InvalidateRect(status, 0, TRUE);
        UpdateWindow(status);
    }

    return same;
}

/* A window's corner dragged by its status bar's grip, the pointer then taken away. */
static BOOL dragged(HWND sized, int across, int down)
{
    RECT before;
    RECT after;

    GetWindowRect(sized, &before);
    point_at(before.right - 8, before.bottom - 8);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_to(before.right - 8 + across, before.bottom - 8 + down);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    take_input();
    point_at(20, 20);
    GetWindowRect(sized, &after);

    return after.right == before.right + across && after.bottom == before.bottom + down;
}

/* The status bar of a window dragged wider and then narrower, its grip and last part with it. */
static void status_sized_check(HINSTANCE instance, HWND frame)
{
    unsigned long checks = 0;
    int rights[2] = {144, -1};
    HWND sized = CreateWindowExA(0, "ViewsCheck", "sized", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100,
                                 100, 300, 200, 0, 0, instance, 0);

    placed_status = status_make(sized, 40961, instance);
    SendMessageA(placed_status, SB_SETPARTS, 2, (LPARAM) rights);
    SendMessageA(placed_status, SB_SETTEXTA, 0, (LPARAM) "6 object(s)");
    SendMessageA(placed_status, SB_SETTEXTA, 1, (LPARAM) "1.21MB");
    take_input();
    if (dragged(sized, 90, 0) && shown_as_drawn(placed_status)) {
        checks |= APP_VIEWS_STATUS_WIDER;
    }
    if (dragged(sized, -130, 0) && shown_as_drawn(placed_status)) {
        checks |= APP_VIEWS_STATUS_NARROWER;
    }
    if (dragged(sized, 0, 60) && shown_as_drawn(placed_status)) {
        checks |= APP_VIEWS_STATUS_TALLER;
    }
    placed_status = 0;
    DestroyWindow(sized);
    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

static void status_check(HINSTANCE instance, HWND frame)
{
    unsigned long checks = 0;
    HWND status = status_make(frame, 40961, instance);
    RECT client;
    RECT bar;
    RECT part;
    int rights[2] = {144, -1};
    int read[2] = {0, 0};
    char text[64];

    GetClientRect(frame, &client);
    if (status != 0 && GetWindowRect(status, &bar) && bar.left == 0 && bar.right == client.right &&
        bar.bottom == client.bottom && bar.bottom - bar.top == 19 && status_height() == 19 &&
        GetWindow(status, GW_CHILD) == 0 &&
        SendMessageA(status, WM_NCHITTEST, 0,
                     (LPARAM) (((bar.bottom - 2) << 16) | (bar.right - 2))) == HTBOTTOMRIGHT) {
        checks |= APP_VIEWS_STATUS_PLACED;
    }
    if (SendMessageA(status, SB_SETPARTS, 2, (LPARAM) rights) &&
        SendMessageA(status, SB_GETPARTS, 2, (LPARAM) read) == 2 && read[0] == 144 &&
        read[1] == -1 && SendMessageA(status, SB_GETRECT, 0, (LPARAM) &part) && part.left == 0 &&
        part.right == 144 && SendMessageA(status, SB_GETRECT, 1, (LPARAM) &part) &&
        part.left == 146 && part.right == client.right - 16) {
        checks |= APP_VIEWS_STATUS_PARTS;
    }
    SendMessageA(status, SB_SETTEXTA, 0, (LPARAM) "6 object(s) (plus 1 hidden)");
    SendMessageA(status, SB_SETTEXTA, 1, (LPARAM) "1.21MB");
    if ((SendMessageA(status, SB_GETTEXTLENGTHA, 0, 0) & 0xFFFF) == 27 &&
        (SendMessageA(status, SB_GETTEXTA, 1, (LPARAM) text) & 0xFFFF) == 6 &&
        text[0] == '1' && text[5] == 'B' && text[6] == '\0') {
        checks |= APP_VIEWS_STATUS_TEXTS;
    }
    SendMessageA(status, SB_SIMPLE, TRUE, 0);
    SendMessageA(status, SB_SETTEXTA, 255 | SBT_NOBORDERS, (LPARAM) "Help");
    if ((SendMessageA(status, SB_GETTEXTA, 255, (LPARAM) text) & 0xFFFF) == 4 &&
        ((SendMessageA(status, SB_GETTEXTA, 255, (LPARAM) text) >> 16) & SBT_NOBORDERS) != 0 &&
        (SendMessageA(status, SB_GETTEXTA, 1, (LPARAM) text) & 0xFFFF) == 6) {
        checks |= APP_VIEWS_STATUS_SIMPLE;
    }
    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

/*
 * Explorer's toolbar (SHOTSW5, SHOTSW14): twenty entries, buttons 23x22 at
 * y 2 to 24 and separators as wide as they say, 539 in all; a button checked
 * and one grayed, read back; a click telling the parent its command, none
 * from the grayed one, and a check button's click taking its check off; the
 * tip asked of the parent half a second after the
 * pointer rests on Delete, shown with its top left 18 below the pointer.
 */
static void toolbar_check(HINSTANCE instance, HWND frame)
{
    static const TBBUTTON entries[20] = {
        {192, 40962, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
        {0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
        {23, 40994, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
        {24, 28726, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {25, 28727, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
        {0, 28696, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {1, 28697, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {2, 28698, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
        {3, 28699, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
        {5, 28689, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {10, 28691, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
        {15, 28713, TBSTATE_ENABLED, TBSTYLE_CHECK, {0, 0}, 0, 0},
        {16, 28714, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {17, 28715, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
        {18, 28716, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    };
    unsigned long checks = 0;
    HWND toolbar = toolbar_make(frame, 40960, instance, 0);
    TBBUTTON read;
    RECT rect;
    RECT last;
    RECT tip_rect;
    char text[32] = "";

    ShowWindow(toolbar, SW_SHOW);
    SendMessageA(toolbar, TB_ADDBUTTONSA, 20, (LPARAM) entries);
    if (SendMessageA(toolbar, TB_BUTTONCOUNT, 0, 0) == 20 && toolbar_height() == 28 &&
        SendMessageA(toolbar, TB_GETITEMRECT, 2, (LPARAM) &rect) && rect.left == 200 &&
        rect.top == 2 && rect.right == 223 && rect.bottom == 24 &&
        SendMessageA(toolbar, TB_GETITEMRECT, 19, (LPARAM) &last) && last.right == 539 &&
        SendMessageA(toolbar, TB_GETBUTTON, 13, (LPARAM) &read) && read.iBitmap == 5 &&
        read.idCommand == 28689 && read.fsState == TBSTATE_ENABLED &&
        read.fsStyle == TBSTYLE_BUTTON) {
        checks |= APP_VIEWS_TOOLBAR_LAID;
    }
    SendMessageA(toolbar, TB_CHECKBUTTON, 28713, TRUE);
    SendMessageA(toolbar, TB_ENABLEBUTTON, 28696, FALSE);
    if (SendMessageA(toolbar, TB_ISBUTTONCHECKED, 28713, 0) &&
        (SendMessageA(toolbar, TB_GETSTATE, 28696, 0) & TBSTATE_ENABLED) == 0 &&
        SendMessageA(toolbar, TB_COMMANDTOINDEX, 28716, 0) == 19) {
        checks |= APP_VIEWS_TOOLBAR_STATES;
    }
    heard_command = 0;
    SendMessageA(toolbar, WM_LBUTTONDOWN, MK_LBUTTON, at_point(211, 13));
    SendMessageA(toolbar, WM_LBUTTONUP, 0, at_point(211, 13));

    int clicked = heard_command == 40994;

    heard_command = 0;
    SendMessageA(toolbar, WM_LBUTTONDOWN, MK_LBUTTON, at_point(296, 13));
    SendMessageA(toolbar, WM_LBUTTONUP, 0, at_point(296, 13));

    int grayed_quiet = heard_command == 0;

    /* Large Icons, a check button checked above, at 447..470: a click unchecks it. */
    SendMessageA(toolbar, WM_LBUTTONDOWN, MK_LBUTTON, at_point(458, 13));
    SendMessageA(toolbar, WM_LBUTTONUP, 0, at_point(458, 13));
    if (clicked && grayed_quiet && heard_command == 28713 &&
        !SendMessageA(toolbar, TB_ISBUTTONCHECKED, 28713, 0)) {
        checks |= APP_VIEWS_TOOLBAR_CLICK;
    }

    HWND tip = (HWND) SendMessageA(toolbar, TB_GETTOOLTIPS, 0, 0);
    MSG message;

    SetCursorPos(404, 13);
    SendMessageA(toolbar, WM_MOUSEMOVE, 0, at_point(404, 13));
    for (int round = 0; round < 100 && heard_tips == 0; round++) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(20);
    }
    if (tip != 0 && heard_tips != 0 && heard_tip_command == 28689 && IsWindowVisible(tip) &&
        GetWindowRect(tip, &tip_rect) && tip_rect.left == 404 && tip_rect.top == 31 &&
        tip_rect.bottom - tip_rect.top == 17 && GetWindowTextA(tip, text, sizeof(text)) == 6) {
        checks |= APP_VIEWS_TOOLBAR_TIP;
    }
    /* Owned by the toolbar's window, a tool window not topmost (SHOTSW14 W29: 0x80, own). */
    if (tip != 0 && GetWindow(tip, GW_OWNER) == frame &&
        (GetWindowLongA(tip, GWL_EXSTYLE) & 0x0088UL) == 0x0080UL) {
        checks |= APP_VIEWS_TOOLBAR_OWNED;
    }

    /* 28 high, its client the 26 below a divider in shadow and white (SHOTSW14). */
    POINT origin = {0, 0};
    RECT client;

    UpdateWindow(toolbar);

    HDC window_dc = GetWindowDC(toolbar);
    DWORD shadow = GetPixel(window_dc, 100, 0);
    DWORD white = GetPixel(window_dc, 100, 1);

    ReleaseDC(toolbar, window_dc);
    if (GetWindowRect(toolbar, &rect) && ClientToScreen(toolbar, &origin) &&
        GetClientRect(toolbar, &client) && rect.bottom - rect.top == 28 &&
        origin.y == rect.top + 2 && client.bottom == 26 &&
        shadow == (GetSysColor(COLOR_3DSHADOW) & 0xFFFFFFUL) &&
        white == (GetSysColor(COLOR_3DHILIGHT) & 0xFFFFFFUL)) {
        checks |= APP_VIEWS_TOOLBAR_DIVIDER;
    }
    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

/*
 * Across: details five columns of 120 in a list 300 wide, and a list of names
 * in a short window, each with a horizontal bar, details' header moving with
 * its rows (the bar folders1 left out); LVN_ITEMCHANGED telling the item and
 * its states before and after; LVM_GETSELECTEDCOUNT.
 */
static void across(HINSTANCE instance, HWND frame)
{
    unsigned long checks = 0;
    HWND details = CreateWindowExA(0, "SysListView32", "",
                                   (FOLDER_STYLE & ~LVS_TYPEMASK) | LVS_REPORT, 0, 0, 300, HEIGHT,
                                   frame, (HMENU) 6, instance, 0);
    HWND names = CreateWindowExA(0, "SysListView32", "", (FOLDER_STYLE & ~LVS_TYPEMASK) | LVS_LIST,
                                 0, 300, 300, 80, frame, (HMENU) 7, instance, 0);
    HICON icon = LoadIconA(0, (const char *) 32512);
    HWND header = GetWindow(details, GW_CHILD);
    LV_COLUMN column;
    SCROLLINFO info;
    RECT before;
    RECT after;
    DWORD state[8];
    char name[24];

    for (int index = 0; index < 5; index++) {
        column.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT;
        column.fmt = LVCFMT_LEFT;
        column.cx = 120;
        column.pszText = "Column";
        column.cchTextMax = 0;
        column.iSubItem = index;
        SendMessageA(details, LVM_INSERTCOLUMNA, (WPARAM) index, (LPARAM) &column);
    }
    for (int index = 0; index < 4; index++) {
        wsprintfA(name, "Row %d", index);
        listview_add(details, name, icon, index);
    }
    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    GetWindowRect(header, &before);
    if (GetScrollInfo(details, SB_HORZ, &info) && info.nMax == 599 && info.nPage == 300) {
        SendMessageA(details, WM_HSCROLL, SB_PAGEDOWN, 0);
        GetWindowRect(header, &after);
        if (rect_is(details, 0, LVIR_BOUNDS, -(int) info.nPage, 17, 600 - (int) info.nPage, 34) &&
            after.left == before.left - (int) info.nPage) {
            checks |= APP_VIEWS_ACROSS_DETAILS;
        }
    }
    for (int index = 0; index < 40; index++) {
        wsprintfA(name, "Name %d", index);
        listview_add(names, name, icon, index);
    }
    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    if (GetScrollInfo(names, SB_HORZ, &info) && info.nMax > 300 && info.nPage > 0) {
        checks |= APP_VIEWS_ACROSS_LIST;
    }
    for (int slot = 0; slot < 8; slot++) {
        state[slot] = 0;
    }
    state[3] = LVIS_SELECTED;
    state[4] = LVIS_SELECTED;
    heard_item_changed = -1;
    SendMessageA(names, LVM_SETITEMSTATE, 2, (LPARAM) state);

    int told = heard_item_changed == 2 && (heard_new_state & LVIS_SELECTED) != 0 &&
               (heard_old_state & LVIS_SELECTED) == 0 && heard_changed_kind == LVIF_STATE;

    SendMessageA(names, LVM_SETITEMSTATE, (WPARAM) -1, (LPARAM) state);
    if (told && SendMessageA(names, LVM_GETSELECTEDCOUNT, 0, 0) == 40) {
        checks |= APP_VIEWS_ACROSS_CHANGED;
    }
    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

static BOOL turned(HWND list, int by)
{
    return SendMessageA(list, WM_MOUSEWHEEL, (WPARAM) ((DWORD) by << 16), 0) == 1;
}

static int across_or_down(HWND list, int bar)
{
    SCROLLINFO info;

    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    info.nPos = -1;

    return GetScrollInfo(list, bar, &info) ? info.nPos : -1;
}

static HWND wheel_list(HINSTANCE instance, HWND frame, unsigned long view, int height)
{
    HWND list = CreateWindowExA(0, "SysListView32", "", (FOLDER_STYLE & ~LVS_TYPEMASK) | view, 0, 0,
                                WIDTH, height, frame, (HMENU) 11, instance, 0);
    HICON icon = LoadIconA(0, (const char *) 32512);
    char name[16];

    for (int index = 0; index < ITEMS; index++) {
        wsprintfA(name, "Item %d", index);
        listview_add(list, name, icon, index);
    }

    return list;
}

/*
 * The wheel over each view (PROVISIONAL): three halves of a 75 pixel cell a
 * notch in icons, held where they end, and one where no more than two fit;
 * three rows in details; whole columns across in a list; nothing on the
 * desktop, which has no bar. Every turn is answered 1, but one with Ctrl held,
 * which the parent hears.
 */
static void wheel(HINSTANCE instance, HWND frame)
{
    unsigned long checks = 0;
    HWND icons = wheel_list(instance, frame, LVS_ICON, HEIGHT);
    HWND low = wheel_list(instance, frame, LVS_ICON, 100);
    HWND details = wheel_list(instance, frame, LVS_REPORT, HEIGHT);
    HWND names = wheel_list(instance, frame, LVS_LIST, 100);
    HWND still = CreateWindowExA(0, "SysListView32", "", DESKTOP_STYLE, 0, 0, WIDTH, HEIGHT, frame,
                                 (HMENU) 12, instance, 0);
    LV_COLUMN column;
    RECT first;
    RECT next;

    if (turned(icons, -120) && across_or_down(icons, SB_VERT) == 111 && turned(icons, -240) &&
        across_or_down(icons, SB_VERT) == 333 && turned(icons, 120) &&
        across_or_down(icons, SB_VERT) == 222 && turned(icons, 1200) &&
        across_or_down(icons, SB_VERT) == 0 && turned(icons, -60) &&
        across_or_down(icons, SB_VERT) == 0 && turned(icons, -60) &&
        across_or_down(icons, SB_VERT) == 111 &&
        SendMessageA(icons, LVM_GETSELECTEDCOUNT, 0, 0) == 0) {
        checks |= APP_VIEWS_WHEEL_ICONS;
    }
    if (turned(low, -120) && across_or_down(low, SB_VERT) == 37) {
        checks |= APP_VIEWS_WHEEL_PAGE;
    }

    column.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT;
    column.fmt = LVCFMT_LEFT;
    column.cx = 120;
    column.pszText = "Column";
    column.cchTextMax = 0;
    column.iSubItem = 0;
    SendMessageA(details, LVM_INSERTCOLUMNA, 0, (LPARAM) &column);
    if (turned(details, -120) && across_or_down(details, SB_VERT) == 3 * 17) {
        checks |= APP_VIEWS_WHEEL_DETAILS;
    }

    /* The first two items of a column, and the first of the next: a column is their distance. */
    first.left = LVIR_BOUNDS;
    SendMessageA(names, LVM_GETITEMRECT, 0, (LPARAM) &first);
    if (turned(names, -120) && across_or_down(names, SB_VERT) <= 0) {
        int width = first.right - first.left;
        int fit = WIDTH / width;
        int by = fit > 3 ? 3 : (fit > 2 ? fit - 1 : 1);

        next.left = LVIR_BOUNDS;
        SendMessageA(names, LVM_GETITEMRECT, 0, (LPARAM) &next);
        if (across_or_down(names, SB_HORZ) == by * width && next.left == -by * width) {
            checks |= APP_VIEWS_WHEEL_LIST;
        }
    }

    /* An icon put below the desktop's edge is no reason to scroll there. */
    listview_add(still, "Item", LoadIconA(0, (const char *) 32512), 0);
    SendMessageA(still, LVM_SETITEMPOSITION, 0, at_point(21, 400));
    first.left = LVIR_BOUNDS;
    SendMessageA(still, LVM_GETITEMRECT, 0, (LPARAM) &first);
    heard_turns = 0;
    if (turned(still, -120) &&
        rect_is(still, 0, LVIR_BOUNDS, first.left, first.top, first.right, first.bottom) &&
        heard_turns == 0) {
        SendMessageA(icons, WM_MOUSEWHEEL, (WPARAM) ((DWORD) -120 << 16 | MK_CONTROL), 0);
        if (heard_turns == 1 && across_or_down(icons, SB_VERT) == 111) {
            checks |= APP_VIEWS_WHEEL_LEFT;
        }
    }
    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

/*
 * Lists on three threads at once, eight a thread three times over, more than
 * the eight the views once kept for a whole process: each made, filled, lined
 * up, arranged and destroyed while the other threads do the same (ADR-219,
 * folders2's windows, a thread each).
 */
#define THREADS 3
#define THREAD_LISTS 8
#define THREAD_ROUNDS 3
#define THREAD_ITEMS 12

static volatile int thread_right[THREADS];

static DWORD WINAPI lists_thread(void *parameter)
{
    int which = (int) parameter;
    HINSTANCE instance = GetModuleHandleA(0);
    HICON icon = LoadIconA(0, (const char *) 32512);
    int right = 1;
    char name[32];

    for (int round = 0; round < THREAD_ROUNDS; round++) {
        HWND frame = CreateWindowExA(0, "ViewsCheck", "lists", WS_POPUP, 0, 0, 640, 480, 0, 0,
                                     instance, 0);
        HWND lists[THREAD_LISTS];

        for (int index = 0; index < THREAD_LISTS; index++) {
            lists[index] = CreateWindowExA(0, "SysListView32", "", FOLDER_STYLE, 0, 0, WIDTH,
                                           HEIGHT, frame, (HMENU) (index + 1), instance, 0);
            if (lists[index] == 0) {
                right = 0;
                continue;
            }
            for (int item = 0; item < THREAD_ITEMS; item++) {
                wsprintfA(name, "Thread %d item %d", which, item);
                listview_add(lists[index], name, icon, item);
            }
            SendMessageA(lists[index], LVM_ARRANGE, LVA_SNAPTOGRID, 0);
            SendMessageA(lists[index], LVM_ARRANGE, LVA_DEFAULT, 0);
            if (SendMessageA(lists[index], LVM_GETITEMCOUNT, 0, 0) != THREAD_ITEMS) {
                right = 0;
            }
        }
        DestroyWindow(frame);
    }
    thread_right[which] = right;

    return 0;
}

static void threads_check(void)
{
    unsigned long checks = 0;
    HANDLE threads[THREADS];
    DWORD id = 0;
    int right = 1;

    for (int which = 0; which < THREADS; which++) {
        threads[which] = CreateThread(0, 0, lists_thread, (void *) which, 0, &id);
    }
    for (int which = 0; which < THREADS; which++) {
        if (threads[which] == 0 || WaitForSingleObject(threads[which], 20000) != 0 ||
            !thread_right[which]) {
            right = 0;
        }
        if (threads[which] != 0) {
            CloseHandle(threads[which]);
        }
    }
    if (right) {
        checks |= APP_VIEWS_THREADS_LISTS;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}

static void arranging(HINSTANCE instance, HWND frame)
{
    static const POINT moved[6] = {{141, 97},  {266, 202}, {433, 40},
                                   {434, 264}, {536, 312}, {551, 307}};
    static const POINT lined[6] = {{171, 77},  {246, 227}, {396, 77},
                                   {471, 227}, {471, 302}, {546, 302}};
    unsigned long checks = 0;
    HWND list = CreateWindowExA(0, "SysListView32", "", DESKTOP_STYLE, 0, 0, 640, 452, frame,
                                (HMENU) 8, instance, 0);
    HICON icon = LoadIconA(0, (const char *) 32512);
    char name[8];
    BOOL all = TRUE;

    for (int index = 0; index < 6; index++) {
        wsprintfA(name, "I%d", index);
        listview_add(list, name, icon, index);
        SendMessageA(list, LVM_SETITEMPOSITION, (WPARAM) index,
                     at_point((int) moved[index].x, (int) moved[index].y));
        all = all && corner_is(list, index, (int) moved[index].x, (int) moved[index].y);
    }
    if (all) {
        checks |= APP_VIEWS_ARRANGE_PLACED;
    }
    SendMessageA(list, LVM_ARRANGE, LVA_SNAPTOGRID, 0);
    all = TRUE;
    for (int index = 0; index < 6; index++) {
        all = all && corner_is(list, index, (int) lined[index].x, (int) lined[index].y);
    }
    if (all) {
        checks |= APP_VIEWS_ARRANGE_LINED;
    }
    /* No icon sits in the first cell any more: a new one goes there. */
    if (listview_add(list, "New", icon, 6) == 6 && corner_is(list, 6, 21, 2)) {
        checks |= APP_VIEWS_ARRANGE_NEW;
    }
    /* New, in the first column, comes first; I5, in the eighth, last. */
    SendMessageA(list, LVM_ARRANGE, LVA_DEFAULT, 0);
    if (corner_is(list, 6, 21, 2) && corner_is(list, 0, 21, 77) && corner_is(list, 5, 96, 2)) {
        checks |= APP_VIEWS_ARRANGE_GRID;
    }
    /*
     * I0 moved to the far right goes last when Auto Arrange comes on, New staying first, though
     * the list's order has I0 first; Auto, made after, goes after it.
     */
    SendMessageA(list, LVM_SETITEMPOSITION, 0, at_point(551, 307));
    SetWindowLongA(list, -16, (LONG) (DESKTOP_STYLE | LVS_AUTOARRANGE));
    if (corner_is(list, 6, 21, 2) && corner_is(list, 1, 21, 77) && corner_is(list, 0, 96, 2) &&
        listview_add(list, "Auto", icon, 7) == 7 && corner_is(list, 7, 96, 77)) {
        checks |= APP_VIEWS_ARRANGE_AUTO;
    }

    /* Auto Arrange off, a sort still lays the icons out in its own order, as COMCTL32's does. */
    SetWindowLongA(list, -16, (LONG) DESKTOP_STYLE);
    if (SendMessageA(list, LVM_SORTITEMS, 0, (LPARAM) by_value_descending) &&
        listview_data(list, 0) == 7 && corner_is(list, 0, 21, 2) && corner_is(list, 7, 96, 77)) {
        checks |= APP_VIEWS_ARRANGE_SORTED;
    }

    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

static BOOL scroll_shown(HWND list, int *position)
{
    SCROLLINFO info;

    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    info.nMin = 0;
    info.nMax = 0;
    info.nPage = 0;
    info.nPos = 0;
    info.nTrackPos = 0;
    *position = 0;
    if (!GetScrollInfo(list, SB_VERT, &info)) {
        return FALSE;
    }
    *position = info.nPos;

    return info.nMax > (int) info.nPage && info.nPage != 0;
}

void WinMainCRTStartup(void)
{
    HINSTANCE instance = GetModuleHandleA(0);
    WNDCLASSA frame_class;
    char *fill = (char *) &frame_class;
    unsigned long checks = 0;
    char name[16];
    POINT at;
    RECT client;
    RECT rect;
    int position = 0;

    for (unsigned index = 0; index < sizeof(frame_class); index++) {
        fill[index] = 0;
    }
    frame_class.lpfnWndProc = frame_procedure;
    frame_class.hInstance = instance;
    frame_class.lpszClassName = "ViewsCheck";
    if (!views_register(instance) || RegisterClassA(&frame_class) == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    HWND frame = CreateWindowExA(0, "ViewsCheck", "views", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, 0,
                                 0, instance, 0);

    if (has_word("/modes")) {
        modes(instance, frame);
    }
    if (has_word("/header")) {
        headers_check(instance, frame);
    }
    if (has_word("/details")) {
        details(instance, frame);
    }
    if (has_word("/label")) {
        labels(instance, frame);
    }
    if (has_word("/select")) {
        selection(instance, frame);
    }
    if (has_word("/arrange")) {
        arranging(instance, frame);
    }
    if (has_word("/threads")) {
        threads_check();
    }
    if (has_word("/cursor")) {
        cursor_check(instance, frame);
    }
    if (has_word("/sized")) {
        status_sized_check(instance, frame);
    }
    if (has_word("/status")) {
        status_check(instance, frame);
    }
    if (has_word("/tabs")) {
        tabs_check(instance, frame);
    }
    if (has_word("/toolbar")) {
        toolbar_check(instance, frame);
    }
    if (has_word("/across")) {
        across(instance, frame);
    }
    if (has_word("/wheel")) {
        wheel(instance, frame);
    }

    HWND folder = CreateWindowExA(0, "SysListView32", "", FOLDER_STYLE, 0, 0, WIDTH, HEIGHT, frame,
                                  (HMENU) 1, instance, 0);
    HWND desktop = CreateWindowExA(0, "SysListView32", "", DESKTOP_STYLE, 330, 0, WIDTH, HEIGHT,
                                   frame, (HMENU) 2, instance, 0);
    HICON icon = LoadIconA(0, (const char *) 32512);

    for (int index = 0; index < ITEMS; index++) {
        wsprintfA(name, "Item %d", index);
        listview_add(folder, name, icon, index);
        listview_add(desktop, name, icon, index);
    }

    GetClientRect(folder, &client);
    if (SendMessageA(folder, LVM_GETITEMCOUNT, 0, 0) == ITEMS && listview_data(folder, 99) == 99) {
        checks |= APP_VIEWS_SCROLL_MANY;
    }
    /* Across, then down: the client holds 4 a row, so item 5 heads the second. */
    if (SendMessageA(folder, LVM_GETITEMPOSITION, 3, (LPARAM) &at) && at.x == 225 + 21 &&
        at.y == 2 && SendMessageA(folder, LVM_GETITEMPOSITION, 4, (LPARAM) &at) && at.x == 21 &&
        at.y == 77) {
        checks |= APP_VIEWS_SCROLL_ROWS;
    }
    if (scroll_shown(folder, &position) && position == 0) {
        checks |= APP_VIEWS_SCROLL_BAR;
    }
    rect.left = LVIR_BOUNDS;
    if (SendMessageA(folder, LVM_ENSUREVISIBLE, 99, FALSE) && scroll_shown(folder, &position) &&
        position > 0 && SendMessageA(folder, LVM_GETITEMRECT, 99, (LPARAM) &rect) &&
        rect.top >= 0 && rect.bottom <= client.bottom) {
        checks |= APP_VIEWS_SCROLL_VISIBLE;
    }
    /* The desktop fills columns and keeps no scroll bar, whatever it holds. */
    if (!scroll_shown(desktop, &position) &&
        SendMessageA(desktop, LVM_GETITEMPOSITION, 1, (LPARAM) &at) && at.x == 21 && at.y == 77) {
        checks |= APP_VIEWS_SCROLL_DESKTOP;
    }

    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
