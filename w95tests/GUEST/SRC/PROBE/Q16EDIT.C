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
 * A form as a plain window makes one: a label, a single-line EDIT with the
 * sunken edge of Windows 95, a default OK button and a Cancel button, with
 * IsDialogMessageA in the message loop. Window p is a WS_OVERLAPPEDWINDOW at
 * 40,40 320x240 on the button face colour; its children are made in its
 * WM_CREATE:
 *   - STATIC "Name:" (id 300) at 10,14 56x16;
 *   - EDIT (id 100), WS_EX_CLIENTEDGE, WS_TABSTOP, at 70,10 200x24;
 *   - BUTTON "OK" (IDOK), BS_DEFPUSHBUTTON, WS_TABSTOP, at 110,150 75x23;
 *   - BUTTON "Cancel" (IDCANCEL), WS_TABSTOP, at 195,150 75x23.
 * Every message p receives is traced, and each one GetMessageA returns,
 * with whether IsDialogMessageA took it.
 *
 * Each tick of a timer does one step:
 *   - metrics: the EDIT's window and client rectangles, and what it answers
 *     WM_GETDLGCODE, EM_GETSEL and WM_GETTEXTLENGTH;
 *   - pixels: the EDIT, the OK and the Cancel buttons read back through their
 *     window DCs, as runs of colours per row;
 *   - focus: SetFocus on the EDIT, and where its caret is;
 *   - type: "Ab c" typed with keybd_event, then Left, Left, Home, Delete,
 *     End and Backspace, each followed by the text and the caret;
 *   - text pixels, read with the focus on p so that no caret is drawn;
 *   - click: a click 40 pixels into the EDIT's client, and the caret;
 *   - tab: Tab three times, the focus after each, the buttons' pixels once
 *     Cancel has it, and EM_GETSEL once the EDIT has it again;
 *   - enter and escape: each pressed in the EDIT;
 *   - settext: SetWindowTextA on the EDIT;
 *   - then p is destroyed.
 * Caret positions depend on the font, which is the system font here.
 */

#include "PROBE.H"

#define Q16_SCREEN_W 640
#define Q16_SCREEN_H 480
#define Q16_TICK_MS 600
#define Q16_TIMER 1

#define Q16_EDIT_ID 100
#define Q16_LABEL_ID 300

/* Newer than the VC++ 2.0 headers, or spelled here to be sure. */
#define Q16_WS_EX_CLIENTEDGE 0x00000200L
#define Q16_EM_GETSEL 0x00B0
#define Q16_EM_SETSEL 0x00B1
#define Q16_WM_GETDLGCODE 0x0087
#define Q16_BS_DEFPUSHBUTTON 0x00000001L

#define Q16_SCAN_A 0x1E
#define Q16_SCAN_B 0x30
#define Q16_SCAN_C 0x2E
#define Q16_SCAN_SPACE 0x39
#define Q16_SCAN_SHIFT 0x2A
#define Q16_SCAN_LEFT 0x4B
#define Q16_SCAN_HOME 0x47
#define Q16_SCAN_END 0x4F
#define Q16_SCAN_DELETE 0x53
#define Q16_SCAN_BACK 0x0E
#define Q16_SCAN_TAB 0x0F
#define Q16_SCAN_RETURN 0x1C
#define Q16_SCAN_ESCAPE 0x01

#define Q16_RUNS_CAP 400
#define Q16_CHUNK 48

static HWND q16_p;
static HWND q16_edit;
static HWND q16_ok;
static HWND q16_cancel;
static int q16_depth;
static int q16_dispatching;
static int q16_step;
static const char *q16_pending_name;

static DWORD q16_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q16_key(BYTE vk, BYTE scan, int extended, int up)
{
    keybd_event(vk, scan, (DWORD) ((extended ? KEYEVENTF_EXTENDEDKEY : 0) |
                                   (up ? KEYEVENTF_KEYUP : 0)), 0);
}

static void q16_tap(BYTE vk, BYTE scan, int extended)
{
    q16_key(vk, scan, extended, 0);
    q16_key(vk, scan, extended, 1);
}

static void q16_click(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q16_absolute(x, Q16_SCREEN_W),
                q16_absolute(y, Q16_SCREEN_H), 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

typedef struct Q16Colour
{
    COLORREF colour;
    char code;
} Q16Colour;

static const Q16Colour q16_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
};

static char q16_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q16_colours) / sizeof(q16_colours[0]); index++) {
        if (q16_colours[index].colour == colour) {
            return q16_colours[index].code;
        }
    }
    return '?';
}

static DWORD q16_put_count(char *text, DWORD length, DWORD count)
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

/*
 * One row of a window, as runs "<colour><count>", in lines of at most two
 * 24-character values, the most the trace writer keeps of one.
 */
static void q16_row(HDC dc, const char *name, long y, long width)
{
    static char runs[Q16_RUNS_CAP + 16];
    DWORD length = 0;
    long x = 0;
    DWORD part = 0;
    DWORD start;

    while (x < width && length < Q16_RUNS_CAP) {
        char code = q16_colour_char(GetPixel(dc, x, y));
        DWORD count = 0;

        while (x < width && q16_colour_char(GetPixel(dc, x, y)) == code) {
            x++;
            count++;
        }
        runs[length++] = code;
        length = q16_put_count(runs, length, count);
    }

    for (start = 0; start < length; start += Q16_CHUNK) {
        static const char *const keys[] = {"r0", "r1", "r2"};
        char field[25];
        DWORD offset;
        DWORD index;

        probe_start("px");
        probe_str("w", name);
        probe_s32("y", y);
        probe_u32("part", part++);
        for (offset = start; offset < start + Q16_CHUNK && offset < length; offset += 24) {
            for (index = 0; index < 24 && offset + index < length &&
                            offset + index < start + Q16_CHUNK;
                 index++) {
                field[index] = runs[offset + index];
            }
            field[index] = '\0';
            probe_str(keys[(offset - start) / 24], field);
        }
        probe_end();
    }
}

static void q16_pixels(HWND window, const char *name)
{
    HDC dc = GetWindowDC(window);
    RECT rect;
    long y;

    GetWindowRect(window, &rect);
    probe_start("pixels");
    probe_str("w", name);
    probe_rect("rc", &rect);
    probe_end();
    for (y = 0; y < rect.bottom - rect.top; y++) {
        q16_row(dc, name, y, rect.right - rect.left);
    }
    ReleaseDC(window, dc);
}

/* What the EDIT holds, where its selection is and where its caret is. */
static void q16_state(const char *what)
{
    char text[64];
    DWORD selection;
    POINT caret;

    text[0] = '\0';
    GetWindowTextA(q16_edit, text, sizeof(text));
    selection = (DWORD) SendMessageA(q16_edit, Q16_EM_GETSEL, 0, 0);
    probe_start("state");
    probe_str("at", what);
    probe_str("text", text);
    probe_u32("sel_start", (DWORD) LOWORD(selection));
    probe_u32("sel_end", (DWORD) HIWORD(selection));
    probe_window("focus", GetFocus());
    probe_end();
    caret.x = -1;
    caret.y = -1;
    GetCaretPos(&caret);
    probe_start("caret");
    probe_str("at", what);
    probe_point("pos", caret.x, caret.y);
    probe_end();
}

static void q16_metrics(void)
{
    RECT rect;

    GetWindowRect(q16_edit, &rect);
    probe_start("edit_window");
    probe_rect("rc", &rect);
    probe_end();
    GetClientRect(q16_edit, &rect);
    probe_start("edit_client");
    probe_rect("rc", &rect);
    probe_end();
    probe_start("dlgcode");
    probe_hex("edit", (DWORD) SendMessageA(q16_edit, Q16_WM_GETDLGCODE, 0, 0));
    probe_hex("ok", (DWORD) SendMessageA(q16_ok, Q16_WM_GETDLGCODE, 0, 0));
    probe_hex("cancel", (DWORD) SendMessageA(q16_cancel, Q16_WM_GETDLGCODE, 0, 0));
    probe_end();
    probe_start("textlength");
    probe_u32("n", (DWORD) SendMessageA(q16_edit, WM_GETTEXTLENGTH, 0, 0));
    probe_end();
    q16_state("created");
}

static void q16_tick(void)
{
    q16_step++;
    switch (q16_step) {
        case 1:
            probe_phase("metrics");
            q16_metrics();
            probe_phase("pixels");
            q16_pixels(q16_edit, "edit");
            q16_pixels(q16_ok, "ok");
            q16_pixels(q16_cancel, "cancel");
            break;

        case 2:
            probe_phase("focus");
            SetFocus(q16_edit);
            q16_state("focused");
            probe_phase("type");
            q16_key(VK_SHIFT, Q16_SCAN_SHIFT, 0, 0);
            q16_tap('A', Q16_SCAN_A, 0);
            q16_key(VK_SHIFT, Q16_SCAN_SHIFT, 0, 1);
            q16_tap('B', Q16_SCAN_B, 0);
            q16_tap(VK_SPACE, Q16_SCAN_SPACE, 0);
            q16_tap('C', Q16_SCAN_C, 0);
            break;

        case 3:
            q16_state("typed");
            probe_phase("left");
            q16_tap(VK_LEFT, Q16_SCAN_LEFT, 1);
            q16_tap(VK_LEFT, Q16_SCAN_LEFT, 1);
            break;

        case 4:
            q16_state("left");
            probe_phase("home_delete");
            q16_tap(VK_HOME, Q16_SCAN_HOME, 1);
            q16_tap(VK_DELETE, Q16_SCAN_DELETE, 1);
            break;

        case 5:
            q16_state("home_delete");
            probe_phase("end_back");
            q16_tap(VK_END, Q16_SCAN_END, 1);
            q16_tap(VK_BACK, Q16_SCAN_BACK, 0);
            break;

        case 6:
            q16_state("end_back");
            probe_phase("text_pixels");
            SetFocus(q16_p);
            q16_pixels(q16_edit, "edit_text");
            probe_phase("click");
            {
                RECT rect;

                GetWindowRect(q16_edit, &rect);
                q16_click(rect.left + 2 + 40, rect.top + 12);
            }
            break;

        case 7:
            q16_state("click");
            probe_phase("tab1");
            q16_tap(VK_TAB, Q16_SCAN_TAB, 0);
            break;

        case 8:
            q16_state("tab1");
            probe_phase("tab2");
            q16_tap(VK_TAB, Q16_SCAN_TAB, 0);
            break;

        case 9:
            q16_state("tab2");
            probe_phase("tab2_pixels");
            q16_pixels(q16_ok, "ok_tab2");
            q16_pixels(q16_cancel, "cancel_tab2");
            probe_phase("tab3");
            q16_tap(VK_TAB, Q16_SCAN_TAB, 0);
            break;

        case 10:
            q16_state("tab3");
            probe_phase("enter");
            q16_tap(VK_RETURN, Q16_SCAN_RETURN, 0);
            break;

        case 11:
            q16_state("enter");
            probe_phase("escape");
            q16_tap(VK_ESCAPE, Q16_SCAN_ESCAPE, 0);
            break;

        case 12:
            q16_state("escape");
            probe_phase("settext");
            SetWindowTextA(q16_edit, "Hello");
            q16_state("settext");
            break;

        default:
            probe_phase("destroy");
            KillTimer(q16_p, Q16_TIMER);
            DestroyWindow(q16_p);
            break;
    }
}

static void q16_create_children(HWND parent)
{
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND label;

    label = CreateWindowExA(0, "STATIC", "Name:", WS_CHILD | WS_VISIBLE, 10, 14, 56, 16, parent,
                            (HMENU) Q16_LABEL_ID, instance, NULL);
    q16_edit = CreateWindowExA(Q16_WS_EX_CLIENTEDGE, "EDIT", "",
                               WS_CHILD | WS_VISIBLE | WS_TABSTOP, 70, 10, 200, 24, parent,
                               (HMENU) Q16_EDIT_ID, instance, NULL);
    q16_ok = CreateWindowExA(0, "BUTTON", "OK",
                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | Q16_BS_DEFPUSHBUTTON, 110, 150,
                             75, 23, parent, (HMENU) IDOK, instance, NULL);
    q16_cancel = CreateWindowExA(0, "BUTTON", "Cancel",
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 195, 150, 75,
                                 23, parent, (HMENU) IDCANCEL, instance, NULL);
    probe_check(label != NULL && q16_edit != NULL && q16_ok != NULL && q16_cancel != NULL,
                "children");
    probe_name_window(label, "label");
    probe_name_window(q16_edit, "edit");
    probe_name_window(q16_ok, "ok");
    probe_name_window(q16_cancel, "cancel");
}

static LRESULT CALLBACK q16_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q16_pending_name != NULL) {
        probe_name_window(window, q16_pending_name);
        q16_pending_name = NULL;
    }
    q16_depth++;
    probe_trace(q16_dispatching && q16_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_TIMER && wparam == Q16_TIMER) {
        q16_tick();
        result = 0;
    } else if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        result = 0;
    } else {
        if (message == WM_CREATE) {
            q16_create_children(window);
        }
        if (message == WM_DESTROY) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q16_depth--;
    return result;
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    MSG message;
    BOOL got;

    probe_begin("Q16EDIT");
    probe_trace_mouse(1);
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q16_absolute(Q16_SCREEN_W - 1,
                                                                      Q16_SCREEN_W),
                q16_absolute(Q16_SCREEN_H - 1, Q16_SCREEN_H), 0, 0);

    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q16_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q16";
    RegisterClassA(&window_class);

    probe_phase("create");
    q16_pending_name = "p";
    q16_p = CreateWindowExA(0, "W95T_Q16", "Q16", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, NULL,
                            NULL, GetModuleHandleA(NULL), NULL);
    probe_check(q16_p != NULL, "created");
    if (q16_p == NULL) {
        probe_finish();
    }
    probe_phase("show");
    ShowWindow(q16_p, SW_SHOW);
    UpdateWindow(q16_p);
    SetTimer(q16_p, Q16_TIMER, Q16_TICK_MS, NULL);

    probe_phase("settle");
    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        if (IsDialogMessageA(q16_p, &message)) {
            probe_start("idm");
            probe_str("r", "1");
            probe_end();
            continue;
        }
        TranslateMessage(&message);
        q16_dispatching = 1;
        DispatchMessageA(&message);
        q16_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_finish();
}
