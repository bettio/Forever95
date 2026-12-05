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
 * MessageBoxA's layout and close box, for the rules message_box.c fitted to
 * thirteen boxes and the few it could not. Three entries share the program,
 * each box read from its owner's timer (a message box sends no WM_ENTERIDLE)
 * and answered by a posted command: IDCANCEL for a box with OK alone (its one
 * button's number), IDNO, IDIGNORE or IDCANCEL for the others.
 *
 *   Q100BOX (/fit): the boxes whose place our rule missed, with their own
 *     words, icons and buttons: REGEDIT's import box (SHOTSR9's R37, 401 wide
 *     there) and its success box beside it (R36, which our rule matches), its
 *     Confirm Value Delete (SHOTSR13's R43, 2 pixels right there), GALLERY's
 *     About box (G08), and COMDLG32's missing path and create prompts (Q86ERR
 *     e3b, e4b); boxes of one to five lines beside an icon, and of three
 *     without one; and one box for each width from 316 to 334 pixels of a
 *     line of two words beside an icon, built from the font's own widths, to
 *     find where Windows 95 starts breaking the line. Each box's rectangle,
 *     client, styles and every control's class, id, style and rectangle.
 *   Q100BOXT (/tall): boxes too tall and too wide for the screen; and
 *     commands posted one at a time, the box looked for after each: IDOK,
 *     IDYES, WM_CLOSE and SC_CLOSE to a box with OK alone, IDCANCEL, WM_CLOSE,
 *     SC_CLOSE and IDOK to MB_YESNO and MB_ABORTRETRYIGNORE, WM_CLOSE to every
 *     other kind.
 *   Q100BOXC (/close): the system menu's Close and the close box's pixels on
 *     each of the six kinds, and a press on MB_YESNO's grayed close box; then
 *     windows of the program's own: a class with CS_NOCLOSE, Close deleted
 *     from the system menu by its place and by its command, grayed by its
 *     place and by its command, grayed and then reverted with
 *     GetSystemMenu(TRUE), each close box before and after its frame is
 *     painted again, a press on a grayed close box and on a disabled maximize
 *     button, with the messages each window gets.
 *
 * A close box is found by WM_NCHITTEST along its caption; its pixels are
 * counted by colour (BTNTEXT k, BTNSHADOW g, BTNHIGHLIGHT w, BTNFACE f, any
 * other o) with a CRC of all of them. A guard thread answers any box still up
 * past its time, and PROBEIN's watchdog presses Escape.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q100B_ID "Q100BOX"
#define Q100B_TALL_ID "Q100BOXT"
#define Q100B_CLOSE_ID "Q100BOXC"

#define Q100B_CLASS "W95T_Q100B"
#define Q100B_NOCLOSE_CLASS "W95T_Q100BN"
#define Q100B_TIMER 0xB1
#define Q100B_TICK_MS 120
#define Q100B_GUARD_MS 5000
#define Q100B_SENTINEL 0xC100UL
#define Q100B_POSTS 6
#define Q100B_FIT_FIRST 316
#define Q100B_FIT_LAST 334
#define Q100B_TEXT 200

#ifndef MB_TYPEMASK
#define MB_TYPEMASK 0x0000000FL
#endif
#ifndef DEFAULT_GUI_FONT
#define DEFAULT_GUI_FONT 17
#endif
#ifndef HTCLOSE
#define HTCLOSE 20
#endif
#ifndef HTMAXBUTTON
#define HTMAXBUTTON 9
#endif
#ifndef RDW_FRAME
#define RDW_FRAME 0x0400
#endif

typedef int (*Q100BReader)(HWND box, DWORD step);

typedef struct Q100BPost
{
    UINT message;
    WPARAM wparam;
} Q100BPost;

static HINSTANCE q100b_instance;
static HWND q100b_owner;
static int q100b_tracing;

/* The box being driven. */
static const char *q100b_tag;
static UINT q100b_type;
static Q100BReader q100b_reader;
static DWORD q100b_step;
static DWORD q100b_ticks;
static int q100b_done;
static int q100b_in_tick;
static const Q100BPost *q100b_posts;
static DWORD q100b_post_count;

/* The guard. */
static volatile LONG q100b_guard_stop;
static volatile DWORD q100b_guard_until;
static volatile DWORD q100b_guard_posts;
static DWORD q100b_thread;

/* A pressed button's look, written by a timer that may fire inside a tracking loop. */
static HWND q100b_held_window;
static UINT q100b_held_hit;
static int q100b_held_read;

static char q100b_text[Q100B_TEXT];

/* ---- helpers ------------------------------------------------------------------------- */

static void q100b_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_ALLINPUT);
    }
}

static int q100b_class_is(HWND window, const char *name)
{
    char text[32];

    text[0] = '\0';
    GetClassNameA(window, text, sizeof(text));
    return lstrcmpiA(text, name) == 0;
}

typedef struct Q100BFind
{
    HWND found;
} Q100BFind;

static BOOL CALLBACK q100b_find_one(HWND window, LPARAM parameter)
{
    Q100BFind *find = (Q100BFind *) parameter;

    if (IsWindowVisible(window) && q100b_class_is(window, "#32770")) {
        find->found = window;
        return FALSE;
    }
    return TRUE;
}

/* The message box up on the program's first thread, or NULL. */
static HWND q100b_find_box(void)
{
    Q100BFind find;

    find.found = NULL;
    EnumThreadWindows(q100b_thread, (WNDENUMPROC) q100b_find_one, (LPARAM) &find);
    return find.found;
}

static WPARAM q100b_answer_for(UINT type)
{
    switch (type & MB_TYPEMASK) {
    case MB_YESNO:
        return IDNO;
    case MB_ABORTRETRYIGNORE:
        return IDIGNORE;
    default:
        return IDCANCEL;
    }
}

static void q100b_post_answer(HWND box)
{
    PostMessageA(box, WM_COMMAND, q100b_answer_for(q100b_type), 0);
}

/* Any box still up past its time: IDCANCEL, WM_CLOSE, IDNO, IDIGNORE, IDOK, a round each. */
static DWORD WINAPI q100b_guard(LPVOID unused)
{
    static const WPARAM rounds[5] = {IDCANCEL, 0, IDNO, IDIGNORE, IDOK};
    DWORD round = 0;
    HWND box;

    (void) unused;
    while (!q100b_guard_stop) {
        Sleep(250);
        if (q100b_guard_stop || (long) (GetTickCount() - q100b_guard_until) < 0) {
            continue;
        }
        box = q100b_find_box();
        if (box == NULL) {
            continue;
        }
        if (rounds[round % 5] == 0) {
            PostMessageA(box, WM_CLOSE, 0, 0);
        } else {
            PostMessageA(box, WM_COMMAND, rounds[round % 5], 0);
        }
        round++;
        q100b_guard_posts++;
    }
    return 0;
}

static void q100b_tick(void)
{
    HWND box;

    if (q100b_in_tick) {
        return;
    }
    q100b_in_tick = 1;
    q100b_ticks++;
    box = q100b_find_box();
    if (box != NULL && q100b_reader != NULL && !q100b_done) {
        q100b_done = q100b_reader(box, q100b_step);
        q100b_step++;
    }
    q100b_in_tick = 0;
}

static LRESULT CALLBACK q100b_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result;

    if (message == WM_TIMER && wparam == Q100B_TIMER) {
        q100b_tick();
        probe_ms_leave();
        return 0;
    }
    if (q100b_tracing && probe_quiet == 0 && message != WM_TIMER) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_CLOSE) {
        probe_ms_leave();
        return 0;
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    probe_ms_leave();
    return result;
}

static void q100b_register(void)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q100b_proc;
    wc.hInstance = q100b_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = Q100B_CLASS;
    RegisterClassA(&wc);
    wc.style = CS_NOCLOSE;
    wc.lpszClassName = Q100B_NOCLOSE_CLASS;
    RegisterClassA(&wc);
}

/* Shows a box and drives it with @p reader; answers MessageBoxA's answer. */
static int q100b_run_box(const char *tag, const char *text, const char *caption, UINT type,
                         Q100BReader reader)
{
    HANDLE guard;
    DWORD id;
    int answer;

    q100b_tag = tag;
    q100b_type = type;
    q100b_reader = reader;
    q100b_step = 0;
    q100b_ticks = 0;
    q100b_done = 0;
    q100b_in_tick = 0;
    q100b_guard_stop = 0;
    q100b_guard_posts = 0;
    q100b_guard_until = GetTickCount() + Q100B_GUARD_MS;
    guard = CreateThread(NULL, 0, q100b_guard, NULL, 0, &id);
    SetForegroundWindow(q100b_owner);
    SetTimer(q100b_owner, Q100B_TIMER, Q100B_TICK_MS, NULL);
    probe_in_watch(Q100B_GUARD_MS + 1500);
    answer = MessageBoxA(q100b_owner, text, caption, type);
    probe_in_watch_off();
    KillTimer(q100b_owner, Q100B_TIMER);
    q100b_guard_stop = 1;
    if (guard != NULL) {
        WaitForSingleObject(guard, 2000);
        CloseHandle(guard);
    }
    q100b_reader = NULL;
    probe_start("ans");
    probe_str("f", tag);
    probe_s32("r", (long) answer);
    probe_u32("steps", q100b_step);
    probe_u32("guard", q100b_guard_posts);
    probe_end();
    q100b_pump(60);
    return answer;
}

static void q100b_place_owner(long x, long y, long cx, long cy)
{
    MoveWindow(q100b_owner, x, y, cx, cy, TRUE);
    q100b_pump(30);
}

/* ---- reading a box ------------------------------------------------------------------------ */

static void q100b_client_rect(HWND box, HWND control, RECT *rect)
{
    POINT corner;

    GetWindowRect(control, rect);
    corner.x = rect->left;
    corner.y = rect->top;
    ScreenToClient(box, &corner);
    rect->right += corner.x - rect->left;
    rect->bottom += corner.y - rect->top;
    rect->left = corner.x;
    rect->top = corner.y;
}

static void q100b_box_lines(const char *tag, HWND box)
{
    RECT rect;
    RECT client;
    RECT units;
    POINT origin;
    HWND control;
    DWORD index = 0;
    char name[16];
    RECT place;

    GetWindowRect(box, &rect);
    GetClientRect(box, &client);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(box, &origin);
    units.left = 0;
    units.top = 0;
    units.right = 4;
    units.bottom = 8;
    MapDialogRect(box, &units);
    probe_start("box");
    probe_str("f", tag);
    probe_rect("rc", &rect);
    probe_point("cl", client.right, client.bottom);
    probe_end();
    probe_start("boxo");
    probe_str("f", tag);
    probe_point("org", origin.x - rect.left, origin.y - rect.top);
    probe_point("u", units.right, units.bottom);
    probe_hex("st", (DWORD) GetWindowLongA(box, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(box, GWL_EXSTYLE));
    probe_end();
    for (control = GetWindow(box, GW_CHILD); control != NULL && index < 8;
         control = GetWindow(control, GW_HWNDNEXT)) {
        name[0] = '\0';
        GetClassNameA(control, name, sizeof(name));
        q100b_client_rect(box, control, &place);
        probe_start("boxc");
        probe_str("f", tag);
        probe_u32("i", index);
        probe_str("c", name);
        probe_u32("id", (DWORD) (GetDlgCtrlID(control) & 0xFFFF));
        probe_hex("st", (DWORD) GetWindowLongA(control, GWL_STYLE));
        probe_rect("rc", &place);
        probe_end();
        index++;
    }
}

static int q100b_read_fit(HWND box, DWORD step)
{
    (void) step;
    q100b_box_lines(q100b_tag, box);
    q100b_post_answer(box);
    return 1;
}

/* The box's text: the static whose id is 0xFFFF (SHOTSR9's boxt lines). */
static HWND q100b_text_control(HWND box)
{
    HWND control;

    for (control = GetWindow(box, GW_CHILD); control != NULL;
         control = GetWindow(control, GW_HWNDNEXT)) {
        if ((GetDlgCtrlID(control) & 0xFFFF) == 0xFFFF && q100b_class_is(control, "Static")) {
            return control;
        }
    }
    return NULL;
}

/* The fit series: the box's rectangle and its text's, one line. */
static int q100b_read_width(HWND box, DWORD step)
{
    RECT rect;
    RECT text;
    HWND control = q100b_text_control(box);

    (void) step;
    GetWindowRect(box, &rect);
    probe_zero(&text, sizeof(text));
    if (control != NULL) {
        q100b_client_rect(box, control, &text);
    }
    probe_start("fitb");
    probe_str("f", q100b_tag);
    probe_rect("rc", &rect);
    probe_rect("tx", &text);
    probe_end();
    q100b_post_answer(box);
    return 1;
}

/* One posted command a tick; the box seen again means it outlived the last one. */
static int q100b_read_posts(HWND box, DWORD step)
{
    const Q100BPost *post;

    if (step == 0) {
        q100b_box_lines(q100b_tag, box);
    } else {
        probe_start("post");
        probe_str("f", q100b_tag);
        probe_u32("i", step - 1);
        probe_u32("up", 1);
        probe_end();
    }
    if (step >= q100b_post_count) {
        q100b_post_answer(box);
        return 1;
    }
    post = &q100b_posts[step];
    if (post->message == WM_COMMAND) {
        PostMessageA(box, WM_COMMAND, post->wparam, 0);
    } else {
        PostMessageA(box, post->message, post->wparam, 0);
    }
    return 0;
}

/* ---- the close box ------------------------------------------------------------------------- */

static LRESULT q100b_hit(HWND window, long x, long y)
{
    return probe_ask(window, WM_NCHITTEST, 0, MAKELPARAM((WORD) x, (WORD) y));
}

/* The screen rectangle where WM_NCHITTEST answers @p hit, from the caption's right end. */
static int q100b_button_rect(HWND window, UINT hit, RECT *button)
{
    RECT rect;
    long x;
    long y;
    long probe_x = -1;
    long probe_y = -1;

    GetWindowRect(window, &rect);
    for (y = rect.top + 1; y < rect.top + 40 && probe_y < 0; y++) {
        for (x = rect.right - 2; x > rect.right - 80 && x > rect.left; x -= 3) {
            if ((UINT) q100b_hit(window, x, y) == hit) {
                probe_x = x;
                probe_y = y;
                break;
            }
        }
    }
    if (probe_x < 0) {
        return 0;
    }
    button->left = probe_x;
    while (button->left > rect.left && (UINT) q100b_hit(window, button->left - 1, probe_y) == hit) {
        button->left--;
    }
    button->right = probe_x + 1;
    while (button->right < rect.right && (UINT) q100b_hit(window, button->right, probe_y) == hit) {
        button->right++;
    }
    x = (button->left + button->right) / 2;
    button->top = probe_y;
    while (button->top > rect.top && (UINT) q100b_hit(window, x, button->top - 1) == hit) {
        button->top--;
    }
    button->bottom = probe_y + 1;
    while (button->bottom < rect.bottom && (UINT) q100b_hit(window, x, button->bottom) == hit) {
        button->bottom++;
    }
    return 1;
}

static void q100b_look(const char *what, HWND window, UINT hit)
{
    RECT rect;
    RECT button;
    HDC dc;
    long x;
    long y;
    COLORREF colour;
    COLORREF text = GetSysColor(COLOR_BTNTEXT);
    COLORREF shadow = GetSysColor(COLOR_BTNSHADOW);
    COLORREF light = GetSysColor(COLOR_BTNHIGHLIGHT);
    COLORREF face = GetSysColor(COLOR_BTNFACE);
    DWORD counts[5];
    DWORD crc = 0;

    probe_zero(counts, sizeof(counts));
    if (window == NULL || !IsWindow(window) || !q100b_button_rect(window, hit, &button)) {
        probe_start("look");
        probe_str("c", what);
        probe_str("found", "0");
        probe_end();
        return;
    }
    GetWindowRect(window, &rect);
    dc = GetWindowDC(window);
    for (y = button.top; y < button.bottom; y++) {
        for (x = button.left; x < button.right; x++) {
            colour = GetPixel(dc, x - rect.left, y - rect.top);
            crc = probe_crc32(crc, &colour, sizeof(colour));
            if (colour == text) {
                counts[0]++;
            } else if (colour == shadow) {
                counts[1]++;
            } else if (colour == light) {
                counts[2]++;
            } else if (colour == face) {
                counts[3]++;
            } else {
                counts[4]++;
            }
        }
    }
    ReleaseDC(window, dc);
    button.left -= rect.left;
    button.right -= rect.left;
    button.top -= rect.top;
    button.bottom -= rect.top;
    probe_start("look");
    probe_str("c", what);
    probe_rect("b", &button);
    probe_u32("k", counts[0]);
    probe_u32("g", counts[1]);
    probe_u32("w", counts[2]);
    probe_u32("f", counts[3]);
    probe_u32("o", counts[4]);
    probe_hex("crc", crc);
    probe_end();
}

/* The system menu's items: how many, and each one's command and state. */
static void q100b_menu_lines(const char *what, HWND window)
{
    HMENU menu = GetSystemMenu(window, FALSE);
    int count;
    int index;
    UINT state;
    UINT id;

    count = menu != NULL ? GetMenuItemCount(menu) : -1;
    state = menu != NULL ? GetMenuState(menu, SC_CLOSE, MF_BYCOMMAND) : 0xFFFFFFFFUL;
    probe_start("sm");
    probe_str("c", what);
    probe_set("h", menu);
    probe_s32("n", (long) count);
    probe_hex("close", (DWORD) state);
    probe_end();
    for (index = 0; menu != NULL && index < count && index < 10; index++) {
        id = GetMenuItemID(menu, index);
        state = GetMenuState(menu, (UINT) index, MF_BYPOSITION);
        probe_start("smi");
        probe_str("c", what);
        probe_s32("i", (long) index);
        probe_hex("id", (DWORD) id);
        probe_hex("st", (DWORD) state);
        probe_end();
    }
}

static int q100b_read_close(HWND box, DWORD step)
{
    (void) step;
    q100b_menu_lines(q100b_tag, box);
    q100b_look(q100b_tag, box, HTCLOSE);
    q100b_post_answer(box);
    return 1;
}

/*
 * A one-shot timer: the pressed button's look, wherever the press left the
 * thread. It answers an int, as the 1994 headers' TIMERPROC has it.
 */
static int CALLBACK q100b_held_tick(HWND window, UINT message, UINT id, DWORD time)
{
    (void) message;
    (void) time;
    KillTimer(window, id);
    if (!q100b_held_read) {
        q100b_held_read = 1;
        q100b_look("held", q100b_held_window, q100b_held_hit);
    }
    return 0;
}

static void q100b_press_on(HWND window, UINT hit, const char *what)
{
    RECT button;
    int pressed = 0;

    if (q100b_button_rect(window, hit, &button)) {
        q100b_held_window = window;
        q100b_held_hit = hit;
        q100b_held_read = 0;
        SetTimer(q100b_owner, 0xB2, 300, (TIMERPROC) q100b_held_tick);
        pressed = probe_in_press((button.left + button.right) / 2, (button.top + button.bottom) / 2,
                                 1200);
    }
    probe_start("press");
    probe_str("c", what);
    probe_u32("ok", (DWORD) pressed);
    probe_end();
}

static int q100b_read_press(HWND box, DWORD step)
{
    if (step == 0) {
        q100b_menu_lines(q100b_tag, box);
        q100b_look("rest", box, HTCLOSE);
        q100b_press_on(box, HTCLOSE, q100b_tag);
        return 0;
    }
    if (step < 5) {
        return 0;
    }
    probe_in_release();
    probe_start("pressed");
    probe_str("f", q100b_tag);
    probe_u32("read", (DWORD) q100b_held_read);
    probe_u32("fired", probe_in_fired());
    probe_u32("up", (DWORD) IsWindowVisible(box));
    probe_end();
    q100b_look("after", box, HTCLOSE);
    q100b_post_answer(box);
    return 1;
}

/* ---- Q100BOX: the fits ----------------------------------------------------------------------- */

typedef struct Q100BFit
{
    const char *tag;
    const char *text;
    const char *caption;
    UINT type;
    int owner;
} Q100BFit;

/* The owners' places: REGEDIT's (SHOTSR), GALLERY's, the Open box's (Q86ERR CD22), a plain one. */
static const RECT q100b_owners[4] = {
    {40, 40, 600, 420},
    {10, 10, 610, 450},
    {24, 43, 450, 307},
    {40, 40, 340, 240},
};

static const Q100BFit q100b_fits[] = {
    {"r36", "Information in C:\\W95T\\SHOTSR9.REG has been successfully entered into the registry.",
     "Registry Editor", MB_OK | MB_ICONASTERISK | MB_SETFOREGROUND, 0},
    {"r37",
     "Cannot import C:\\W95T\\SHOTSR9B.REG: The specified file is not a registry script. You can "
     "import only registry files.",
     "Registry Editor", MB_OK | MB_ICONHAND | MB_SETFOREGROUND, 0},
    {"r43", "Are you sure you want to delete this value?", "Confirm Value Delete",
     MB_YESNO | MB_ICONEXCLAMATION | MB_SETFOREGROUND, 0},
    {"g08", "Controls Gallery\r\n\r\nWindows 95's common controls, five pages of them.",
     "About Controls Gallery", MB_OK | MB_ICONASTERISK, 1},
    {"e3b",
     "c:\\w95t\\q86\\nodir\\x.txt\nThe path does not exist.\nMake sure that the correct path is "
     "given.",
     "Open", MB_OK | MB_ICONEXCLAMATION, 2},
    {"e4b", "C:\\W95T\\Q86\\NEW2.TXT\nThis file does not exist.\nDo you want to create it?", "Open",
     MB_YESNO | MB_ICONQUESTION, 2},
    {"l1", "One line beside the icon.", "Q100 lines", MB_OK | MB_ICONASTERISK, 3},
    {"l2", "The first line of two.\nThe second line.", "Q100 lines", MB_OK | MB_ICONASTERISK, 3},
    {"l3", "The first line of three.\nThe second line.\nThe third line.", "Q100 lines",
     MB_OK | MB_ICONASTERISK, 3},
    {"l4", "The first line of four.\nThe second line.\nThe third line.\nThe fourth line.",
     "Q100 lines", MB_OK | MB_ICONASTERISK, 3},
    {"l5", "Line one of five.\nLine two.\nLine three.\nLine four.\nLine five.", "Q100 lines",
     MB_OK | MB_ICONASTERISK, 3},
    {"l3n", "The first line of three.\nThe second line.\nThe third line.", "Q100 lines", MB_OK, 3},
    {"l3q", "The first line of three.\nThe second line.\nThe third line.", "Q100 lines",
     MB_YESNO | MB_ICONQUESTION, 3},
};

static void q100b_owner_at(int which)
{
    const RECT *rect = &q100b_owners[which];

    q100b_place_owner(rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top);
}

/* A word of k A's and m i's, a space and an i: one line @p width pixels wide in @p dc's font. */
static int q100b_width_text(HDC dc, long width, DWORD *as, DWORD *is)
{
    SIZE one;
    SIZE size;
    long wide_a;
    long wide_i;
    long tail;
    long k;
    long m;
    long rest;
    DWORD used;
    DWORD index;

    GetTextExtentPoint32A(dc, "A", 1, &one);
    wide_a = one.cx;
    GetTextExtentPoint32A(dc, "i", 1, &one);
    wide_i = one.cx;
    GetTextExtentPoint32A(dc, " i", 2, &one);
    tail = one.cx;
    if (wide_a <= 0 || wide_i <= 0) {
        return 0;
    }
    for (k = (width - tail) / wide_a; k >= 0; k--) {
        rest = width - tail - k * wide_a;
        if (rest < 0 || rest % wide_i != 0) {
            continue;
        }
        m = rest / wide_i;
        if (k + m + 3 >= (long) sizeof(q100b_text)) {
            continue;
        }
        used = 0;
        for (index = 0; index < (DWORD) k; index++) {
            q100b_text[used++] = 'A';
        }
        for (index = 0; index < (DWORD) m; index++) {
            q100b_text[used++] = 'i';
        }
        q100b_text[used++] = ' ';
        q100b_text[used++] = 'i';
        q100b_text[used] = '\0';
        GetTextExtentPoint32A(dc, q100b_text, (int) used, &size);
        if (size.cx == width) {
            *as = (DWORD) k;
            *is = (DWORD) m;
            return 1;
        }
    }
    return 0;
}

static void q100b_run_fit(void)
{
    DWORD index;
    long width;
    HDC dc;
    HGDIOBJ old;
    DWORD as;
    DWORD is;
    char tag[8];
    int found;

    for (index = 0; index < sizeof(q100b_fits) / sizeof(q100b_fits[0]); index++) {
        probe_phase(q100b_fits[index].tag);
        q100b_owner_at(q100b_fits[index].owner);
        q100b_run_box(q100b_fits[index].tag, q100b_fits[index].text, q100b_fits[index].caption,
                      q100b_fits[index].type, q100b_read_fit);
    }

    /* Where a line beside an icon starts to break: one box a pixel. */
    probe_phase("widths");
    q100b_owner_at(3);
    dc = GetDC(q100b_owner);
    old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    for (width = Q100B_FIT_FIRST; width <= Q100B_FIT_LAST; width++) {
        found = q100b_width_text(dc, width, &as, &is);
        tag[0] = 'w';
        tag[1] = (char) ('0' + width / 100);
        tag[2] = (char) ('0' + (width / 10) % 10);
        tag[3] = (char) ('0' + width % 10);
        tag[4] = '\0';
        probe_start("fit");
        probe_str("f", tag);
        probe_u32("ok", (DWORD) found);
        probe_u32("a", found ? as : 0);
        probe_u32("i", found ? is : 0);
        probe_end();
        if (!found) {
            continue;
        }
        SelectObject(dc, old);
        ReleaseDC(q100b_owner, dc);
        q100b_run_box(tag, q100b_text, "Q100 width", MB_OK | MB_ICONASTERISK, q100b_read_width);
        dc = GetDC(q100b_owner);
        old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    }
    SelectObject(dc, old);
    ReleaseDC(q100b_owner, dc);
}

/* ---- Q100BOXT: too tall, too wide, posted commands ---------------------------------------- */

static void q100b_lines_text(DWORD count)
{
    DWORD used = 0;
    DWORD line;

    for (line = 1; line <= count && used + 4 < sizeof(q100b_text); line++) {
        if (line >= 10) {
            q100b_text[used++] = (char) ('0' + line / 10);
        }
        q100b_text[used++] = (char) ('0' + line % 10);
        if (line < count) {
            q100b_text[used++] = '\n';
        }
    }
    q100b_text[used] = '\0';
}

static void q100b_wide_text(DWORD count)
{
    DWORD used;

    for (used = 0; used < count && used + 1 < sizeof(q100b_text); used++) {
        q100b_text[used] = 'W';
    }
    q100b_text[used] = '\0';
}

typedef struct Q100BPostCase
{
    const char *tag;
    UINT type;
    const Q100BPost *posts;
    DWORD count;
} Q100BPostCase;

static const Q100BPost q100b_ok_posts[] = {{WM_COMMAND, IDOK}, {WM_COMMAND, IDCANCEL}};
static const Q100BPost q100b_yes_posts[] = {{WM_COMMAND, IDYES}, {WM_COMMAND, IDCANCEL}};
static const Q100BPost q100b_yesno_posts[] = {{WM_COMMAND, IDCANCEL},
                                              {WM_CLOSE, 0},
                                              {WM_SYSCOMMAND, SC_CLOSE},
                                              {WM_COMMAND, IDOK},
                                              {WM_COMMAND, IDNO}};
static const Q100BPost q100b_ari_posts[] = {{WM_COMMAND, IDCANCEL},
                                            {WM_CLOSE, 0},
                                            {WM_SYSCOMMAND, SC_CLOSE},
                                            {WM_COMMAND, IDOK},
                                            {WM_COMMAND, IDIGNORE}};
static const Q100BPost q100b_close_posts[] = {{WM_CLOSE, 0}, {WM_COMMAND, IDCANCEL}};
static const Q100BPost q100b_sc_posts[] = {{WM_SYSCOMMAND, SC_CLOSE}, {WM_COMMAND, IDCANCEL}};

static const Q100BPostCase q100b_post_cases[] = {
    {"p_ok", MB_OK, q100b_ok_posts, 2},
    {"p_yes", MB_OK, q100b_yes_posts, 2},
    {"p_okclose", MB_OK, q100b_close_posts, 2},
    {"p_oksc", MB_OK, q100b_sc_posts, 2},
    {"p_yesno", MB_YESNO, q100b_yesno_posts, 5},
    {"p_ari", MB_ABORTRETRYIGNORE, q100b_ari_posts, 5},
    {"p_okcan", MB_OKCANCEL, q100b_close_posts, 2},
    {"p_ync", MB_YESNOCANCEL, q100b_close_posts, 2},
    {"p_rc", MB_RETRYCANCEL, q100b_close_posts, 2},
};

static void q100b_run_tall(void)
{
    DWORD index;

    q100b_owner_at(3);
    probe_phase("tall40");
    q100b_lines_text(40);
    q100b_run_box("tall40", q100b_text, "Q100 tall", MB_OK, q100b_read_fit);
    probe_phase("tall60");
    q100b_lines_text(60);
    q100b_run_box("tall60", q100b_text, "Q100 tall", MB_OK | MB_ICONHAND, q100b_read_fit);
    probe_phase("wide");
    q100b_wide_text(150);
    q100b_run_box("wide", q100b_text, "Q100 wide", MB_OK, q100b_read_fit);
    probe_phase("widei");
    q100b_run_box("widei", q100b_text, "Q100 wide", MB_OK | MB_ICONHAND, q100b_read_fit);

    for (index = 0; index < sizeof(q100b_post_cases) / sizeof(q100b_post_cases[0]); index++) {
        probe_phase(q100b_post_cases[index].tag);
        q100b_posts = q100b_post_cases[index].posts;
        q100b_post_count = q100b_post_cases[index].count;
        q100b_run_box(q100b_post_cases[index].tag, "Posted commands.", "Q100 posts",
                      q100b_post_cases[index].type, q100b_read_posts);
    }
}

/* ---- Q100BOXC: close boxes --------------------------------------------------------------- */

typedef struct Q100BKind
{
    const char *tag;
    UINT type;
} Q100BKind;

static const Q100BKind q100b_kinds[] = {
    {"k_ok", MB_OK},           {"k_okcan", MB_OKCANCEL}, {"k_ari", MB_ABORTRETRYIGNORE},
    {"k_ync", MB_YESNOCANCEL}, {"k_yesno", MB_YESNO},    {"k_rc", MB_RETRYCANCEL},
};

static HWND q100b_window(const char *class_name, const char *title, DWORD style, long x, long y)
{
    HWND window = CreateWindowExA(0, class_name, title, style, x, y, 220, 120, NULL, NULL,
                                  q100b_instance, NULL);

    if (window != NULL) {
        ShowWindow(window, SW_SHOW);
        SetForegroundWindow(window);
        q100b_pump(150);
    }
    return window;
}

static void q100b_frame_again(HWND window)
{
    RedrawWindow(window, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW);
    q100b_pump(80);
}

/* A press held on a caption button and let go there: the messages, and whether the window stays. */
static void q100b_own_press(HWND window, const char *name, UINT hit)
{
    probe_phase(name);
    q100b_tracing = 1;
    probe_trace_mouse(1);
    q100b_press_on(window, hit, name);
    q100b_pump(500);
    probe_in_release();
    q100b_pump(300);
    probe_trace_mouse(0);
    q100b_tracing = 0;
    probe_start("pressed");
    probe_str("f", name);
    probe_u32("read", (DWORD) q100b_held_read);
    probe_u32("alive", (DWORD) IsWindow(window));
    probe_u32("z", (DWORD) IsZoomed(window));
    probe_end();
    probe_in_park();
    q100b_pump(100);
}

static void q100b_run_close(void)
{
    DWORD index;
    HWND window;
    HMENU menu;
    HMENU reverted;
    DWORD answer;

    q100b_owner_at(3);
    for (index = 0; index < sizeof(q100b_kinds) / sizeof(q100b_kinds[0]); index++) {
        probe_phase(q100b_kinds[index].tag);
        q100b_run_box(q100b_kinds[index].tag, "Close box.", "Q100 close", q100b_kinds[index].type,
                      q100b_read_close);
    }
    probe_phase("k_press");
    q100b_run_box("k_press", "A press on a grayed close box.", "Q100 press", MB_YESNO,
                  q100b_read_press);
    probe_in_park();

    probe_forget_windows(1);
    /* A class with CS_NOCLOSE. */
    probe_phase("own");
    window = q100b_window(Q100B_NOCLOSE_CLASS, "cnc", WS_OVERLAPPEDWINDOW, 300, 60);
    probe_name_window(window, "cnc");
    q100b_menu_lines("cnc", window);
    q100b_look("cnc", window, HTCLOSE);
    q100b_own_press(window, "cnc_press", HTCLOSE);
    DestroyWindow(window);

    /* Close deleted from the system menu by its place, then by its command. */
    window = q100b_window(Q100B_CLASS, "wdp", WS_OVERLAPPEDWINDOW, 300, 60);
    menu = GetSystemMenu(window, FALSE);
    answer = (DWORD) DeleteMenu(menu, 6, MF_BYPOSITION);
    probe_start("edit");
    probe_str("c", "del_pos");
    probe_u32("r", answer);
    probe_end();
    q100b_look("dp_now", window, HTCLOSE);
    q100b_frame_again(window);
    q100b_look("dp_frame", window, HTCLOSE);
    q100b_menu_lines("wdp", window);
    DestroyWindow(window);
    window = q100b_window(Q100B_CLASS, "wdc", WS_OVERLAPPEDWINDOW, 300, 60);
    answer = (DWORD) DeleteMenu(GetSystemMenu(window, FALSE), SC_CLOSE, MF_BYCOMMAND);
    probe_start("edit");
    probe_str("c", "del_cmd");
    probe_u32("r", answer);
    probe_end();
    q100b_look("dc_now", window, HTCLOSE);
    q100b_frame_again(window);
    q100b_look("dc_frame", window, HTCLOSE);
    DestroyWindow(window);

    /* Close grayed by its place, then by its command, and a press on that one. */
    window = q100b_window(Q100B_CLASS, "wgp", WS_OVERLAPPEDWINDOW, 300, 60);
    answer = (DWORD) EnableMenuItem(GetSystemMenu(window, FALSE), 6, MF_BYPOSITION | MF_GRAYED);
    probe_start("edit");
    probe_str("c", "gray_pos");
    probe_hex("r", answer);
    probe_end();
    q100b_look("gp_now", window, HTCLOSE);
    q100b_frame_again(window);
    q100b_look("gp_frame", window, HTCLOSE);
    DestroyWindow(window);
    window = q100b_window(Q100B_CLASS, "wgc", WS_OVERLAPPEDWINDOW, 300, 60);
    probe_name_window(window, "wgc");
    menu = GetSystemMenu(window, FALSE);
    answer = (DWORD) EnableMenuItem(menu, SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);
    probe_start("edit");
    probe_str("c", "gray_cmd");
    probe_hex("r", answer);
    probe_end();
    q100b_look("gc_now", window, HTCLOSE);
    q100b_frame_again(window);
    q100b_look("gc_frame", window, HTCLOSE);
    q100b_own_press(window, "gc_press", HTCLOSE);
    DestroyWindow(window);

    /* Grayed, then reverted: the close box before its frame is painted again, and after. */
    window = q100b_window(Q100B_CLASS, "wrv", WS_OVERLAPPEDWINDOW, 300, 60);
    EnableMenuItem(GetSystemMenu(window, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);
    q100b_pump(50);
    q100b_look("rv_gray", window, HTCLOSE);
    reverted = GetSystemMenu(window, TRUE);
    probe_start("edit");
    probe_str("c", "revert");
    probe_set("r", reverted);
    probe_end();
    q100b_look("rv_now", window, HTCLOSE);
    q100b_pump(200);
    q100b_look("rv_later", window, HTCLOSE);
    q100b_frame_again(window);
    q100b_look("rv_frame", window, HTCLOSE);
    q100b_menu_lines("wrv", window);
    DestroyWindow(window);

    /* A minimize box without a maximize box: the maximize button drawn disabled, and pressed. */
    window = q100b_window(Q100B_CLASS, "wmx",
                          WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, 300, 60);
    probe_name_window(window, "wmx");
    q100b_look("mx_max", window, HTMAXBUTTON);
    q100b_own_press(window, "mx_press", HTMAXBUTTON);
    DestroyWindow(window);
    q100b_pump(100);
}

/* ---- the entry ------------------------------------------------------------------------ */

void w95t_entry(void)
{
    const char *id = Q100B_ID;
    int mode = 0;

    probe_no_fault_box();
    q100b_instance = GetModuleHandleA(NULL);
    q100b_thread = GetCurrentThreadId();
    if (probe_has_argument("/tall")) {
        id = Q100B_TALL_ID;
        mode = 1;
    } else if (probe_has_argument("/close")) {
        id = Q100B_CLOSE_ID;
        mode = 2;
    }
    probe_begin(id);
    probe_in_init(id);
    probe_env("start");
    q100b_register();
    q100b_owner = CreateWindowExA(0, Q100B_CLASS, "Q100 owner", WS_OVERLAPPEDWINDOW, 40, 40, 300,
                                  200, NULL, NULL, q100b_instance, NULL);
    probe_check(q100b_owner != NULL, "owner");
    if (q100b_owner != NULL) {
        probe_name_window(q100b_owner, "o");
        ShowWindow(q100b_owner, SW_SHOW);
        SetForegroundWindow(q100b_owner);
        q100b_pump(150);
        if (mode == 1) {
            q100b_run_tall();
        } else if (mode == 2) {
            q100b_run_close();
        } else {
            q100b_run_fit();
        }
        DestroyWindow(q100b_owner);
        q100b_pump(100);
    }
    probe_env("end");
    probe_finish();
}
