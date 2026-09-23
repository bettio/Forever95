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
 * What a key does, traced from the window that has the focus. Window a holds
 * a child of the probe's own class and a push button. Each tick of a timer
 * presses and releases keys with keybd_event, giving the set 1 scan code a
 * PC keyboard would send, so that the messages carry the same lParam a real
 * key would:
 *   - a letter, with Shift, with Caps Lock on, and with both;
 *   - a digit and a punctuation key, plain and shifted;
 *   - Enter, Backspace, Tab, Escape and Space;
 *   - Ctrl with a letter and with a digit;
 *   - a key held down long enough to repeat, as three presses and a release;
 *   - Alt with a letter, Alt alone, and F10;
 *   - three extended keys: Right, keypad Enter and right Ctrl;
 *   - a key with no window focused;
 *   - a letter and Alt with a letter on the child;
 *   - Space and Enter on the button.
 * Every message a and the child receive is traced, with what TranslateMessage
 * answered for each key message GetMessageA returned, and GetKeyState for the
 * modifiers as each key message is handled.
 *
 * Alt and F10 ask DefWindowProcA for the menu with WM_SYSCOMMAND(SC_KEYMENU).
 * The probe answers that itself: a menu loop would take the keys that follow.
 *
 * It calls nothing beyond U02PAINT's set, mouse_event (to park the pointer
 * where no window is, as Q11CLICK does), keybd_event, GetKeyState, SetFocus
 * and GetFocus, so the same bytes can run elsewhere and be compared with this
 * trace line for line.
 */

#include "PROBE.H"

#define Q13_TICK_MS 600
#define Q13_TIMER 1
#define Q13_BUTTON_ID 100
#define Q13_KID_ID 200

/* The VC++ 2.0 headers name no OEM keys; ';' is VK_OEM_1 on a US layout. */
#define Q13_VK_SEMICOLON 0xBA

/* Set 1 scan codes. */
#define Q13_SCAN_ESCAPE 0x01
#define Q13_SCAN_1 0x02
#define Q13_SCAN_BACK 0x0E
#define Q13_SCAN_TAB 0x0F
#define Q13_SCAN_RETURN 0x1C
#define Q13_SCAN_CONTROL 0x1D
#define Q13_SCAN_A 0x1E
#define Q13_SCAN_SEMICOLON 0x27
#define Q13_SCAN_SHIFT 0x2A
#define Q13_SCAN_X 0x2D
#define Q13_SCAN_B 0x30
#define Q13_SCAN_MENU 0x38
#define Q13_SCAN_SPACE 0x39
#define Q13_SCAN_CAPITAL 0x3A
#define Q13_SCAN_F10 0x44
#define Q13_SCAN_RIGHT 0x4D

#define Q13_EXTENDED 1

static HWND q13_a;
static HWND q13_kid;
static HWND q13_button;
static int q13_depth;
static int q13_dispatching;
static int q13_step;
static const char *q13_pending_name;
static HWND *q13_pending_slot;

static DWORD q13_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q13_down(BYTE vk, BYTE scan, int extended)
{
    keybd_event(vk, scan, extended ? KEYEVENTF_EXTENDEDKEY : 0, 0);
}

static void q13_up(BYTE vk, BYTE scan, int extended)
{
    keybd_event(vk, scan, KEYEVENTF_KEYUP | (extended ? KEYEVENTF_EXTENDEDKEY : 0), 0);
}

static void q13_tap(BYTE vk, BYTE scan)
{
    q13_down(vk, scan, 0);
    q13_up(vk, scan, 0);
}

static void q13_tap_extended(BYTE vk, BYTE scan)
{
    q13_down(vk, scan, Q13_EXTENDED);
    q13_up(vk, scan, Q13_EXTENDED);
}

static void q13_chord(BYTE modifier_vk, BYTE modifier_scan, BYTE vk, BYTE scan)
{
    q13_down(modifier_vk, modifier_scan, 0);
    q13_tap(vk, scan);
    q13_up(modifier_vk, modifier_scan, 0);
}

static void q13_focus_line(void)
{
    probe_start("focus");
    probe_window("focus", GetFocus());
    probe_end();
}

/* GetKeyState answers from the message just retrieved, not from the keyboard
 * now; the low bit of a toggle key is its toggle. A character message names
 * no key, so only the modifiers are read for it. */
static void q13_key_state(WPARAM vk)
{
    probe_start("ks");
    if (vk != 0) {
        probe_hex("vk", (DWORD) (WORD) GetKeyState((int) vk));
    }
    probe_hex("shift", (DWORD) (WORD) GetKeyState(VK_SHIFT));
    probe_hex("ctrl", (DWORD) (WORD) GetKeyState(VK_CONTROL));
    probe_hex("alt", (DWORD) (WORD) GetKeyState(VK_MENU));
    probe_hex("caps", (DWORD) (WORD) GetKeyState(VK_CAPITAL));
    probe_hex("lshift", (DWORD) (WORD) GetKeyState(VK_LSHIFT));
    probe_end();
}

static void q13_name_child(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message != WM_PARENTNOTIFY || LOWORD(wparam) != WM_CREATE) {
        return;
    }
    if (HIWORD(wparam) == Q13_BUTTON_ID) {
        probe_name_window((HWND) lparam, "button");
        q13_button = (HWND) lparam;
    }
}

static void q13_create_children(HWND parent)
{
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND button;
    HWND kid;

    button = CreateWindowExA(0, "BUTTON", "OK", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 20, 20, 140,
                             32, parent, (HMENU) Q13_BUTTON_ID, instance, NULL);
    q13_pending_name = "kid";
    q13_pending_slot = &q13_kid;
    kid = CreateWindowExA(0, "W95T_Q13K", "kid", WS_CHILD | WS_VISIBLE, 20, 100, 140, 60, parent,
                          (HMENU) Q13_KID_ID, instance, NULL);
    probe_check(button != NULL && kid != NULL, "children");
}

static void q13_tick(void)
{
    q13_step++;
    switch (q13_step) {
        case 1:
            probe_phase("key_a");
            q13_focus_line();
            q13_tap('A', Q13_SCAN_A);
            break;

        case 2:
            probe_phase("shift_a");
            q13_chord(VK_SHIFT, Q13_SCAN_SHIFT, 'A', Q13_SCAN_A);
            break;

        case 3:
            probe_phase("caps_a");
            q13_tap(VK_CAPITAL, Q13_SCAN_CAPITAL);
            q13_tap('A', Q13_SCAN_A);
            break;

        case 4:
            probe_phase("caps_shift_a");
            q13_chord(VK_SHIFT, Q13_SCAN_SHIFT, 'A', Q13_SCAN_A);
            q13_tap(VK_CAPITAL, Q13_SCAN_CAPITAL);
            break;

        case 5:
            probe_phase("digit");
            q13_tap('1', Q13_SCAN_1);
            q13_chord(VK_SHIFT, Q13_SCAN_SHIFT, '1', Q13_SCAN_1);
            break;

        case 6:
            probe_phase("punct");
            q13_tap(Q13_VK_SEMICOLON, Q13_SCAN_SEMICOLON);
            q13_chord(VK_SHIFT, Q13_SCAN_SHIFT, Q13_VK_SEMICOLON, Q13_SCAN_SEMICOLON);
            break;

        case 7:
            probe_phase("control_keys");
            q13_tap(VK_RETURN, Q13_SCAN_RETURN);
            q13_tap(VK_BACK, Q13_SCAN_BACK);
            q13_tap(VK_TAB, Q13_SCAN_TAB);
            q13_tap(VK_ESCAPE, Q13_SCAN_ESCAPE);
            q13_tap(VK_SPACE, Q13_SCAN_SPACE);
            break;

        case 8:
            probe_phase("ctrl");
            q13_chord(VK_CONTROL, Q13_SCAN_CONTROL, 'A', Q13_SCAN_A);
            q13_chord(VK_CONTROL, Q13_SCAN_CONTROL, '1', Q13_SCAN_1);
            break;

        case 9:
            probe_phase("repeat");
            q13_down('A', Q13_SCAN_A, 0);
            q13_down('A', Q13_SCAN_A, 0);
            q13_down('A', Q13_SCAN_A, 0);
            q13_up('A', Q13_SCAN_A, 0);
            break;

        case 10:
            probe_phase("alt_x");
            q13_chord(VK_MENU, Q13_SCAN_MENU, 'X', Q13_SCAN_X);
            break;

        case 11:
            probe_phase("alt");
            q13_tap(VK_MENU, Q13_SCAN_MENU);
            break;

        case 12:
            probe_phase("f10");
            q13_tap(VK_F10, Q13_SCAN_F10);
            break;

        case 13:
            probe_phase("extended");
            q13_tap_extended(VK_RIGHT, Q13_SCAN_RIGHT);
            q13_tap_extended(VK_RETURN, Q13_SCAN_RETURN);
            q13_tap_extended(VK_CONTROL, Q13_SCAN_CONTROL);
            break;

        case 14:
            probe_phase("no_focus");
            SetFocus(NULL);
            q13_focus_line();
            q13_tap('A', Q13_SCAN_A);
            break;

        case 15:
            probe_phase("kid");
            SetFocus(q13_kid);
            q13_focus_line();
            q13_tap('B', Q13_SCAN_B);
            q13_chord(VK_MENU, Q13_SCAN_MENU, 'X', Q13_SCAN_X);
            break;

        case 16:
            probe_phase("button");
            SetFocus(q13_button);
            q13_focus_line();
            q13_tap(VK_SPACE, Q13_SCAN_SPACE);
            q13_tap(VK_RETURN, Q13_SCAN_RETURN);
            break;

        default:
            probe_phase("quit");
            KillTimer(q13_a, Q13_TIMER);
            SetFocus(q13_a);
            q13_focus_line();
            PostQuitMessage(0);
            break;
    }
}

static LRESULT CALLBACK q13_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q13_pending_name != NULL) {
        probe_name_window(window, q13_pending_name);
        q13_pending_name = NULL;
        if (q13_pending_slot != NULL) {
            *q13_pending_slot = window;
            q13_pending_slot = NULL;
        }
    }
    q13_name_child(message, wparam, lparam);
    q13_depth++;
    probe_trace(q13_dispatching && q13_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message >= WM_KEYFIRST && message <= WM_SYSDEADCHAR) {
        q13_key_state(message == WM_KEYDOWN || message == WM_KEYUP || message == WM_SYSKEYDOWN ||
                              message == WM_SYSKEYUP
                          ? wparam
                          : 0);
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        result = 0;
    } else if (message == WM_TIMER && wparam == Q13_TIMER) {
        q13_tick();
        result = 0;
    } else if (message == WM_SYSCOMMAND && (wparam & 0xFFF0) == SC_KEYMENU) {
        result = 0;
    } else {
        if (message == WM_CREATE && window == q13_a) {
            q13_create_children(window);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q13_depth--;
    return result;
}

static void q13_register(const char *class_name, UINT style, int background)
{
    WNDCLASSA window_class;

    window_class.style = style;
    window_class.lpfnWndProc = q13_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (background + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = class_name;
    RegisterClassA(&window_class);
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;
    BOOL translated;

    probe_begin("Q13KEYS");
    q13_register("W95T_Q13", CS_HREDRAW | CS_VREDRAW, COLOR_WINDOW);
    q13_register("W95T_Q13K", 0, COLOR_BTNFACE);

    /* Out of the way of the window, so that no mouse message is counted. */
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q13_absolute(620, 640),
                q13_absolute(10, 480), 0, 0);

    probe_phase("create");
    q13_pending_name = "a";
    q13_pending_slot = &q13_a;
    q13_a = CreateWindowExA(0, "W95T_Q13", "Q13A", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, NULL,
                            NULL, GetModuleHandleA(NULL), NULL);
    probe_check(q13_a != NULL && q13_kid != NULL && q13_button != NULL, "created");
    if (q13_a == NULL || q13_kid == NULL || q13_button == NULL) {
        probe_finish();
    }
    probe_phase("show");
    ShowWindow(q13_a, SW_SHOW);
    UpdateWindow(q13_a);
    SetTimer(q13_a, Q13_TIMER, Q13_TICK_MS, NULL);

    probe_phase("settle");
    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        translated = TranslateMessage(&message);
        if (message.message >= WM_KEYFIRST && message.message <= WM_SYSDEADCHAR) {
            probe_start("xlat");
            probe_u32("r", (DWORD) translated);
            probe_end();
        }
        q13_dispatching = 1;
        DispatchMessageA(&message);
        q13_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(GetKeyState(VK_CAPITAL) == 0, "caps_off");

    probe_phase("destroy");
    DestroyWindow(q13_a);
    probe_finish();
}
