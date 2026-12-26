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
 * USER32's calls that Visual Basic's runtimes import and no probe has asked:
 *
 *   - Q119CUR (/cursor): CreateCursor: the hot spot, the two bitmaps and the
 *     pixels of cursors of several sizes; destroying one twice.
 *   - Q119USR (/user): IsWindowUnicode, GetClassInfoExA, ChildWindowFromPointEx,
 *     DestroyAcceleratorTable, IsCharAlphaA and ToAscii.
 *   - Q119BOX (/box): MessageBoxIndirectA: its sizes, icons, missing texts and
 *     Help's callback; every box is read and closed by a timer.
 *   - Q119LST (/list): how high a list with rows of their own heights is made
 *     and sized, and WaitForInputIdle on children that wait in five ways.
 *
 * The calls are taken with GetProcAddress, so that the program starts where they
 * are not there and says so.
 */

#include "PROBEPX.H"
#include "W95X.H"

#define Q119_MARK 0x5A5A5A5AUL
#define Q119_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

static void q119_arm(void)
{
    SetLastError(Q119_MARK);
}

static void q119_error(void)
{
    DWORD error = GetLastError();

    if (error == Q119_MARK) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static FARPROC q119_find(const char *name)
{
    FARPROC call = GetProcAddress(GetModuleHandle("USER32.DLL"), name);

    if (call == NULL) {
        probe_start("absent");
        probe_str("f", name);
        probe_end();
    }
    return call;
}

/* CreateCursor. */

typedef HCURSOR(WINAPI *Q119CreateCursor)(HINSTANCE, int, int, int, int, const void *,
                                          const void *);

static void q119_bitmap(const char *key, HBITMAP bitmap)
{
    BITMAP object;

    probe_zero(&object, sizeof(object));
    if (bitmap == NULL) {
        probe_str(key, "null");
        return;
    }
    GetObject(bitmap, sizeof(object), &object);
    probe_point(key, object.bmWidth, object.bmHeight);
    probe_u32("bpp", object.bmBitsPixel);
}

static void q119_cursor(Q119CreateCursor create, const char *name, int hot_x, int hot_y, int width,
                        int height, int pixels)
{
    static BYTE and_mask[64 * 8];
    static BYTE xor_mask[64 * 8];
    ICONINFO info;
    HCURSOR cursor;
    HCURSOR old;
    int stride = (width + 15) / 16 * 2;
    int row;
    int column;
    BOOL answer;

    /* A border of black, a cross of white, the rest see-through and one quarter inverted. */
    for (row = 0; row < height; row++) {
        for (column = 0; column < stride; column++) {
            and_mask[row * stride + column] = 0xFF;
            xor_mask[row * stride + column] = 0x00;
        }
        for (column = 0; column < width; column++) {
            BYTE bit = (BYTE) (0x80 >> (column % 8));
            int at = row * stride + column / 8;

            if (row == 0 || column == 0 || row == height - 1 || column == width - 1) {
                and_mask[at] = (BYTE) (and_mask[at] & ~bit);
            } else if (row == height / 2 || column == width / 2) {
                and_mask[at] = (BYTE) (and_mask[at] & ~bit);
                xor_mask[at] = (BYTE) (xor_mask[at] | bit);
            } else if (row < height / 2 && column < width / 2) {
                xor_mask[at] = (BYTE) (xor_mask[at] | bit);
            }
        }
    }
    q119_arm();
    cursor = create(GetModuleHandle(NULL), hot_x, hot_y, width, height, and_mask, xor_mask);
    probe_start("cursor");
    probe_str("f", name);
    probe_set("r", cursor);
    q119_error();
    probe_end();
    if (cursor == NULL) {
        return;
    }
    probe_zero(&info, sizeof(info));
    q119_arm();
    answer = GetIconInfo(cursor, &info);
    probe_start("info");
    probe_s32("r", answer);
    probe_s32("icon", info.fIcon);
    probe_point("hot", (long) info.xHotspot, (long) info.yHotspot);
    q119_bitmap("mask", info.hbmMask);
    q119_bitmap("colour", info.hbmColor);
    q119_error();
    probe_end();
    if (info.hbmMask != NULL) {
        DeleteObject(info.hbmMask);
    }
    if (info.hbmColor != NULL) {
        DeleteObject(info.hbmColor);
    }
    if (pixels) {
        HDC screen = GetDC(NULL);
        HDC dc = CreateCompatibleDC(screen);
        HBITMAP bitmap = CreateCompatibleBitmap(screen, 40, 40);
        HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
        RECT all;

        SetRect(&all, 0, 0, 40, 40);
        FillRect(dc, &all, (HBRUSH) GetStockObject(LTGRAY_BRUSH));
        answer = DrawIcon(dc, 2, 2, cursor);
        probe_start("drawn");
        probe_s32("r", answer);
        probe_end();
        probe_px_dc(name, dc, 0, 0, 40, 40);
        SelectObject(dc, old_bitmap);
        DeleteObject(bitmap);
        DeleteDC(dc);
        ReleaseDC(NULL, screen);
    }
    old = SetCursor(cursor);
    probe_start("set");
    probe_s32("same", GetCursor() == cursor);
    SetCursor(old);
    q119_arm();
    probe_s32("destroy", DestroyCursor(cursor));
    q119_error();
    q119_arm();
    probe_s32("again", DestroyCursor(cursor));
    q119_error();
    probe_end();
}

static void q119_cursor_entry(void)
{
    Q119CreateCursor create = (Q119CreateCursor) q119_find("CreateCursor");

    probe_env("start");
    if (create == NULL) {
        return;
    }
    q119_cursor(create, "c32", 5, 7, 32, 32, 1);
    q119_cursor(create, "c16", 3, 4, 16, 16, 1);
    q119_cursor(create, "c24", 3, 4, 24, 20, 1);
    q119_cursor(create, "c48", 40, 44, 48, 48, 1);
    q119_cursor(create, "c0", 0, 0, 0, 0, 0);
    q119_cursor(create, "far", 100, -3, 32, 32, 0);
}

/* The rest. */

typedef BOOL(WINAPI *Q119IsUnicode)(HWND);
typedef BOOL(WINAPI *Q119ClassInfoEx)(HINSTANCE, LPCSTR, WNDCLASSEXA *);
typedef HWND(WINAPI *Q119FromPoint)(HWND, POINT, UINT);
typedef BOOL(WINAPI *Q119DestroyTable)(HACCEL);
typedef BOOL(WINAPI *Q119IsAlpha)(CHAR);
typedef int(WINAPI *Q119ToAscii)(UINT, UINT, BYTE *, WORD *, UINT);

static LRESULT CALLBACK q119_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProc(window, message, wparam, lparam);
}

static void q119_unicode(HWND window, HWND child)
{
    Q119IsUnicode is_unicode = (Q119IsUnicode) q119_find("IsWindowUnicode");
    struct
    {
        const char *name;
        HWND window;
    } asked[6];
    DWORD index;

    if (is_unicode == NULL) {
        return;
    }
    probe_phase("unicode");
    asked[0].name = "own";
    asked[0].window = window;
    asked[1].name = "button";
    asked[1].window = child;
    asked[2].name = "desktop";
    asked[2].window = GetDesktopWindow();
    asked[3].name = "null";
    asked[3].window = NULL;
    asked[4].name = "broadcast";
    asked[4].window = HWND_BROADCAST;
    asked[5].name = "bad";
    asked[5].window = (HWND) 0x7FFE;
    for (index = 0; index < Q119_COUNT_OF(asked); index++) {
        BOOL answer;

        q119_arm();
        answer = is_unicode(asked[index].window);
        probe_start("isw");
        probe_str("f", asked[index].name);
        probe_s32("r", answer);
        q119_error();
        probe_end();
    }
}

static void q119_class(Q119ClassInfoEx info_ex, const char *name, HINSTANCE instance, UINT size)
{
    WNDCLASSEXA info;
    BYTE *bytes = (BYTE *) &info;
    DWORD index;
    BOOL answer;

    for (index = 0; index < sizeof(info); index++) {
        bytes[index] = 0xA5;
    }
    info.cbSize = size;
    q119_arm();
    answer = info_ex(instance, name, &info);
    probe_start("class");
    probe_str("f", name);
    probe_u32("sz", size);
    probe_str("r", answer == 0 ? "0" : answer == 1 ? "1" : answer >= 0xC000 ? "atom" : "other");
    q119_error();
    probe_u32("cb", info.cbSize);
    probe_end();
    if (answer == 0 && info.style == 0xA5A5A5A5UL) {
        return;
    }
    probe_start("is");
    probe_hex("style", info.style);
    probe_s32("cls", info.cbClsExtra);
    probe_s32("wnd", info.cbWndExtra);
    probe_s32("inst", info.hInstance == instance);
    probe_set("proc", (const void *) info.lpfnWndProc);
    probe_set("icon", info.hIcon);
    probe_set("cur", info.hCursor);
    probe_end();
    probe_start("and");
    probe_hex("br", (DWORD) info.hbrBackground < 32 ? (DWORD) info.hbrBackground : 0xFFFF);
    probe_set("menu", info.lpszMenuName);
    probe_str("name", info.lpszClassName == name ? "asked" : "own");
    probe_str("sm", (DWORD) info.hIconSm == 0xA5A5A5A5UL ? "kept"
                        : info.hIconSm != NULL           ? "set"
                                                         : "null");
    probe_end();
}

static void q119_classes(void)
{
    Q119ClassInfoEx info_ex = (Q119ClassInfoEx) q119_find("GetClassInfoExA");
    HINSTANCE own = GetModuleHandle(NULL);

    if (info_ex == NULL) {
        return;
    }
    probe_phase("classes");
    q119_class(info_ex, "BUTTON", NULL, 48);
    q119_class(info_ex, "Edit", NULL, 48);
    q119_class(info_ex, "ListBox", own, 48);
    q119_class(info_ex, "ComboLBox", NULL, 48);
    q119_class(info_ex, "#32770", NULL, 48);
    q119_class(info_ex, "Q119PLAIN", own, 48);
    q119_class(info_ex, "q119plain", own, 48);
    q119_class(info_ex, "Q119SMALL", own, 48);
    q119_class(info_ex, "Q119PLAIN", NULL, 48);
    q119_class(info_ex, "Q119NONE", own, 48);
    q119_class(info_ex, "Q119SMALL", own, 0);
    q119_class(info_ex, "Q119SMALL", own, 40);
    q119_class(info_ex, "Q119SMALL", own, 44);
    q119_class(info_ex, "Q119SMALL", own, 52);
}

static HWND q119_child(HWND parent, const char *class_name, const char *name, DWORD style,
                       DWORD extended, int left, int top, int width, int height)
{
    HWND child = CreateWindowEx(extended, class_name, name, WS_CHILD | style, left, top, width,
                                height, parent, NULL, GetModuleHandle(NULL), NULL);

    probe_name_window(child, name);
    return child;
}

static void q119_points(HWND window)
{
    static const POINT points[] = {{5, 5},   {25, 5},  {45, 5},  {65, 5},  {85, 5},  {105, 5},
                                   {5, 45},  {15, 50}, {199, 5}, {-1, 5},  {5, 500}};
    Q119FromPoint from_point = (Q119FromPoint) q119_find("ChildWindowFromPointEx");
    DWORD index;
    UINT flags;

    if (from_point == NULL) {
        return;
    }
    probe_phase("points");
    q119_child(window, "STATIC", "plain", WS_VISIBLE, 0, 0, 0, 20, 20);
    q119_child(window, "STATIC", "hidden", 0, 0, 20, 0, 20, 20);
    q119_child(window, "STATIC", "disabled", WS_VISIBLE | WS_DISABLED, 0, 40, 0, 20, 20);
    q119_child(window, "STATIC", "through", WS_VISIBLE, WS_EX_TRANSPARENT, 60, 0, 20, 20);
    q119_child(window, "STATIC", "both", WS_DISABLED, WS_EX_TRANSPARENT, 80, 0, 20, 20);
    /* One over another: the hidden one is on top. */
    q119_child(window, "STATIC", "over", 0, 0, 0, 40, 20, 20);
    q119_child(window, "STATIC", "under", WS_VISIBLE, 0, 0, 40, 20, 20);
    for (flags = 0; flags < 9; flags++) {
        for (index = 0; index < Q119_COUNT_OF(points); index++) {
            HWND found;

            q119_arm();
            found = from_point(window, points[index], flags);
            probe_start("from");
            probe_u32("fl", flags);
            probe_point("p", points[index].x, points[index].y);
            probe_window("r", found);
            q119_error();
            probe_end();
        }
    }
    q119_arm();
    probe_start("from");
    probe_str("f", "no window");
    probe_window("r", from_point((HWND) 0x7FFE, points[0], 0));
    q119_error();
    probe_end();
}

static void q119_tables(void)
{
    Q119DestroyTable destroy = (Q119DestroyTable) q119_find("DestroyAcceleratorTable");
    static ACCEL entries[2] = {{FVIRTKEY | FCONTROL, 'M', 100}, {FVIRTKEY, VK_F5, 101}};
    HACCEL table;
    int answer;

    if (destroy == NULL) {
        return;
    }
    probe_phase("tables");
    table = CreateAcceleratorTable(entries, 2);
    probe_start("table");
    probe_set("r", table);
    probe_s32("n", CopyAcceleratorTable(table, NULL, 0));
    probe_end();
    for (answer = 0; answer < 2; answer++) {
        q119_arm();
        probe_start("destroy");
        probe_s32("r", destroy(table));
        q119_error();
        probe_end();
    }
    q119_arm();
    probe_start("destroyed");
    probe_s32("n", CopyAcceleratorTable(table, NULL, 0));
    q119_error();
    probe_end();
    q119_arm();
    probe_start("destroy");
    probe_str("f", "null");
    probe_s32("r", destroy(NULL));
    q119_error();
    probe_end();
}

static char q119_digit(DWORD value)
{
    value &= 15;
    return (char) (value < 10 ? '0' + value : 'A' + value - 10);
}

static void q119_letters(void)
{
    Q119IsAlpha is_alpha = (Q119IsAlpha) q119_find("IsCharAlphaA");
    Q119ToAscii to_ascii = (Q119ToAscii) q119_find("ToAscii");
    static const struct
    {
        const char *name;
        BYTE shift;
        BYTE control;
        BYTE alt;
        BYTE caps;
        BYTE num;
        UINT up;
    } states[] = {
        {"none", 0, 0, 0, 0, 0, 0},    {"shift", 0x80, 0, 0, 0, 0, 0},
        {"ctrl", 0, 0x80, 0, 0, 0, 0}, {"ctrlshift", 0x80, 0x80, 0, 0, 0, 0},
        {"alt", 0, 0, 0x80, 0, 0, 0},  {"caps", 0, 0, 0, 1, 0, 0},
        {"num", 0, 0, 0, 0, 1, 0},     {"ctrlalt", 0, 0x80, 0x80, 0, 0, 0},
        {"up", 0, 0, 0, 0, 0, 0x8000},
    };
    char text[72];
    DWORD index;
    DWORD state;

    probe_phase("letters");
    if (is_alpha != NULL) {
        for (index = 0; index < 64; index++) {
            DWORD digit = 0;
            DWORD bit;

            for (bit = 0; bit < 4; bit++) {
                if (is_alpha((CHAR) (index * 4 + bit))) {
                    digit |= 8U >> bit;
                }
            }
            text[index] = q119_digit(digit);
        }
        text[64] = '\0';
        probe_start("alpha");
        probe_str("b", text);
        probe_end();
    }
    if (to_ascii == NULL) {
        return;
    }
    for (state = 0; state < Q119_COUNT_OF(states); state++) {
        static BYTE keys[256];
        DWORD row;

        probe_zero(keys, sizeof(keys));
        keys[VK_SHIFT] = states[state].shift;
        keys[VK_CONTROL] = states[state].control;
        keys[VK_MENU] = states[state].alt;
        keys[VK_CAPITAL] = states[state].caps;
        keys[VK_NUMLOCK] = states[state].num;
        for (row = 0; row < 16; row++) {
            int any = 0;

            for (index = 0; index < 16; index++) {
                UINT key = row * 16 + index;
                WORD characters = 0xEEEE;
                int answer = to_ascii(key, MapVirtualKey(key, 0) | states[state].up, keys,
                                      &characters, 0);

                text[index * 3] = answer < 0 ? '-' : (char) ('0' + answer);
                text[index * 3 + 1] = answer == 0 ? '.' : q119_digit((DWORD) characters >> 4);
                text[index * 3 + 2] = answer == 0 ? '.' : q119_digit(characters);
                any |= answer != 0;
            }
            text[48] = '\0';
            if (any) {
                probe_start("asc");
                probe_str("s", states[state].name);
                probe_hex("vk", row * 16);
                probe_str("t", text);
                probe_end();
            }
        }
    }
}

static HWND q119_make_window(void)
{
    WNDCLASS plain;
    WNDCLASSEXA with_small;
    HINSTANCE own = GetModuleHandle(NULL);

    probe_zero(&plain, sizeof(plain));
    plain.style = CS_DBLCLKS;
    plain.lpfnWndProc = q119_window_proc;
    plain.cbClsExtra = 4;
    plain.cbWndExtra = 8;
    plain.hInstance = own;
    plain.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    plain.hCursor = LoadCursor(NULL, IDC_ARROW);
    plain.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    plain.lpszMenuName = "Q119MENU";
    plain.lpszClassName = "Q119PLAIN";
    RegisterClass(&plain);
    probe_zero(&with_small, sizeof(with_small));
    with_small.cbSize = sizeof(with_small);
    with_small.lpfnWndProc = q119_window_proc;
    with_small.hInstance = own;
    with_small.hIcon = plain.hIcon;
    with_small.hIconSm = plain.hIcon;
    with_small.lpszClassName = "Q119SMALL";
    RegisterClassExA(&with_small);
    return CreateWindow("Q119SMALL", "Q119SMALL", WS_POPUP | WS_CLIPCHILDREN, 100, 100, 200, 100,
                        NULL, NULL, own, NULL);
}

static void q119_user_entry(void)
{
    HWND window = q119_make_window();
    HWND button = q119_child(window, "BUTTON", "button", WS_VISIBLE, 0, 180, 80, 10, 10);

    probe_name_window(window, "main");
    ShowWindow(window, SW_SHOWNOACTIVATE);
    q119_unicode(window, button);
    q119_classes();
    q119_points(window);
    q119_tables();
    q119_letters();
    DestroyWindow(window);
}

/* MessageBoxIndirectA. */

typedef struct Q119BoxHelp
{
    UINT cbSize;
    int iContextType;
    int iCtrlId;
    HANDLE hItemHandle;
    DWORD dwContextId;
    POINT MousePos;
} Q119BoxHelp;

typedef void(CALLBACK *Q119HelpProc)(Q119BoxHelp *);

typedef struct Q119BoxParameters
{
    UINT cbSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    LPCSTR lpszText;
    LPCSTR lpszCaption;
    DWORD dwStyle;
    LPCSTR lpszIcon;
    DWORD dwContextHelpId;
    Q119HelpProc lpfnMsgBoxCallback;
    DWORD dwLanguageId;
} Q119BoxParameters;

typedef int(WINAPI *Q119Indirect)(Q119BoxParameters *);

typedef DWORD(WINAPI *Q119ContextId)(HWND);

/* For the closer: the first button of the box, whatever its number. */
#define Q119_FIRST 0x100

static Q119ContextId q119_context_id;
static HWND q119_box;
static int q119_press[2];
static DWORD q119_pressed;

static BOOL CALLBACK q119_find_box(HWND window, LPARAM unused)
{
    char name[16];

    (void) unused;
    GetClassName(window, name, sizeof(name));
    if (lstrcmp(name, "#32770") == 0 && IsWindowVisible(window)) {
        q119_box = window;
        return FALSE;
    }
    return TRUE;
}

static void q119_read_box(HWND box)
{
    HWND child = GetWindow(box, GW_CHILD);
    char text[40];
    RECT rect;

    GetClientRect(box, &rect);
    GetWindowText(box, text, sizeof(text));
    probe_start("box");
    probe_str("t", text);
    probe_rect("client", &rect);
    probe_hex("ctx", q119_context_id != NULL ? q119_context_id(box) : 0xFFFF);
    probe_hex("style", (DWORD) GetWindowLong(box, GWL_STYLE));
    probe_end();
    while (child != NULL) {
        char class_name[16];

        GetClassName(child, class_name, sizeof(class_name));
        text[0] = '\0';
        GetWindowText(child, text, sizeof(text));
        GetWindowRect(child, &rect);
        MapWindowPoints(NULL, box, (POINT *) &rect, 2);
        probe_start("item");
        probe_str("c", class_name);
        probe_s32("id", GetDlgCtrlID(child));
        probe_rect("r", &rect);
        probe_str("t", text);
        probe_end();
        child = GetWindow(child, GW_HWNDNEXT);
    }
}

/* It answers an int and is told nothing, as the 1994 headers' TIMERPROC has it. */
static int CALLBACK q119_tick(HWND window, UINT message, UINT id, DWORD time)
{
    (void) window;
    (void) message;
    (void) id;
    (void) time;
    q119_box = NULL;
    EnumThreadWindows(GetCurrentThreadId(), q119_find_box, 0);
    if (q119_box == NULL) {
        return 0;
    }
    if (q119_pressed == 0) {
        q119_read_box(q119_box);
    }
    if (q119_pressed < 2 && q119_press[q119_pressed] != 0) {
        int button = q119_press[q119_pressed++];

        if (button == Q119_FIRST) {
            button = GetDlgCtrlID(GetWindow(q119_box, GW_CHILD));
        }
        probe_start("press");
        probe_s32("id", button);
        probe_s32("there", GetDlgItem(q119_box, button) != NULL);
        probe_end();
        PostMessage(q119_box, WM_COMMAND, (WPARAM) button,
                    (LPARAM) GetDlgItem(q119_box, button));
    }
    return 0;
}

static void CALLBACK q119_help(Q119BoxHelp *help)
{
    probe_start("help");
    probe_u32("cb", help->cbSize);
    probe_s32("type", help->iContextType);
    probe_s32("id", help->iCtrlId);
    probe_s32("item", help->hItemHandle == q119_box);
    probe_hex("ctx", help->dwContextId);
    probe_end();
}

static void q119_show(Q119Indirect indirect, const char *name, const Q119BoxParameters *parameters,
                      int first, int second)
{
    UINT timer;
    int answer;

    probe_start("case");
    probe_str("f", name);
    probe_end();
    q119_press[0] = first;
    q119_press[1] = second;
    q119_pressed = 0;
    timer = SetTimer(NULL, 0, 300, (TIMERPROC) q119_tick);
    q119_arm();
    answer = indirect((Q119BoxParameters *) parameters);
    probe_start("answer");
    probe_str("f", name);
    probe_s32("r", answer);
    q119_error();
    probe_end();
    KillTimer(NULL, timer);
}

static void q119_box_entry(void)
{
    Q119Indirect indirect = (Q119Indirect) q119_find("MessageBoxIndirectA");
    Q119BoxParameters box;

    q119_context_id = (Q119ContextId) q119_find("GetWindowContextHelpId");
    if (indirect == NULL) {
        return;
    }
    probe_zero(&box, sizeof(box));
    box.cbSize = sizeof(box);
    box.lpszText = "What the box says";
    box.lpszCaption = "Caption";
    box.dwStyle = MB_OK;
    q119_show(indirect, "plain", &box, IDOK, Q119_FIRST);
    box.dwStyle = MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2;
    box.dwContextHelpId = 0x77;
    q119_show(indirect, "question", &box, IDNO, 0);
    box.dwStyle = MB_OKCANCEL | 0x80;
    box.lpszIcon = IDI_EXCLAMATION;
    q119_show(indirect, "user icon", &box, IDCANCEL, 0);
    box.hInstance = GetModuleHandle(NULL);
    box.lpszIcon = MAKEINTRESOURCE(7);
    q119_show(indirect, "own icon", &box, IDCANCEL, 0);
    box.hInstance = NULL;
    box.dwStyle = MB_OK | 0x4000;
    box.lpszIcon = NULL;
    box.lpfnMsgBoxCallback = q119_help;
    q119_show(indirect, "help", &box, 9, Q119_FIRST);
    box.lpfnMsgBoxCallback = NULL;
    box.dwStyle = MB_OK;
    box.lpszCaption = NULL;
    q119_show(indirect, "no caption", &box, Q119_FIRST, 0);
    box.lpszCaption = "Caption";
    box.lpszText = NULL;
    q119_show(indirect, "no text", &box, Q119_FIRST, 0);
    box.lpszText = "sized";
    box.cbSize = 0;
    q119_show(indirect, "size 0", &box, Q119_FIRST, 0);
    box.cbSize = sizeof(box) - 4;
    q119_show(indirect, "size 36", &box, Q119_FIRST, 0);
    box.cbSize = sizeof(box) + 4;
    q119_show(indirect, "size 44", &box, Q119_FIRST, 0);
}

/* Lists with rows of their own heights, and who is idle. */

/* The list being made has rows of one height: its question names no row. */
static int q119_one_height;

static LRESULT CALLBACK q119_owner_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_MEASUREITEM) {
        MEASUREITEMSTRUCT *measure = (MEASUREITEMSTRUCT *) lparam;

        probe_start("measure");
        probe_s32("i", q119_one_height ? -1 : (int) measure->itemID);
        probe_u32("h", measure->itemHeight);
        probe_end();
        measure->itemHeight = q119_one_height ? 23 : 17 + measure->itemID * 6;
        return TRUE;
    }
    return DefWindowProc(window, message, wparam, lparam);
}

static void q119_list(HWND owner, const char *name, DWORD style)
{
    static const int heights[] = {100, 57, 40, 3};
    HWND list = CreateWindow("LISTBOX", NULL, WS_CHILD | WS_VISIBLE | style, 0, 0, 80, 101, owner,
                             NULL, GetModuleHandle(NULL), NULL);
    DWORD index;
    RECT rect;

    GetWindowRect(list, &rect);
    probe_start("list");
    probe_str("f", name);
    probe_s32("made", rect.bottom - rect.top);
    probe_s32("row", SendMessage(list, LB_GETITEMHEIGHT, 0, 0));
    probe_end();
    for (index = 0; index < 4; index++) {
        SendMessage(list, LB_ADDSTRING, 0, (LPARAM) "row");
    }
    for (index = 0; index < Q119_COUNT_OF(heights); index++) {
        MoveWindow(list, 0, 0, 80, heights[index], TRUE);
        GetWindowRect(list, &rect);
        probe_start("sized");
        probe_s32("to", heights[index]);
        probe_s32("is", rect.bottom - rect.top);
        probe_end();
    }
    DestroyWindow(list);
}

static void q119_lists(void)
{
    WNDCLASS window_class;
    HWND owner;

    probe_phase("lists");
    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q119_owner_proc;
    window_class.hInstance = GetModuleHandle(NULL);
    window_class.lpszClassName = "Q119OWNER";
    RegisterClass(&window_class);
    owner = CreateWindow("Q119OWNER", NULL, WS_POPUP | WS_VISIBLE, 0, 0, 200, 200, NULL, NULL,
                         window_class.hInstance, NULL);
    q119_list(owner, "plain", 0);
    q119_list(owner, "border", WS_BORDER);
    q119_one_height = 1;
    q119_list(owner, "fixed", LBS_OWNERDRAWFIXED);
    q119_one_height = 0;
    q119_list(owner, "variable", LBS_OWNERDRAWVARIABLE);
    q119_list(owner, "variable strings", LBS_OWNERDRAWVARIABLE | LBS_HASSTRINGS | WS_VSCROLL);
    q119_list(owner, "whole", LBS_NOINTEGRALHEIGHT);
    DestroyWindow(owner);
}

/* What a child does once it runs, by its argument's digit. */
static void q119_wait_as(DWORD way)
{
    HANDLE event = CreateEvent(NULL, TRUE, FALSE, NULL);
    MSG message;

    switch (way) {
    case 1:
        GetMessage(&message, NULL, WM_USER + 5, WM_USER + 5);
        break;
    case 2:
        while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessage(&message);
        }
        WaitMessage();
        break;
    case 3:
        MsgWaitForMultipleObjects(1, &event, FALSE, INFINITE, QS_ALLINPUT);
        break;
    case 4:
        WaitForSingleObject(event, INFINITE);
        break;
    default:
        PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE);
        WaitForSingleObject(event, INFINITE);
        break;
    }
    Sleep(INFINITE);
}

static void q119_idle(void)
{
    static const char *const arguments[] = {"/way1", "/way2", "/way3", "/way4", "/way5"};
    static const char *const names[] = {"getmessage", "waitmessage", "msgwait", "object", "peeked"};
    DWORD index;

    probe_phase("idle");
    for (index = 0; index < Q119_COUNT_OF(arguments); index++) {
        PROCESS_INFORMATION process;
        DWORD start = GetTickCount();
        DWORD answer;
        DWORD spent;

        if (!probe_spawn_self(arguments[index], &process)) {
            continue;
        }
        answer = WaitForInputIdle(process.hProcess, 4000);
        spent = GetTickCount() - start;
        probe_start("idle");
        probe_str("f", names[index]);
        probe_u32("r", answer);
        probe_str("ms", spent < 3500 ? "early" : "full");
        probe_end();
        TerminateProcess(process.hProcess, 0);
        WaitForSingleObject(process.hProcess, 4000);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
}

static void q119_list_entry(void)
{
    q119_lists();
    q119_idle();
}

typedef struct Q119Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q119Entry;

static const Q119Entry q119_entries[] = {
    {"/cursor", "Q119CUR", q119_cursor_entry},
    {"/user", "Q119USR", q119_user_entry},
    {"/box", "Q119BOX", q119_box_entry},
    {"/list", "Q119LST", q119_list_entry},
};

void w95t_entry(void)
{
    static const char *const ways[] = {"/way1", "/way2", "/way3", "/way4", "/way5"};
    DWORD index;

    for (index = 0; index < Q119_COUNT_OF(ways); index++) {
        if (probe_has_argument(ways[index])) {
            q119_wait_as(index + 1);
        }
    }
    for (index = 0; index < Q119_COUNT_OF(q119_entries); index++) {
        if (probe_has_argument(q119_entries[index].argument)) {
            break;
        }
    }
    if (index == Q119_COUNT_OF(q119_entries)) {
        index = 1;
    }
    probe_begin(q119_entries[index].id);
    probe_no_fault_box();
    q119_entries[index].run();
    probe_finish();
}
