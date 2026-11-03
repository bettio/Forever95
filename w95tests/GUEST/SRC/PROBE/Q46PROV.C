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
 * Behaviour this kernel guesses at, measured on Windows 95 with input: where
 * the Find box opens, how wide a popup is and where its accelerators start,
 * where message boxes break their text and sit, when SetFocus activates, a
 * single-line edit's double-click, how long a list box waits between typed
 * letters, hidden owned windows when their owner rises, and calls made on
 * another thread's window.
 *
 * Window m (a WS_OVERLAPPEDWINDOW with a menu, at 40,40 300x200) holds an edit
 * e ("alpha beta gamma") and a list box l (apple, apricot, banana, blueberry,
 * cherry, coconut); o is a second top-level window; h is a hidden popup m
 * owns; x is a helper thread's window (the helper never writes a line).
 * Trace kinds: S, D, G and R as in every probe, for m, o and h.
 *
 * Message boxes are read from this probe's own timer, which the box's loop
 * dispatches, then closed with Enter. Popups are read from WM_ENTERIDLE, then
 * closed with Escape. The double-click time is set to 250 once and put back.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q46_ID "Q46PROV"
#define Q46_TIMER 1
#define Q46_TICK_MS 500
#define Q46_HOME_X 40
#define Q46_HOME_Y 40
#define Q46_ASK (WM_USER + 0x20)

/* Newer than the VC++ 2.0 headers. */
#define Q46_EM_POSFROMCHAR 0x00D6

typedef struct Q46FindReplace
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    DWORD Flags;
    LPSTR lpstrFindWhat;
    LPSTR lpstrReplaceWith;
    WORD wFindWhatLen;
    WORD wReplaceWithLen;
    LPARAM lCustData;
    void *lpfnHook;
    LPCSTR lpTemplateName;
} Q46FindReplace;

__declspec(dllimport) HWND WINAPI FindTextA(Q46FindReplace *find);

static const char *const q46_texts[4] = {
    "One two three four five six seven eight nine ten eleven.",
    "One two three four five six seven eight nine ten eleven twelve thirteen fourteen "
    "fifteen sixteen seventeen eighteen.",
    "One two three four five six seven eight nine ten eleven twelve thirteen fourteen "
    "fifteen sixteen seventeen eighteen nineteen twenty twenty-one twenty-two twenty-three "
    "twenty-four twenty-five twenty-six.",
    "Onetwothreefourfivesixseveneightnineteneleventwelvethirteenfourteenfifteensixteen"
    "seventeeneighteennineteentwentyabcdefgh",
};

static HINSTANCE q46_instance;
static HWND q46_m;
static HWND q46_e;
static HWND q46_l;
static HWND q46_o;
static HWND q46_h;
static volatile HWND q46_x;
static HMENU q46_bar;
static HMENU q46_popup_menu;
static DWORD q46_step;
static int q46_box_open;
static int q46_box_done;
static int q46_popup_read;
static UINT q46_double_click;
static char q46_find_text[32];
static Q46FindReplace q46_find;

/* ---- helpers --------------------------------------------------------------- */

static void q46_answer(const char *name, long result)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", result);
    probe_end();
}

static void q46_relative(const char *tag, HWND window, HWND owner)
{
    RECT rect;
    POINT origin;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    if (window != NULL) {
        GetWindowRect(window, &rect);
    }
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(owner, &origin);
    probe_start(tag);
    probe_set("h", window);
    probe_rect("rc", &rect);
    probe_point("client", origin.x, origin.y);
    probe_point("rel", rect.left - origin.x, rect.top - origin.y);
    probe_end();
}

static void q46_open_find(const char *tag)
{
    HWND box;

    probe_zero(&q46_find, sizeof(q46_find));
    q46_find_text[0] = 'x';
    q46_find_text[1] = '\0';
    q46_find.lStructSize = sizeof(q46_find);
    q46_find.hwndOwner = q46_m;
    q46_find.lpstrFindWhat = q46_find_text;
    q46_find.wFindWhatLen = sizeof(q46_find_text);
    q46_find.Flags = 1;
    probe_quiet++;
    box = FindTextA(&q46_find);
    probe_quiet--;
    q46_relative(tag, box, q46_m);
    if (box != NULL) {
        probe_quiet++;
        DestroyWindow(box);
        probe_quiet--;
    }
}

static void q46_place_m(int x, int y)
{
    probe_quiet++;
    SetWindowPos(q46_m, HWND_TOP, x, y, 0, 0, SWP_NOSIZE);
    probe_quiet--;
}

static void q46_edit_point(int index, POINT *point)
{
    LRESULT position = probe_ask(q46_e, Q46_EM_POSFROMCHAR, (WPARAM) index, 0);

    point->x = (short) LOWORD(position) + 2;
    point->y = (short) HIWORD(position) + 6;
    ClientToScreen(q46_e, point);
}

static void q46_selection(const char *when)
{
    DWORD start = 0;
    DWORD end = 0;

    probe_ask(q46_e, EM_GETSEL, (WPARAM) &start, (LPARAM) &end);
    probe_start("sel");
    probe_str("when", when);
    probe_u32("start", start);
    probe_u32("end", end);
    probe_end();
}

static void q46_list_state(const char *when)
{
    probe_start("ta");
    probe_str("when", when);
    probe_s32("cur", (long) probe_ask(q46_l, LB_GETCURSEL, 0, 0));
    probe_end();
}

static void q46_focus_state(const char *when)
{
    probe_start("fs");
    probe_str("when", when);
    probe_window("active", GetActiveWindow());
    probe_window("focus", GetFocus());
    probe_window("fg", GetForegroundWindow());
    probe_end();
}

/* Inside a message box's loop: where it is, its text and its button. */
static void q46_read_box(void)
{
    HWND box = GetForegroundWindow();
    HWND text = box != NULL ? GetDlgItem(box, 0xFFFF) : NULL;
    HWND button = box != NULL ? GetDlgItem(box, IDOK) : NULL;
    RECT rect;
    RECT inner;
    RECT key;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    inner = rect;
    key = rect;
    if (box != NULL) {
        GetWindowRect(box, &rect);
    }
    if (text != NULL) {
        GetWindowRect(text, &inner);
    }
    if (button != NULL) {
        GetWindowRect(button, &key);
    }
    probe_start("box");
    probe_rect("rc", &rect);
    probe_rect("text", &inner);
    probe_rect("ok", &key);
    probe_end();
    probe_in_key(VK_RETURN);
}

/* ---- steps ------------------------------------------------------------------- */

static int q46_find_home(void)
{
    probe_phase("find_home");
    q46_open_find("find1");
    return 1;
}

static int q46_find_moved(void)
{
    probe_phase("find_moved");
    q46_place_m(200, 150);
    q46_open_find("find2");
    return 1;
}

static int q46_find_nomenu(void)
{
    probe_phase("find_nomenu");
    probe_quiet++;
    SetMenu(q46_m, NULL);
    probe_quiet--;
    q46_open_find("find3");
    probe_quiet++;
    SetMenu(q46_m, q46_bar);
    probe_quiet--;
    return 1;
}

static int q46_find_corner(void)
{
    probe_phase("find_corner");
    q46_place_m(450, 330);
    q46_open_find("find4");
    q46_place_m(Q46_HOME_X, Q46_HOME_Y);
    return 1;
}

static int q46_popup(void)
{
    HMENU menu = CreatePopupMenu();
    BOOL chosen;

    probe_phase("popup");
    AppendMenuA(menu, MF_STRING, 301, "&One\tCtrl+O");
    AppendMenuA(menu, MF_STRING, 302, "Two words here\tAlt+F4");
    AppendMenuA(menu, MF_STRING, 303, "Three");
    AppendMenuA(menu, MF_STRING, 304, "&Four\tShift+Del");
    q46_popup_read = 0;
    q46_popup_menu = menu;
    probe_in_watch(3000);
    chosen = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, 100, 100, q46_m,
                              NULL);
    probe_in_watch_off();
    q46_answer("chosen", (long) chosen);
    DestroyMenu(menu);
    return 1;
}

static void q46_read_popup(HWND popup)
{
    HDC screen = GetDC(NULL);
    RECT rect;
    UINT index;

    GetWindowRect(popup, &rect);
    probe_start("popup");
    probe_rect("rc", &rect);
    probe_end();
    for (index = 0; index < 4; index++) {
        RECT item;
        RECT right_half;

        item.left = item.top = item.right = item.bottom = 0;
        GetMenuItemRect(NULL, q46_popup_menu, index, &item);
        right_half = item;
        right_half.left = (item.left + item.right) / 2;
        probe_start("pitem");
        probe_u32("i", index);
        probe_rect("rc", &item);
        probe_end();
        if (item.right > item.left) {
            probe_px_ink("acc", screen, &right_half, GetSysColor(COLOR_MENU));
        }
    }
    ReleaseDC(NULL, screen);
    probe_in_key(VK_ESCAPE);
}

static int q46_box_step(DWORD which)
{
    q46_box_open = 1;
    q46_box_done = 0;
    MessageBoxA(q46_m, q46_texts[which], "Q46", MB_OK);
    q46_box_open = 0;
    return 1;
}

static int q46_box0(void)
{
    probe_phase("box0");
    return q46_box_step(0);
}

static int q46_box1(void)
{
    probe_phase("box1");
    return q46_box_step(1);
}

static int q46_box2(void)
{
    probe_phase("box2");
    return q46_box_step(2);
}

static int q46_box3(void)
{
    probe_phase("box3");
    return q46_box_step(3);
}

static int q46_focus_child(void)
{
    probe_phase("focus_child");
    SetForegroundWindow(q46_o);
    q46_focus_state("o_front");
    SetFocus(q46_e);
    q46_focus_state("after");
    return 1;
}

static int q46_focus_top(void)
{
    probe_phase("focus_top");
    SetForegroundWindow(q46_o);
    q46_focus_state("o_front");
    q46_answer("setfocus_m", SetFocus(q46_m) != NULL);
    q46_focus_state("after");
    return 1;
}

static int q46_focus_hidden(void)
{
    probe_phase("focus_hidden");
    q46_answer("setfocus_h", SetFocus(q46_h) != NULL);
    q46_focus_state("after");
    SetForegroundWindow(q46_m);
    SetFocus(q46_e);
    return 1;
}

static int q46_dbl_word(void)
{
    POINT point;

    probe_phase("dbl_word");
    q46_edit_point(7, &point);
    probe_in_dblclick(point.x, point.y);
    return 1;
}

static int q46_dbl_space(void)
{
    POINT point;

    q46_selection("word");
    probe_phase("dbl_space");
    q46_edit_point(5, &point);
    probe_in_dblclick(point.x - 2, point.y);
    return 1;
}

static int q46_dbl_end(void)
{
    RECT rect;

    q46_selection("space");
    probe_phase("dbl_end");
    GetWindowRect(q46_e, &rect);
    probe_in_dblclick(rect.right - 6, (rect.top + rect.bottom) / 2);
    return 1;
}

static int q46_dbl_drag(void)
{
    POINT point;

    q46_selection("end");
    probe_phase("dbl_drag");
    q46_edit_point(1, &point);
    probe_in_click(point.x, point.y);
    probe_in_press(point.x, point.y, 3000);
    return 1;
}

static int q46_dbl_drag_move(void)
{
    POINT point;

    q46_edit_point(12, &point);
    probe_in_move(point.x, point.y);
    return 1;
}

static int q46_dbl_drag_up(void)
{
    probe_in_release();
    return 1;
}

static int q46_ta_fast(void)
{
    q46_selection("drag");
    probe_phase("ta_fast");
    SetFocus(q46_l);
    probe_in_key('B');
    probe_in_key('L');
    return 1;
}

/* A letter now and another after n ticks; returns 1 once the second is sent. */
static DWORD q46_wait;

static int q46_letters(const char *phase, BYTE first, BYTE second, DWORD ticks)
{
    if (q46_wait == 0) {
        q46_list_state(phase);
        probe_phase(phase);
        probe_in_key(first);
        q46_wait = 1;
        return 0;
    }
    if (q46_wait < ticks) {
        q46_wait++;
        return 0;
    }
    probe_in_key(second);
    q46_wait = 0;
    return 1;
}

static int q46_ta_05(void)
{
    return q46_letters("ta_05", 'A', 'P', 1);
}

static int q46_ta_15(void)
{
    return q46_letters("ta_15", 'C', 'O', 3);
}

static int q46_ta_25(void)
{
    return q46_letters("ta_25", 'B', 'A', 5);
}

static int q46_ta_dct(void)
{
    if (q46_wait == 0) {
        q46_double_click = GetDoubleClickTime();
        SetDoubleClickTime(250);
    }
    if (!q46_letters("ta_dct", 'B', 'L', 1)) {
        return 0;
    }
    return 1;
}

static int q46_ta_end(void)
{
    q46_list_state("ta_dct");
    SetDoubleClickTime(q46_double_click);
    probe_phase("owned_raise");
    probe_quiet++;
    SetWindowPos(q46_o, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    probe_quiet--;
    SetWindowPos(q46_m, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    return 1;
}

static int q46_other(void)
{
    HDC dc;
    RECT rect;
    LRESULT sent;
    BOOL caret;

    probe_phase("other");
    q46_answer("setfocus_x", SetFocus(q46_x) != NULL);
    probe_start("other_focus");
    probe_window("focus", GetFocus());
    probe_end();
    dc = GetDC(q46_x);
    q46_answer("getdc_x", dc != NULL);
    if (dc != NULL) {
        ReleaseDC(q46_x, dc);
    }
    q46_answer("swp_x", SetWindowPos(q46_x, NULL, 10, 400, 0, 0,
                                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE));
    GetWindowRect(q46_x, &rect);
    probe_start("x_rect");
    probe_rect("rc", &rect);
    probe_end();
    sent = SendMessageA(q46_x, Q46_ASK, 5, 6);
    q46_answer("send_x", (long) sent);
    q46_answer("capture_x", SetCapture(q46_x) != NULL);
    probe_start("other_capture");
    probe_window("capture", GetCapture());
    probe_end();
    ReleaseCapture();
    caret = CreateCaret(q46_x, NULL, 2, 10);
    q46_answer("caret_x", caret);
    if (caret) {
        DestroyCaret();
    }
    return 1;
}

static int q46_end(void)
{
    probe_phase("end_m");
    probe_in_park();
    KillTimer(q46_m, Q46_TIMER);
    if (q46_x != NULL) {
        SendMessageA(q46_x, WM_CLOSE, 0, 0);
    }
    probe_env("end");
    DestroyWindow(q46_o);
    DestroyWindow(q46_m);
    return 1;
}

typedef int (*Q46Step)(void);

static const Q46Step q46_steps[] = {
    q46_find_home,   q46_find_moved,  q46_find_nomenu,   q46_find_corner, q46_popup,
    q46_box0,        q46_box1,        q46_box2,          q46_box3,        q46_focus_child,
    q46_focus_top,   q46_focus_hidden, q46_dbl_word,     q46_dbl_space,   q46_dbl_end,
    q46_dbl_drag,    q46_dbl_drag_move, q46_dbl_drag_up, q46_ta_fast,     q46_ta_05,
    q46_ta_15,       q46_ta_25,       q46_ta_dct,        q46_ta_end,      q46_other,
    q46_end,
};

static void q46_tick(void)
{
    /* A message box's loop dispatches this timer: read it, then let it close. */
    if (q46_box_open) {
        if (!q46_box_done) {
            q46_box_done = 1;
            q46_read_box();
        }
        return;
    }
    if (q46_step < sizeof(q46_steps) / sizeof(q46_steps[0]) && q46_steps[q46_step]()) {
        q46_step++;
    }
}

/* ---- the helper thread's window ---------------------------------------------- */

static LRESULT CALLBACK q46_other_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q46_ASK) {
        return (LRESULT) (wparam + lparam);
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static DWORD WINAPI q46_other_thread(LPVOID unused)
{
    MSG message;

    (void) unused;
    q46_x = CreateWindowExA(0, "W95T_Q46X", "x", WS_POPUP | WS_VISIBLE, 560, 400, 60, 40, NULL,
                            NULL, q46_instance, NULL);
    while (GetMessageA(&message, NULL, 0, 0)) {
        DispatchMessageA(&message);
    }
    return 0;
}

/* ---- procedure and program ------------------------------------------------- */

static LRESULT CALLBACK q46_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118 &&
                 message != WM_SETCURSOR && message != WM_NCHITTEST &&
                 message != WM_MOUSEMOVE && message != WM_NCMOUSEMOVE;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_TIMER && wparam == Q46_TIMER) {
        q46_tick();
        result = 0;
    } else if (message == WM_ENTERIDLE && wparam == MSGF_MENU && lparam != 0 &&
               !q46_popup_read) {
        q46_popup_read = 1;
        q46_read_popup((HWND) lparam);
        result = 0;
    } else if (message == WM_DESTROY && window == q46_m) {
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static void q46_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q46_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

void w95t_entry(void)
{
    static const char *const fruit[6] = {"apple",     "apricot", "banana",
                                         "blueberry", "cherry",  "coconut"};
    MSG message;
    HANDLE thread;
    DWORD thread_id;
    HMENU file;
    int index;

    probe_begin(Q46_ID);
    probe_in_init(Q46_ID);
    q46_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();
    q46_register("W95T_Q46", q46_proc);
    q46_register("W95T_Q46X", q46_other_proc);
    thread = CreateThread(NULL, 0, q46_other_thread, NULL, 0, &thread_id);
    for (index = 0; index < 100 && q46_x == NULL; index++) {
        Sleep(10);
    }
    if (thread != NULL) {
        CloseHandle(thread);
    }
    probe_name_window(q46_x, "x");

    q46_bar = CreateMenu();
    file = CreatePopupMenu();
    AppendMenuA(file, MF_STRING, 100, "&New");
    AppendMenuA(q46_bar, MF_POPUP, (UINT) file, "&File");
    probe_phase("create");
    q46_m = CreateWindowExA(0, "W95T_Q46", "Q46", WS_OVERLAPPEDWINDOW, Q46_HOME_X, Q46_HOME_Y, 300,
                            200, NULL, q46_bar, q46_instance, NULL);
    probe_name_window(q46_m, "m");
    q46_e = CreateWindowExA(0, "Edit", "alpha beta gamma", WS_CHILD | WS_VISIBLE | WS_BORDER, 10,
                            10, 200, 24, q46_m, (HMENU) 1, q46_instance, NULL);
    probe_name_window(q46_e, "e");
    q46_l = CreateWindowExA(0, "ListBox", "", WS_CHILD | WS_VISIBLE | WS_BORDER | LBS_NOTIFY, 10, 40,
                            120, 100, q46_m, (HMENU) 2, q46_instance, NULL);
    probe_name_window(q46_l, "l");
    for (index = 0; index < 6; index++) {
        probe_ask(q46_l, LB_ADDSTRING, 0, (LPARAM) fruit[index]);
    }
    q46_o = CreateWindowExA(0, "W95T_Q46", "o", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 360, 40, 200, 150,
                            NULL, NULL, q46_instance, NULL);
    probe_name_window(q46_o, "o");
    q46_h = CreateWindowExA(0, "W95T_Q46", "h", WS_POPUP | WS_CAPTION, 80, 80, 100, 60, q46_m, NULL,
                            q46_instance, NULL);
    probe_name_window(q46_h, "h");
    probe_phase("show");
    ShowWindow(q46_m, SW_SHOW);
    UpdateWindow(q46_m);
    SetForegroundWindow(q46_m);
    probe_phase("settle");
    SetTimer(q46_m, Q46_TIMER, Q46_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != 0x0118 &&
            message.message != WM_MOUSEMOVE && message.message != WM_NCMOUSEMOVE) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q46_m), "closed");
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
