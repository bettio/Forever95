/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * msctls_updown32 (ADR-407): two halves, each a scroll arrow drawn as
 * DrawFrameControl draws one, grey when the control is disabled. With
 * UDS_AUTOBUDDY the window before it is its buddy, and UDS_ALIGNRIGHT puts
 * it at the buddy's right edge, the buddy narrowed to leave it room, the two
 * overlapping by 2 pixels (V1's Screen Saver page: the edit 317-347, the
 * up-down 345-362); UDS_SETBUDDYINT keeps the position in the buddy's text.
 * A press says UDN_DELTAPOS, then WM_VSCROLL with SB_THUMBPOSITION; its
 * release SB_ENDSCROLL. Accelerations, held repeats, other bases and the
 * buddy's arrow keys are not built (PROVISIONAL: nothing of ours uses them).
 */

#include "comctl32.h"

#define WM_USER_UPDOWN 0x0400U
#define UDM_SETRANGE (WM_USER_UPDOWN + 101)
#define UDM_GETRANGE (WM_USER_UPDOWN + 102)
#define UDM_SETPOS (WM_USER_UPDOWN + 103)
#define UDM_GETPOS (WM_USER_UPDOWN + 104)
#define UDM_SETBUDDY (WM_USER_UPDOWN + 105)
#define UDM_GETBUDDY (WM_USER_UPDOWN + 106)
#define UDS_SETBUDDYINT 0x0002U
#define UDS_ALIGNRIGHT 0x0004U
#define UDS_AUTOBUDDY 0x0010U
#define UDN_DELTAPOS ((UINT) - 722)
#define WS_DISABLED_STYLE 0x08000000UL
#define GW_HWNDPREV 3U
#define GWL_STYLE (-16)
#define DFC_SCROLL 3U
#define DFCS_SCROLLUP 0x0000U
#define DFCS_SCROLLDOWN 0x0001U
#define DFCS_INACTIVE 0x0100U
#define DFCS_PUSHED 0x0200U
#define SB_THUMBPOSITION 4
#define SB_ENDSCROLL 8
#define OVERLAP 2

#define WM_CREATE 0x0001U
#define WM_DESTROY 0x0002U
#define WM_ENABLE 0x000AU
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_VSCROLL 0x0115U
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U

typedef struct
{
    NMHDR hdr;
    int iPos;
    int iDelta;
} NMUPDOWN;

typedef struct
{
    HWND window;
    HWND buddy;
    int upper;
    int lower;
    int position;
    int pressed;
} UpDown;

static UpDown *updown_of(HWND window)
{
    return (UpDown *) GetWindowLongA(window, 0);
}

static void show_position(const UpDown *control)
{
    char text[12];
    int length = 0;
    unsigned int value =
        (unsigned int) (control->position < 0 ? -control->position : control->position);
    char digits[11];
    int count = 0;

    if ((GetWindowLongA(control->window, GWL_STYLE) & UDS_SETBUDDYINT) == 0 ||
        control->buddy == 0) {
        return;
    }
    do {
        digits[count++] = (char) ('0' + value % 10U);
        value /= 10U;
    } while (value != 0);
    if (control->position < 0) {
        text[length++] = '-';
    }
    while (count > 0) {
        text[length++] = digits[--count];
    }
    text[length] = '\0';
    SetWindowTextA(control->buddy, text);
}

/* The control at its buddy's right edge, the buddy narrowed to leave it room (UDS_ALIGNRIGHT). */
static void attach(UpDown *control)
{
    RECT buddy;
    RECT own;
    POINT corner;
    int width;

    if (control->buddy == 0 || (GetWindowLongA(control->window, GWL_STYLE) & UDS_ALIGNRIGHT) == 0) {
        return;
    }
    GetWindowRect(control->buddy, &buddy);
    GetWindowRect(control->window, &own);
    width = own.right - own.left;
    corner.x = buddy.left;
    corner.y = buddy.top;
    ScreenToClient(GetParent(control->window), &corner);
    SetWindowPos(control->buddy, 0, corner.x, corner.y, buddy.right - buddy.left - width + OVERLAP,
                 buddy.bottom - buddy.top, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(control->window, 0, corner.x + buddy.right - buddy.left - width, corner.y, width,
                 buddy.bottom - buddy.top, SWP_NOZORDER | SWP_NOACTIVATE);
}

static void paint(UpDown *control)
{
    PAINTSTRUCT ps;
    RECT client;
    HDC dc = BeginPaint(control->window, &ps);
    UINT inactive =
        (GetWindowLongA(control->window, GWL_STYLE) & WS_DISABLED_STYLE) != 0 ? DFCS_INACTIVE : 0;
    RECT up;
    RECT down;

    GetClientRect(control->window, &client);
    up = client;
    up.bottom = client.bottom / 2;
    down = client;
    down.top = up.bottom;
    DrawFrameControl(dc, &up, DFC_SCROLL,
                     DFCS_SCROLLUP | inactive | (control->pressed == 1 ? DFCS_PUSHED : 0));
    DrawFrameControl(dc, &down, DFC_SCROLL,
                     DFCS_SCROLLDOWN | inactive | (control->pressed == -1 ? DFCS_PUSHED : 0));
    EndPaint(control->window, &ps);
}

/* A step toward the upper end for the top half, the lower end for the bottom one. */
static void step(UpDown *control, int up)
{
    NMUPDOWN notice;
    int delta = (control->upper >= control->lower) == (up != 0) ? 1 : -1;
    int low = control->upper < control->lower ? control->upper : control->lower;
    int high = control->upper < control->lower ? control->lower : control->upper;

    notice.hdr.hwndFrom = control->window;
    notice.hdr.idFrom = (UINT) GetDlgCtrlID(control->window);
    notice.hdr.code = UDN_DELTAPOS;
    notice.iPos = control->position;
    notice.iDelta = delta;
    if (SendMessageA(GetParent(control->window), WM_NOTIFY, notice.hdr.idFrom, (LPARAM) &notice) !=
        0) {
        return;
    }
    if (control->position + delta < low || control->position + delta > high) {
        return;
    }
    control->position += delta;
    show_position(control);
    SendMessageA(GetParent(control->window), WM_VSCROLL,
                 (WPARAM) (((DWORD) control->position << 16) | SB_THUMBPOSITION),
                 (LPARAM) control->window);
}

static LRESULT WINAPI updown_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    UpDown *control = updown_of(window);

    if (message == WM_CREATE) {
        control = (UpDown *) comctl32_alloc(sizeof(UpDown));
        if (control == 0) {
            return -1;
        }
        control->window = window;
        control->upper = 0;
        control->lower = 100;
        SetWindowLongA(window, 0, (LONG) control);
        if ((GetWindowLongA(window, GWL_STYLE) & UDS_AUTOBUDDY) != 0) {
            control->buddy = GetWindow(window, GW_HWNDPREV);
            attach(control);
        }
        return 0;
    }
    if (control == 0) {
        return DefWindowProcA(window, message, wparam, lparam);
    }

    switch (message) {
    case WM_DESTROY:
        SetWindowLongA(window, 0, 0);
        comctl32_free(control);
        return 0;
    case UDM_SETRANGE:
        control->upper = (short) LOWORD(lparam);
        control->lower = (short) HIWORD(lparam);
        return 0;
    case UDM_GETRANGE:
        return (LRESULT) (((DWORD) (WORD) control->lower) | ((DWORD) (WORD) control->upper << 16));
    case UDM_SETPOS: {
        int was = control->position;

        control->position = (short) LOWORD(lparam);
        show_position(control);
        return was;
    }
    case UDM_GETPOS:
        return (LRESULT) (WORD) control->position;
    case UDM_SETBUDDY: {
        HWND was = control->buddy;

        control->buddy = (HWND) wparam;
        attach(control);
        show_position(control);
        return (LRESULT) was;
    }
    case UDM_GETBUDDY:
        return (LRESULT) control->buddy;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(control);
        return 0;
    case WM_ENABLE:
        InvalidateRect(window, 0, FALSE);
        return 0;
    case WM_LBUTTONDOWN: {
        RECT client;

        GetClientRect(window, &client);
        control->pressed = (short) HIWORD(lparam) < client.bottom / 2 ? 1 : -1;
        SetCapture(window);
        InvalidateRect(window, 0, FALSE);
        step(control, control->pressed == 1);
        return 0;
    }
    case WM_LBUTTONUP:
        if (control->pressed != 0) {
            control->pressed = 0;
            ReleaseCapture();
            InvalidateRect(window, 0, FALSE);
            SendMessageA(GetParent(window), WM_VSCROLL,
                         (WPARAM) (((DWORD) control->position << 16) | SB_ENDSCROLL),
                         (LPARAM) window);
        }
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

/* The control made with its buddy, range and position, as one call (COMCTL32 @16). */
HWND WINAPI CreateUpDownControl(DWORD style, int x, int y, int cx, int cy, HWND parent, int id,
                                HINSTANCE instance, HWND buddy, int upper, int lower, int position)
{
    HWND control = CreateWindowExA(0, "msctls_updown32", "", style, x, y, cx, cy, parent,
                                   (HMENU) id, instance, 0);

    if (control == 0) {
        return 0;
    }
    if (buddy != 0) {
        SendMessageA(control, UDM_SETBUDDY, (WPARAM) buddy, 0);
    }
    SendMessageA(control, UDM_SETRANGE, 0, (LPARAM) (((DWORD) (WORD) lower << 16) | (WORD) upper));
    SendMessageA(control, UDM_SETPOS, 0, (LPARAM) (WORD) position);

    return control;
}

BOOL comctl32_register_updown(void)
{
    WNDCLASSA updown_class;

    for (unsigned long at = 0; at < sizeof(updown_class); at++) {
        ((char *) &updown_class)[at] = 0;
    }
    updown_class.style = CS_GLOBALCLASS;
    updown_class.lpfnWndProc = updown_procedure;
    updown_class.cbWndExtra = sizeof(LONG);
    updown_class.hInstance = comctl32_instance;
    updown_class.hCursor = LoadCursorA(0, IDC_ARROW);
    updown_class.lpszClassName = "msctls_updown32";

    return RegisterClassA(&updown_class) != 0;
}
