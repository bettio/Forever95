/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Controls Gallery: Windows 95's common controls on five pages of a tab
 * control, for people to try, and for this project's tests to hold the same
 * DLL, unchanged, to what it does on Windows 95.
 *
 *   Progress  three progress bars (plain, smooth, vertical) that Start fills
 *   Sliders   two trackbars, up-down controls (decimal, hexadecimal, wrapping)
 *             and a hot key
 *   List      a list view in any of its four views, with grid lines and full
 *             row selection on request
 *   Tree      a tree view of three levels, all expanded or collapsed at once
 *   Header    a header control, a flat toolbar with text, and an image list
 *             drawn four ways
 * File > Options opens a property sheet of two pages; the status bar names
 * the page, the last thing done, and the progress.
 *
 * It imports InitCommonControls and CreateStatusWindowA by ordinal, as
 * Windows 95's own programs import COMCTL32, and takes the rest by name.
 * With /auto it visits every page, works each a little, opens the property
 * sheet and the About box from inside their own loops, and writes a trace
 * with a shot (PROBESH, G01.BMP ...) at each checkpoint; "/hold N" (hex) stops
 * at checkpoint N.
 */

#include "PROBEPX.H"
#include "PROBESH.H"
#include "CC470.H"

#define GAL_ID "GALLERY"
#define GAL_TIMER 1
#define GAL_PROGRESS_TIMER 2
#define GAL_TICK_MS 500
#define GAL_PAGES 5

#define IDM_OPTIONS 100
#define IDM_EXIT 101
#define IDM_ABOUT 102

#define GAL_ID_TABS 10
#define GAL_ID_STATUS 11
#define GAL_ID_START 201
#define GAL_ID_STOP 202
#define GAL_ID_PERCENT 203
#define GAL_ID_TRACK 210
#define GAL_ID_VTRACK 211
#define GAL_ID_VALUE 212
#define GAL_ID_SPIN 213
#define GAL_ID_HEX 214
#define GAL_ID_WRAP 215
#define GAL_ID_WRAPPED 216
#define GAL_ID_HOTKEY 217
#define GAL_ID_LIST 220
#define GAL_ID_VIEW 221
#define GAL_ID_GRID 222
#define GAL_ID_ROW 223
#define GAL_ID_TREE 230
#define GAL_ID_EXPAND 231
#define GAL_ID_COLLAPSE 232
#define GAL_ID_HEADER 240
#define GAL_ID_TOOLBAR 241
#define GAL_ID_IMAGES 242

/* TB_ADDBITMAP takes a bitmap by number. */
#define GAL_TOOLBAR_BITMAP 300

static const char *const gal_page_names[GAL_PAGES] = {"Progress", "Sliders", "List", "Tree",
                                                      "Header"};

static HINSTANCE gal_instance;
static HWND gal_main;
static HWND gal_tabs;
static HWND gal_status;
static HWND gal_pages[GAL_PAGES];
static HWND gal_bars[3];
static HWND gal_track;
static HWND gal_vtrack;
static HWND gal_spin;
static HWND gal_hex;
static HWND gal_wrap;
static HWND gal_hotkey;
static HWND gal_list;
static HWND gal_tree;
static HWND gal_header;
static HWND gal_toolbar;
static HIMAGELIST gal_small;
static HIMAGELIST gal_large;
static int gal_auto;
static int gal_running;
static DWORD gal_step;
static DWORD gal_wait;
static DWORD gal_hold;
static DWORD gal_checkpoint;
static int gal_holding;
static int gal_in_loop;
static DWORD gal_loop_ticks;
static HTREEITEM gal_roots[3];

/* ---- helpers --------------------------------------------------------------- */

static void gal_status_text(int part, const char *text)
{
    if (gal_status != NULL) {
        SendMessageA(gal_status, SB_SETTEXTA, (WPARAM) part, (LPARAM) text);
    }
}

static void gal_number(char *text, long value)
{
    char digits[12];
    DWORD length = 0;
    DWORD magnitude = value < 0 ? (DWORD) -value : (DWORD) value;

    if (value < 0) {
        *text++ = '-';
    }
    do {
        digits[length++] = (char) ('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude != 0);
    while (length > 0) {
        *text++ = digits[--length];
    }
    *text = '\0';
}

static HWND gal_child(HWND parent, DWORD exstyle, const char *class_name, const char *text,
                      DWORD style, int x, int y, int cx, int cy, int id)
{
    return CreateWindowExA(exstyle, class_name, text, WS_CHILD | WS_VISIBLE | style, x, y, cx, cy,
                           parent, (HMENU) id, gal_instance, NULL);
}

static void gal_font(HWND window)
{
    if (window != NULL) {
        SendMessageA(window, WM_SETFONT, (WPARAM) GetStockObject(ANSI_VAR_FONT), FALSE);
    }
}

static void gal_select(int page)
{
    int index;

    for (index = 0; index < GAL_PAGES; index++) {
        if (gal_pages[index] != NULL) {
            ShowWindow(gal_pages[index], index == page ? SW_SHOW : SW_HIDE);
        }
    }
    gal_status_text(0, gal_page_names[page]);
}

/* ---- the pages ----------------------------------------------------------------- */

static void gal_make_progress(HWND page)
{
    gal_bars[0] = gal_child(page, 0, PROGRESS_CLASSA, "", WS_BORDER, 20, 20, 300, 18, 0);
    gal_bars[1] = gal_child(page, 0, PROGRESS_CLASSA, "", WS_BORDER | PBS_SMOOTH, 20, 50, 300, 18,
                            0);
    gal_bars[2] = gal_child(page, 0, PROGRESS_CLASSA, "", WS_BORDER | PBS_VERTICAL, 340, 20, 18,
                            120, 0);
    gal_font(gal_child(page, 0, "BUTTON", "&Start", BS_PUSHBUTTON, 20, 90, 80, 24, GAL_ID_START));
    gal_font(gal_child(page, 0, "BUTTON", "S&top", BS_PUSHBUTTON, 110, 90, 80, 24, GAL_ID_STOP));
    gal_font(gal_child(page, 0, "STATIC", "0%", SS_LEFT, 210, 94, 60, 16, GAL_ID_PERCENT));
}

static void gal_make_sliders(HWND page)
{
    HWND edit;

    gal_track = gal_child(page, 0, TRACKBAR_CLASSA, "", TBS_AUTOTICKS | TBS_HORZ, 20, 20, 300, 34,
                          GAL_ID_TRACK);
    SendMessageA(gal_track, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageA(gal_track, TBM_SETTICFREQ, 10, 0);
    SendMessageA(gal_track, TBM_SETPAGESIZE, 0, 10);
    gal_vtrack = gal_child(page, 0, TRACKBAR_CLASSA, "", TBS_VERT | TBS_BOTH | TBS_AUTOTICKS, 340,
                           10, 40, 150, GAL_ID_VTRACK);
    SendMessageA(gal_vtrack, TBM_SETRANGE, TRUE, MAKELPARAM(0, 10));
    gal_font(gal_child(page, 0, "STATIC", "Value: 0", SS_LEFT, 20, 60, 120, 16, GAL_ID_VALUE));
    edit = gal_child(page, WS_EX_CLIENTEDGE, "EDIT", "", ES_LEFT, 20, 90, 70, 22, 0);
    gal_font(edit);
    if (probe_cc.CreateUpDownControl != NULL) {
        gal_spin = probe_cc.CreateUpDownControl(WS_CHILD | WS_VISIBLE | UDS_ALIGNRIGHT |
                                                    UDS_SETBUDDYINT | UDS_ARROWKEYS,
                                                0, 0, 0, 0, page, GAL_ID_SPIN, gal_instance, edit,
                                                100, 0, 25);
    }
    edit = gal_child(page, WS_EX_CLIENTEDGE, "EDIT", "", ES_LEFT, 120, 90, 70, 22, 0);
    gal_font(edit);
    if (probe_cc.CreateUpDownControl != NULL) {
        gal_hex = probe_cc.CreateUpDownControl(WS_CHILD | WS_VISIBLE | UDS_ALIGNRIGHT |
                                                   UDS_SETBUDDYINT | UDS_ARROWKEYS,
                                               0, 0, 0, 0, page, GAL_ID_HEX, gal_instance, edit,
                                               255, 0, 200);
        SendMessageA(gal_hex, UDM_SETBASE, 16, 0);
        SendMessageA(gal_hex, UDM_SETPOS, 0, MAKELPARAM(200, 0));
    }
    gal_wrap = gal_child(page, 0, UPDOWN_CLASSA, "", UDS_HORZ | UDS_WRAP, 220, 90, 40, 22,
                         GAL_ID_WRAP);
    SendMessageA(gal_wrap, UDM_SETRANGE, 0, MAKELPARAM(3, 0));
    gal_font(gal_child(page, 0, "STATIC", "0", SS_LEFT, 270, 94, 40, 16, GAL_ID_WRAPPED));
    gal_hotkey = gal_child(page, WS_EX_CLIENTEDGE, HOTKEY_CLASSA, "", 0, 20, 130, 160, 22,
                           GAL_ID_HOTKEY);
    gal_font(gal_hotkey);
}

static void gal_make_list(HWND page)
{
    static const char *const names[] = {"Ant",  "Bee",  "Cat",  "Dog",  "Eel",  "Fox",
                                        "Gnu",  "Hen",  "Ibis", "Jay",  "Kiwi", "Lynx"};
    static const char *const kinds[] = {"insect", "insect", "mammal", "mammal", "fish", "mammal",
                                        "mammal", "bird",   "bird",   "bird",   "bird", "mammal"};
    static const char *const views[] = {"Report", "Icon", "Small icons", "List"};
    LVCOLUMNA column;
    LVITEMA item;
    HWND combo;
    DWORD index;

    gal_list = gal_child(page, WS_EX_CLIENTEDGE, WC_LISTVIEWA, "", LVS_REPORT | LVS_SHOWSELALWAYS,
                         10, 10, 400, 230, GAL_ID_LIST);
    if (gal_small != NULL) {
        SendMessageA(gal_list, LVM_SETIMAGELIST, LVSIL_SMALL, (LPARAM) gal_small);
    }
    if (gal_large != NULL) {
        SendMessageA(gal_list, LVM_SETIMAGELIST, LVSIL_NORMAL, (LPARAM) gal_large);
    }
    probe_zero(&column, sizeof(column));
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
    column.fmt = LVCFMT_LEFT;
    column.cx = 120;
    column.pszText = "Name";
    SendMessageA(gal_list, LVM_INSERTCOLUMNA, 0, (LPARAM) &column);
    column.cx = 100;
    column.pszText = "Kind";
    column.iSubItem = 1;
    SendMessageA(gal_list, LVM_INSERTCOLUMNA, 1, (LPARAM) &column);
    column.fmt = LVCFMT_RIGHT;
    column.cx = 60;
    column.pszText = "Legs";
    column.iSubItem = 2;
    SendMessageA(gal_list, LVM_INSERTCOLUMNA, 2, (LPARAM) &column);
    for (index = 0; index < sizeof(names) / sizeof(names[0]); index++) {
        char legs[8];

        probe_zero(&item, sizeof(item));
        item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
        item.iItem = (int) index;
        item.pszText = (LPSTR) names[index];
        item.iImage = (int) (index % 8);
        item.lParam = (LPARAM) index;
        SendMessageA(gal_list, LVM_INSERTITEMA, 0, (LPARAM) &item);
        item.mask = LVIF_TEXT;
        item.iSubItem = 1;
        item.pszText = (LPSTR) kinds[index];
        SendMessageA(gal_list, LVM_SETITEMTEXTA, index, (LPARAM) &item);
        gal_number(legs, kinds[index][0] == 'i' ? 6 : (kinds[index][0] == 'f' ? 0 :
                                                      (kinds[index][1] == 'i' ? 2 : 4)));
        item.iSubItem = 2;
        item.pszText = legs;
        SendMessageA(gal_list, LVM_SETITEMTEXTA, index, (LPARAM) &item);
    }
    combo = gal_child(page, 0, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL, 420, 10, 110, 100,
                      GAL_ID_VIEW);
    gal_font(combo);
    for (index = 0; index < 4; index++) {
        SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) views[index]);
    }
    SendMessageA(combo, CB_SETCURSEL, 0, 0);
    gal_font(gal_child(page, 0, "BUTTON", "&Grid lines", BS_AUTOCHECKBOX, 420, 50, 120, 18,
                       GAL_ID_GRID));
    gal_font(gal_child(page, 0, "BUTTON", "&Full row", BS_AUTOCHECKBOX, 420, 72, 120, 18,
                       GAL_ID_ROW));
}

static HTREEITEM gal_tree_add(HTREEITEM parent, const char *text, int image, LPARAM lparam)
{
    TVINSERTSTRUCTA insert;

    probe_zero(&insert, sizeof(insert));
    insert.hParent = parent;
    insert.hInsertAfter = TVI_LAST;
    insert.item.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_PARAM;
    insert.item.pszText = (LPSTR) text;
    insert.item.iImage = image;
    insert.item.iSelectedImage = image;
    insert.item.lParam = lparam;
    return (HTREEITEM) SendMessageA(gal_tree, TVM_INSERTITEMA, 0, (LPARAM) &insert);
}

static void gal_make_tree(HWND page)
{
    HTREEITEM pea;

    gal_tree = gal_child(page, WS_EX_CLIENTEDGE, WC_TREEVIEWA, "",
                         TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS, 10,
                         10, 300, 230, GAL_ID_TREE);
    if (gal_small != NULL) {
        SendMessageA(gal_tree, TVM_SETIMAGELIST, TVSIL_NORMAL, (LPARAM) gal_small);
    }
    gal_roots[0] = gal_tree_add(TVI_ROOT, "Fruit", 0, 1);
    gal_tree_add(gal_roots[0], "Apple", 1, 11);
    gal_tree_add(gal_roots[0], "Banana", 2, 12);
    gal_tree_add(gal_roots[0], "Cherry", 3, 13);
    gal_roots[1] = gal_tree_add(TVI_ROOT, "Vegetables", 4, 2);
    gal_tree_add(gal_roots[1], "Carrot", 5, 21);
    pea = gal_tree_add(gal_roots[1], "Pea", 6, 22);
    gal_tree_add(pea, "Green", 7, 221);
    gal_tree_add(pea, "Yellow", 0, 222);
    gal_roots[2] = gal_tree_add(TVI_ROOT, "Minerals", 1, 3);
    gal_tree_add(gal_roots[2], "Quartz", 2, 31);
    gal_font(gal_child(page, 0, "BUTTON", "&Expand all", BS_PUSHBUTTON, 320, 10, 100, 24,
                       GAL_ID_EXPAND));
    gal_font(gal_child(page, 0, "BUTTON", "&Collapse all", BS_PUSHBUTTON, 320, 40, 100, 24,
                       GAL_ID_COLLAPSE));
}

static void gal_expand(HTREEITEM item, UINT how)
{
    while (item != NULL) {
        HTREEITEM child = (HTREEITEM) SendMessageA(gal_tree, TVM_GETNEXTITEM, TVGN_CHILD,
                                                   (LPARAM) item);

        if (child != NULL) {
            SendMessageA(gal_tree, TVM_EXPAND, how, (LPARAM) item);
            gal_expand(child, how);
        }
        item = (HTREEITEM) SendMessageA(gal_tree, TVM_GETNEXTITEM, TVGN_NEXT, (LPARAM) item);
    }
}

static void gal_make_header(HWND page)
{
    static const char *const titles[] = {"Name", "Size", "Type", "Modified"};
    static const int widths[] = {120, 70, 90, 110};
    TBADDBITMAP own;
    TBBUTTON buttons[4];
    HDITEMA item;
    LRESULT first;
    LRESULT strings;
    DWORD index;

    gal_header = gal_child(page, 0, WC_HEADERA, "", HDS_BUTTONS | HDS_HORZ, 10, 10, 420, 22,
                           GAL_ID_HEADER);
    gal_font(gal_header);
    for (index = 0; index < 4; index++) {
        probe_zero(&item, sizeof(item));
        item.mask = HDI_TEXT | HDI_WIDTH | HDI_FORMAT;
        item.cxy = widths[index];
        item.pszText = (LPSTR) titles[index];
        item.fmt = HDF_STRING | (index == 1 ? HDF_RIGHT : HDF_LEFT);
        SendMessageA(gal_header, HDM_INSERTITEMA, index, (LPARAM) &item);
    }
    gal_toolbar = gal_child(page, 0, TOOLBARCLASSNAMEA, "",
                            TBSTYLE_FLAT | TBSTYLE_LIST | CCS_NOPARENTALIGN | CCS_NORESIZE |
                                CCS_NODIVIDER,
                            10, 50, 420, 30, GAL_ID_TOOLBAR);
    SendMessageA(gal_toolbar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    own.hInst = gal_instance;
    own.nID = GAL_TOOLBAR_BITMAP;
    first = SendMessageA(gal_toolbar, TB_ADDBITMAP, 8, (LPARAM) &own);
    strings = SendMessageA(gal_toolbar, TB_ADDSTRINGA, 0, (LPARAM) "One\0Two\0Three\0Four\0");
    probe_zero(buttons, sizeof(buttons));
    for (index = 0; index < 4; index++) {
        buttons[index].iBitmap = (int) (first + index);
        buttons[index].idCommand = (int) (250 + index);
        buttons[index].fsState = TBSTATE_ENABLED;
        buttons[index].fsStyle = index == 3 ? TBSTYLE_CHECK : TBSTYLE_BUTTON;
        buttons[index].iString = (int) (strings + index);
    }
    SendMessageA(gal_toolbar, TB_ADDBUTTONSA, 4, (LPARAM) buttons);
    SendMessageA(gal_toolbar, TB_AUTOSIZE, 0, 0);
    gal_child(page, 0, "STATIC", "", SS_OWNERDRAW, 10, 100, 420, 60, GAL_ID_IMAGES);
}

static void gal_draw_images(const DRAWITEMSTRUCT *item)
{
    static const UINT styles[] = {ILD_NORMAL, ILD_BLEND50, ILD_SELECTED, ILD_TRANSPARENT};
    HBRUSH brush = CreateSolidBrush(RGB(255, 255, 255));
    DWORD index;

    FillRect(item->hDC, &item->rcItem, brush);
    DeleteObject(brush);
    if (gal_large == NULL || probe_cc.ImageList_Draw == NULL) {
        return;
    }
    for (index = 0; index < 4; index++) {
        probe_cc.ImageList_Draw(gal_large, (int) index, item->hDC, (int) (10 + 50 * index), 10,
                                styles[index]);
    }
}

/* ---- tracing ----------------------------------------------------------------------- */

static void gal_trace(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!gal_auto || probe_quiet != 0) {
        return;
    }
    if (message == WM_NOTIFY && lparam != 0) {
        if (((const NMHDR *) lparam)->code == NM_CUSTOMDRAW) {
            return;
        }
        probe_trace_x(kind, window, message, wparam, lparam);
        probe_cc_notify(lparam);
    } else if (message == WM_COMMAND || message == WM_HSCROLL || message == WM_VSCROLL) {
        probe_trace(kind, window, message, wparam, lparam);
    }
}

static int gal_shot(const char *what)
{
    static const char digits[] = "0123456789ABCDEF";
    char name[4];
    MSG message;

    gal_checkpoint++;
    name[0] = 'G';
    name[1] = digits[(gal_checkpoint >> 4) & 15];
    name[2] = digits[gal_checkpoint & 15];
    name[3] = '\0';
    UpdateWindow(gal_main);
    while (PeekMessageA(&message, NULL, WM_PAINT, WM_PAINT, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    probe_in_park();
    probe_start("check");
    probe_str("f", name);
    probe_str("what", what);
    probe_end();
    probe_shot(name, 0);
    if (gal_hold != 0 && gal_checkpoint == gal_hold) {
        gal_holding = 1;
        probe_start("hold");
        probe_u32("n", gal_checkpoint);
        probe_end();
        return 0;
    }
    return 1;
}

static void gal_click(HWND window, long x, long y)
{
    POINT point;

    point.x = x;
    point.y = y;
    ClientToScreen(window, &point);
    probe_in_click(point.x, point.y);
}

static void gal_click_center(HWND window)
{
    RECT rect;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    if (window != NULL) {
        GetClientRect(window, &rect);
    }
    gal_click(window, rect.right / 2, rect.bottom / 2);
}

static void gal_click_tab(int index)
{
    RECT rect;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    SendMessageA(gal_tabs, TCM_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
    gal_click(gal_tabs, (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
}

static void gal_value_line(const char *what, LRESULT value)
{
    probe_start("val");
    probe_str("of", what);
    probe_s32("v", (long) value);
    probe_end();
}

/* ---- the /auto script ----------------------------------------------------------------- */

static int gal_auto_step(void)
{
    switch (gal_step) {
        case 0:
            probe_phase("progress");
            gal_click_center(GetDlgItem(gal_pages[0], GAL_ID_START));
            gal_wait = 3;
            return 1;
        case 1:
            if (gal_wait > 0) {
                gal_wait--;
                return 0;
            }
            gal_click_center(GetDlgItem(gal_pages[0], GAL_ID_STOP));
            return 1;
        case 2:
            gal_value_line("pb_running", gal_running);
            return gal_shot("progress");
        case 3:
            probe_phase("sliders");
            gal_click_tab(1);
            return 1;
        case 4:
            gal_value_line("tab", SendMessageA(gal_tabs, TCM_GETCURSEL, 0, 0));
            SetFocus(gal_track);
            probe_in_key(VK_RIGHT);
            probe_in_key(VK_RIGHT);
            probe_in_key(VK_NEXT);
            return 1;
        case 5:
            gal_value_line("track", SendMessageA(gal_track, TBM_GETPOS, 0, 0));
            {
                RECT rect;

                rect.left = rect.top = rect.right = rect.bottom = 0;
                GetClientRect(gal_spin, &rect);
                gal_click(gal_spin, rect.right / 2, rect.bottom / 4);
            }
            SetFocus(gal_hotkey);
            probe_in_key_down(VK_CONTROL);
            probe_in_key_down(VK_MENU);
            probe_in_key('K');
            probe_in_key_up(VK_MENU);
            probe_in_key_up(VK_CONTROL);
            return 1;
        case 6:
            gal_value_line("spin", SendMessageA(gal_spin, UDM_GETPOS, 0, 0));
            gal_value_line("hotkey", SendMessageA(gal_hotkey, HKM_GETHOTKEY, 0, 0));
            return gal_shot("sliders");
        case 7:
            probe_phase("list");
            gal_click_tab(2);
            return 1;
        case 8:
            SendDlgItemMessageA(gal_pages[2], GAL_ID_VIEW, CB_SETCURSEL, 1, 0);
            SendMessageA(gal_pages[2], WM_COMMAND, MAKEWPARAM(GAL_ID_VIEW, CBN_SELCHANGE),
                         (LPARAM) GetDlgItem(gal_pages[2], GAL_ID_VIEW));
            return 1;
        case 9:
            if (!gal_shot("icons")) {
                return 0;
            }
            SendDlgItemMessageA(gal_pages[2], GAL_ID_VIEW, CB_SETCURSEL, 0, 0);
            SendMessageA(gal_pages[2], WM_COMMAND, MAKEWPARAM(GAL_ID_VIEW, CBN_SELCHANGE),
                         (LPARAM) GetDlgItem(gal_pages[2], GAL_ID_VIEW));
            gal_click_center(GetDlgItem(gal_pages[2], GAL_ID_GRID));
            return 1;
        case 10:
            {
                RECT rect;

                rect.left = LVIR_LABEL;
                rect.top = rect.right = rect.bottom = 0;
                SendMessageA(gal_list, LVM_GETITEMRECT, 2, (LPARAM) &rect);
                gal_click(gal_list, rect.left + 8, (rect.top + rect.bottom) / 2);
            }
            return 1;
        case 11:
            gal_value_line("list_sel",
                           SendMessageA(gal_list, LVM_GETNEXTITEM, (WPARAM) -1, LVNI_SELECTED));
            return gal_shot("report");
        case 12:
            probe_phase("tree");
            gal_click_tab(3);
            return 1;
        case 13:
            gal_click_center(GetDlgItem(gal_pages[3], GAL_ID_EXPAND));
            return 1;
        case 14:
            {
                RECT rect;
                HTREEITEM second = (HTREEITEM) SendMessageA(gal_tree, TVM_GETNEXTITEM,
                                                            TVGN_CHILD, (LPARAM) gal_roots[0]);

                /* TVM_GETITEMRECT takes the item in the rectangle's first field. */
                rect.left = (LONG) second;
                if (second == NULL || !SendMessageA(gal_tree, TVM_GETITEMRECT, TRUE,
                                                    (LPARAM) &rect)) {
                    rect.left = rect.top = rect.right = rect.bottom = 0;
                }
                gal_click(gal_tree, rect.left + 6, (rect.top + rect.bottom) / 2);
            }
            return 1;
        case 15:
            {
                TVITEMA item;

                probe_zero(&item, sizeof(item));
                item.mask = TVIF_PARAM | TVIF_HANDLE;
                item.hItem = (HTREEITEM) SendMessageA(gal_tree, TVM_GETNEXTITEM, TVGN_CARET, 0);
                if (item.hItem != NULL) {
                    SendMessageA(gal_tree, TVM_GETITEMA, 0, (LPARAM) &item);
                }
                gal_value_line("tree_sel", item.hItem != NULL ? (long) item.lParam : -1);
            }
            return gal_shot("tree");
        case 16:
            gal_click_center(GetDlgItem(gal_pages[3], GAL_ID_COLLAPSE));
            probe_phase("header");
            return 1;
        case 17:
            gal_click_tab(4);
            return 1;
        case 18:
            {
                RECT rect;

                rect.left = rect.top = rect.right = rect.bottom = 0;
                SendMessageA(gal_header, HDM_GETITEMRECT, 1, (LPARAM) &rect);
                gal_click(gal_header, (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
                SendMessageA(gal_toolbar, TB_GETITEMRECT, 1, (LPARAM) &rect);
                gal_click(gal_toolbar, (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
            }
            return 1;
        case 19:
            return gal_shot("header");
        case 20:
            probe_phase("options");
            PostMessageA(gal_main, WM_COMMAND, IDM_OPTIONS, 0);
            return 1;
        case 21:
            probe_phase("about");
            PostMessageA(gal_main, WM_COMMAND, IDM_ABOUT, 0);
            return 1;
        case 22:
            probe_phase("exit");
            PostMessageA(gal_main, WM_CLOSE, 0, 0);
            return 1;
        default:
            return 0;
    }
}

/* Inside the property sheet's or the About box's loop. */
static void gal_loop_tick(void)
{
    gal_loop_ticks++;
    if (gal_loop_ticks == 2) {
        gal_shot(gal_in_loop == 1 ? "options" : "about");
    } else if (gal_loop_ticks == 3 && !gal_holding) {
        probe_in_key(gal_in_loop == 1 ? VK_ESCAPE : VK_RETURN);
    } else if (gal_loop_ticks == 6 && !gal_holding) {
        HWND front = GetForegroundWindow();

        if (front != NULL && front != gal_main) {
            PostMessageA(front, WM_COMMAND, IDCANCEL, 0);
        }
    }
}

static void gal_tick(void)
{
    if (gal_in_loop) {
        gal_loop_tick();
        return;
    }
    if (gal_holding) {
        return;
    }
    if (gal_auto_step()) {
        gal_step++;
    }
}

/* ---- options ----------------------------------------------------------------------- */

static BOOL CALLBACK gal_option_proc(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) wparam;
    if (message == WM_INITDIALOG) {
        CheckDlgButton(page, 1001, IsWindowVisible(gal_status) ? 1 : 0);
        SetDlgItemTextA(page, 1002, "Controls Gallery");
        CheckRadioButton(page, 1011, 1013, 1011);
        return TRUE;
    }
    if (message == WM_NOTIFY && lparam != 0) {
        const NMHDR *header = (const NMHDR *) lparam;

        gal_trace('S', page, message, wparam, lparam);
        if (header->code == PSN_APPLY && GetDlgItem(page, 1001) != NULL) {
            ShowWindow(gal_status, IsDlgButtonChecked(page, 1001) ? SW_SHOW : SW_HIDE);
        }
        SetWindowLongA(page, DWL_MSGRESULT, PSNRET_NOERROR);
        return TRUE;
    }
    return FALSE;
}

static void gal_options(void)
{
    PROPSHEETPAGEA pages[2];
    PROPSHEETHEADERA header;
    int answer = -1;

    probe_zero(pages, sizeof(pages));
    pages[0].dwSize = sizeof(PROPSHEETPAGEA);
    pages[0].hInstance = gal_instance;
    pages[0].pszTemplate = "GALP1";
    pages[0].pfnDlgProc = (DLGPROC) gal_option_proc;
    pages[1].dwSize = sizeof(PROPSHEETPAGEA);
    pages[1].hInstance = gal_instance;
    pages[1].pszTemplate = "GALP2";
    pages[1].pfnDlgProc = (DLGPROC) gal_option_proc;
    probe_zero(&header, sizeof(header));
    header.dwSize = sizeof(header);
    header.dwFlags = PSH_PROPSHEETPAGE | PSH_NOAPPLYNOW;
    header.hwndParent = gal_main;
    header.hInstance = gal_instance;
    header.pszCaption = "Gallery Options";
    header.nPages = 2;
    header.ppsp = pages;
    gal_in_loop = 1;
    gal_loop_ticks = 0;
    if (probe_cc.PropertySheetA != NULL) {
        answer = probe_cc.PropertySheetA(&header);
    }
    gal_in_loop = 0;
    if (gal_auto) {
        probe_start("sheet");
        probe_s32("r", answer);
        probe_end();
    }
}

/* ---- procedures ---------------------------------------------------------------------- */

static LRESULT CALLBACK gal_page_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result;

    gal_trace(kind, window, message, wparam, lparam);
    if (message == WM_COMMAND) {
        switch (LOWORD(wparam)) {
            case GAL_ID_START:
                gal_running = 1;
                SetTimer(gal_main, GAL_PROGRESS_TIMER, 100, NULL);
                gal_status_text(1, "Started");
                break;
            case GAL_ID_STOP:
                gal_running = 0;
                KillTimer(gal_main, GAL_PROGRESS_TIMER);
                gal_status_text(1, "Stopped");
                break;
            case GAL_ID_VIEW:
                if (HIWORD(wparam) == CBN_SELCHANGE) {
                    static const DWORD views[] = {LVS_REPORT, LVS_ICON, LVS_SMALLICON, LVS_LIST};
                    LRESULT choice = SendDlgItemMessageA(window, GAL_ID_VIEW, CB_GETCURSEL, 0, 0);
                    DWORD style = (DWORD) GetWindowLongA(gal_list, GWL_STYLE);

                    if (choice >= 0 && choice < 4) {
                        SetWindowLongA(gal_list, GWL_STYLE,
                                       (LONG) ((style & ~(DWORD) LVS_TYPEMASK) | views[choice]));
                    }
                }
                break;
            case GAL_ID_GRID:
            case GAL_ID_ROW: {
                DWORD styles = 0;

                if (IsDlgButtonChecked(window, GAL_ID_GRID)) {
                    styles |= LVS_EX_GRIDLINES;
                }
                if (IsDlgButtonChecked(window, GAL_ID_ROW)) {
                    styles |= LVS_EX_FULLROWSELECT;
                }
                SendMessageA(gal_list, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, (LPARAM) styles);
                break;
            }
            case GAL_ID_EXPAND:
                gal_expand(gal_roots[0], TVE_EXPAND);
                break;
            case GAL_ID_COLLAPSE:
                gal_expand(gal_roots[0], TVE_COLLAPSE);
                break;
            default:
                if (LOWORD(wparam) >= 250 && LOWORD(wparam) < 254) {
                    gal_status_text(1, "Toolbar button");
                }
                break;
        }
        result = 0;
    } else if (message == WM_HSCROLL || message == WM_VSCROLL) {
        char text[24];

        if ((HWND) lparam == gal_track || (HWND) lparam == gal_vtrack) {
            lstrcpyA(text, "Value: ");
            gal_number(text + 7, (long) SendMessageA((HWND) lparam, TBM_GETPOS, 0, 0));
            SetDlgItemTextA(window, GAL_ID_VALUE, text);
            gal_status_text(1, text);
        } else if ((HWND) lparam == gal_wrap) {
            gal_number(text, (long) LOWORD(SendMessageA(gal_wrap, UDM_GETPOS, 0, 0)));
            SetDlgItemTextA(window, GAL_ID_WRAPPED, text);
        }
        result = 0;
    } else if (message == WM_DRAWITEM && wparam == GAL_ID_IMAGES) {
        gal_draw_images((const DRAWITEMSTRUCT *) lparam);
        result = TRUE;
    } else if (message == WM_NOTIFY && lparam != 0 &&
               ((const NMHDR *) lparam)->code == LVN_COLUMNCLICK) {
        gal_status_text(1, "Column clicked");
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_ms_leave();
    return result;
}

static void gal_layout(void)
{
    RECT client;
    RECT status;
    RECT display;
    int index;

    GetClientRect(gal_main, &client);
    status.top = status.bottom = 0;
    if (gal_status != NULL) {
        int parts[3];

        SendMessageA(gal_status, WM_SIZE, 0, 0);
        GetWindowRect(gal_status, &status);
        parts[0] = 120;
        parts[1] = client.right - 120;
        parts[2] = -1;
        SendMessageA(gal_status, SB_SETPARTS, 3, (LPARAM) parts);
    }
    client.bottom -= IsWindowVisible(gal_status) ? status.bottom - status.top : 0;
    MoveWindow(gal_tabs, 4, 4, client.right - 8, client.bottom - 8, TRUE);
    display.left = 4;
    display.top = 4;
    display.right = client.right - 4;
    display.bottom = client.bottom - 4;
    SendMessageA(gal_tabs, TCM_ADJUSTRECT, FALSE, (LPARAM) &display);
    for (index = 0; index < GAL_PAGES; index++) {
        if (gal_pages[index] != NULL) {
            MoveWindow(gal_pages[index], display.left, display.top, display.right - display.left,
                       display.bottom - display.top, TRUE);
        }
    }
}

static void gal_create(HWND window)
{
    TCITEMA item;
    int index;

    gal_main = window;
    gal_status = CreateStatusWindowA(WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, "", window,
                                     GAL_ID_STATUS);
    gal_tabs = gal_child(window, 0, WC_TABCONTROLA, "", WS_CLIPSIBLINGS, 0, 0, 0, 0, GAL_ID_TABS);
    gal_font(gal_tabs);
    for (index = 0; index < GAL_PAGES; index++) {
        probe_zero(&item, sizeof(item));
        item.mask = TCIF_TEXT;
        item.pszText = (LPSTR) gal_page_names[index];
        SendMessageA(gal_tabs, TCM_INSERTITEMA, (WPARAM) index, (LPARAM) &item);
        gal_pages[index] = CreateWindowExA(0, "W95T_GALPAGE", "", WS_CHILD | WS_CLIPCHILDREN, 0, 0,
                                           0, 0, window, NULL, gal_instance, NULL);
    }
    if (probe_cc.ImageList_LoadImageA != NULL) {
        gal_small = probe_cc.ImageList_LoadImageA(gal_instance, "GALS", 16, 0, RGB(255, 0, 255),
                                                  IMAGE_BITMAP, 0);
        gal_large = probe_cc.ImageList_LoadImageA(gal_instance, "GALL", 32, 0, RGB(255, 0, 255),
                                                  IMAGE_BITMAP, 0);
    }
    gal_make_progress(gal_pages[0]);
    gal_make_sliders(gal_pages[1]);
    gal_make_list(gal_pages[2]);
    gal_make_tree(gal_pages[3]);
    gal_make_header(gal_pages[4]);
    gal_layout();
    gal_select(0);
    gal_status_text(1, "Ready");
}

static LRESULT CALLBACK gal_main_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result = 0;

    gal_trace(kind, window, message, wparam, lparam);
    switch (message) {
        case WM_CREATE:
            gal_create(window);
            break;
        case WM_SIZE:
            if (gal_tabs != NULL) {
                gal_layout();
            }
            break;
        case WM_TIMER:
            if (wparam == GAL_TIMER) {
                gal_tick();
            } else if (wparam == GAL_PROGRESS_TIMER && gal_running) {
                char text[16];
                LRESULT position = 0;
                int index;

                for (index = 0; index < 3; index++) {
                    SendMessageA(gal_bars[index], PBM_SETSTEP, 2, 0);
                    position = SendMessageA(gal_bars[index], PBM_STEPIT, 0, 0);
                }
                gal_number(text, (long) position);
                lstrcatA(text, "%");
                SetDlgItemTextA(gal_pages[0], GAL_ID_PERCENT, text);
                gal_status_text(2, text);
            }
            break;
        case WM_NOTIFY:
            if (((const NMHDR *) lparam)->hwndFrom == gal_tabs &&
                ((const NMHDR *) lparam)->code == TCN_SELCHANGE) {
                gal_select((int) SendMessageA(gal_tabs, TCM_GETCURSEL, 0, 0));
            }
            break;
        case WM_COMMAND:
            if (LOWORD(wparam) == IDM_OPTIONS) {
                gal_options();
            } else if (LOWORD(wparam) == IDM_ABOUT) {
                gal_in_loop = 2;
                gal_loop_ticks = 0;
                MessageBoxA(window, "Controls Gallery\r\n\r\nWindows 95's common controls, "
                                    "five pages of them.",
                            "About Controls Gallery", MB_OK | MB_ICONASTERISK);
                gal_in_loop = 0;
            } else if (LOWORD(wparam) == IDM_EXIT) {
                PostMessageA(window, WM_CLOSE, 0, 0);
            }
            break;
        case WM_DESTROY:
            if (gal_small != NULL && probe_cc.ImageList_Destroy != NULL) {
                probe_cc.ImageList_Destroy(gal_small);
            }
            if (gal_large != NULL && probe_cc.ImageList_Destroy != NULL) {
                probe_cc.ImageList_Destroy(gal_large);
            }
            PostQuitMessage(0);
            break;
        default:
            result = DefWindowProcA(window, message, wparam, lparam);
            break;
    }
    probe_ms_leave();
    return result;
}

/* ---- program ---------------------------------------------------------------------------- */

static void gal_register(const char *name, WNDPROC proc, const char *menu, int background)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = gal_instance;
    wc.hIcon = LoadIconA(gal_instance, "GALICON");
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (background + 1);
    wc.lpszMenuName = menu;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

void w95t_entry(void)
{
    MSG message;

    probe_no_fault_box();
    gal_instance = GetModuleHandleA(NULL);
    gal_auto = probe_has_argument("/auto");
    gal_hold = probe_argument_hex("/hold");
    probe_begin(GAL_ID);
    if (gal_auto) {
        probe_in_init(GAL_ID);
        probe_env("start");
        probe_in_park();
    }
    InitCommonControls();
    probe_cc_bind(NULL);
    gal_register("W95T_GAL", gal_main_proc, "GALMENU", COLOR_BTNFACE);
    gal_register("W95T_GALPAGE", gal_page_proc, NULL, COLOR_BTNFACE);
    CreateWindowExA(0, "W95T_GAL", "Controls Gallery", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 10,
                    10, 600, 440, NULL, NULL, gal_instance, NULL);
    if (gal_main == NULL) {
        probe_check(0, "window");
        probe_finish();
        return;
    }
    ShowWindow(gal_main, SW_SHOW);
    UpdateWindow(gal_main);
    if (gal_auto) {
        SetForegroundWindow(gal_main);
        SetTimer(gal_main, GAL_TIMER, GAL_TICK_MS, NULL);
    }
    while (GetMessageA(&message, NULL, 0, 0)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    if (gal_auto) {
        probe_env("end");
        probe_check(!IsWindow(gal_main), "closed");
    }
    probe_finish();
}
