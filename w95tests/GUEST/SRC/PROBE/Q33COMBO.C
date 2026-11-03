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
 * The combo box, the COMBOBOX class, as a dialog holds it.
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 330,40 290x200) owns the step timer and
 * first holds three combo boxes of its own in the system font, one of each
 * kind, for their sizes and parts. Then dialog d (Q33COMBO.RC's Q33D, MS Sans
 * Serif 8, no owner) holds cs (CBS_SIMPLE), cd (CBS_DROPDOWN) and cl
 * (CBS_DROPDOWNLIST | CBS_SORT, Notepad's Page Setup kind). cs, cd, cl, cd's
 * edit ed, and the lists cd and cl drop down, ld and ll, are subclassed, so
 * that everything they are sent is traced under their names; the message loop
 * hands d IsDialogMessageA first, as a program with a modeless dialog does.
 *
 * Trace kinds: S, D, G and R as in every probe, X for the DLGPROC. WM_TIMER
 * and the caret's WM_SYSTIMER are never traced: their count is the clock's.
 * Pointers in messages print as 1 (or 0), never their value; a message that
 * carries a string has it on a "str" line of its own.
 *
 * Each tick of the step timer does one step:
 *   - mstruct: m's combo boxes, their heights, children, classes and lists;
 *   - dlg, dstruct, find: d made and shown, its combo boxes' parts, and which
 *     list drops down for which;
 *   - cb_fill ... cb_reset, cb_sort, cb_kinds: every CB_ message, with bad
 *     indexes, the sorted order, and the text of each kind;
 *   - focus, px_closed: where the focus goes, and closed combo boxes' pixels;
 *   - btn_click ... bar_click: presses with mouse_event on the button, on
 *     the items, outside, on the list's own bar, and one press dragged into
 *     the list;
 *   - keys_l ... letters2, f4_alt, dlgcode, enter_drop ... tab_drop, ext_ui:
 *     keys closed and dropped, what the dialog is asked and told;
 *   - simple: the CBS_SIMPLE box's list;
 *   - place: a list dropping where the screen ends;
 *   - destroy: the dialog destroyed with a list down.
 * Pixels are one character each, with Q20MENU's letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own. Text is
 * drawn in the reference machine's font, so rows with text only describe that
 * machine.
 */

#include "PROBE.H"

#define Q33_SCREEN_W 640
#define Q33_SCREEN_H 480
#define Q33_TICK_MS 500
#define Q33_TIMER 1
#define Q33_RELEASE_MS 6000

/* Newer than the VC++ 2.0 headers, or spelled here to be sure of them. */
#define Q33_WM_SYSTIMER 0x0118
#define Q33_WM_STYLECHANGING 0x007C
#define Q33_WM_STYLECHANGED 0x007D
#define Q33_WM_DELETEITEM 0x002D

#define Q33_SCAN_ESCAPE 0x01
#define Q33_SCAN_TAB 0x0F
#define Q33_SCAN_RETURN 0x1C
#define Q33_SCAN_ALT 0x38
#define Q33_SCAN_F4 0x3E
#define Q33_SCAN_HOME 0x47
#define Q33_SCAN_UP 0x48
#define Q33_SCAN_PRIOR 0x49
#define Q33_SCAN_END 0x4F
#define Q33_SCAN_DOWN 0x50
#define Q33_SCAN_NEXT 0x51
#define Q33_SCAN_B 0x30
#define Q33_SCAN_I 0x17
#define Q33_SCAN_P 0x19
#define Q33_SCAN_T 0x14

#define Q33_ID_SIMPLE 401
#define Q33_ID_DROPDOWN 402
#define Q33_ID_LIST 403
#define Q33_ID_PUSH 404
#define Q33_ID_OUT 407
#define Q33_ID_EDIT 1001
#define Q33_ID_LISTBOX 1000

#define Q33_SUBCLASSED 8
#define Q33_LISTS 8

static HINSTANCE q33_instance;
static HWND q33_m;
static HWND q33_d;
static HWND q33_cs;
static HWND q33_cd;
static HWND q33_cl;
static HWND q33_ed;
static HWND q33_ld;
static HWND q33_ll;
static DWORD q33_step;
static int q33_depth;
static int q33_dispatching;
static int q33_quiet;
static DWORD q33_serial;
static volatile DWORD q33_live;
static volatile DWORD q33_fired;
static long q33_list_height;
static RECT q33_d_home;

static HWND q33_subclassed[Q33_SUBCLASSED];
static WNDPROC q33_originals[Q33_SUBCLASSED];
static DWORD q33_subclass_count;

static HWND q33_lists[Q33_LISTS];
static DWORD q33_list_count;

/* ---- input ---------------------------------------------------------------- */

static DWORD q33_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q33_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q33_absolute(x, Q33_SCREEN_W),
                q33_absolute(y, Q33_SCREEN_H), 0, 0);
}

static void q33_button(int down)
{
    mouse_event(down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q33_click(long x, long y)
{
    q33_move(x, y);
    q33_button(1);
    q33_button(0);
}

/* Out of the way of every window and every pixel the probe reads. */
static void q33_park(void)
{
    q33_move(Q33_SCREEN_W - 1, Q33_SCREEN_H - 1);
}

static void q33_key(BYTE vk, BYTE scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

/* Alt held round one key, released within the same tick. */
static void q33_alt_key(BYTE vk, BYTE scan)
{
    keybd_event(VK_MENU, Q33_SCAN_ALT, 0, 0);
    q33_key(vk, scan);
    keybd_event(VK_MENU, Q33_SCAN_ALT, KEYEVENTF_KEYUP, 0);
}

/* The release a held press gets if the probe did not release it before. */
static DWORD WINAPI q33_release_thread(LPVOID parameter)
{
    DWORD serial = (DWORD) parameter;

    Sleep(Q33_RELEASE_MS);
    if (q33_live == serial) {
        q33_live = 0;
        q33_fired = serial;
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    }
    return 0;
}

static void q33_press(long x, long y)
{
    HANDLE thread;
    DWORD id;

    q33_serial++;
    q33_live = q33_serial;
    thread = CreateThread(NULL, 0, q33_release_thread, (LPVOID) q33_serial, 0, &id);
    if (thread != NULL) {
        CloseHandle(thread);
    }
    q33_move(x, y);
    q33_button(1);
}

static void q33_release(void)
{
    q33_live = 0;
    q33_button(0);
}

/* ---- pixels --------------------------------------------------------------- */

typedef struct Q33Colour
{
    COLORREF colour;
    char code;
} Q33Colour;

static const Q33Colour q33_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q33_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q33_colours) / sizeof(q33_colours[0]); index++) {
        if (q33_colours[index].colour == colour) {
            return q33_colours[index].code;
        }
    }
    return '?';
}

/* At most 24 characters survive in a value; three values make a line. */
#define Q33_FIELD 24
#define Q33_CHUNK 72

/* Rows top..bottom-1 of the screen's columns left..left+count-1, one character a pixel. */
static void q33_pixels(const char *name, long left, long count, long top, long bottom)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[Q33_FIELD + 1];
    HDC dc = GetDC(NULL);
    long y;
    long chunk;
    long start;
    long index;

    for (y = top; y < bottom; y++) {
        for (chunk = 0; chunk < count; chunk += Q33_CHUNK) {
            long width = count - chunk < Q33_CHUNK ? count - chunk : Q33_CHUNK;
            COLORREF unknown = 0;
            int has_unknown = 0;

            probe_start("px");
            probe_str("f", name);
            probe_s32("y", y - top);
            probe_s32("x", chunk);
            for (start = 0; start < width; start += Q33_FIELD) {
                for (index = 0; index < Q33_FIELD && start + index < width; index++) {
                    COLORREF colour = GetPixel(dc, left + chunk + start + index, y);

                    field[index] = q33_colour_char(colour);
                    if (field[index] == '?' && !has_unknown) {
                        unknown = colour;
                        has_unknown = 1;
                    }
                }
                field[index] = '\0';
                probe_str(keys[start / Q33_FIELD], field);
            }
            probe_end();
            if (has_unknown) {
                probe_start("pxq");
                probe_str("f", name);
                probe_s32("y", y - top);
                probe_s32("x", chunk);
                probe_hex("c", (DWORD) unknown);
                probe_end();
            }
        }
    }
    ReleaseDC(NULL, dc);
}

/* Every pixel of a window, a row at a time; nothing for a window that is not there. */
static void q33_strip(const char *name, HWND window)
{
    RECT rect;

    if (window == NULL || !GetWindowRect(window, &rect)) {
        return;
    }
    q33_pixels(name, rect.left, rect.right - rect.left, rect.top, rect.bottom);
}

/* A list's left three columns and its right twenty, a row at a time. */
static void q33_list_strips(const char *left_name, const char *right_name, HWND list)
{
    RECT rect;

    if (list == NULL || !GetWindowRect(list, &rect)) {
        return;
    }
    q33_pixels(left_name, rect.left, 3, rect.top, rect.bottom);
    q33_pixels(right_name, rect.right - 20, 20, rect.top, rect.bottom);
}

/* ---- tracing -------------------------------------------------------------- */

static int q33_traced(UINT message)
{
    return message != WM_TIMER && message != Q33_WM_SYSTIMER;
}

static char q33_kind(void)
{
    return q33_dispatching && q33_depth == 1 ? 'D' : 'S';
}

/* Messages whose lParam is a string to be read. */
static int q33_string_l(UINT message)
{
    return message == CB_ADDSTRING || message == CB_INSERTSTRING || message == CB_FINDSTRING ||
           message == CB_FINDSTRINGEXACT || message == CB_SELECTSTRING ||
           message == LB_ADDSTRING || message == LB_INSERTSTRING || message == LB_FINDSTRING ||
           message == LB_FINDSTRINGEXACT || message == LB_SELECTSTRING ||
           message == EM_REPLACESEL;
}

/* A pointer argument prints as whether it is there, never as its value. */
static int q33_pointer_w(UINT message)
{
    return message == CB_GETEDITSEL || message == EM_GETSEL || message == WM_SETFONT;
}

static int q33_pointer_l(UINT message)
{
    return q33_string_l(message) || message == WM_GETDLGCODE || message == CB_GETLBTEXT ||
           message == CB_GETDROPPEDCONTROLRECT || message == CB_GETEDITSEL ||
           message == LB_GETTEXT || message == LB_GETITEMRECT || message == EM_GETSEL ||
           message == Q33_WM_STYLECHANGING || message == Q33_WM_STYLECHANGED ||
           message == Q33_WM_DELETEITEM || message == WM_GETTEXT || message == EM_GETLINE;
}

static void q33_trace(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    WPARAM w = q33_pointer_w(message) ? (WPARAM) (wparam != 0 ? 1 : 0) : wparam;
    LPARAM l = q33_pointer_l(message) ? (LPARAM) (lparam != 0 ? 1 : 0) : lparam;

    probe_trace(kind, window, message, w, l);
    if (q33_string_l(message) && lparam != 0) {
        probe_start("str");
        probe_hex("m", message);
        probe_str("s", (const char *) lparam);
        probe_end();
    }
}

static void q33_result(UINT message, LRESULT result)
{
    if (message == WM_GETFONT) {
        result = result != 0 ? 1 : 0;
    }
    probe_result(message, result);
}

static WNDPROC q33_original_of(HWND window)
{
    DWORD index;

    for (index = 0; index < q33_subclass_count; index++) {
        if (q33_subclassed[index] == window) {
            return q33_originals[index];
        }
    }
    return NULL;
}

/* A subclassed control: everything it is sent, around its own procedure. */
static LRESULT CALLBACK q33_control(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    WNDPROC original = q33_original_of(window);
    int traced = q33_traced(message) && !q33_quiet;
    LRESULT result;

    if (original == NULL) {
        return DefWindowProcA(window, message, wparam, lparam);
    }
    q33_depth++;
    if (traced) {
        q33_trace(q33_kind(), window, message, wparam, lparam);
    }
    result = CallWindowProcA((FARPROC) original, window, message, wparam, lparam);
    if (traced) {
        q33_result(message, result);
    }
    q33_depth--;
    return result;
}

static void q33_subclass(HWND window, const char *name)
{
    if (window == NULL || q33_subclass_count >= Q33_SUBCLASSED || q33_original_of(window) != NULL) {
        return;
    }
    if (name != NULL) {
        probe_name_window(window, name);
    }
    q33_subclassed[q33_subclass_count] = window;
    q33_originals[q33_subclass_count] =
        (WNDPROC) SetWindowLongA(window, GWL_WNDPROC, (LONG) q33_control);
    q33_subclass_count++;
}

/* A message the probe sends for its own bookkeeping, traced nowhere. */
static LRESULT q33_ask(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer;

    q33_quiet++;
    answer = SendMessageA(window, message, wparam, lparam);
    q33_quiet--;
    return answer;
}

/* ---- what the combo boxes hold -------------------------------------------- */

static HWND q33_list_of(HWND combo)
{
    return combo == q33_cd ? q33_ld : combo == q33_cl ? q33_ll : NULL;
}

/* Who has the focus, the capture and the activation; a combo box's own state. */
static void q33_st(const char *name, HWND combo)
{
    HWND focus = GetFocus();
    HWND list = q33_list_of(combo);
    LRESULT dropped = q33_ask(combo, CB_GETDROPPEDSTATE, 0, 0);
    LRESULT current = q33_ask(combo, CB_GETCURSEL, 0, 0);
    LRESULT top = list != NULL ? q33_ask(list, LB_GETTOPINDEX, 0, 0) : -9;
    LRESULT list_current = list != NULL ? q33_ask(list, LB_GETCURSEL, 0, 0) : -9;

    probe_start("st");
    probe_str("f", name);
    probe_window("focus", focus);
    probe_s32("fid", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_window("fpar", focus != NULL ? GetParent(focus) : NULL);
    probe_window("cap", GetCapture());
    probe_window("act", GetActiveWindow());
    probe_s32("dr", (long) dropped);
    probe_s32("cur", (long) current);
    probe_s32("lcur", (long) list_current);
    probe_s32("top", (long) top);
    probe_end();
}

/* The text a combo box shows, and its edit's selection where it has one. */
static void q33_txt(const char *name, HWND combo)
{
    static char text[40];
    DWORD selection;
    LRESULT length;
    LRESULT copied;

    probe_zero(text, sizeof(text));
    q33_quiet++;
    length = (LRESULT) GetWindowTextLengthA(combo);
    copied = (LRESULT) GetWindowTextA(combo, text, sizeof(text) - 1);
    q33_quiet--;
    selection = (DWORD) q33_ask(combo, CB_GETEDITSEL, 0, 0);
    probe_start("txt");
    probe_str("f", name);
    probe_s32("len", (long) length);
    probe_s32("r", (long) copied);
    probe_s32("a", (long) (short) LOWORD(selection));
    probe_s32("b", (long) (short) HIWORD(selection));
    probe_str("s", text);
    probe_end();
}

/* Where a combo box's list is, against the combo box. */
static void q33_drop(const char *name, HWND combo)
{
    HWND list = q33_list_of(combo);
    RECT box;
    RECT dropped;
    RECT asked;

    probe_zero(&dropped, sizeof(dropped));
    probe_zero(&asked, sizeof(asked));
    GetWindowRect(combo, &box);
    if (list != NULL) {
        GetWindowRect(list, &dropped);
    }
    q33_ask(combo, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM) &asked);
    probe_start("drop");
    probe_str("f", name);
    probe_s32("dx", dropped.left - box.left);
    probe_s32("dy", dropped.top - box.bottom);
    probe_s32("w", dropped.right - dropped.left);
    probe_s32("h", dropped.bottom - dropped.top);
    probe_u32("above", (DWORD) (dropped.bottom <= box.top));
    probe_u32("vis", (DWORD) (list != NULL && IsWindowVisible(list)));
    probe_s32("ax", asked.left - box.left);
    probe_s32("ay", asked.top - box.top);
    probe_s32("aw", asked.right - asked.left);
    probe_s32("ah", asked.bottom - asked.top);
    probe_end();
}

static void q33_ht(const char *name, HWND combo)
{
    RECT rect;
    RECT asked;

    probe_zero(&asked, sizeof(asked));
    GetWindowRect(combo, &rect);
    q33_ask(combo, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM) &asked);
    probe_start("ht");
    probe_str("f", name);
    probe_s32("w", rect.right - rect.left);
    probe_s32("h", rect.bottom - rect.top);
    probe_s32("field", (long) q33_ask(combo, CB_GETITEMHEIGHT, (WPARAM) -1, 0));
    probe_s32("item", (long) q33_ask(combo, CB_GETITEMHEIGHT, 0, 0));
    probe_s32("dropw", asked.right - asked.left);
    probe_s32("droph", asked.bottom - asked.top);
    probe_end();
}

/* A combo box's children, in order, in its client. */
static void q33_kids(const char *name, HWND combo)
{
    HWND child = GetWindow(combo, GW_CHILD);
    long index = 0;

    while (child != NULL && index < 4) {
        char class_name[16];
        RECT rect;

        probe_zero(class_name, sizeof(class_name));
        GetClassNameA(child, class_name, sizeof(class_name) - 1);
        GetWindowRect(child, &rect);
        MapWindowPoints(HWND_DESKTOP, combo, (POINT *) &rect, 2);
        probe_start("kid");
        probe_str("f", name);
        probe_s32("i", index);
        probe_str("cls", class_name);
        probe_s32("id", (long) GetDlgCtrlID(child));
        probe_hex("st", (DWORD) GetWindowLongA(child, GWL_STYLE));
        probe_hex("ex", (DWORD) GetWindowLongA(child, GWL_EXSTYLE));
        probe_rect("rc", &rect);
        probe_end();
        child = GetWindow(child, GW_HWNDNEXT);
        index++;
    }
    probe_start("kids");
    probe_str("f", name);
    probe_s32("n", index);
    probe_hex("st", (DWORD) GetWindowLongA(combo, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(combo, GWL_EXSTYLE));
    probe_end();
}

static void q33_gcl(const char *name, HWND window)
{
    probe_start("gcl");
    probe_str("f", name);
    probe_hex("style", (DWORD) GetClassLongA(window, GCL_STYLE));
    probe_s32("wnd", (long) GetClassLongA(window, GCL_CBWNDEXTRA));
    probe_hex("atom", (DWORD) GetClassLongA(window, GCW_ATOM));
    probe_end();
}

static void q33_cls(const char *name)
{
    WNDCLASSA info;
    BOOL found;

    probe_zero(&info, sizeof(info));
    found = GetClassInfoA(NULL, name, &info);
    probe_start("cls");
    probe_str("n", name);
    probe_u32("r", (DWORD) (found != 0));
    probe_hex("style", info.style);
    probe_s32("cls", (long) info.cbClsExtra);
    probe_s32("wnd", (long) info.cbWndExtra);
    if ((DWORD) info.hbrBackground < 0x100) {
        probe_u32("brush", (DWORD) info.hbrBackground);
    } else {
        probe_str("brush", "h");
    }
    probe_u32("arrow", (DWORD) (info.hCursor == LoadCursorA(NULL, IDC_ARROW)));
    probe_end();
}

/* The top-level ComboLBox windows of this thread, in EnumWindows' order. */
static BOOL CALLBACK q33_list_found(HWND window, LPARAM parameter)
{
    char class_name[16];

    (void) parameter;
    probe_zero(class_name, sizeof(class_name));
    if (GetWindowThreadProcessId(window, NULL) != GetCurrentThreadId()) {
        return TRUE;
    }
    GetClassNameA(window, class_name, sizeof(class_name) - 1);
    if (lstrcmpiA(class_name, "ComboLBox") == 0 && q33_list_count < Q33_LISTS) {
        q33_lists[q33_list_count++] = window;
    }
    return TRUE;
}

static void q33_find_lists(void)
{
    q33_list_count = 0;
    EnumWindows(q33_list_found, 0);
}

static void q33_lboxes(const char *name)
{
    DWORD index;

    q33_find_lists();
    for (index = 0; index < q33_list_count; index++) {
        HWND list = q33_lists[index];
        HWND owner = GetWindow(list, GW_OWNER);
        HWND parent = GetParent(list);

        probe_start("lbox");
        probe_str("f", name);
        probe_u32("i", index);
        probe_window("own", owner);
        probe_s32("oid", owner != NULL ? (long) GetDlgCtrlID(owner) : -1);
        probe_window("par", parent);
        probe_s32("pid", parent != NULL ? (long) GetDlgCtrlID(parent) : -1);
        probe_u32("desk", (DWORD) (parent == GetDesktopWindow()));
        probe_u32("vis", (DWORD) IsWindowVisible(list));
        probe_hex("st", (DWORD) GetWindowLongA(list, GWL_STYLE));
        probe_hex("ex", (DWORD) GetWindowLongA(list, GWL_EXSTYLE));
        probe_end();
    }
    probe_start("lboxes");
    probe_str("f", name);
    probe_u32("n", q33_list_count);
    probe_end();
}

/* The one list of this thread that is shown now, or NULL. */
static HWND q33_shown_list(void)
{
    DWORD index;

    q33_find_lists();
    for (index = 0; index < q33_list_count; index++) {
        if (IsWindowVisible(q33_lists[index])) {
            return q33_lists[index];
        }
    }
    return NULL;
}

/*
 * A point in a list's item, on the screen. With no list, a point on d's
 * caption, where a press does nothing but activate d.
 */
static POINT q33_item_point(HWND list, long index)
{
    RECT item;
    POINT point;

    if (list == NULL && q33_d != NULL && GetWindowRect(q33_d, &item)) {
        point.x = item.left + 40;
        point.y = item.top + 8;
        return point;
    }
    probe_zero(&item, sizeof(item));
    q33_ask(list, LB_GETITEMRECT, (WPARAM) index, (LPARAM) &item);
    point.x = item.left + 20;
    point.y = (item.top + item.bottom) / 2;
    ClientToScreen(list, &point);
    return point;
}

static POINT q33_button_point(HWND combo)
{
    RECT rect;
    POINT point;

    GetWindowRect(combo, &rect);
    point.x = rect.right - 9;
    point.y = (rect.top + rect.bottom) / 2;
    return point;
}

static POINT q33_field_point(HWND combo)
{
    RECT rect;
    POINT point;

    GetWindowRect(combo, &rect);
    point.x = rect.left + 10;
    point.y = (rect.top + rect.bottom) / 2;
    return point;
}

/* A list a step left down closes quietly, and says so. */
static void q33_fix(void)
{
    if (q33_cd != NULL && q33_ask(q33_cd, CB_GETDROPPEDSTATE, 0, 0)) {
        q33_ask(q33_cd, CB_SHOWDROPDOWN, FALSE, 0);
        probe_start("fix");
        probe_str("f", "cd");
        probe_end();
    }
    if (q33_cl != NULL && q33_ask(q33_cl, CB_GETDROPPEDSTATE, 0, 0)) {
        q33_ask(q33_cl, CB_SHOWDROPDOWN, FALSE, 0);
        probe_start("fix");
        probe_str("f", "cl");
        probe_end();
    }
    if (q33_live != 0) {
        q33_release();
        probe_start("fix");
        probe_str("f", "held");
        probe_end();
    }
}

/* ---- steps: structure ----------------------------------------------------- */

static int q33_mstruct(void)
{
    static const DWORD kinds[] = {CBS_SIMPLE, CBS_DROPDOWN, CBS_DROPDOWNLIST | CBS_SORT};
    static const char *const names[] = {"m501", "m502", "m503"};
    HWND made[3];
    DWORD index;

    probe_phase("mstruct");
    for (index = 0; index < 3; index++) {
        made[index] = CreateWindowExA(0, "ComboBox", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL |
                                      WS_TABSTOP | kinds[index], 8 + 92 * (long) index, 8, 76,
                                      120, q33_m, (HMENU) (501 + index), q33_instance, NULL);
    }
    UpdateWindow(q33_m);
    for (index = 0; index < 3; index++) {
        if (made[index] != NULL) {
            q33_ht(names[index], made[index]);
            q33_kids(names[index], made[index]);
        }
    }
    if (made[0] != NULL) {
        q33_gcl("m501", made[0]);
    }
    q33_cls("ComboBox");
    q33_cls("ComboLBox");
    q33_cls("MDIClient");
    q33_lboxes("m");
    if (made[1] != NULL) {
        SendMessageA(made[1], CB_SETITEMHEIGHT, (WPARAM) -1, 30);
        q33_ht("m502f30", made[1]);
        SendMessageA(made[1], CB_SETITEMHEIGHT, 0, 20);
        q33_ht("m502i20", made[1]);
    }
    for (index = 0; index < 3; index++) {
        if (made[index] != NULL) {
            DestroyWindow(made[index]);
        }
    }
    q33_find_lists();
    probe_start("gone");
    probe_str("f", "m");
    probe_u32("n", q33_list_count);
    probe_end();
    return 1;
}

static BOOL CALLBACK q33_dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static int q33_dialog(void)
{
    HWND made;

    probe_phase("dlg");
    made = CreateDialogParamA(q33_instance, "Q33D", NULL, (DLGPROC) q33_dialog_proc, 0);
    probe_start("dmade");
    probe_window("r", made);
    probe_end();
    probe_check(made != NULL && q33_cd != NULL && q33_cl != NULL && q33_cs != NULL, "dialog");
    if (made == NULL) {
        return 1;
    }
    ShowWindow(made, SW_SHOWNORMAL);
    UpdateWindow(made);
    GetWindowRect(made, &q33_d_home);
    return 1;
}

static int q33_dstruct(void)
{
    probe_phase("dstruct");
    q33_ht("cs", q33_cs);
    q33_ht("cd", q33_cd);
    q33_ht("cl", q33_cl);
    q33_kids("cs", q33_cs);
    q33_kids("cd", q33_cd);
    q33_kids("cl", q33_cl);
    q33_gcl("cd", q33_cd);
    q33_st("start", q33_cd);
    return 1;
}

static int q33_find(void)
{
    HWND list;

    probe_phase("find");
    q33_lboxes("d");
    SendMessageA(q33_cd, CB_SHOWDROPDOWN, TRUE, 0);
    list = q33_shown_list();
    q33_subclass(list, "ld");
    q33_ld = list;
    q33_drop("show_cd", q33_cd);
    q33_st("show_cd", q33_cd);
    SendMessageA(q33_cd, CB_SHOWDROPDOWN, FALSE, 0);
    q33_st("hide_cd", q33_cd);
    SendMessageA(q33_cl, CB_SHOWDROPDOWN, TRUE, 0);
    list = q33_shown_list();
    q33_subclass(list, "ll");
    q33_ll = list;
    q33_drop("show_cl", q33_cl);
    if (q33_ll != NULL) {
        RECT rect;

        GetWindowRect(q33_ll, &rect);
        q33_list_height = rect.bottom - rect.top;
    }
    SendMessageA(q33_cl, CB_SHOWDROPDOWN, FALSE, 0);
    q33_st("hide_cl", q33_cl);
    q33_lboxes("named");
    probe_check(q33_ld != NULL && q33_ll != NULL, "lists");
    return 1;
}

/* ---- steps: the CB_ messages ---------------------------------------------- */

/* One message sent to a combo box, with its answer. */
static LRESULT q33_cb(const char *name, HWND combo, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer = SendMessageA(combo, message, wparam, lparam);

    probe_start("cb");
    probe_str("f", name);
    probe_hex("w", q33_pointer_w(message) ? (DWORD) (wparam != 0) : (DWORD) wparam);
    probe_s32("r", (long) answer);
    probe_end();
    return answer;
}

/* The text of item @p index, and its length as the combo box tells it. */
static void q33_cb_text(const char *name, HWND combo, long index)
{
    static char text[40];
    LRESULT length = SendMessageA(combo, CB_GETLBTEXTLEN, (WPARAM) index, 0);
    LRESULT copied = -9;

    probe_zero(text, sizeof(text));
    if (length >= 0 && length < (LRESULT) sizeof(text)) {
        copied = SendMessageA(combo, CB_GETLBTEXT, (WPARAM) index, (LPARAM) text);
    }
    probe_start("cbs");
    probe_str("f", name);
    probe_s32("i", index);
    probe_s32("len", (long) length);
    probe_s32("r", (long) copied);
    probe_str("s", text);
    probe_end();
}

static int q33_cb_fill(void)
{
    probe_phase("cb_fill");
    q33_cb("count0", q33_cd, CB_GETCOUNT, 0, 0);
    q33_cb("cursel0", q33_cd, CB_GETCURSEL, 0, 0);
    q33_cb("add_beta", q33_cd, CB_ADDSTRING, 0, (LPARAM) "beta");
    q33_cb("add_alpha", q33_cd, CB_ADDSTRING, 0, (LPARAM) "alpha");
    q33_cb("add_gamma", q33_cd, CB_ADDSTRING, 0, (LPARAM) "gamma");
    q33_cb("ins_delta", q33_cd, CB_INSERTSTRING, 1, (LPARAM) "delta");
    q33_cb("ins_tail", q33_cd, CB_INSERTSTRING, (WPARAM) -1, (LPARAM) "tail");
    q33_cb("ins_far", q33_cd, CB_INSERTSTRING, 40, (LPARAM) "far");
    q33_cb("count", q33_cd, CB_GETCOUNT, 0, 0);
    q33_cb_text("t0", q33_cd, 0);
    q33_cb_text("t4", q33_cd, 4);
    q33_cb_text("t9", q33_cd, 9);
    q33_txt("fill", q33_cd);
    return 1;
}

static int q33_cb_sel(void)
{
    probe_phase("cb_sel");
    q33_cb("setcur2", q33_cd, CB_SETCURSEL, 2, 0);
    q33_txt("cur2", q33_cd);
    q33_cb("cursel2", q33_cd, CB_GETCURSEL, 0, 0);
    q33_cb("setcur99", q33_cd, CB_SETCURSEL, 99, 0);
    q33_txt("cur99", q33_cd);
    q33_cb("cursel99", q33_cd, CB_GETCURSEL, 0, 0);
    q33_cb("setcur_none", q33_cd, CB_SETCURSEL, (WPARAM) -1, 0);
    q33_txt("none", q33_cd);
    q33_cb("cursel_none", q33_cd, CB_GETCURSEL, 0, 0);
    q33_cb("setdata", q33_cd, CB_SETITEMDATA, 1, 0x00C0FFEE);
    q33_cb("getdata", q33_cd, CB_GETITEMDATA, 1, 0);
    q33_cb("getdata99", q33_cd, CB_GETITEMDATA, 99, 0);
    q33_cb("setdata99", q33_cd, CB_SETITEMDATA, 99, 7);
    return 1;
}

static int q33_cb_find(void)
{
    probe_phase("cb_find");
    q33_cb("find_ga", q33_cd, CB_FINDSTRING, (WPARAM) -1, (LPARAM) "ga");
    q33_cb("find_A", q33_cd, CB_FINDSTRING, (WPARAM) -1, (LPARAM) "A");
    q33_cb("find_after", q33_cd, CB_FINDSTRING, 1, (LPARAM) "a");
    q33_cb("find_none", q33_cd, CB_FINDSTRING, (WPARAM) -1, (LPARAM) "zz");
    q33_cb("find_far", q33_cd, CB_FINDSTRING, 99, (LPARAM) "b");
    q33_cb("exact_GAMMA", q33_cd, CB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) "GAMMA");
    q33_cb("exact_gam", q33_cd, CB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) "gam");
    q33_cb("select_al", q33_cd, CB_SELECTSTRING, (WPARAM) -1, (LPARAM) "al");
    q33_txt("select_al", q33_cd);
    q33_cb("select_zz", q33_cd, CB_SELECTSTRING, (WPARAM) -1, (LPARAM) "zz");
    q33_txt("select_zz", q33_cd);
    return 1;
}

static int q33_cb_edit(void)
{
    probe_phase("cb_edit");
    q33_cb("limit5", q33_cd, CB_LIMITTEXT, 5, 0);
    SetWindowTextA(q33_cd, "abcdefgh");
    q33_txt("limited", q33_cd);
    q33_cb("seledit", q33_cd, CB_SETEDITSEL, 0, MAKELPARAM(1, 3));
    q33_txt("seledit", q33_cd);
    q33_cb("limit0", q33_cd, CB_LIMITTEXT, 0, 0);
    q33_cb("setext", q33_cd, CB_SETEXTENDEDUI, TRUE, 0);
    q33_cb("getext", q33_cd, CB_GETEXTENDEDUI, 0, 0);
    q33_cb("clearext", q33_cd, CB_SETEXTENDEDUI, FALSE, 0);
    q33_cb("dropped0", q33_cd, CB_GETDROPPEDSTATE, 0, 0);
    return 1;
}

static int q33_cb_drop(void)
{
    probe_phase("cb_drop");
    q33_cb("show", q33_cd, CB_SHOWDROPDOWN, TRUE, 0);
    q33_st("shown", q33_cd);
    q33_cb("show_again", q33_cd, CB_SHOWDROPDOWN, TRUE, 0);
    q33_cb("hide", q33_cd, CB_SHOWDROPDOWN, FALSE, 0);
    q33_st("hidden", q33_cd);
    q33_cb("hide_again", q33_cd, CB_SHOWDROPDOWN, FALSE, 0);
    return 1;
}

static int q33_cb_reset(void)
{
    probe_phase("cb_reset");
    q33_cb("del0", q33_cd, CB_DELETESTRING, 0, 0);
    q33_cb("del99", q33_cd, CB_DELETESTRING, 99, 0);
    q33_cb("setcur1", q33_cd, CB_SETCURSEL, 1, 0);
    q33_cb("del_sel", q33_cd, CB_DELETESTRING, 1, 0);
    q33_cb("cursel_del", q33_cd, CB_GETCURSEL, 0, 0);
    q33_txt("del_sel", q33_cd);
    q33_cb("reset", q33_cd, CB_RESETCONTENT, 0, 0);
    q33_cb("count_reset", q33_cd, CB_GETCOUNT, 0, 0);
    q33_txt("reset", q33_cd);
    return 1;
}

static int q33_cb_sort(void)
{
    static const char *const fruit[] = {"pear", "apple", "Banana", "cherry", "apricot", "berry",
                                        "plum"};
    DWORD index;

    probe_phase("cb_sort");
    for (index = 0; index < sizeof(fruit) / sizeof(fruit[0]); index++) {
        q33_cb("add", q33_cl, CB_ADDSTRING, 0, (LPARAM) fruit[index]);
    }
    for (index = 0; index < sizeof(fruit) / sizeof(fruit[0]); index++) {
        q33_cb_text("sorted", q33_cl, (long) index);
    }
    q33_cb("ins_zebra", q33_cl, CB_INSERTSTRING, 1, (LPARAM) "zebra");
    q33_cb_text("ins", q33_cl, 1);
    q33_cb("del_zebra", q33_cl, CB_DELETESTRING, 1, 0);
    return 1;
}

static void q33_kind_text(const char *name, HWND combo, const char *text)
{
    static char got[40];
    LRESULT set;
    LRESULT length;
    LRESULT copied;

    set = SendMessageA(combo, WM_SETTEXT, 0, (LPARAM) text);
    probe_zero(got, sizeof(got));
    length = SendMessageA(combo, WM_GETTEXTLENGTH, 0, 0);
    copied = SendMessageA(combo, WM_GETTEXT, sizeof(got) - 1, (LPARAM) got);
    probe_start("kind");
    probe_str("f", name);
    probe_str("set", text);
    probe_s32("r", (long) set);
    probe_s32("len", (long) length);
    probe_s32("got", (long) copied);
    probe_str("s", got);
    probe_s32("cur", (long) q33_ask(combo, CB_GETCURSEL, 0, 0));
    probe_end();
}

static int q33_cb_kinds(void)
{
    probe_phase("cb_kinds");
    q33_kind_text("cs", q33_cs, "cherry");
    q33_kind_text("cd", q33_cd, "cherry");
    q33_kind_text("cl", q33_cl, "cherry");
    q33_kind_text("cl", q33_cl, "zzz");
    q33_kind_text("cs", q33_cs, "zzz");
    q33_cb("cl_editsel", q33_cl, CB_GETEDITSEL, 0, 0);
    q33_cb("cl_seteditsel", q33_cl, CB_SETEDITSEL, 0, MAKELPARAM(0, 2));
    q33_cb("cl_limit", q33_cl, CB_LIMITTEXT, 3, 0);
    return 1;
}

/* Twelve items for cd, three for cs, the selections the presses start from. */
static void q33_fill(void)
{
    static const char *const three[] = {"one", "two", "three"};
    char text[8];
    int index;

    text[0] = 'i';
    text[1] = 't';
    text[2] = 'e';
    text[3] = 'm';
    text[4] = ' ';
    text[7] = '\0';
    q33_ask(q33_cd, CB_RESETCONTENT, 0, 0);
    for (index = 0; index < 12; index++) {
        text[5] = (char) ('0' + index / 10);
        text[6] = (char) ('0' + index % 10);
        q33_ask(q33_cd, CB_ADDSTRING, 0, (LPARAM) text);
    }
    q33_ask(q33_cs, CB_RESETCONTENT, 0, 0);
    for (index = 0; index < 3; index++) {
        q33_ask(q33_cs, CB_ADDSTRING, 0, (LPARAM) three[index]);
    }
    q33_ask(q33_cd, CB_SETCURSEL, 0, 0);
    q33_ask(q33_cl, CB_SETCURSEL, 2, 0);
}

static int q33_focus(void)
{
    probe_phase("focus");
    q33_quiet++;
    q33_fill();
    q33_quiet--;
    SetFocus(q33_cd);
    q33_st("cd", q33_cd);
    SetFocus(q33_cl);
    q33_st("cl", q33_cl);
    SetFocus(q33_cs);
    q33_st("cs", q33_cs);
    SetFocus(GetDlgItem(q33_d, Q33_ID_OUT));
    q33_st("out", q33_cd);
    return 1;
}

static int q33_px_closed(void)
{
    probe_phase("px_closed");
    q33_park();
    UpdateWindow(q33_d);
    q33_strip("cd_shut", q33_cd);
    q33_strip("cl_shut", q33_cl);
    SetFocus(q33_cl);
    return 1;
}

static int q33_px_focus(void)
{
    probe_phase("px_focus");
    q33_park();
    q33_strip("cl_focus", q33_cl);
    SetFocus(GetDlgItem(q33_d, Q33_ID_OUT));
    return 1;
}

/* ---- steps: presses ------------------------------------------------------- */

static int q33_btn_click(void)
{
    POINT point = q33_button_point(q33_cd);

    q33_fix();
    probe_phase("btn_click");
    q33_click(point.x, point.y);
    return 1;
}

static int q33_hover2(void)
{
    POINT point;

    q33_st("btn", q33_cd);
    q33_drop("btn", q33_cd);
    q33_txt("btn", q33_cd);
    q33_park();
    q33_list_strips("ld_l", "ld_r", q33_ld);
    q33_strip("cd_drop", q33_cd);
    probe_phase("hover2");
    point = q33_item_point(q33_ld, 2);
    q33_move(point.x, point.y);
    return 1;
}

static int q33_hover4(void)
{
    POINT point;

    q33_st("hover2", q33_cd);
    q33_txt("hover2", q33_cd);
    probe_phase("hover4");
    point = q33_item_point(q33_ld, 4);
    q33_move(point.x, point.y);
    return 1;
}

static int q33_item_click(void)
{
    POINT point;

    q33_st("hover4", q33_cd);
    probe_phase("item_click");
    point = q33_item_point(q33_ld, 3);
    q33_click(point.x, point.y);
    return 1;
}

static int q33_btn_again(void)
{
    POINT point = q33_button_point(q33_cd);

    q33_st("item", q33_cd);
    q33_txt("item", q33_cd);
    q33_fix();
    probe_phase("btn_again");
    q33_click(point.x, point.y);
    return 1;
}

static int q33_out_click(void)
{
    RECT rect;

    q33_st("again", q33_cd);
    probe_phase("out_click");
    GetWindowRect(GetDlgItem(q33_d, Q33_ID_OUT), &rect);
    q33_click((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    return 1;
}

static int q33_l_field(void)
{
    POINT point = q33_field_point(q33_cl);

    q33_st("out", q33_cd);
    q33_fix();
    probe_phase("l_field");
    q33_click(point.x, point.y);
    return 1;
}

static int q33_l_item(void)
{
    POINT point;

    q33_st("field", q33_cl);
    q33_drop("field", q33_cl);
    q33_park();
    q33_list_strips("ll_l", "ll_r", q33_ll);
    probe_phase("l_item");
    point = q33_item_point(q33_ll, 1);
    q33_click(point.x, point.y);
    return 1;
}

static int q33_drag_press(void)
{
    POINT point = q33_button_point(q33_cd);

    q33_st("l_item", q33_cl);
    q33_txt("l_item", q33_cl);
    q33_fix();
    probe_phase("drag_press");
    q33_press(point.x, point.y);
    return 1;
}

static int q33_drag_move(void)
{
    POINT point;

    q33_st("pressed", q33_cd);
    probe_phase("drag_move");
    point = q33_item_point(q33_ld, 5);
    q33_move(point.x, point.y);
    return 1;
}

static int q33_drag_up(void)
{
    q33_st("moved", q33_cd);
    probe_phase("drag_up");
    q33_release();
    return 1;
}

static int q33_list_bar(void)
{
    POINT point = q33_button_point(q33_cd);

    q33_st("dragged", q33_cd);
    q33_txt("dragged", q33_cd);
    probe_start("held");
    probe_u32("wd", q33_fired != 0 ? 1 : 0);
    probe_end();
    q33_fired = 0;
    q33_fix();
    probe_phase("list_bar");
    q33_ask(q33_cd, CB_SETCURSEL, 0, 0);
    q33_click(point.x, point.y);
    return 1;
}

static int q33_bar_click(void)
{
    RECT rect;

    q33_st("bar_drop", q33_cd);
    probe_phase("bar_click");
    if (q33_ld != NULL && GetWindowRect(q33_ld, &rect)) {
        q33_click(rect.right - 9, rect.bottom - 9);
    }
    return 1;
}

static int q33_bar_esc(void)
{
    RECT rect;

    q33_st("bar", q33_cd);
    q33_park();
    if (q33_ld != NULL && GetWindowRect(q33_ld, &rect)) {
        q33_pixels("ld_bar", rect.right - 20, 20, rect.top, rect.bottom);
    }
    probe_phase("bar_esc");
    q33_key(VK_ESCAPE, Q33_SCAN_ESCAPE);
    return 1;
}

/* ---- steps: keys ---------------------------------------------------------- */

static int q33_keys_l(void)
{
    q33_st("bar_esc", q33_cd);
    q33_txt("bar_esc", q33_cd);
    q33_fix();
    probe_phase("keys_l");
    SetFocus(q33_cl);
    q33_key(VK_DOWN, Q33_SCAN_DOWN);
    q33_key(VK_DOWN, Q33_SCAN_DOWN);
    q33_key(VK_UP, Q33_SCAN_UP);
    q33_key(VK_NEXT, Q33_SCAN_NEXT);
    q33_key(VK_PRIOR, Q33_SCAN_PRIOR);
    q33_key(VK_END, Q33_SCAN_END);
    q33_key(VK_HOME, Q33_SCAN_HOME);
    return 1;
}

static int q33_letters1(void)
{
    q33_st("keys_l", q33_cl);
    q33_txt("keys_l", q33_cl);
    probe_phase("letters1");
    q33_key('B', Q33_SCAN_B);
    q33_key('B', Q33_SCAN_B);
    return 1;
}

static int q33_keys_d(void)
{
    q33_st("letters1", q33_cl);
    q33_txt("letters1", q33_cl);
    probe_phase("keys_d");
    SetFocus(q33_cd);
    q33_key(VK_DOWN, Q33_SCAN_DOWN);
    q33_key(VK_DOWN, Q33_SCAN_DOWN);
    q33_key(VK_UP, Q33_SCAN_UP);
    q33_key(VK_END, Q33_SCAN_END);
    q33_key(VK_HOME, Q33_SCAN_HOME);
    return 1;
}

static int q33_type_d(void)
{
    q33_st("keys_d", q33_cd);
    q33_txt("keys_d", q33_cd);
    probe_phase("type_d");
    q33_quiet++;
    SetWindowTextA(q33_cd, "");
    q33_quiet--;
    q33_key('I', Q33_SCAN_I);
    q33_key('T', Q33_SCAN_T);
    return 1;
}

static int q33_type_drop(void)
{
    q33_st("type_d", q33_cd);
    q33_txt("type_d", q33_cd);
    probe_phase("type_drop");
    q33_key(VK_F4, Q33_SCAN_F4);
    q33_key('I', Q33_SCAN_I);
    return 1;
}

static int q33_type_esc(void)
{
    q33_st("type_drop", q33_cd);
    q33_txt("type_drop", q33_cd);
    probe_phase("type_esc");
    q33_key(VK_ESCAPE, Q33_SCAN_ESCAPE);
    return 1;
}

typedef struct Q33Key
{
    const char *name;
    HWND *combo;
    BYTE vk;
    BYTE scan;
    int alt;
} Q33Key;

static const Q33Key q33_f4_keys[] = {
    {"f4_d1", &q33_cd, VK_F4, Q33_SCAN_F4, 0},
    {"f4_d2", &q33_cd, VK_F4, Q33_SCAN_F4, 0},
    {"altdn_d", &q33_cd, VK_DOWN, Q33_SCAN_DOWN, 1},
    {"altup_d", &q33_cd, VK_UP, Q33_SCAN_UP, 1},
    {"altdn_l", &q33_cl, VK_DOWN, Q33_SCAN_DOWN, 1},
    {"altdn_l2", &q33_cl, VK_DOWN, Q33_SCAN_DOWN, 1},
    {"f4_l", &q33_cl, VK_F4, Q33_SCAN_F4, 0},
};

static DWORD q33_f4_at;

/* One key a tick, each read back at the next. */
static int q33_f4_alt(void)
{
    const Q33Key *key;

    if (q33_f4_at > 0) {
        key = &q33_f4_keys[q33_f4_at - 1];
        q33_st(key->name, *key->combo);
    } else {
        q33_st("type_esc", q33_cd);
        q33_txt("type_esc", q33_cd);
        q33_fix();
    }
    if (q33_f4_at >= sizeof(q33_f4_keys) / sizeof(q33_f4_keys[0])) {
        return 1;
    }
    key = &q33_f4_keys[q33_f4_at];
    probe_phase(key->name);
    if (q33_f4_at == 0 || key->combo != q33_f4_keys[q33_f4_at - 1].combo) {
        SetFocus(*key->combo);
    }
    if (key->alt) {
        q33_alt_key(key->vk, key->scan);
    } else {
        q33_key(key->vk, key->scan);
    }
    q33_f4_at++;
    return 0;
}

static void q33_dlgcode(const char *name, HWND window, BYTE vk)
{
    static MSG message;
    LRESULT answer;

    probe_zero(&message, sizeof(message));
    message.hwnd = window;
    message.message = WM_KEYDOWN;
    message.wParam = vk;
    answer = SendMessageA(window, WM_GETDLGCODE, vk, (LPARAM) &message);
    probe_start("dlgc");
    probe_str("f", name);
    probe_hex("k", vk);
    probe_hex("r", (DWORD) answer);
    probe_end();
}

static void q33_dlgcodes(const char *name, HWND window)
{
    q33_dlgcode(name, window, VK_RETURN);
    q33_dlgcode(name, window, VK_ESCAPE);
    q33_dlgcode(name, window, VK_TAB);
    q33_dlgcode(name, window, VK_DOWN);
}

static int q33_dlgcode_step(void)
{
    q33_fix();
    probe_phase("dlgcode");
    q33_dlgcodes("cd", q33_cd);
    q33_dlgcodes("ed", q33_ed);
    q33_dlgcodes("cl", q33_cl);
    q33_ask(q33_cd, CB_SHOWDROPDOWN, TRUE, 0);
    q33_dlgcodes("cd_dr", q33_cd);
    q33_dlgcodes("ed_dr", q33_ed);
    q33_ask(q33_cd, CB_SHOWDROPDOWN, FALSE, 0);
    q33_ask(q33_cl, CB_SHOWDROPDOWN, TRUE, 0);
    q33_dlgcodes("cl_dr", q33_cl);
    q33_ask(q33_cl, CB_SHOWDROPDOWN, FALSE, 0);
    return 1;
}

static int q33_letters2(void)
{
    probe_phase("letters2");
    SetFocus(q33_cl);
    q33_key('B', Q33_SCAN_B);
    q33_key('P', Q33_SCAN_P);
    q33_key('P', Q33_SCAN_P);
    q33_key('P', Q33_SCAN_P);
    return 1;
}

static int q33_enter_drop(void)
{
    q33_st("letters2", q33_cl);
    q33_txt("letters2", q33_cl);
    q33_fix();
    probe_phase("enter_drop");
    SetFocus(q33_cd);
    q33_key(VK_F4, Q33_SCAN_F4);
    q33_key(VK_DOWN, Q33_SCAN_DOWN);
    q33_key(VK_RETURN, Q33_SCAN_RETURN);
    return 1;
}

static int q33_esc_drop(void)
{
    q33_st("enter_drop", q33_cd);
    q33_txt("enter_drop", q33_cd);
    q33_fix();
    probe_phase("esc_drop");
    q33_key(VK_F4, Q33_SCAN_F4);
    q33_key(VK_DOWN, Q33_SCAN_DOWN);
    q33_key(VK_ESCAPE, Q33_SCAN_ESCAPE);
    return 1;
}

static int q33_enter_shut(void)
{
    q33_st("esc_drop", q33_cd);
    q33_txt("esc_drop", q33_cd);
    q33_fix();
    probe_phase("enter_shut");
    q33_key(VK_RETURN, Q33_SCAN_RETURN);
    return 1;
}

static int q33_esc_shut(void)
{
    q33_st("enter_shut", q33_cd);
    probe_phase("esc_shut");
    q33_key(VK_ESCAPE, Q33_SCAN_ESCAPE);
    return 1;
}

static int q33_tab_drop(void)
{
    q33_st("esc_shut", q33_cd);
    q33_fix();
    probe_phase("tab_drop");
    SetFocus(q33_cd);
    q33_key(VK_F4, Q33_SCAN_F4);
    q33_key(VK_TAB, Q33_SCAN_TAB);
    return 1;
}

static int q33_ext_ui(void)
{
    q33_st("tab_drop", q33_cd);
    q33_fix();
    probe_phase("ext_ui");
    q33_ask(q33_cl, CB_SETEXTENDEDUI, TRUE, 0);
    SetFocus(q33_cl);
    q33_key(VK_DOWN, Q33_SCAN_DOWN);
    return 1;
}

static int q33_ext_esc(void)
{
    q33_st("ext_ui", q33_cl);
    q33_txt("ext_ui", q33_cl);
    probe_phase("ext_esc");
    q33_key(VK_ESCAPE, Q33_SCAN_ESCAPE);
    return 1;
}

/* ---- steps: the simple box, placement, the end ---------------------------- */

static int q33_simple(void)
{
    HWND list;
    POINT point;

    q33_st("ext_esc", q33_cl);
    q33_ask(q33_cl, CB_SETEXTENDEDUI, FALSE, 0);
    q33_fix();
    probe_phase("simple");
    list = GetDlgItem(q33_cs, Q33_ID_LISTBOX);
    if (list == NULL) {
        list = GetWindow(q33_cs, GW_CHILD);
    }
    point = q33_item_point(list, 1);
    q33_click(point.x, point.y);
    return 1;
}

static int q33_simple_dbl(void)
{
    HWND list;
    POINT point;

    q33_st("simple", q33_cs);
    q33_txt("simple", q33_cs);
    probe_phase("simple_dbl");
    list = GetDlgItem(q33_cs, Q33_ID_LISTBOX);
    if (list == NULL) {
        list = GetWindow(q33_cs, GW_CHILD);
    }
    point = q33_item_point(list, 2);
    q33_click(point.x, point.y);
    q33_click(point.x, point.y);
    return 1;
}

static int q33_simple_key(void)
{
    q33_st("simple_dbl", q33_cs);
    q33_txt("simple_dbl", q33_cs);
    probe_phase("simple_key");
    q33_park();
    SetFocus(q33_cs);
    q33_key(VK_DOWN, Q33_SCAN_DOWN);
    return 1;
}

/* d moved so that cl's list would end at @p bottom below it, the list dropped. */
static void q33_place(const char *name, long bottom)
{
    RECT box;
    long delta;

    GetWindowRect(q33_cl, &box);
    delta = bottom - (box.bottom + q33_list_height);
    q33_quiet++;
    SetWindowPos(q33_d, NULL, q33_d_home.left, q33_d_home.top + delta, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    q33_quiet--;
    q33_ask(q33_cl, CB_SHOWDROPDOWN, TRUE, 0);
    q33_drop(name, q33_cl);
    q33_ask(q33_cl, CB_SHOWDROPDOWN, FALSE, 0);
}

static int q33_place_step(void)
{
    q33_st("simple_key", q33_cs);
    q33_txt("simple_key", q33_cs);
    probe_phase("place");
    q33_place("low", 523);
    q33_place("mid", 466);
    q33_quiet++;
    SetWindowPos(q33_d, NULL, q33_d_home.left, q33_d_home.top, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    q33_quiet--;
    return 1;
}

static int q33_destroy(void)
{
    q33_fix();
    probe_phase("destroy");
    SetFocus(q33_cd);
    q33_ask(q33_cd, CB_SHOWDROPDOWN, TRUE, 0);
    DestroyWindow(q33_d);
    return 1;
}

static int q33_end(void)
{
    q33_find_lists();
    probe_start("gone");
    probe_str("f", "d");
    probe_u32("n", q33_list_count);
    probe_end();
    probe_phase("end_m");
    q33_park();
    KillTimer(q33_m, Q33_TIMER);
    DestroyWindow(q33_m);
    return 1;
}

typedef int (*Q33Step)(void);

static const Q33Step q33_steps[] = {
    q33_mstruct,    q33_dialog,     q33_dstruct,    q33_find,       q33_cb_fill,
    q33_cb_sel,     q33_cb_find,    q33_cb_edit,    q33_cb_drop,    q33_cb_reset,
    q33_cb_sort,    q33_cb_kinds,   q33_focus,      q33_px_closed,  q33_px_focus,
    q33_btn_click,  q33_hover2,     q33_hover4,     q33_item_click, q33_btn_again,
    q33_out_click,  q33_l_field,    q33_l_item,     q33_drag_press, q33_drag_move,
    q33_drag_up,    q33_list_bar,   q33_bar_click,  q33_bar_esc,    q33_keys_l,
    q33_letters1,   q33_keys_d,     q33_type_d,     q33_type_drop,  q33_type_esc,
    q33_f4_alt,     q33_dlgcode_step, q33_letters2, q33_enter_drop, q33_esc_drop,
    q33_enter_shut, q33_esc_shut,   q33_tab_drop,   q33_ext_ui,     q33_ext_esc,
    q33_simple,     q33_simple_dbl, q33_simple_key, q33_place_step, q33_destroy,
    q33_end,
};

static void q33_tick(void)
{
    if (q33_step < sizeof(q33_steps) / sizeof(q33_steps[0]) && q33_steps[q33_step]()) {
        q33_step++;
    }
}

/* ---- procedures ----------------------------------------------------------- */

static LRESULT CALLBACK q33_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result = 0;
    int traced = q33_traced(message) && !q33_quiet;

    if (message == WM_NCCREATE && q33_m == NULL) {
        probe_name_window(window, "m");
    }
    q33_depth++;
    if (traced) {
        q33_trace(q33_kind(), window, message, wparam, lparam);
    }
    if (message == WM_TIMER && wparam == Q33_TIMER) {
        q33_tick();
    } else if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
    } else {
        if (message == WM_DESTROY && window == q33_m) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        q33_result(message, result);
    }
    q33_depth--;
    return result;
}

/* d's DLGPROC: it answers WM_INITDIALOG and leaves everything else to DefDlgProcA. */
static BOOL CALLBACK q33_dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    int traced = q33_traced(message) && !q33_quiet;

    if (q33_d == NULL) {
        q33_d = window;
        probe_name_window(window, "d");
    }
    if (message == WM_INITDIALOG) {
        q33_cs = GetDlgItem(window, Q33_ID_SIMPLE);
        q33_cd = GetDlgItem(window, Q33_ID_DROPDOWN);
        q33_cl = GetDlgItem(window, Q33_ID_LIST);
        q33_subclass(q33_cs, "cs");
        q33_subclass(q33_cd, "cd");
        q33_subclass(q33_cl, "cl");
        q33_ed = GetDlgItem(q33_cd, Q33_ID_EDIT);
        if (q33_ed == NULL) {
            q33_ed = GetWindow(q33_cd, GW_CHILD);
        }
        q33_subclass(q33_ed, "ed");
    }
    q33_depth++;
    if (traced) {
        q33_trace('X', window, message, wparam, lparam);
    }
    if (message == WM_NCDESTROY) {
        q33_d = NULL;
        q33_cs = NULL;
        q33_cd = NULL;
        q33_cl = NULL;
        q33_ed = NULL;
        q33_ld = NULL;
        q33_ll = NULL;
    }
    if (traced) {
        q33_result(message, message == WM_INITDIALOG ? TRUE : FALSE);
    }
    q33_depth--;
    return message == WM_INITDIALOG ? TRUE : FALSE;
}

static int q33_register(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = q33_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = q33_instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q33";
    return RegisterClassA(&window_class) != 0;
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;
    int registered;

    q33_instance = GetModuleHandleA(NULL);
    probe_begin("Q33COMBO");
    probe_trace_mouse(1);
    registered = q33_register();
    q33_park();

    probe_phase("create");
    q33_m = CreateWindowExA(0, "W95T_Q33", "Q33M", WS_OVERLAPPEDWINDOW, 330, 40, 290, 200, NULL,
                            NULL, q33_instance, NULL);
    probe_check(registered && q33_m != NULL, "created");
    if (!registered || q33_m == NULL) {
        probe_finish();
    }
    probe_phase("show");
    ShowWindow(q33_m, SW_SHOW);
    UpdateWindow(q33_m);
    probe_phase("settle");
    SetTimer(q33_m, Q33_TIMER, Q33_TICK_MS, NULL);

    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        if (q33_traced(message.message)) {
            probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        if (q33_d != NULL && IsDialogMessageA(q33_d, &message)) {
            continue;
        }
        TranslateMessage(&message);
        q33_dispatching = 1;
        DispatchMessageA(&message);
        q33_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q33_m) && q33_d == NULL, "closed");
    probe_finish();
}
