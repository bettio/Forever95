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
 * What the Calculator's WinMain asks of USER32 and KERNEL32, asked of our own
 * resources (Q18RES.RC), which have the Calculator's shapes:
 *   - strings: LoadStringA by block, a missing entry and a missing block,
 *     truncation, cchMax 0, and the bytes around what it wrote;
 *   - icons: LoadIconA by name, by number, in another case, twice, missing,
 *     and a system icon;
 *   - menus: LoadMenuA, GetSubMenu, CheckMenuItem and EnableMenuItem by
 *     command and by position (their answers are the previous state), and
 *     DestroyMenu twice;
 *   - accelerators: LoadAcceleratorsA;
 *   - profile strings: GetProfileIntA, GetProfileStringA and
 *     WriteProfileStringA in a section of our own, which is deleted after;
 *   - class: RegisterClassExA with a bad cbSize and a good one, as the
 *     Calculator fills it (DLGWINDOWEXTRA, the class menu), and GetClassInfoA;
 *   - dialog: CreateDialogParamA with no dialog procedure on a template that
 *     names that class, as the Calculator's does, every message its class
 *     procedure receives, the geometry of the window, the menu bar and each
 *     control, GetDlgItem, MapDialogRect, CheckRadioButton, CheckDlgButton,
 *     SetDlgItemTextA, IsIconic and SetRect;
 *   - then, shown, one step per timer tick: the check glyphs and the menu bar
 *     read back with GetPixel; TranslateAcceleratorA on messages made up
 *     here; then accelerators typed with keybd_event, through a message loop
 *     that calls TranslateAcceleratorA as the Calculator's does.
 * Handle values and atoms are the system's, so they go on "raw" lines of their
 * own; the other lines say only whether two handles are the same.
 */

#include "PROBE.H"

#define Q18_SCREEN_W 640
#define Q18_SCREEN_H 480
#define Q18_TICK_MS 600
#define Q18_TIMER 1
#define Q18_SENTINEL 0x0000ABCDUL
#define Q18_FILL 'x'
#define Q18_SECTION "W95TQ18"

#define Q18_HEX 121
#define Q18_DEC 122
#define Q18_OCT 123
#define Q18_INV 125
#define Q18_HYP 126
#define Q18_S1 401
#define Q18_S2 402
#define Q18_S3 403

#define Q18_VK_F2 0x71
#define Q18_VK_F3 0x72
#define Q18_SCAN_F2 0x3C
#define Q18_SCAN_F3 0x3D
#define Q18_SCAN_CONTROL 0x1D
#define Q18_SCAN_SHIFT 0x2A
#define Q18_SCAN_ALT 0x38
#define Q18_SCAN_A 0x1E
#define Q18_SCAN_B 0x30
#define Q18_SCAN_C 0x2E
#define Q18_SCAN_G 0x22
#define Q18_SCAN_N 0x31
#define Q18_SCAN_V 0x2F

/* Newer than the VC++ 2.0 headers. */
#define Q18_DLGWINDOWEXTRA 30
#define Q18_BM_GETCHECK 0x00F0
#define Q18_WM_INITDIALOG 0x0110

typedef struct Q18ClassEx
{
    UINT cbSize;
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    LPCSTR lpszMenuName;
    LPCSTR lpszClassName;
    HICON hIconSm;
} Q18ClassEx;

__declspec(dllimport) ATOM WINAPI RegisterClassExA(const Q18ClassEx *window_class);

#define Q18_RUNS_CAP 200

static HINSTANCE q18_instance;
static HWND q18_d;
static HACCEL q18_accel;
static int q18_depth;
static int q18_dispatching;
static int q18_step;
static const char *q18_pending_name;
static const char q18_menu_name[] = "Q18MENU";

static DWORD q18_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q18_key(BYTE vk, BYTE scan, int extended, int up)
{
    keybd_event(vk, scan, (DWORD) ((extended ? KEYEVENTF_EXTENDEDKEY : 0) |
                                   (up ? KEYEVENTF_KEYUP : 0)), 0);
}

static void q18_tap(BYTE vk, BYTE scan)
{
    q18_key(vk, scan, 0, 0);
    q18_key(vk, scan, 0, 1);
}

static void q18_error(void)
{
    probe_hex("err", GetLastError());
}

static void q18_raw(const char *what, DWORD value)
{
    probe_start("raw");
    probe_str("what", what);
    probe_hex("v", value);
    probe_end();
}

/* ---- strings ------------------------------------------------------------ */

static void q18_string(UINT id, int cch)
{
    char buffer[32];
    int index;
    int result;

    for (index = 0; index < (int) sizeof(buffer) - 1; index++) {
        buffer[index] = Q18_FILL;
    }
    buffer[sizeof(buffer) - 1] = '\0';
    SetLastError(Q18_SENTINEL);
    result = LoadStringA(q18_instance, id, buffer, cch);
    probe_start("string");
    probe_u32("id", id);
    probe_s32("cch", cch);
    probe_s32("r", result);
    q18_error();
    probe_str("text", buffer);
    probe_hex("b0", (DWORD) (BYTE) buffer[0]);
    if (result >= 0 && result < 29) {
        probe_hex("at_r", (DWORD) (BYTE) buffer[result]);
        probe_hex("after", (DWORD) (BYTE) buffer[result + 1]);
    }
    probe_end();
}

static void q18_strings(void)
{
    probe_phase("strings");
    q18_string(0, 32);
    q18_string(1, 32);
    q18_string(2, 32);
    q18_string(2, 3);
    q18_string(2, 2);
    q18_string(2, 1);
    q18_string(2, 0);
    q18_string(3, 32);
    q18_string(5, 32);
    q18_string(17, 32);
    q18_string(40, 32);
    q18_string(41, 32);
    q18_string(99, 32);
}

/* ---- icons -------------------------------------------------------------- */

static HICON q18_icon;

static void q18_icon_line(const char *what, HICON icon)
{
    probe_start("icon");
    probe_str("what", what);
    probe_set("h", icon);
    probe_u32("same_first", (DWORD) (icon != NULL && icon == q18_icon));
    q18_error();
    probe_end();
    q18_raw(what, (DWORD) icon);
}

static void q18_icons(void)
{
    HICON system_first;
    HICON icon;

    probe_phase("icons");
    SetLastError(Q18_SENTINEL);
    q18_icon = LoadIconA(q18_instance, "Q18ICON");
    q18_icon_line("name", q18_icon);
    SetLastError(Q18_SENTINEL);
    q18_icon_line("again", LoadIconA(q18_instance, "Q18ICON"));
    SetLastError(Q18_SENTINEL);
    q18_icon_line("lower", LoadIconA(q18_instance, "q18icon"));
    SetLastError(Q18_SENTINEL);
    q18_icon_line("number", LoadIconA(q18_instance, MAKEINTRESOURCE(2)));
    SetLastError(Q18_SENTINEL);
    q18_icon_line("missing", LoadIconA(q18_instance, "NOPE"));
    SetLastError(Q18_SENTINEL);
    q18_icon_line("missing_number", LoadIconA(q18_instance, MAKEINTRESOURCE(77)));
    SetLastError(Q18_SENTINEL);
    system_first = LoadIconA(NULL, IDI_APPLICATION);
    q18_icon_line("system", system_first);
    SetLastError(Q18_SENTINEL);
    icon = LoadIconA(NULL, IDI_APPLICATION);
    q18_icon_line("system_again", icon);
    probe_start("icon_system_same");
    probe_u32("same", (DWORD) (icon == system_first));
    probe_end();
}

/* ---- menus -------------------------------------------------------------- */

static void q18_menu_answer(const char *what, DWORD answer)
{
    probe_start("menu");
    probe_str("what", what);
    probe_hex("r", answer);
    q18_error();
    probe_end();
}

static void q18_menus(void)
{
    HMENU menu;
    HMENU file;
    HMENU view;
    HMENU popup;

    probe_phase("menus");
    SetLastError(Q18_SENTINEL);
    menu = LoadMenuA(q18_instance, q18_menu_name);
    probe_start("loadmenu");
    probe_set("h", menu);
    q18_error();
    probe_end();
    q18_raw("menu", (DWORD) menu);
    SetLastError(Q18_SENTINEL);
    probe_start("loadmenu_missing");
    probe_set("h", LoadMenuA(q18_instance, "NOPE"));
    q18_error();
    probe_end();

    file = GetSubMenu(menu, 0);
    view = GetSubMenu(menu, 1);
    probe_start("submenu");
    probe_set("p0", file);
    probe_set("p1", view);
    probe_set("p2", GetSubMenu(menu, 2));
    probe_set("p3", GetSubMenu(menu, 3));
    probe_set("item", GetSubMenu(file, 0));
    probe_set("sep", GetSubMenu(file, 1));
    probe_u32("same", (DWORD) (GetSubMenu(menu, 1) == view));
    probe_end();

    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_301_off", CheckMenuItem(menu, 301, MF_BYCOMMAND | MF_UNCHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_301_off_again", CheckMenuItem(menu, 301, MF_BYCOMMAND | MF_UNCHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_301_on", CheckMenuItem(menu, 301, MF_BYCOMMAND | MF_CHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_301_view", CheckMenuItem(view, 301, MF_BYCOMMAND | MF_CHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_999", CheckMenuItem(menu, 999, MF_BYCOMMAND | MF_CHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_pos_1", CheckMenuItem(view, 1, MF_BYPOSITION | MF_CHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_pos_1_off", CheckMenuItem(view, 1, MF_BYPOSITION | MF_UNCHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_pos_5", CheckMenuItem(view, 5, MF_BYPOSITION | MF_CHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_popup", CheckMenuItem(menu, 1, MF_BYPOSITION | MF_CHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_popup_off", CheckMenuItem(menu, 1, MF_BYPOSITION | MF_UNCHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_sep", CheckMenuItem(file, 1, MF_BYPOSITION | MF_CHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_sep_off", CheckMenuItem(file, 1, MF_BYPOSITION | MF_UNCHECKED));

    SetLastError(Q18_SENTINEL);
    q18_menu_answer("enable_302", EnableMenuItem(menu, 302, MF_BYCOMMAND | MF_ENABLED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("disable_302", EnableMenuItem(menu, 302, MF_BYCOMMAND | MF_DISABLED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("gray_302", EnableMenuItem(menu, 302, MF_BYCOMMAND | MF_GRAYED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("gray_302_again", EnableMenuItem(menu, 302, MF_BYCOMMAND | MF_GRAYED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("enable_999", EnableMenuItem(menu, 999, MF_BYCOMMAND | MF_ENABLED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("gray_popup", EnableMenuItem(menu, 0, MF_BYPOSITION | MF_GRAYED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("enable_popup", EnableMenuItem(menu, 0, MF_BYPOSITION | MF_ENABLED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("enable_pos_9", EnableMenuItem(menu, 9, MF_BYPOSITION | MF_ENABLED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("check_after_gray", CheckMenuItem(menu, 302, MF_BYCOMMAND | MF_CHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("enable_after_check", EnableMenuItem(menu, 302, MF_BYCOMMAND | MF_ENABLED));

    SetLastError(Q18_SENTINEL);
    popup = LoadMenuA(q18_instance, MAKEINTRESOURCE(4));
    probe_start("loadmenu_number");
    probe_set("h", popup);
    probe_set("p0", GetSubMenu(popup, 0));
    probe_set("p1", GetSubMenu(popup, 1));
    q18_error();
    probe_end();

    SetLastError(Q18_SENTINEL);
    q18_menu_answer("destroy", (DWORD) DestroyMenu(menu));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("destroy_again", (DWORD) DestroyMenu(menu));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("destroy_sub_after", (DWORD) DestroyMenu(view));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("destroy_popup", (DWORD) DestroyMenu(popup));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("destroy_null", (DWORD) DestroyMenu(NULL));
}

/* ---- accelerators and profile strings ----------------------------------- */

static void q18_accelerators(void)
{
    HACCEL again;

    probe_phase("accel_load");
    SetLastError(Q18_SENTINEL);
    q18_accel = LoadAcceleratorsA(q18_instance, "Q18ACC");
    probe_start("accel");
    probe_set("h", q18_accel);
    q18_error();
    probe_end();
    q18_raw("accel", (DWORD) q18_accel);
    SetLastError(Q18_SENTINEL);
    again = LoadAcceleratorsA(q18_instance, "Q18ACC");
    probe_start("accel_again");
    probe_set("h", again);
    probe_u32("same", (DWORD) (again == q18_accel));
    q18_error();
    probe_end();
    SetLastError(Q18_SENTINEL);
    probe_start("accel_missing");
    probe_set("h", LoadAcceleratorsA(q18_instance, "NOPE"));
    q18_error();
    probe_end();
}

static void q18_profile_int(const char *key, int fallback)
{
    UINT result;

    SetLastError(Q18_SENTINEL);
    result = GetProfileIntA(Q18_SECTION, key, fallback);
    probe_start("profile_int");
    probe_str("key", key);
    probe_s32("default", fallback);
    probe_s32("r", (long) result);
    q18_error();
    probe_end();
}

/* A list of keys comes back NUL-separated; '/' stands for each NUL here. */
static void q18_profile_string(const char *key, const char *fallback, DWORD size)
{
    char buffer[40];
    DWORD result;
    DWORD index;

    for (index = 0; index < sizeof(buffer); index++) {
        buffer[index] = Q18_FILL;
    }
    SetLastError(Q18_SENTINEL);
    result = GetProfileStringA(Q18_SECTION, key, fallback, buffer, size);
    for (index = 0; index < sizeof(buffer) - 1 && index < result + 2; index++) {
        if (buffer[index] == '\0') {
            buffer[index] = '/';
        }
    }
    buffer[index] = '\0';
    probe_start("profile_string");
    probe_str("key", key != NULL ? key : "(null)");
    probe_str("default", fallback != NULL ? fallback : "(null)");
    probe_u32("size", size);
    probe_u32("r", result);
    q18_error();
    probe_str("text", buffer);
    probe_end();
}

static void q18_profile_write(const char *key, const char *value)
{
    BOOL result;

    SetLastError(Q18_SENTINEL);
    result = WriteProfileStringA(Q18_SECTION, key, value);
    probe_start("profile_write");
    probe_str("key", key != NULL ? key : "(null)");
    probe_str("value", value != NULL ? value : "(null)");
    probe_u32("r", (DWORD) result);
    q18_error();
    probe_end();
}

static void q18_profile(void)
{
    probe_phase("profile");
    q18_profile_int("none", 7);
    q18_profile_int("none", -3);
    q18_profile_string("none", "def", 16);
    q18_profile_string("none", "default", 4);
    q18_profile_string("none", "default", 1);
    q18_profile_string("none", NULL, 16);
    q18_profile_string(NULL, "", 16);
    q18_profile_write("k", "v42");
    q18_profile_write("n", "12abc");
    q18_profile_write("m", " 34 ");
    q18_profile_string("k", "def", 16);
    q18_profile_string("K", "def", 16);
    q18_profile_string("m", "def", 16);
    q18_profile_int("k", 7);
    q18_profile_int("n", 7);
    q18_profile_int("m", 7);
    q18_profile_string(NULL, "", 32);
    q18_profile_string(NULL, "", 4);
    q18_profile_write("k", NULL);
    q18_profile_string("k", "gone", 16);
    q18_profile_write(NULL, NULL);
    q18_profile_string(NULL, "", 32);
    q18_profile_int("n", 7);
}

/* ---- class and dialog --------------------------------------------------- */

static LRESULT CALLBACK q18_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static void q18_register(void)
{
    Q18ClassEx window_class;
    WNDCLASSA read;
    ATOM atom;
    BOOL found;

    probe_phase("class");
    window_class.cbSize = 0;
    window_class.style = 0;
    window_class.lpfnWndProc = q18_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = Q18_DLGWINDOWEXTRA;
    window_class.hInstance = q18_instance;
    window_class.hIcon = q18_icon;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    window_class.lpszMenuName = q18_menu_name;
    window_class.lpszClassName = "W95T_Q18X";
    window_class.hIconSm = NULL;
    SetLastError(Q18_SENTINEL);
    atom = RegisterClassExA(&window_class);
    probe_start("register_bad_size");
    probe_u32("atom_set", (DWORD) (atom != 0));
    q18_error();
    probe_end();

    window_class.cbSize = sizeof(window_class);
    window_class.lpszClassName = "W95T_Q18";
    SetLastError(Q18_SENTINEL);
    atom = RegisterClassExA(&window_class);
    probe_start("register");
    probe_u32("size", window_class.cbSize);
    probe_u32("atom_set", (DWORD) (atom != 0));
    q18_error();
    probe_end();
    q18_raw("atom", (DWORD) atom);

    probe_zero(&read, sizeof(read));
    found = GetClassInfoA(q18_instance, "W95T_Q18", &read);
    probe_start("classinfo");
    probe_u32("r", (DWORD) found);
    probe_hex("style", read.style);
    probe_u32("proc_same", (DWORD) (read.lpfnWndProc == q18_proc));
    probe_s32("wnd_extra", read.cbWndExtra);
    probe_u32("icon_same", (DWORD) (read.hIcon == q18_icon));
    probe_u32("menu_same", (DWORD) (read.lpszMenuName == q18_menu_name));
    probe_end();
}

static void q18_child_rect(HWND child, const char *name, const POINT *origin)
{
    RECT rect;

    GetWindowRect(child, &rect);
    rect.left -= origin->x;
    rect.right -= origin->x;
    rect.top -= origin->y;
    rect.bottom -= origin->y;
    probe_start("control");
    probe_str("w", name);
    probe_s32("id", GetDlgCtrlID(child));
    probe_rect("rc", &rect);
    probe_end();
}

static DWORD q18_check_of(int id)
{
    return (DWORD) SendMessageA(GetDlgItem(q18_d, id), Q18_BM_GETCHECK, 0, 0);
}

static void q18_checks(const char *at)
{
    probe_start("checks");
    probe_str("at", at);
    probe_u32("hex", q18_check_of(Q18_HEX));
    probe_u32("dec", q18_check_of(Q18_DEC));
    probe_u32("oct", q18_check_of(Q18_OCT));
    probe_u32("inv", q18_check_of(Q18_INV));
    probe_u32("hyp", q18_check_of(Q18_HYP));
    probe_end();
}

static void q18_map(long left, long top, long right, long bottom)
{
    RECT rect;
    BOOL result;

    rect.left = left;
    rect.top = top;
    rect.right = right;
    rect.bottom = bottom;
    result = MapDialogRect(q18_d, &rect);
    probe_start("map");
    probe_s32("l", left);
    probe_s32("t", top);
    probe_s32("r", right);
    probe_s32("b", bottom);
    probe_u32("ok", (DWORD) result);
    probe_rect("rc", &rect);
    probe_end();
}

static void q18_radio(const char *what, int first, int last, int check)
{
    BOOL result;

    SetLastError(Q18_SENTINEL);
    result = CheckRadioButton(q18_d, first, last, check);
    probe_start("radio");
    probe_str("what", what);
    probe_u32("r", (DWORD) result);
    q18_error();
    probe_end();
    q18_checks(what);
}

static void q18_check_button(const char *what, int id, UINT state)
{
    BOOL result;

    SetLastError(Q18_SENTINEL);
    result = CheckDlgButton(q18_d, id, state);
    probe_start("checkbutton");
    probe_str("what", what);
    probe_u32("r", (DWORD) result);
    q18_error();
    probe_end();
    q18_checks(what);
}

static void q18_set_text(const char *what, int id, const char *text)
{
    char read[32];
    BOOL result;

    SetLastError(Q18_SENTINEL);
    result = SetDlgItemTextA(q18_d, id, text);
    probe_start("settext");
    probe_str("what", what);
    probe_u32("r", (DWORD) result);
    q18_error();
    read[0] = '\0';
    if (GetDlgItem(q18_d, id) != NULL) {
        GetWindowTextA(GetDlgItem(q18_d, id), read, sizeof(read));
    }
    probe_str("text", read);
    probe_end();
}

static void q18_dialog_state(void)
{
    static const int ids[] = {Q18_HEX, Q18_DEC, Q18_OCT, Q18_INV, Q18_HYP, Q18_S1, Q18_S2, Q18_S3};
    static const char *const names[] = {"hex", "dec", "oct", "inv", "hyp", "s1", "s2", "s3"};
    RECT rect;
    POINT origin;
    HMENU menu;
    HMENU view;
    DWORD index;

    probe_phase("dialog");
    for (index = 0; index < sizeof(ids) / sizeof(ids[0]); index++) {
        probe_name_window(GetDlgItem(q18_d, ids[index]), names[index]);
    }
    GetWindowRect(q18_d, &rect);
    probe_start("window");
    probe_rect("rc", &rect);
    probe_end();
    GetClientRect(q18_d, &rect);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(q18_d, &origin);
    probe_start("client");
    probe_rect("rc", &rect);
    probe_point("origin", origin.x, origin.y);
    probe_end();
    GetWindowRect(q18_d, &rect);
    probe_start("nonclient");
    probe_s32("left", origin.x - rect.left);
    probe_s32("top", origin.y - rect.top);
    probe_end();
    for (index = 0; index < sizeof(ids) / sizeof(ids[0]); index++) {
        q18_child_rect(GetDlgItem(q18_d, ids[index]), names[index], &origin);
    }
    SetLastError(Q18_SENTINEL);
    probe_start("getdlgitem_missing");
    probe_window("h", GetDlgItem(q18_d, 999));
    q18_error();
    probe_end();
    SetLastError(Q18_SENTINEL);
    probe_start("getdlgitem_null");
    probe_window("h", GetDlgItem(NULL, Q18_HEX));
    q18_error();
    probe_end();
    probe_start("focus");
    probe_window("focus", GetFocus());
    probe_window("active", GetActiveWindow());
    probe_end();

    menu = GetMenu(q18_d);
    view = GetSubMenu(menu, 1);
    probe_start("dialog_menu");
    probe_set("menu", menu);
    probe_set("view", view);
    probe_end();
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("dialog_check_301", CheckMenuItem(view, 301, MF_BYCOMMAND | MF_CHECKED));
    SetLastError(Q18_SENTINEL);
    q18_menu_answer("dialog_gray_302", EnableMenuItem(menu, 302, MF_BYCOMMAND | MF_GRAYED));

    q18_map(0, 0, 4, 8);
    q18_map(10, 20, 30, 40);
    q18_map(1, 1, 1, 1);
    q18_map(3, 5, 7, 9);
    q18_map(-3, -5, 7, 9);
    q18_map(0, 0, 200, 100);

    q18_checks("created");
    q18_radio("radio_dec", Q18_HEX, Q18_OCT, Q18_DEC);
    q18_radio("radio_hex", Q18_HEX, Q18_OCT, Q18_HEX);
    q18_radio("radio_outside", Q18_HEX, Q18_DEC, Q18_OCT);
    q18_radio("radio_missing", Q18_HEX, Q18_OCT, 999);
    q18_check_button("check_inv", Q18_INV, 1);
    q18_check_button("check_hyp_2", Q18_HYP, 2);
    q18_check_button("check_missing", 999, 1);

    q18_set_text("s1", Q18_S1, "12");
    q18_set_text("missing", 999, "x");

    SetLastError(Q18_SENTINEL);
    probe_start("iconic");
    probe_u32("d", (DWORD) IsIconic(q18_d));
    probe_u32("null", (DWORD) IsIconic(NULL));
    q18_error();
    probe_end();
    SetLastError(Q18_SENTINEL);
    rect.left = 9;
    rect.top = 9;
    rect.right = 9;
    rect.bottom = 9;
    index = (DWORD) SetRect(&rect, 1, 2, -3, 4);
    probe_start("setrect");
    probe_u32("r", index);
    probe_rect("rc", &rect);
    q18_error();
    probe_end();
}

/* ---- pixels ------------------------------------------------------------- */

typedef struct Q18Colour
{
    COLORREF colour;
    char code;
} Q18Colour;

static Q18Colour q18_colours[16] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'},
};
static DWORD q18_colour_count = 5;

/* A colour first seen here gets the next lowercase letter, said once. */
static char q18_colour_char(COLORREF colour)
{
    char code[2];
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < q18_colour_count; index++) {
        if (q18_colours[index].colour == colour) {
            return q18_colours[index].code;
        }
    }
    if (q18_colour_count == sizeof(q18_colours) / sizeof(q18_colours[0])) {
        return '?';
    }
    q18_colours[q18_colour_count].colour = colour;
    q18_colours[q18_colour_count].code = (char) ('a' + q18_colour_count - 5);
    code[0] = q18_colours[q18_colour_count].code;
    code[1] = '\0';
    probe_start("colour");
    probe_str("code", code);
    probe_hex("rgb", colour);
    probe_end();
    return q18_colours[q18_colour_count++].code;
}

static DWORD q18_put_count(char *text, DWORD length, DWORD count)
{
    char digits[12];
    int number = 0;

    do {
        digits[number++] = (char) ('0' + count % 10);
        count /= 10;
    } while (count != 0);
    while (number > 0) {
        text[length++] = digits[--number];
    }
    return length;
}

/* Columns [x0, x1) of one row, as runs "<colour><count>", 24 characters a field. */
static void q18_row(HDC dc, const char *name, long y, long x0, long x1)
{
    static char runs[Q18_RUNS_CAP + 16];
    static const char *const keys[] = {"r0", "r1", "r2"};
    DWORD length = 0;
    long x = x0;
    DWORD offset;

    while (x < x1 && length < Q18_RUNS_CAP) {
        char code = q18_colour_char(GetPixel(dc, x, y));
        DWORD count = 0;

        while (x < x1 && q18_colour_char(GetPixel(dc, x, y)) == code) {
            x++;
            count++;
        }
        runs[length++] = code;
        length = q18_put_count(runs, length, count);
    }
    probe_start("px");
    probe_str("w", name);
    probe_s32("y", y);
    for (offset = 0; offset < length && offset < 72; offset += 24) {
        char field[25];
        DWORD index;

        for (index = 0; index < 24 && offset + index < length; index++) {
            field[index] = runs[offset + index];
        }
        field[index] = '\0';
        probe_str(keys[offset / 24], field);
    }
    probe_end();
}

/* The first 16 columns of a control: its check glyph, left of the text. */
static void q18_glyph(int id, const char *name)
{
    HWND child = GetDlgItem(q18_d, id);
    HDC dc = GetWindowDC(child);
    RECT rect;
    long y;

    GetWindowRect(child, &rect);
    for (y = 0; y < rect.bottom - rect.top; y++) {
        q18_row(dc, name, y, 0, 16);
    }
    ReleaseDC(child, dc);
}

/* The menu bar's rows, at its right end where no item's text is. */
static void q18_menu_bar(void)
{
    HDC dc = GetWindowDC(q18_d);
    RECT rect;
    POINT origin;
    long top;
    long y;

    GetWindowRect(q18_d, &rect);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(q18_d, &origin);
    top = origin.y - rect.top;
    for (y = top - 24; y < top + 2; y++) {
        q18_row(dc, "menubar", y, rect.right - rect.left - 12, rect.right - rect.left);
    }
    ReleaseDC(q18_d, dc);
}

/* ---- accelerators ------------------------------------------------------- */

static void q18_translate(const char *what, HWND target, HACCEL table, HWND hwnd, UINT message,
                          WPARAM wparam, LPARAM lparam)
{
    MSG made;
    int result;

    made.hwnd = hwnd;
    made.message = message;
    made.wParam = wparam;
    made.lParam = lparam;
    made.time = 0;
    made.pt.x = 0;
    made.pt.y = 0;
    probe_start("tacc_begin");
    probe_str("what", what);
    probe_end();
    SetLastError(Q18_SENTINEL);
    result = TranslateAcceleratorA(target, table, &made);
    probe_start("tacc");
    probe_str("what", what);
    probe_s32("r", result);
    q18_error();
    probe_end();
}

static void q18_made_up(void)
{
    HWND hex = GetDlgItem(q18_d, Q18_HEX);

    probe_phase("tacc_made");
    q18_translate("f2_down", q18_d, q18_accel, q18_d, WM_KEYDOWN, Q18_VK_F2, 0x003C0001L);
    q18_translate("f2_up", q18_d, q18_accel, q18_d, WM_KEYUP, Q18_VK_F2, 0xC03C0001L);
    q18_translate("f2_child", q18_d, q18_accel, hex, WM_KEYDOWN, Q18_VK_F2, 0x003C0001L);
    q18_translate("f2_sys", q18_d, q18_accel, q18_d, WM_SYSKEYDOWN, Q18_VK_F2, 0x203C0001L);
    q18_translate("char_A", q18_d, q18_accel, q18_d, WM_CHAR, 'A', 0x001E0001L);
    q18_translate("char_a", q18_d, q18_accel, q18_d, WM_CHAR, 'a', 0x001E0001L);
    q18_translate("char_b", q18_d, q18_accel, q18_d, WM_CHAR, 'b', 0x00300001L);
    q18_translate("char_ctrl_d", q18_d, q18_accel, q18_d, WM_CHAR, 4, 0x00200001L);
    q18_translate("syschar_A", q18_d, q18_accel, q18_d, WM_SYSCHAR, 'A', 0x201E0001L);
    q18_translate("key_A", q18_d, q18_accel, q18_d, WM_KEYDOWN, 'A', 0x001E0001L);
    q18_translate("key_C_plain", q18_d, q18_accel, q18_d, WM_KEYDOWN, 'C', 0x002E0001L);
    q18_translate("f3_plain", q18_d, q18_accel, q18_d, WM_KEYDOWN, Q18_VK_F3, 0x003D0001L);
    q18_translate("f3_sys_alt", q18_d, q18_accel, q18_d, WM_SYSKEYDOWN, Q18_VK_F3, 0x203D0001L);
    q18_translate("f3_key_alt", q18_d, q18_accel, q18_d, WM_KEYDOWN, Q18_VK_F3, 0x203D0001L);
    q18_translate("null_table", q18_d, NULL, q18_d, WM_KEYDOWN, Q18_VK_F2, 0x003C0001L);
    q18_translate("null_window", NULL, q18_accel, q18_d, WM_KEYDOWN, Q18_VK_F2, 0x003C0001L);
    q18_translate("timer", q18_d, q18_accel, q18_d, WM_TIMER, 77, 0);
}

/* ---- the class procedure and the loop ------------------------------------ */

static void q18_tick(void)
{
    q18_step++;
    switch (q18_step) {
        case 1:
            probe_phase("pixels");
            q18_glyph(Q18_HEX, "hex");
            q18_glyph(Q18_DEC, "dec");
            q18_glyph(Q18_OCT, "oct");
            q18_glyph(Q18_INV, "inv");
            q18_glyph(Q18_HYP, "hyp");
            q18_menu_bar();
            q18_made_up();
            break;

        case 2:
            probe_phase("keys_ctrl");
            SetFocus(q18_d);
            probe_start("focus");
            probe_window("focus", GetFocus());
            probe_end();
            q18_key(VK_CONTROL, Q18_SCAN_CONTROL, 0, 0);
            q18_tap('C', Q18_SCAN_C);
            q18_tap('N', Q18_SCAN_N);
            q18_tap('G', Q18_SCAN_G);
            q18_key(VK_SHIFT, Q18_SCAN_SHIFT, 0, 0);
            q18_tap('V', Q18_SCAN_V);
            q18_key(VK_SHIFT, Q18_SCAN_SHIFT, 0, 1);
            q18_key(VK_CONTROL, Q18_SCAN_CONTROL, 0, 1);
            break;

        case 3:
            probe_phase("keys_plain");
            q18_tap(Q18_VK_F2, Q18_SCAN_F2);
            q18_key(VK_SHIFT, Q18_SCAN_SHIFT, 0, 0);
            q18_tap('A', Q18_SCAN_A);
            q18_key(VK_SHIFT, Q18_SCAN_SHIFT, 0, 1);
            q18_tap('B', Q18_SCAN_B);
            break;

        case 4:
            probe_phase("keys_alt");
            q18_key(VK_MENU, Q18_SCAN_ALT, 0, 0);
            q18_tap(Q18_VK_F3, Q18_SCAN_F3);
            q18_key(VK_MENU, Q18_SCAN_ALT, 0, 1);
            break;

        default:
            probe_phase("destroy");
            KillTimer(q18_d, Q18_TIMER);
            DestroyWindow(q18_d);
            break;
    }
}

static LRESULT CALLBACK q18_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q18_pending_name != NULL) {
        probe_name_window(window, q18_pending_name);
        q18_pending_name = NULL;
    }
    q18_depth++;
    probe_trace(q18_dispatching && q18_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_TIMER && wparam == Q18_TIMER) {
        q18_tick();
        result = 0;
    } else if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        result = 0;
    } else {
        if (message == WM_DESTROY) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q18_depth--;
    return result;
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;
    int translated;

    probe_begin("Q18RES");
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                q18_absolute(Q18_SCREEN_W - 1, Q18_SCREEN_W),
                q18_absolute(Q18_SCREEN_H - 1, Q18_SCREEN_H), 0, 0);
    q18_instance = GetModuleHandleA(NULL);

    q18_strings();
    q18_icons();
    q18_menus();
    q18_accelerators();
    q18_profile();
    q18_register();

    probe_phase("create");
    q18_pending_name = "d";
    SetLastError(Q18_SENTINEL);
    q18_d = CreateDialogParamA(q18_instance, "Q18DLG", NULL, NULL, 0x1234);
    probe_start("created");
    probe_window("d", q18_d);
    q18_error();
    probe_end();
    probe_check(q18_d != NULL, "created");
    probe_check(q18_accel != NULL, "accel");
    if (q18_d == NULL) {
        probe_finish();
    }
    q18_dialog_state();

    probe_phase("show");
    ShowWindow(q18_d, SW_SHOWNORMAL);
    UpdateWindow(q18_d);
    SetTimer(q18_d, Q18_TIMER, Q18_TICK_MS, NULL);

    probe_phase("settle");
    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        q18_depth++;
        translated = TranslateAcceleratorA(q18_d, q18_accel, &message);
        q18_depth--;
        if (translated) {
            probe_start("loop_tacc");
            probe_str("r", "1");
            probe_end();
            continue;
        }
        TranslateMessage(&message);
        q18_dispatching = 1;
        DispatchMessageA(&message);
        q18_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_finish();
}
