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
 * How far the pointer goes for the counts a mouse reports, and the setting
 * that decides it: SPI_SETMOUSE's two thresholds and speed. A window over the
 * whole screen keeps the pointer off everything else. One program, one entry
 * for each question:
 *
 *   - Q112MOVE (/move), mouse_event's relative moves. Under each of fourteen
 *     settings, 1 to 117 counts on one axis and on both; at three of them
 *     counts past 16 bits, and moves that ClipCursor's rectangle stops; then
 *     how many WM_MOUSEMOVEs come of a move, and in which order a press and a
 *     move given in one call are told.
 *   - Q112CNTS (/counts), the mouse's own counts. Whoever drives the machine
 *     sends them and marks each step with N, which says where the pointer
 *     went and puts it back; a digit chooses a setting, and Q ends.
 *   - Q112BRST (/burst), the same for counts sent several at once, whose
 *     answers may depend on how fast the machine takes them.
 *   - Q112SETM (/set), SPI_SETMOUSE itself: its answers, values below 0 and
 *     past 16 bits, which of fWinIni's flags write the registry or WIN.INI
 *     and tell the windows, and the registry changed without it. All of it is
 *     put back.
 *   - Q112KEEP (/keep), Q112RD1 (/read1), Q112ONLY (/only), Q112RD2 (/read2)
 *     and Q112GONE (/clean), run in that order with Windows started again
 *     before each read: what a session takes from the registry as it starts,
 *     with every value there and then with the speed alone. The last leaves
 *     the registry as Q112KEEP found it, when no mouse setting was in it.
 *   - Q112SLID (/slider), in no list: each setting there is while Control
 *     Panel's speed slider is moved by hand, until F8.
 */

#include "PROBE.H"
#include "PROBEPX.H"

#define Q112_KEY "Control Panel\\Mouse"
#define Q112_CLASS "W95T_Q112"
/* Colours nothing else on the screen has: a screendump shows which kind of entry is up. */
#define Q112_ALONE RGB(16, 80, 144)
#define Q112_DRIVEN RGB(144, 80, 16)
#define Q112_UNSET 0x5A5A5A5AUL
#define Q112_MIDDLE_X 320
#define Q112_MIDDLE_Y 240
/* Below TSTRUN's 60 s. */
#define Q112_DEADLINE_MS 54000
#define Q112_PER_LINE 8
#define Q112_PAIRS_PER_LINE 6
#define Q112_EVENTS 16
#define Q112_TEXT 32
#define Q112_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

/* The settings by number. Number 0 is whatever the probe found, and is not read from here. */
static const int q112_settings[14][3] = {
    {0, 0, 0},  {0, 0, 0},  {4, 0, 1}, {10, 0, 1}, {4, 6, 2}, {4, 12, 2},  {10, 4, 2},
    {2, 0, 0},  {2, 0, 2},  {3, 5, 3}, {0, 0, 1},  {5, 5, -1}, {-1, 0, 1}, {1, 3, 2},
};

/* One axis: every count up to 16, then steps to the most the screen has room for four times. */
static const long q112_counts[24] = {1,  2,  3,  4,  5,  6,  7,  8,  9,  10,  11, 12,
                                     13, 14, 15, 16, 20, 25, 32, 40, 50, 64, 100, 117};

static const long q112_pairs[14][2] = {
    {1, 3},  {3, 1}, {2, 2},  {3, 3},  {5, 2},  {-1, 3}, {-5, -2},
    {7, 5},  {5, 7}, {-7, 4}, {20, 1}, {1, 20}, {-64, 3}, {13, -7},
};

/* Counts whose double, or whose own value, does not fit 16 bits. */
static const long q112_big[30] = {
    127,    128,    255,    256,        1000,       8192,   16383,  16384,  20000,  32767,
    32768,  40000,  49152,  65535,      65536,      65537,  65541,  70000,  100000, -128,
    -16384, -32767, -32768, -40000,     -65535,     -65536, -65541, -70000, 2147483647L, -2147483647L,
};

static const char *const q112_names[3] = {"MouseThreshold1", "MouseThreshold2", "MouseSpeed"};

typedef struct Q112Event
{
    UINT message;
    long x;
    long y;
    POINT screen;
    WPARAM keys;
} Q112Event;

/* What the registry's key holds: one entry for each of q112_names. */
typedef struct Q112Kept
{
    int key;
    int had[3];
    DWORD type[3];
    DWORD size[3];
    char text[3][Q112_TEXT];
} Q112Kept;

static HWND q112_window;
static int q112_found[3];
static Q112Event q112_events[Q112_EVENTS];
static DWORD q112_event_count;
static DWORD q112_strays;
static DWORD q112_told;
static WPARAM q112_told_action;
static char q112_told_text[Q112_TEXT];

static LRESULT CALLBACK q112_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_WININICHANGE) {
        q112_told++;
        q112_told_action = wparam;
        lstrcpynA(q112_told_text, lparam != 0 ? (const char *) lparam : "null", Q112_TEXT);
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The window over the whole screen, in front and with the keyboard. */
static void q112_open(COLORREF colour)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q112_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(colour);
    wc.lpszClassName = Q112_CLASS;
    RegisterClassA(&wc);
    q112_window =
        CreateWindowExA(WS_EX_TOPMOST, Q112_CLASS, "Q112", WS_POPUP | WS_VISIBLE, 0, 0,
                        GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL,
                        wc.hInstance, NULL);
    probe_check(q112_window != NULL, "window");
    SetForegroundWindow(q112_window);
    SetFocus(q112_window);
    UpdateWindow(q112_window);
}

static void q112_record(const MSG *message)
{
    Q112Event *event;

    if (q112_event_count < Q112_EVENTS) {
        event = &q112_events[q112_event_count];
        event->message = message->message;
        event->x = (long) (short) LOWORD(message->lParam);
        event->y = (long) (short) HIWORD(message->lParam);
        event->screen = message->pt;
        event->keys = message->wParam;
    }
    q112_event_count++;
}

/* Takes messages until @p quiet milliseconds pass with none of the mouse's, keeping those. */
static void q112_pump(DWORD quiet, int keep)
{
    DWORD last = GetTickCount();
    MSG message;

    while (GetTickCount() - last < quiet) {
        if (!PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            Sleep(5);
            continue;
        }
        if (message.message >= WM_MOUSEFIRST && message.message <= WM_MOUSELAST) {
            if (keep) {
                q112_record(&message);
            }
            last = GetTickCount();
        }
        DispatchMessageA(&message);
    }
}

static const char *q112_event_name(UINT message)
{
    switch (message) {
        case WM_MOUSEMOVE:
            return "move";
        case WM_LBUTTONDOWN:
            return "ldown";
        case WM_LBUTTONUP:
            return "lup";
        case WM_RBUTTONDOWN:
            return "rdown";
        case WM_RBUTTONUP:
            return "rup";
        case WM_MBUTTONDOWN:
            return "mdown";
        case WM_MBUTTONUP:
            return "mup";
        default:
            return "other";
    }
}

/* The mouse's messages kept so far, one line each, and none kept from then on. */
static void q112_tell_events(const char *tag, const char *what)
{
    DWORD index;

    for (index = 0; index < q112_event_count && index < Q112_EVENTS; index++) {
        const Q112Event *event = &q112_events[index];

        probe_start(tag);
        probe_str("c", what);
        probe_u32("i", index);
        probe_str("m", q112_event_name(event->message));
        probe_point("at", event->x, event->y);
        probe_point("pt", event->screen.x, event->screen.y);
        probe_hex("k", (DWORD) event->keys);
        probe_end();
    }
    q112_event_count = 0;
}

/* ---- the setting ----------------------------------------------------------------------------- */

static void q112_values(const char *key, const int *value)
{
    char text[64];

    wsprintfA(text, "%d,%d,%d", value[0], value[1], value[2]);
    probe_str(key, text);
}

static BOOL q112_get(int *value)
{
    value[0] = -99;
    value[1] = -99;
    value[2] = -99;
    return SystemParametersInfoA(SPI_GETMOUSE, 0, value, 0);
}

static BOOL q112_set(const int *value, UINT flags)
{
    int copy[3];

    copy[0] = value[0];
    copy[1] = value[1];
    copy[2] = value[2];
    return SystemParametersInfoA(SPI_SETMOUSE, 0, copy, flags);
}

static void q112_tell_setting(const char *when)
{
    int now[3];
    BOOL answer = q112_get(now);

    probe_start("get");
    probe_str("at", when);
    probe_u32("r", (DWORD) answer);
    q112_values("v", now);
    probe_end();
}

static void q112_choose(DWORD index)
{
    const int *value = index == 0 ? q112_found : q112_settings[index];
    int now[3];
    BOOL answer = q112_set(value, 0);

    q112_get(now);
    probe_start("set");
    probe_u32("i", index);
    q112_values("s", value);
    probe_u32("r", (DWORD) answer);
    q112_values("got", now);
    probe_end();
}

/* ---- Q112MOVE -------------------------------------------------------------------------------- */

/* Where a relative move from @p x, @p y ends. */
static void q112_move(long x, long y, long dx, long dy, POINT *at)
{
    SetCursorPos((int) x, (int) y);
    mouse_event(MOUSEEVENTF_MOVE, (DWORD) dx, (DWORD) dy, 0, 0);
    GetCursorPos(at);
}

/* "count=distance" for each count on one axis, from the edge that leaves it the most room. */
static void q112_axis(DWORD setting, const char *name, int vertical, long sign)
{
    long x = vertical ? Q112_MIDDLE_X : (sign > 0 ? 4 : 635);
    long y = vertical ? (sign > 0 ? 4 : 475) : Q112_MIDDLE_Y;
    DWORD index;

    for (index = 0; index < Q112_COUNT_OF(q112_counts); index++) {
        long count = sign * q112_counts[index];
        char key[Q112_TEXT];
        POINT at;

        if (index % Q112_PER_LINE == 0) {
            if (index != 0) {
                probe_end();
            }
            probe_start("mv");
            probe_u32("i", setting);
            probe_str("a", name);
        }
        q112_move(x, y, vertical ? 0 : count, vertical ? count : 0, &at);
        if ((vertical ? at.x - x : at.y - y) != 0) {
            q112_strays++;
        }
        wsprintfA(key, "%ld", count);
        probe_s32(key, vertical ? at.y - y : at.x - x);
    }
    probe_end();
}

static void q112_both(DWORD setting)
{
    DWORD index;

    for (index = 0; index < Q112_COUNT_OF(q112_pairs); index++) {
        char key[Q112_TEXT];
        POINT at;

        if (index % Q112_PAIRS_PER_LINE == 0) {
            if (index != 0) {
                probe_end();
            }
            probe_start("both");
            probe_u32("i", setting);
        }
        q112_move(Q112_MIDDLE_X, Q112_MIDDLE_Y, q112_pairs[index][0], q112_pairs[index][1], &at);
        wsprintfA(key, "%ld,%ld", q112_pairs[index][0], q112_pairs[index][1]);
        probe_point(key, at.x - Q112_MIDDLE_X, at.y - Q112_MIDDLE_Y);
    }
    probe_end();
}

/* Large counts from the middle: where the pointer is afterwards, not how far it went. */
static void q112_large(DWORD setting, const char *name, int vertical)
{
    DWORD index;

    for (index = 0; index < Q112_COUNT_OF(q112_big); index++) {
        long count = q112_big[index];
        char key[Q112_TEXT];
        POINT at;

        if (index % Q112_PER_LINE == 0) {
            if (index != 0) {
                probe_end();
            }
            probe_start("big");
            probe_u32("i", setting);
            probe_str("a", name);
        }
        q112_move(Q112_MIDDLE_X, Q112_MIDDLE_Y, vertical ? 0 : count, vertical ? count : 0, &at);
        wsprintfA(key, "%ld", count);
        probe_s32(key, vertical ? at.y : at.x);
    }
    probe_end();
}

static void q112_clip_case(const char *what, long x, long y, long dx, long dy)
{
    POINT at;

    q112_move(x, y, dx, dy, &at);
    probe_start("clip");
    probe_str("c", what);
    probe_point("from", x, y);
    probe_point("d", dx, dy);
    probe_point("at", at.x, at.y);
    probe_end();
}

static void q112_clip(void)
{
    RECT clip;

    clip.left = 200;
    clip.top = 150;
    clip.right = 400;
    clip.bottom = 300;
    ClipCursor(&clip);
    q112_clip_case("inside", 380, 200, 9, 0);
    q112_clip_case("onto", 380, 200, 10, 0);
    q112_clip_case("past", 380, 200, 30, 0);
    q112_clip_case("left", 220, 200, -10, 0);
    q112_clip_case("left_past", 220, 200, -11, 0);
    q112_clip_case("down", 300, 290, 0, 5);
    q112_clip_case("up", 300, 160, 0, -6);
    q112_clip_case("corner", 390, 290, 30, 30);
    ClipCursor(NULL);
}

/* What a call told the window, the pointer in the middle and nothing waiting before it. */
static void q112_call(const char *what, DWORD flags, DWORD dx, DWORD dy)
{
    SetCursorPos(Q112_MIDDLE_X, Q112_MIDDLE_Y);
    q112_pump(40, 0);
    q112_event_count = 0;
    mouse_event(flags, dx, dy, 0, 0);
    q112_pump(60, 1);
    probe_start("call");
    probe_str("c", what);
    probe_u32("n", q112_event_count);
    probe_end();
    q112_tell_events("ev", what);
}

static void q112_calls(void)
{
    DWORD x = (400UL * 65536UL + 32768UL) / 640UL;
    DWORD y = (300UL * 65536UL + 32768UL) / 480UL;

    q112_call("none", MOUSEEVENTF_MOVE, 0, 0);
    q112_call("move", MOUSEEVENTF_MOVE, 20, 10);
    q112_call("move_ldown", MOUSEEVENTF_MOVE | MOUSEEVENTF_LEFTDOWN, 20, 10);
    q112_call("move_lup", MOUSEEVENTF_MOVE | MOUSEEVENTF_LEFTUP, 20, 10);
    q112_call("move_lclick", MOUSEEVENTF_MOVE | MOUSEEVENTF_LEFTDOWN | MOUSEEVENTF_LEFTUP, 20, 10);
    q112_call("move_rdown", MOUSEEVENTF_MOVE | MOUSEEVENTF_RIGHTDOWN, 20, 10);
    q112_call("move_rup", MOUSEEVENTF_MOVE | MOUSEEVENTF_RIGHTUP, 20, 10);
    q112_call("move_mdown", MOUSEEVENTF_MOVE | MOUSEEVENTF_MIDDLEDOWN, 20, 10);
    q112_call("move_mup", MOUSEEVENTF_MOVE | MOUSEEVENTF_MIDDLEUP, 20, 10);
    q112_call("place_ldown", MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_LEFTDOWN, x, y);
    q112_call("place_lup", MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_LEFTUP, x, y);
    q112_call("two_down", MOUSEEVENTF_MOVE | MOUSEEVENTF_LEFTDOWN | MOUSEEVENTF_RIGHTDOWN, 20, 10);
    q112_call("two_up", MOUSEEVENTF_MOVE | MOUSEEVENTF_LEFTUP | MOUSEEVENTF_RIGHTUP, 20, 10);
}

/* How many WM_MOUSEMOVEs come of moves that go nowhere, and of two taken together. */
static void q112_messages(void)
{
    SetCursorPos(639, Q112_MIDDLE_Y);
    q112_pump(40, 0);
    q112_event_count = 0;
    mouse_event(MOUSEEVENTF_MOVE, 5, 0, 0, 0);
    q112_pump(60, 1);
    probe_start("edge");
    probe_u32("n", q112_event_count);
    probe_end();
    q112_tell_events("ev", "edge");

    SetCursorPos(Q112_MIDDLE_X, Q112_MIDDLE_Y);
    q112_pump(40, 0);
    q112_event_count = 0;
    mouse_event(MOUSEEVENTF_MOVE, 3, 0, 0, 0);
    mouse_event(MOUSEEVENTF_MOVE, 3, 0, 0, 0);
    q112_pump(60, 1);
    probe_start("twice");
    probe_u32("n", q112_event_count);
    probe_end();
    q112_tell_events("ev", "twice");
}

static void q112_moves(void)
{
    DWORD setting;

    q112_open(Q112_ALONE);
    q112_pump(100, 0);
    probe_env("start");
    q112_tell_setting("start");
    for (setting = 0; setting < Q112_COUNT_OF(q112_settings); setting++) {
        if (setting != 0) {
            q112_choose(setting);
        }
        q112_axis(setting, "x+", 0, 1);
        q112_axis(setting, "y-", 1, -1);
        if (setting == 0 || setting == 4) {
            q112_axis(setting, "x-", 0, -1);
            q112_axis(setting, "y+", 1, 1);
        }
        if (setting == 0 || setting == 4 || setting == 5) {
            q112_both(setting);
        }
        if (setting == 0 || setting == 1 || setting == 4) {
            q112_large(setting, "x", 0);
            q112_large(setting, "y", 1);
        }
    }
    q112_choose(0);
    probe_start("strays");
    probe_u32("n", q112_strays);
    probe_end();
    q112_clip();
    q112_calls();
    q112_messages();
    q112_tell_setting("end");
}

/* ---- Q112CNTS and Q112BRST ------------------------------------------------------------------- */

/* The pointer back in the middle, and what that tells the window taken before the next step. */
static void q112_home(void)
{
    SetCursorPos(Q112_MIDDLE_X, Q112_MIDDLE_Y);
    q112_pump(40, 0);
}

/* Where the counts since the last step took the pointer, said once the next step may come. */
static void q112_step(DWORD step)
{
    char name[Q112_TEXT];
    DWORD told = q112_event_count;
    POINT at;

    GetCursorPos(&at);
    q112_home();
    wsprintfA(name, "%lu", step);
    q112_tell_events("ev", name);
    probe_start("step");
    probe_u32("n", step);
    probe_point("to", at.x - Q112_MIDDLE_X, at.y - Q112_MIDDLE_Y);
    probe_u32("msgs", told);
    probe_end();
}

static void q112_driven(void)
{
    DWORD start = GetTickCount();
    DWORD step = 0;
    MSG message;

    q112_open(Q112_DRIVEN);
    q112_home();
    q112_tell_setting("start");
    probe_check(GetForegroundWindow() == q112_window, "front");
    SetTimer(q112_window, 1, 250, NULL);
    probe_start("ready");
    probe_end();
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        if (message.message >= WM_MOUSEFIRST && message.message <= WM_MOUSELAST) {
            q112_record(&message);
        } else if (message.message == WM_KEYDOWN && message.wParam == 'N') {
            step++;
            q112_step(step);
        } else if (message.message == WM_KEYDOWN && message.wParam >= '0' &&
                   message.wParam <= '9') {
            q112_choose((DWORD) (message.wParam - '0'));
        } else if (message.message == WM_KEYDOWN && message.wParam == 'Q') {
            break;
        } else if (message.message == WM_TIMER && GetTickCount() - start > Q112_DEADLINE_MS) {
            probe_check(0, "deadline");
            break;
        }
        DispatchMessageA(&message);
    }
    KillTimer(q112_window, 1);
    q112_choose(0);
}

/* ---- Q112SETM and what a session keeps ------------------------------------------------------- */

static void q112_read_kept(Q112Kept *kept)
{
    HKEY key;
    DWORD index;

    probe_zero(kept, sizeof(*kept));
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q112_KEY, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return;
    }
    kept->key = 1;
    for (index = 0; index < 3; index++) {
        kept->size[index] = Q112_TEXT - 1;
        kept->had[index] =
            RegQueryValueExA(key, (char *) q112_names[index], NULL, &kept->type[index],
                             (BYTE *) kept->text[index], &kept->size[index]) == ERROR_SUCCESS;
        kept->text[index][Q112_TEXT - 1] = '\0';
    }
    RegCloseKey(key);
}

/* The registry's three values, with their types and sizes, and WIN.INI's [windows] lines. */
static void q112_tell_kept(const char *when)
{
    static const char *const keys[3] = {"t1", "t2", "sp"};
    Q112Kept kept;
    DWORD index;

    q112_read_kept(&kept);
    probe_start("reg");
    probe_str("at", when);
    probe_u32("key", (DWORD) kept.key);
    for (index = 0; index < 3; index++) {
        probe_str(keys[index], kept.had[index] ? kept.text[index] : "none");
        if (kept.had[index]) {
            probe_u32("ty", kept.type[index]);
            probe_u32("sz", kept.size[index]);
        }
    }
    probe_end();
    probe_start("ini");
    probe_str("at", when);
    for (index = 0; index < 3; index++) {
        char text[Q112_TEXT];

        GetProfileStringA("windows", q112_names[index], "none", text, sizeof(text));
        probe_str(keys[index], text);
    }
    probe_end();
}

/* One value written, or taken away with a NULL @p text, without SystemParametersInfoA. */
static void q112_write_kept(DWORD which, const char *text)
{
    HKEY key;

    if (RegCreateKeyA(HKEY_CURRENT_USER, Q112_KEY, &key) != ERROR_SUCCESS) {
        probe_check(0, "registry");
        return;
    }
    if (text != NULL) {
        RegSetValueExA(key, (char *) q112_names[which], 0, REG_SZ, (const BYTE *) text,
                       (DWORD) lstrlenA(text) + 1);
    } else {
        RegDeleteValueA(key, (char *) q112_names[which]);
    }
    RegCloseKey(key);
}

/* The key as it was: each value it had, none it did not, and no key if there was none. */
static void q112_put_back(const Q112Kept *before)
{
    DWORD index;

    for (index = 0; index < 3; index++) {
        q112_write_kept(index, before->had[index] ? before->text[index] : NULL);
    }
    if (!before->key) {
        RegDeleteKeyA(HKEY_CURRENT_USER, Q112_KEY);
    }
}

static void q112_ask(const char *what, const int *value, UINT param, UINT flags)
{
    int copy[3];
    int now[3];
    BOOL answer;
    DWORD error;

    copy[0] = value[0];
    copy[1] = value[1];
    copy[2] = value[2];
    q112_told = 0;
    q112_told_action = 0;
    q112_told_text[0] = '\0';
    SetLastError(Q112_UNSET);
    answer = SystemParametersInfoA(SPI_SETMOUSE, param, copy, flags);
    error = GetLastError();
    q112_get(now);
    probe_start("ask");
    probe_str("c", what);
    q112_values("s", value);
    probe_u32("f", flags);
    probe_u32("r", (DWORD) answer);
    probe_hex("e", error);
    q112_values("got", now);
    probe_end();
    probe_start("told");
    probe_str("c", what);
    probe_u32("n", q112_told);
    probe_hex("w", (DWORD) q112_told_action);
    probe_str("l", q112_told != 0 ? q112_told_text : "-");
    probe_end();
}

static void q112_setting(void)
{
    static const int values[7][3] = {
        {4, 6, 2}, {0, 0, 0}, {-1, -1, -1}, {70000, 65536, 65538}, {32768, 40000, 3},
        {5, 9, 7}, {2, 0, 1},
    };
    static const int flagged[4][3] = {{6, 10, 1}, {7, 11, 2}, {8, 12, 1}, {9, 13, 2}};
    static const char *const flag_names[4] = {"f0", "f1", "f2", "f3"};
    Q112Kept before;
    Q112Kept after;
    int now[3];
    DWORD index;

    q112_open(Q112_ALONE);
    q112_pump(100, 0);
    probe_env("start");
    q112_read_kept(&before);
    q112_tell_setting("start");
    q112_tell_kept("start");

    for (index = 0; index < Q112_COUNT_OF(values); index++) {
        q112_ask("value", values[index], 0, 0);
    }
    q112_ask("param", values[0], 12, 0);
    q112_ask("param", values[5], 0xFFFFFFFFUL, 0);
    q112_tell_kept("values");

    for (index = 0; index < Q112_COUNT_OF(flagged); index++) {
        q112_ask(flag_names[index], flagged[index], 0, index);
        q112_tell_kept(flag_names[index]);
    }

    /* A value written behind USER's back is not what is in force. */
    q112_write_kept(2, "0");
    q112_tell_setting("behind");
    q112_tell_kept("behind");

    q112_set(q112_found, 0);
    q112_put_back(&before);
    q112_read_kept(&after);
    q112_get(now);
    probe_start("restore");
    probe_u32("setting", (DWORD) (now[0] == q112_found[0] && now[1] == q112_found[1] &&
                                  now[2] == q112_found[2]));
    probe_u32("key", (DWORD) (after.key == before.key));
    probe_u32("values", (DWORD) (after.had[0] == before.had[0] && after.had[1] == before.had[1] &&
                                 after.had[2] == before.had[2]));
    probe_end();
}

/* A setting saved for the next session, its second threshold one its speed has no use for. */
static void q112_keep(void)
{
    static const int kept[3] = {5, 9, 1};
    Q112Kept before;

    q112_open(Q112_ALONE);
    q112_read_kept(&before);
    probe_check(!before.key, "clean");
    q112_tell_setting("start");
    q112_ask("keep", kept, 0, SPIF_UPDATEINIFILE);
    q112_tell_kept("kept");
}

static void q112_read(void)
{
    q112_tell_setting("start");
    q112_tell_kept("start");
}

/* The speed alone in the registry, so that the next session shows each threshold's default. */
static void q112_only_speed(void)
{
    q112_write_kept(0, NULL);
    q112_write_kept(1, NULL);
    q112_write_kept(2, "2");
    q112_tell_setting("now");
    q112_tell_kept("only");
}

static void q112_clean(void)
{
    Q112Kept nothing;

    probe_zero(&nothing, sizeof(nothing));
    q112_put_back(&nothing);
    q112_tell_kept("clean");
}

/* ---- Q112SLID -------------------------------------------------------------------------------- */

static void q112_slider(void)
{
    DWORD start = GetTickCount();
    int last[3];
    int now[3];

    q112_get(last);
    q112_tell_setting("start");
    while ((GetAsyncKeyState(VK_F8) & 0x8000) == 0 && GetTickCount() - start < Q112_DEADLINE_MS) {
        q112_get(now);
        if (now[0] != last[0] || now[1] != last[1] || now[2] != last[2]) {
            q112_tell_setting("change");
            last[0] = now[0];
            last[1] = now[1];
            last[2] = now[2];
        }
        Sleep(20);
    }
}

typedef struct Q112Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q112Entry;

static const Q112Entry q112_entries[] = {
    {"/move", "Q112MOVE", q112_moves},     {"/counts", "Q112CNTS", q112_driven},
    {"/burst", "Q112BRST", q112_driven},   {"/set", "Q112SETM", q112_setting},
    {"/keep", "Q112KEEP", q112_keep},      {"/read1", "Q112RD1", q112_read},
    {"/only", "Q112ONLY", q112_only_speed}, {"/read2", "Q112RD2", q112_read},
    {"/clean", "Q112GONE", q112_clean},    {"/slider", "Q112SLID", q112_slider},
};

void w95t_entry(void)
{
    DWORD index;

    for (index = 0; index < Q112_COUNT_OF(q112_entries); index++) {
        if (probe_has_argument(q112_entries[index].argument)) {
            break;
        }
    }
    if (index == Q112_COUNT_OF(q112_entries)) {
        index = 0;
    }
    probe_begin(q112_entries[index].id);
    probe_no_fault_box();
    q112_get(q112_found);
    q112_entries[index].run();
    probe_finish();
}
