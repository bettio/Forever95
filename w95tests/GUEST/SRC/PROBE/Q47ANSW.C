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
 * Answers this kernel guesses at, asked on Windows 95: no input, no pixels.
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 40,40 300x200 with a menu built here)
 * holds a single-line edit e and a multi-line edit me; p is a popup m owns.
 * Nothing is traced but m's messages during the phases that send to it.
 *
 *   - menus: GetMenuState of a popup item, GetMenuStringA into exact and
 *     short buffers;
 *   - colours: GetSysColor and GetSysColorBrush past COLOR_INFOBK;
 *   - caps: every GetDeviceCaps index of the screen;
 *   - objects: GetObjectA of stock fonts into a short buffer and none;
 *   - spi: harmless SPI_SET actions with fWinIni 0, read back, put back;
 *   - format: wsprintfA's edge cases;
 *   - locale: GetLocaleInfoA for every type, a CompareStringA table;
 *   - title: GetFileTitleA (COMDLG32) on paths, names and bad characters;
 *   - desktop: the desktop window's answers;
 *   - misc: ChildWindowFromPoint, GetClassInfoA with another instance,
 *     MapDialogRect on a plain window, a missing GetDlgItemTextA, the edits'
 *     limits, WM_QUIT through a filter, GetLastActivePopup, OpenClipboard
 *     twice, a deferral naming a destroyed window;
 *   - nullfmt, last: wsprintfA's "%s" given NULL.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q47_ID "Q47ANSW"

/* Newer than the VC++ 2.0 headers. */
#define Q47_EM_GETLIMITTEXT 0x00D5

__declspec(dllimport) short WINAPI GetFileTitleA(LPCSTR file, LPSTR title, WORD size);

typedef struct Q47Pair
{
    const char *a;
    const char *b;
} Q47Pair;

static const Q47Pair q47_pairs[] = {
    {"a", "A"},        {"a-b", "ab"},     {"co-op", "coop"}, {"\xE6", "ae"},    {"\xDF", "ss"},
    {"\xE9", "e"},     {"\xC4", "A"},     {"a", "b"},        {"10", "9"},       {"_", "a"},
    {"[", "a"},        {"~", "a"},        {"$", "a"},        {"'a", "a"},       {"a b", "ab"},
    {"", "a"},         {"A", "\xE1"},     {"z", "\xFF"},
};

static HINSTANCE q47_instance;
static HWND q47_m;
static HWND q47_e;
static HWND q47_me;
static HWND q47_p;
static int q47_tracing;

static void q47_answer(const char *name, long result)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", result);
    probe_end();
}

/* ---- menus, colours, caps, objects ---------------------------------------------- */

static void q47_menus(void)
{
    HMENU bar = GetMenu(q47_m);
    char text[16];
    DWORD index;
    static const int sizes[5] = {0, 1, 5, 6, 16};

    probe_phase("menus");
    q47_answer("state_popup", (long) GetMenuState(bar, 0, MF_BYPOSITION));
    q47_answer("state_item", (long) GetMenuState(GetSubMenu(bar, 0), 1, MF_BYPOSITION));
    q47_answer("state_bad", (long) GetMenuState(bar, 9, MF_BYPOSITION));
    for (index = 0; index < 5; index++) {
        int got;

        probe_zero(text, sizeof(text));
        text[0] = 'X';
        got = GetMenuStringA(bar, 0, sizes[index] == 0 ? NULL : text, sizes[index],
                             MF_BYPOSITION);
        probe_start("mstr");
        probe_s32("cap", sizes[index]);
        probe_s32("r", got);
        probe_str("t", text[0] != '\0' ? text : "-");
        probe_end();
    }
}

static void q47_colours(void)
{
    int index;

    probe_phase("colours");
    for (index = 20; index <= 31; index++) {
        probe_start("sysc");
        probe_s32("i", index);
        probe_hex("c", (DWORD) GetSysColor(index));
        probe_set("brush", GetSysColorBrush(index));
        probe_end();
    }
}

static void q47_caps(void)
{
    HDC screen = GetDC(NULL);
    int index;

    probe_phase("caps");
    for (index = 0; index <= 120; index += 2) {
        int value = GetDeviceCaps(screen, index);

        if (value != 0) {
            probe_start("dc");
            probe_s32("i", index);
            probe_s32("v", value);
            probe_end();
        }
    }
    ReleaseDC(NULL, screen);
}

static void q47_objects(void)
{
    static const int fonts[3] = {SYSTEM_FONT, ANSI_VAR_FONT, 17};
    BYTE buffer[64];
    DWORD index;

    probe_phase("objects");
    for (index = 0; index < 3; index++) {
        HGDIOBJ font = GetStockObject(fonts[index]);
        int whole;
        int shortened;
        int none;

        probe_zero(buffer, sizeof(buffer));
        none = GetObjectA(font, 0, NULL);
        whole = GetObjectA(font, sizeof(buffer), buffer);
        probe_zero(buffer, sizeof(buffer));
        shortened = GetObjectA(font, 10, buffer);
        probe_start("obj");
        probe_s32("font", fonts[index]);
        probe_s32("none", none);
        probe_s32("whole", whole);
        probe_s32("short", shortened);
        probe_hex("b0", ((DWORD) buffer[0]) | ((DWORD) buffer[1] << 8) |
                            ((DWORD) buffer[2] << 16) | ((DWORD) buffer[3] << 24));
        probe_hex("b8", ((DWORD) buffer[8]) | ((DWORD) buffer[9] << 8) |
                            ((DWORD) buffer[10] << 16) | ((DWORD) buffer[11] << 24));
        probe_end();
    }
    q47_answer("pen_none", GetObjectA(GetStockObject(BLACK_PEN), 0, NULL));
    q47_answer("brush_none", GetObjectA(GetStockObject(GRAY_BRUSH), 0, NULL));
}

/* ---- spi ------------------------------------------------------------------------- */

static void q47_spi_one(const char *name, UINT get, UINT set, UINT new_value)
{
    UINT old_value = 0;
    UINT read_back = 0;
    BOOL set_answer;
    BOOL restore_answer;

    SystemParametersInfoA(get, 0, &old_value, 0);
    set_answer = SystemParametersInfoA(set, new_value, NULL, 0);
    SystemParametersInfoA(get, 0, &read_back, 0);
    restore_answer = SystemParametersInfoA(set, old_value, NULL, 0);
    probe_start("spi");
    probe_str("f", name);
    probe_u32("old", old_value);
    probe_u32("set", (DWORD) set_answer);
    probe_u32("now", read_back);
    probe_u32("back", (DWORD) restore_answer);
    probe_end();
}

static void q47_spi(void)
{
    int width = GetSystemMetrics(SM_CXDOUBLECLK);
    BOOL answer;

    probe_phase("spi");
    q47_spi_one("beep", SPI_GETBEEP, SPI_SETBEEP, 0);
    q47_spi_one("kbspeed", SPI_GETKEYBOARDSPEED, SPI_SETKEYBOARDSPEED, 5);
    q47_spi_one("kbdelay", SPI_GETKEYBOARDDELAY, SPI_SETKEYBOARDDELAY, 3);
    q47_spi_one("menudrop", SPI_GETMENUDROPALIGNMENT, SPI_SETMENUDROPALIGNMENT, 1);
    q47_spi_one("titlewrap", SPI_GETICONTITLEWRAP, SPI_SETICONTITLEWRAP, 0);
    answer = SystemParametersInfoA(SPI_SETDOUBLECLKWIDTH, 10, NULL, 0);
    probe_start("spi");
    probe_str("f", "dblwidth");
    probe_s32("old", width);
    probe_u32("set", (DWORD) answer);
    probe_s32("now", GetSystemMetrics(SM_CXDOUBLECLK));
    probe_u32("back", (DWORD) SystemParametersInfoA(SPI_SETDOUBLECLKWIDTH, (UINT) width, NULL, 0));
    probe_end();
}

/* ---- format, locale, title ---------------------------------------------------------- */

static void q47_format_line(const char *name, const char *text, int length)
{
    probe_start("fmt");
    probe_str("f", name);
    probe_s32("r", length);
    probe_str("t", text);
    probe_end();
}

static void q47_format(void)
{
    char out[64];
    int length;

    probe_phase("format");
    length = wsprintfA(out, "[%5s]", "abcdefg");
    q47_format_line("wide", out, length);
    length = wsprintfA(out, "[%-5d]", 42);
    q47_format_line("left", out, length);
    length = wsprintfA(out, "[%05d]", -42);
    q47_format_line("zero", out, length);
    length = wsprintfA(out, "[%x|%X]", 0xABC, 0xABC);
    q47_format_line("hex", out, length);
    length = wsprintfA(out, "[%lu]", (unsigned long) 4294967295UL);
    q47_format_line("ulong", out, length);
    length = wsprintfA(out, "[%c%c]", 'A', 'b');
    q47_format_line("chars", out, length);
    length = wsprintfA(out, "[%5.2s]", "abcdef");
    q47_format_line("prec", out, length);
    length = wsprintfA(out, "[%%|%u]", 7);
    q47_format_line("pct", out, length);
    length = wsprintfA(out, "[%#x|%+d]", 255, 5);
    q47_format_line("flags", out, length);
}

static void q47_locale(void)
{
    LCTYPE type;
    DWORD index;

    probe_phase("locale");
    for (type = 1; type <= 0x5A; type++) {
        char text[64];
        int length;

        text[0] = '\0';
        length = GetLocaleInfoA(LOCALE_USER_DEFAULT, type, text, sizeof(text));
        if (length == 0) {
            continue;
        }
        probe_start("li");
        probe_hex("t", type);
        probe_s32("r", length);
        probe_str("v", text[0] != '\0' ? text : "-");
        probe_end();
    }
    for (index = 0; index < sizeof(q47_pairs) / sizeof(q47_pairs[0]); index++) {
        probe_start("cmp");
        probe_u32("i", index);
        probe_s32("plain", CompareStringA(LOCALE_USER_DEFAULT, 0, q47_pairs[index].a, -1,
                                          q47_pairs[index].b, -1));
        probe_s32("nocase", CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE,
                                           q47_pairs[index].a, -1, q47_pairs[index].b, -1));
        probe_s32("string", CompareStringA(LOCALE_USER_DEFAULT, SORT_STRINGSORT,
                                           q47_pairs[index].a, -1, q47_pairs[index].b, -1));
        probe_end();
    }
}

static void q47_title(void)
{
    static const char *const paths[] = {"C:\\dir\\name.txt", "name", "bad*name.txt",
                                        "a:b",             "C:\\dir\\", "C:\\x.y.z",
                                        "..\\up.txt",      "",          "\\\\server\\share\\f.c"};
    DWORD index;

    probe_phase("title");
    for (index = 0; index < sizeof(paths) / sizeof(paths[0]); index++) {
        char title[32];
        short answer;

        title[0] = '\0';
        answer = GetFileTitleA(paths[index], title, sizeof(title));
        probe_start("title");
        probe_u32("i", index);
        probe_s32("r", answer);
        probe_str("t", title[0] != '\0' ? title : "-");
        probe_end();
    }
    q47_answer("title_size", GetFileTitleA("C:\\dir\\name.txt", NULL, 0));
}

/* ---- desktop, misc ------------------------------------------------------------------- */

static void q47_desktop(void)
{
    HWND desktop = GetDesktopWindow();
    RECT rect;
    char name[32];
    char text[32];
    HDC dc;

    probe_phase("desktop");
    rect.left = rect.top = rect.right = rect.bottom = 0;
    GetWindowRect(desktop, &rect);
    name[0] = text[0] = '\0';
    GetClassNameA(desktop, name, sizeof(name));
    GetWindowTextA(desktop, text, sizeof(text));
    dc = GetDC(desktop);
    probe_start("desk");
    probe_u32("is", (DWORD) IsWindow(desktop));
    probe_rect("rc", &rect);
    probe_str("class", name[0] != '\0' ? name : "-");
    probe_str("text", text[0] != '\0' ? text : "-");
    probe_set("dc", dc);
    probe_window("parent", GetParent(desktop));
    probe_u32("vis", (DWORD) IsWindowVisible(desktop));
    probe_end();
    if (dc != NULL) {
        ReleaseDC(desktop, dc);
    }
}

static void q47_misc(void)
{
    POINT inside;
    POINT outside;
    WNDCLASSA info;
    RECT mapped;
    char text[16];
    MSG message;
    BOOL first_open;
    BOOL second_open;
    HDWP deferral;
    HWND doomed;

    probe_phase("misc");
    inside.x = 20;
    inside.y = 12;
    outside.x = 2000;
    outside.y = 10;
    probe_start("cwfp");
    probe_window("in", ChildWindowFromPoint(q47_m, inside));
    probe_window("out", ChildWindowFromPoint(q47_m, outside));
    probe_end();
    probe_zero(&info, sizeof(info));
    q47_answer("ci_user", GetClassInfoA(GetModuleHandleA("USER32"), "Button", &info));
    q47_answer("ci_null", GetClassInfoA(NULL, "Button", &info));
    q47_answer("ci_own", GetClassInfoA(q47_instance, "Button", &info));
    mapped.left = 0;
    mapped.top = 0;
    mapped.right = 4;
    mapped.bottom = 8;
    q47_answer("mapdlg", MapDialogRect(q47_m, &mapped));
    probe_start("mapped");
    probe_rect("rc", &mapped);
    probe_end();
    text[0] = 'X';
    text[1] = '\0';
    q47_answer("dlgtext", (long) GetDlgItemTextA(q47_m, 999, text, sizeof(text)));
    probe_start("dlgtextbuf");
    probe_u32("c0", (BYTE) text[0]);
    probe_end();
    q47_answer("limit_e", (long) SendMessageA(q47_e, Q47_EM_GETLIMITTEXT, 0, 0));
    q47_answer("limit_me", (long) SendMessageA(q47_me, Q47_EM_GETLIMITTEXT, 0, 0));
    SendMessageA(q47_e, EM_LIMITTEXT, 0, 0);
    q47_answer("limit_e0", (long) SendMessageA(q47_e, Q47_EM_GETLIMITTEXT, 0, 0));
    SendMessageA(q47_me, EM_LIMITTEXT, 0, 0);
    q47_answer("limit_me0", (long) SendMessageA(q47_me, Q47_EM_GETLIMITTEXT, 0, 0));

    PostQuitMessage(7);
    q47_answer("quit_user", PeekMessageA(&message, NULL, WM_USER, WM_USER + 5, PM_REMOVE));
    message.wParam = 0;
    q47_answer("quit_exact", PeekMessageA(&message, NULL, WM_QUIT, WM_QUIT, PM_REMOVE));
    q47_answer("quit_w", (long) message.wParam);

    q47_answer("popup_none", GetLastActivePopup(q47_m) == q47_m);
    ShowWindow(q47_p, SW_SHOW);
    q47_answer("popup_shown", GetLastActivePopup(q47_m) == q47_p);
    SetActiveWindow(q47_m);
    q47_answer("popup_back", GetLastActivePopup(q47_m) == q47_p);
    ShowWindow(q47_p, SW_HIDE);

    first_open = OpenClipboard(q47_m);
    second_open = OpenClipboard(q47_m);
    q47_answer("clip_open2", second_open);
    q47_answer("clip_open1", first_open);
    q47_answer("clip_close1", CloseClipboard());
    q47_answer("clip_close2", CloseClipboard());

    doomed = CreateWindowExA(0, "Static", "x", WS_CHILD, 0, 0, 10, 10, q47_m, NULL, q47_instance,
                             NULL);
    deferral = BeginDeferWindowPos(2);
    DestroyWindow(doomed);
    q47_answer("defer_dead", DeferWindowPos(deferral, doomed, NULL, 1, 1, 0, 0,
                                            SWP_NOSIZE | SWP_NOZORDER) != NULL);
    q47_answer("defer_end", EndDeferWindowPos(deferral));
}

/* Last: if wsprintfA faults on a NULL string, nothing after it is lost. */
static void q47_null_format(void)
{
    char out[64];
    int length;

    probe_phase("nullfmt");
    out[0] = '\0';
    length = wsprintfA(out, "[%s]", (const char *) NULL);
    q47_format_line("nulls", out, length);
}

/* ---- the program ----------------------------------------------------------- */

static LRESULT CALLBACK q47_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = q47_tracing && probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_DESTROY && window == q47_m) {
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

void w95t_entry(void)
{
    WNDCLASSA wc;
    MSG message;
    HMENU bar;
    HMENU file;

    probe_begin(Q47_ID);
    probe_in_init(Q47_ID);
    q47_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q47_proc;
    wc.hInstance = q47_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "W95T_Q47";
    RegisterClassA(&wc);
    bar = CreateMenu();
    file = CreatePopupMenu();
    AppendMenuA(file, MF_STRING, 100, "&New");
    AppendMenuA(file, MF_STRING | MF_CHECKED, 101, "&Open");
    AppendMenuA(file, MF_STRING | MF_GRAYED, 102, "E&xit");
    AppendMenuA(bar, MF_POPUP, (UINT) file, "&File");
    q47_m = CreateWindowExA(0, "W95T_Q47", "Q47", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, NULL, bar,
                            q47_instance, NULL);
    probe_name_window(q47_m, "m");
    q47_e = CreateWindowExA(0, "Edit", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 100, 22,
                            q47_m, (HMENU) 1, q47_instance, NULL);
    q47_me = CreateWindowExA(0, "Edit", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE, 10,
                             40, 100, 60, q47_m, (HMENU) 2, q47_instance, NULL);
    q47_p = CreateWindowExA(0, "W95T_Q47", "p", WS_POPUP | WS_CAPTION, 60, 60, 100, 60, q47_m,
                            NULL, q47_instance, NULL);
    probe_name_window(q47_e, "e");
    probe_name_window(q47_me, "me");
    probe_name_window(q47_p, "p");
    ShowWindow(q47_m, SW_SHOW);
    UpdateWindow(q47_m);
    SetForegroundWindow(q47_m);
    probe_in_park();
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        probe_ms_dispatch(&message);
    }

    q47_menus();
    q47_colours();
    q47_caps();
    q47_objects();
    q47_spi();
    q47_format();
    q47_locale();
    q47_title();
    q47_desktop();
    q47_misc();
    q47_null_format();

    probe_env("end");
    DestroyWindow(q47_m);
    while (GetMessageA(&message, NULL, 0, 0)) {
        probe_ms_dispatch(&message);
    }
    probe_check(!IsWindow(q47_m), "closed");
    probe_finish();
}
