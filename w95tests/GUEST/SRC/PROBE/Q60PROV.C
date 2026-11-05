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
 * Rules this project's system has had to guess, measured where a program can
 * see them without anyone's input. (The scroll arrows' depth at a 12-pixel
 * cell is Q45PIX's already, and a window moved off the screen and back is
 * Q44PLACE's.) It needs no input; the phases run one
 * after another once window m (a WS_OVERLAPPEDWINDOW at 40,40 300x200) is up.
 *
 *   - tick: how GetTickCount advances, and when WM_TIMER comes for
 *     intervals from 1 to 300 ms (Windows 95's timers run on a 55 ms tick);
 *   - grip: what WM_NCHITTEST answers across the corner where a child's two
 *     scroll bars meet its sizable parent's border, with and without a
 *     client edge on the child, and on a parent that cannot be sized;
 *   - click: the caret a click puts at every x of a single-line edit, in
 *     two fonts, beside the text's own extents, so the middle of an odd
 *     advance is decided;
 *   - resize: LoadImageA's colour icon at 20, 24, 40 and 48 pixels from its
 *     32-pixel picture, each row's checksum;
 *   - mbox: where MessageBoxA puts boxes of 1 to 12 lines and of long single
 *     lines, read from the owner's timer while each box runs;
 *   - mono: colours on each side of the black and white boundary that
 *     Q52BMP2 left between 505 and 508.
 */

#include "PROBEPX.H"
#include "W95X.H"

#define Q60_ID "Q60PROV"
#define Q60_TIMER 7
#define Q60_BOX_TIMER 8
#define Q60_GUARD_TIMER 9
#define Q60_ARRIVALS 4
#define Q60_CLICK_TEXT "lWiW.mIl1"
#define Q60_CLICK_X 64
#define Q60_ICON 1

typedef struct Q60Info
{
    BITMAPINFOHEADER header;
    RGBQUAD colours[256];
} Q60Info;

static HINSTANCE q60_instance;
static HWND q60_m;
static HDC q60_screen;
static DWORD q60_arrivals[Q60_ARRIVALS + 1];
static DWORD q60_arrived;
static DWORD q60_box_rounds;
static RECT q60_box_rect;
static int q60_box_found;
static Q60Info q60_info;
static BYTE q60_bits[64 * 64 * 4];
static char q60_field[40];

/* ---- helpers --------------------------------------------------------------- */

static void q60_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q60_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

/* One character per value, '0'-'9' then 'A'-'Z', '?' past them. */
static char q60_digit(DWORD value)
{
    if (value < 10) {
        return (char) ('0' + value);
    }
    if (value < 36) {
        return (char) ('A' + value - 10);
    }
    return '?';
}

/* @p count values (at most 24) as one character each. */
static void q60_digits(const char *key, const DWORD *values, DWORD count)
{
    DWORD i;

    for (i = 0; i < count && i < 24; i++) {
        q60_field[i] = q60_digit(values[i]);
    }
    q60_field[i] = '\0';
    probe_str(key, i != 0 ? q60_field : "-");
}

/* ---- tick --------------------------------------------------------------------- */

static void q60_tick(void)
{
    static const UINT intervals[8] = {1, 10, 50, 55, 56, 100, 110, 300};
    DWORD steps[6];
    DWORD last;
    DWORD start;
    DWORD found = 0;
    DWORD i;

    q60_phase("tick");
    start = GetTickCount();
    last = start;
    while (found < 6 && GetTickCount() - start < 1000) {
        DWORD now = GetTickCount();

        if (now != last) {
            steps[found++] = now - last;
            last = now;
        }
    }
    probe_start("ticksteps");
    probe_u32("n", found);
    for (i = 0; i < found; i++) {
        q60_field[0] = 's';
        q60_field[1] = (char) ('0' + i);
        q60_field[2] = '\0';
        probe_u32(q60_field, steps[i]);
    }
    probe_end();

    for (i = 0; i < 8; i++) {
        DWORD k;

        q60_arrived = 0;
        q60_arrivals[0] = GetTickCount();
        SetTimer(q60_m, Q60_TIMER, intervals[i], NULL);
        /* A second timer makes sure the loop below wakes up to give up. */
        SetTimer(q60_m, Q60_GUARD_TIMER, 3000, NULL);
        start = GetTickCount();
        while (q60_arrived < Q60_ARRIVALS && GetTickCount() - start < 3000) {
            MSG message;

            if (GetMessageA(&message, NULL, 0, 0)) {
                DispatchMessageA(&message);
            }
        }
        KillTimer(q60_m, Q60_TIMER);
        KillTimer(q60_m, Q60_GUARD_TIMER);
        probe_start("timer");
        probe_u32("ms", intervals[i]);
        probe_u32("n", q60_arrived);
        for (k = 1; k <= q60_arrived; k++) {
            q60_field[0] = 'd';
            q60_field[1] = (char) ('0' + k);
            q60_field[2] = '\0';
            probe_u32(q60_field, q60_arrivals[k] - q60_arrivals[k - 1]);
        }
        probe_end();
        q60_pump();
    }
}

/* ---- the corner where a child's bars meet its parent's border ------------------------ */

static DWORD q60_hit(LONG x, LONG y)
{
    POINT point;
    HWND under;

    point.x = x;
    point.y = y;
    under = WindowFromPoint(point);
    if (under == NULL) {
        return 0;
    }
    return (DWORD) (SendMessageA(under, WM_NCHITTEST, 0, MAKELPARAM(x, y)) & 0xFF);
}

static void q60_grip_case(const char *tag, DWORD style, DWORD child_ex)
{
    HWND parent;
    HWND child;
    RECT rect;
    RECT client;
    DWORD values[24];
    LONG offset;

    parent = CreateWindowExA(0, "W95T_Q60", "grip", style, 40, 40, 300, 200, NULL, NULL,
                             q60_instance, NULL);
    GetClientRect(parent, &client);
    child = CreateWindowExA(child_ex, "EDIT", "",
                            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE, 0, 0,
                            client.right, client.bottom, parent, (HMENU) 1, q60_instance, NULL);
    ShowWindow(parent, SW_SHOW);
    UpdateWindow(parent);
    q60_pump();
    GetWindowRect(parent, &rect);
    probe_start("grip");
    probe_str("case", tag);
    probe_rect("r", &rect);
    probe_set("child", child);
    probe_end();
    /* Across the bottom edge, 6 pixels up, from 23 left of the corner to it. */
    for (offset = 0; offset < 24; offset++) {
        values[offset] = q60_hit(rect.right - 24 + offset, rect.bottom - 6);
    }
    probe_start("griprow");
    probe_str("case", tag);
    probe_str("at", "b6");
    q60_digits("h", values, 24);
    probe_end();
    for (offset = 0; offset < 24; offset++) {
        values[offset] = q60_hit(rect.right - 24 + offset, rect.bottom - 2);
    }
    probe_start("griprow");
    probe_str("case", tag);
    probe_str("at", "b2");
    q60_digits("h", values, 24);
    probe_end();
    /* Up the right edge, 6 pixels in. */
    for (offset = 0; offset < 24; offset++) {
        values[offset] = q60_hit(rect.right - 6, rect.bottom - 24 + offset);
    }
    probe_start("gripcol");
    probe_str("case", tag);
    probe_str("at", "r6");
    q60_digits("h", values, 24);
    probe_end();
    /* The diagonal into the corner. */
    for (offset = 0; offset < 24; offset++) {
        values[offset] = q60_hit(rect.right - 24 + offset, rect.bottom - 24 + offset);
    }
    probe_start("gripdiag");
    probe_str("case", tag);
    q60_digits("h", values, 24);
    probe_end();
    DestroyWindow(parent);
    q60_pump();
}

static void q60_grip(void)
{
    q60_phase("grip");
    q60_grip_case("sizable_edge", WS_OVERLAPPEDWINDOW, WS_EX_CLIENTEDGE);
    q60_grip_case("sizable_plain", WS_OVERLAPPEDWINDOW, 0);
    q60_grip_case("fixed_edge", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, WS_EX_CLIENTEDGE);
}

/* ---- clicks across a single-line edit ---------------------------------------------- */

static void q60_click_case(const char *tag, HFONT font)
{
    HWND edit;
    HDC dc;
    HFONT old;
    DWORD values[Q60_CLICK_X];
    DWORD extents[12];
    DWORD length = (DWORD) lstrlenA(Q60_CLICK_TEXT);
    DWORD x;
    DWORD i;
    RECT format;

    edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", Q60_CLICK_TEXT,
                           WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 10, 10, 200, 24, q60_m,
                           (HMENU) 2, q60_instance, NULL);
    SendMessageA(edit, WM_SETFONT, (WPARAM) font, TRUE);
    q60_pump();
    SendMessageA(edit, EM_GETRECT, 0, (LPARAM) &format);
    dc = GetDC(edit);
    old = (HFONT) SelectObject(dc, font);
    for (i = 0; i <= length && i < 12; i++) {
        SIZE size;

        size.cx = 0;
        GetTextExtentPointA(dc, Q60_CLICK_TEXT, (int) i, &size);
        extents[i] = (DWORD) size.cx;
    }
    SelectObject(dc, old);
    ReleaseDC(edit, dc);
    probe_start("clickfmt");
    probe_str("case", tag);
    probe_rect("fmt", &format);
    probe_end();
    probe_start("clickext");
    probe_str("case", tag);
    for (i = 0; i <= length && i < 12; i++) {
        q60_field[0] = 'e';
        q60_field[1] = q60_digit(i);
        q60_field[2] = '\0';
        probe_u32(q60_field, extents[i]);
    }
    probe_end();
    for (x = 0; x < Q60_CLICK_X; x++) {
        DWORD start = 0;

        SendMessageA(edit, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, 5));
        SendMessageA(edit, WM_LBUTTONUP, 0, MAKELPARAM(x, 5));
        SendMessageA(edit, EM_GETSEL, (WPARAM) &start, 0);
        values[x] = start;
    }
    ReleaseCapture();
    for (x = 0; x < Q60_CLICK_X; x += 24) {
        probe_start("clickrow");
        probe_str("case", tag);
        probe_u32("x", x);
        q60_digits("c", values + x, Q60_CLICK_X - x < 24 ? Q60_CLICK_X - x : 24);
        probe_end();
    }
    DestroyWindow(edit);
    q60_pump();
}

static void q60_click(void)
{
    q60_phase("click");
    q60_click_case("gui", (HFONT) GetStockObject(ANSI_VAR_FONT));
    q60_click_case("system", (HFONT) GetStockObject(SYSTEM_FONT));
}

/* ---- LoadImageA's resized colour picture ------------------------------------------------ */

static void q60_rows(const char *tag, int size, HBITMAP bitmap)
{
    DWORD stride = (DWORD) (((size * 24 + 31) / 32) * 4);
    int lines;
    int y;

    probe_zero(&q60_info, sizeof(q60_info));
    q60_info.header.biSize = sizeof(BITMAPINFOHEADER);
    q60_info.header.biWidth = size;
    q60_info.header.biHeight = -size;
    q60_info.header.biPlanes = 1;
    q60_info.header.biBitCount = 24;
    q60_info.header.biCompression = BI_RGB;
    probe_zero(q60_bits, sizeof(q60_bits));
    lines = GetDIBits(q60_screen, bitmap, 0, (UINT) size, q60_bits, (BITMAPINFO *) &q60_info,
                      DIB_RGB_COLORS);
    probe_start("rsz");
    probe_str("part", tag);
    probe_u32("s", (DWORD) size);
    probe_s32("lines", lines);
    probe_hex("all", probe_crc32(0, q60_bits, stride * (DWORD) size));
    probe_end();
    for (y = 0; y < size && lines > 0; y++) {
        probe_start("rszrow");
        probe_str("part", tag);
        probe_u32("s", (DWORD) size);
        probe_u32("y", (DWORD) y);
        probe_hex("crc", probe_crc32(0, q60_bits + stride * (DWORD) y, (DWORD) size * 3));
        probe_end();
    }
}

static void q60_resize(void)
{
    static const int sizes[4] = {20, 24, 40, 48};
    DWORD i;

    q60_phase("resize");
    for (i = 0; i < 4; i++) {
        HICON icon = (HICON) LoadImageA(q60_instance, MAKEINTRESOURCE(Q60_ICON), IMAGE_ICON,
                                        sizes[i], sizes[i], 0);
        ICONINFO info;

        probe_start("rszload");
        probe_u32("s", (DWORD) sizes[i]);
        probe_set("h", icon);
        probe_end();
        if (icon == NULL) {
            continue;
        }
        probe_zero(&info, sizeof(info));
        if (GetIconInfo(icon, &info)) {
            if (info.hbmColor != NULL) {
                q60_rows("color", sizes[i], info.hbmColor);
                DeleteObject(info.hbmColor);
            }
            if (info.hbmMask != NULL) {
                q60_rows("mask", sizes[i], info.hbmMask);
                DeleteObject(info.hbmMask);
            }
        }
        DestroyIcon(icon);
    }
}

/* ---- where message boxes go --------------------------------------------------------------- */

static BOOL CALLBACK q60_find_box(HWND window, LPARAM lparam)
{
    char name[16];
    DWORD pid = 0;

    (void) lparam;
    GetWindowThreadProcessId(window, &pid);
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (pid == GetCurrentProcessId() && IsWindowVisible(window) &&
        lstrcmpA(name, "#32770") == 0) {
        GetWindowRect(window, &q60_box_rect);
        q60_box_found = 1;
        if (q60_box_rounds == 1) {
            PostMessageA(window, WM_CLOSE, 0, 0);
        } else if (q60_box_rounds == 2) {
            PostMessageA(window, WM_COMMAND, IDOK, 0);
        } else {
            PostMessageA(window, WM_KEYDOWN, VK_RETURN, 0);
        }
        return FALSE;
    }
    return TRUE;
}

static void q60_box(const char *tag, const char *text)
{
    int answer;

    q60_box_rounds = 0;
    q60_box_found = 0;
    SetTimer(q60_m, Q60_BOX_TIMER, 300, NULL);
    answer = MessageBoxA(q60_m, text, "Q60", MB_OK);
    KillTimer(q60_m, Q60_BOX_TIMER);
    probe_start("mbox");
    probe_str("case", tag);
    probe_s32("r", answer);
    probe_u32("rounds", q60_box_rounds);
    if (q60_box_found) {
        probe_rect("rect", &q60_box_rect);
    }
    probe_end();
    q60_pump();
}

static void q60_mbox(void)
{
    q60_phase("mbox");
    q60_box("l1", "One line.");
    q60_box("l2", "One line.\nTwo lines.");
    q60_box("l3", "One line.\nTwo lines.\nThree lines.");
    q60_box("l5", "1\n2\n3\n4\n5");
    q60_box("l8", "1\n2\n3\n4\n5\n6\n7\n8");
    q60_box("l12", "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12");
    q60_box("w40", "Forty characters of text in one line ok.");
    q60_box("w80", "Eighty characters of text in one line, which is wider than most boxes are, ok.");
    q60_box("w160", "One hundred and sixty characters of text in one line of words, so that the box "
                    "has to break it somewhere and the widest it takes for a text can be read off.");
    q60_box("w300", "Three hundred characters of words without a break, three hundred characters "
                    "of words without a break, three hundred characters of words without a break, "
                    "three hundred characters of words without a break, three hundred characters "
                    "of words without a break, three hundred characters of words, the end.");
    q60_box("long_word", "Averyveryveryveryveryveryveryveryveryveryveryveryveryveryveryveryvery"
                         "veryveryveryveryveryveryveryverylongword");
}

/* ---- the black and white boundary ------------------------------------------------------- */

static void q60_mono(void)
{
    static const BYTE colours[8][3] = {
        {126, 126, 126}, {127, 126, 126}, {126, 127, 126}, {127, 127, 126},
        {126, 126, 127}, {127, 127, 127}, {125, 128, 126}, {128, 126, 127},
    };
    HDC mem = CreateCompatibleDC(q60_screen);
    HBITMAP picture = CreateCompatibleBitmap(q60_screen, 8, 1);
    HBITMAP old = (HBITMAP) SelectObject(mem, picture);
    DWORD i;
    int lines;

    q60_phase("mono");
    for (i = 0; i < 8; i++) {
        SetPixel(mem, (int) i, 0, RGB(colours[i][0], colours[i][1], colours[i][2]));
    }
    SelectObject(mem, old);
    probe_zero(&q60_info, sizeof(q60_info));
    q60_info.header.biSize = sizeof(BITMAPINFOHEADER);
    q60_info.header.biWidth = 8;
    q60_info.header.biHeight = 1;
    q60_info.header.biPlanes = 1;
    q60_info.header.biBitCount = 1;
    q60_info.header.biCompression = BI_RGB;
    q60_info.header.biClrUsed = 2;
    q60_info.colours[1].rgbRed = 255;
    q60_info.colours[1].rgbGreen = 255;
    q60_info.colours[1].rgbBlue = 255;
    probe_zero(q60_bits, 8);
    lines = GetDIBits(q60_screen, picture, 0, 1, q60_bits, (BITMAPINFO *) &q60_info,
                      DIB_RGB_COLORS);
    probe_start("mono");
    probe_s32("lines", lines);
    probe_hex("bits", q60_bits[0]);
    probe_end();
    for (i = 0; i < 8; i++) {
        probe_start("monoc");
        probe_u32("i", i);
        probe_u32("sum", (DWORD) colours[i][0] + 2 * (DWORD) colours[i][1] + colours[i][2]);
        probe_u32("white", (DWORD) ((q60_bits[0] >> (7 - i)) & 1));
        probe_end();
    }
    DeleteObject(picture);
    DeleteDC(mem);
}

/* ---- program ---------------------------------------------------------------------------- */

static LRESULT CALLBACK q60_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_TIMER && wparam == Q60_TIMER) {
        if (q60_arrived < Q60_ARRIVALS) {
            q60_arrived++;
            q60_arrivals[q60_arrived] = GetTickCount();
        }
        return 0;
    }
    if (message == WM_TIMER && wparam == Q60_BOX_TIMER) {
        q60_box_rounds++;
        EnumWindows(q60_find_box, 0);
        return 0;
    }
    if (message == WM_TIMER && wparam == Q60_GUARD_TIMER) {
        return 0;
    }
    if (message == WM_DESTROY && window == q60_m) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    MSG message;

    probe_no_fault_box();
    probe_begin(Q60_ID);
    q60_instance = GetModuleHandleA(NULL);
    probe_env("start");

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q60_proc;
    wc.hInstance = q60_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "W95T_Q60";
    RegisterClassA(&wc);
    q60_m = CreateWindowExA(0, "W95T_Q60", "Q60", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, NULL,
                            NULL, q60_instance, NULL);
    probe_name_window(q60_m, "m");
    ShowWindow(q60_m, SW_SHOW);
    UpdateWindow(q60_m);
    q60_pump();
    q60_screen = GetDC(NULL);

    q60_tick();
    q60_grip();
    q60_click();
    q60_resize();
    q60_mbox();
    q60_mono();

    ReleaseDC(NULL, q60_screen);
    probe_env("end");
    DestroyWindow(q60_m);
    while (GetMessageA(&message, NULL, 0, 0)) {
        DispatchMessageA(&message);
    }
    probe_check(!IsWindow(q60_m), "closed");
    probe_finish();
}
