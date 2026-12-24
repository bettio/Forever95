/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's code, not kernel code. It is
 * built by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

/*
 * msctls_statusbar32 as a folder window shows it (run 11's SHOTSW6, pictures
 * W5, W15, W17): 19 high along its parent's bottom, each part a sunken box
 * from the last one's right and 2 on, its text 4 in and 4 down; SBARS_SIZEGRIP
 * draws a size grip at its right end, which answers HTBOTTOMRIGHT, so a press
 * there sizes the window it is in, and which is no window of its own, as
 * COMCTL32's is none (run 11's SHOTS shotc), nor drawn while that window is
 * maximized. SB_SIMPLE shows one flat part instead, a menu item's help while a
 * menu is open (pix W01-W06). It answers COMCTL32's SB_ messages, a probe's
 * pointers into the shared mapping included (Q98NOT3's SB_GETPARTS and
 * SB_GETTEXTA), and its parent places it by sending it WM_SIZE.
 */

#include "views.h"

#define STATUS_PARTS 8
#define STATUS_TEXT 128
#define WINDOW_STATUS_STATE 0
/* Its height, and a part's text's inset from the part's corner (SW6). */
#define STATUS_HEIGHT 19
#define STATUS_TEXT_X 4
#define STATUS_TEXT_Y 4
/* The gap between parts, and the room a part leaves above it (PROVISIONAL: from pictures). */
#define STATUS_GAP 2
#define STATUS_TOP 2
#define STATUS_GRIP 16
/* The part SB_SIMPLE's text is set as. */
#define STATUS_SIMPLE_PART 255

#define COLOR_BTNFACE 15
#define COLOR_BTNTEXT 18
#define WM_CREATE 0x0001U
#define WM_ERASEBKGND 0x0014U
#define WS_CLIPSIBLINGS 0x04000000UL
#define WM_NCHITTEST 0x0084U
#define HTBOTTOMRIGHT 17
#define DFC_SCROLL 3U
#define DFCS_SCROLLSIZEGRIP 0x0008U
#define WS_MAXIMIZE_STYLE 0x01000000UL
#define DT_SINGLELINE 0x0020U
#define DT_NOPREFIX 0x0800U
#define DT_END_ELLIPSIS 0x8000U

typedef struct
{
    int right;
    UINT flags;
    char text[STATUS_TEXT];
} StatusPart;

typedef struct
{
    HWND window;
    BOOL grip;
    int count;
    BOOL simple;
    StatusPart parts[STATUS_PARTS];
    StatusPart simple_part;
} StatusBar;

static StatusBar *status_of(HWND window)
{
    StatusBar *status = (StatusBar *) GetWindowLongA(window, WINDOW_STATUS_STATE);

    return status != 0 && status->window == window ? status : 0;
}

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static void copy_text(char *out, const char *text, int size)
{
    int length = 0;

    for (; text != 0 && text[length] != '\0' && length < size - 1; length++) {
        out[length] = text[length];
    }
    out[length] = '\0';
}

/* A part's box: from the last part's right and the gap on, to its own right or the end. */
static RECT part_rect(const StatusBar *status, int part)
{
    RECT client;
    RECT rect;
    int end;

    GetClientRect(status->window, &client);
    end = status->grip ? client.right - STATUS_GRIP : client.right;
    rect.left = part == 0 ? 0 : status->parts[part - 1].right + STATUS_GAP;
    rect.right = status->parts[part].right < 0 || status->parts[part].right > end
                     ? end
                     : status->parts[part].right;
    rect.top = STATUS_TOP;
    rect.bottom = client.bottom;

    return rect;
}

static void paint_part(HDC dc, RECT rect, const StatusPart *part, BOOL sunken)
{
    RECT text = rect;

    if (sunken) {
        DrawEdge(dc, &rect, BDR_SUNKENOUTER, BF_RECT);
    }
    text.left += STATUS_TEXT_X;
    text.top += STATUS_TEXT_Y - STATUS_TOP;
    DrawTextA(dc, part->text, text_length(part->text), &text,
              DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

/* The grip's corner, while the window it sizes is not maximized; FALSE when there is none. */
static BOOL grip_rect(const StatusBar *status, RECT *rect)
{
    GetClientRect(status->window, rect);
    if (!status->grip ||
        (GetWindowLongA(GetParent(status->window), -16) & WS_MAXIMIZE_STYLE) != 0) {
        return FALSE;
    }
    rect->left = rect->right - STATUS_GRIP;
    rect->top = rect->bottom - STATUS_GRIP;

    return TRUE;
}

static void paint(StatusBar *status)
{
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(status->window, &paint);
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    RECT client;

    GetClientRect(status->window, &client);
    FillRect(dc, &client, GetSysColorBrush(COLOR_BTNFACE));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    if (status->simple) {
        RECT whole = client;

        whole.top = STATUS_TOP;
        paint_part(dc, whole, &status->simple_part, FALSE);
    } else {
        for (int part = 0; part < status->count; part++) {
            paint_part(dc, part_rect(status, part), &status->parts[part], TRUE);
        }
    }
    RECT grip;

    if (grip_rect(status, &grip)) {
        DrawFrameControl(dc, &grip, DFC_SCROLL, DFCS_SCROLLSIZEGRIP);
    }
    SelectObject(dc, old);
    EndPaint(status->window, &paint);
}

/*
 * Along the parent's bottom, as wide as its client. A new width moves the last
 * part's right edge and the grip, and may cut a text shorter: moving a window
 * keeps what it showed, so all of it is drawn again.
 */
static void place(StatusBar *status)
{
    RECT parent;
    RECT before;

    GetClientRect(GetParent(status->window), &parent);
    GetClientRect(status->window, &before);
    MoveWindow(status->window, 0, parent.bottom - STATUS_HEIGHT, parent.right, STATUS_HEIGHT, TRUE);
    if (parent.right != before.right) {
        InvalidateRect(status->window, 0, TRUE);
    }
}

static LRESULT hit_test(StatusBar *status, LPARAM lparam)
{
    POINT point = {(short) LOWORD(lparam), (short) HIWORD(lparam)};
    RECT grip;

    ScreenToClient(status->window, &point);
    if (grip_rect(status, &grip) && point.x >= grip.left && point.y >= grip.top &&
        point.x < grip.right && point.y < grip.bottom) {
        return HTBOTTOMRIGHT;
    }

    return DefWindowProcA(status->window, WM_NCHITTEST, 0, lparam);
}

/* SB_GETTEXTA's and SB_GETTEXTLENGTHA's answer: the length, the flags above it. */
static LRESULT text_answer(const StatusPart *part)
{
    return (LRESULT) ((DWORD) text_length(part->text) | ((DWORD) part->flags << 16));
}

static const StatusPart *part_of(const StatusBar *status, WPARAM which)
{
    int part = (int) (which & 0xFF);

    if (part == STATUS_SIMPLE_PART) {
        return &status->simple_part;
    }

    return part < status->count ? &status->parts[part] : 0;
}

static LRESULT message(StatusBar *status, UINT msg, WPARAM wparam, LPARAM lparam)
{
    switch (msg) {
    case SB_SETPARTS: {
        const int *rights = (const int *) lparam;

        if (wparam == 0 || wparam > STATUS_PARTS || rights == 0) {
            return FALSE;
        }
        status->count = (int) wparam;
        for (int part = 0; part < status->count; part++) {
            status->parts[part].right = rights[part];
        }
        InvalidateRect(status->window, 0, TRUE);
        return TRUE;
    }
    case SB_GETPARTS: {
        int *rights = (int *) lparam;

        for (int part = 0; rights != 0 && part < status->count && part < (int) wparam; part++) {
            rights[part] = status->parts[part].right;
        }
        return status->count;
    }
    case SB_SETTEXTA: {
        int part = (int) (wparam & 0xFF);
        StatusPart *into = part == STATUS_SIMPLE_PART ? &status->simple_part
                           : part < status->count     ? &status->parts[part]
                                                      : 0;

        if (into == 0) {
            return FALSE;
        }
        copy_text(into->text, (const char *) lparam, STATUS_TEXT);
        into->flags = (UINT) (wparam & 0xFF00);
        InvalidateRect(status->window, 0, TRUE);
        return TRUE;
    }
    case SB_GETTEXTA: {
        const StatusPart *part = part_of(status, wparam);

        if (part == 0) {
            return 0;
        }
        if (lparam != 0) {
            copy_text((char *) lparam, part->text, STATUS_TEXT);
        }
        return text_answer(part);
    }
    case SB_GETTEXTLENGTHA: {
        const StatusPart *part = part_of(status, wparam);

        return part != 0 ? text_answer(part) : 0;
    }
    case SB_SIMPLE:
        status->simple = wparam != 0;
        InvalidateRect(status->window, 0, TRUE);
        return 0;
    case SB_GETRECT: {
        RECT *rect = (RECT *) lparam;

        if ((int) wparam >= status->count || rect == 0) {
            return FALSE;
        }
        *rect = part_rect(status, (int) wparam);
        return TRUE;
    }
    default:
        return -1;
    }
}

static LRESULT WINAPI status_procedure(HWND window, UINT msg, WPARAM wparam, LPARAM lparam)
{
    StatusBar *status = status_of(window);

    if (msg == WM_CREATE) {
        StatusBar *made = HeapAlloc(GetProcessHeap(), 0, sizeof(StatusBar));
        char *fill = (char *) made;

        if (made == 0) {
            return -1;
        }
        for (unsigned index = 0; index < sizeof(StatusBar); index++) {
            fill[index] = 0;
        }
        made->window = window;
        made->count = 1;
        made->parts[0].right = -1;
        SetWindowLongA(window, WINDOW_STATUS_STATE, (LONG) made);
        made->grip = (GetWindowLongA(window, -16) & SBARS_SIZEGRIP) != 0;
        place(made);
        return 0;
    }
    if (status == 0) {
        return DefWindowProcA(window, msg, wparam, lparam);
    }

    switch (msg) {
    case WM_DESTROY:
        SetWindowLongA(window, WINDOW_STATUS_STATE, 0);
        HeapFree(GetProcessHeap(), 0, status);
        return 0;
    case WM_SIZE:
        place(status);
        return 0;
    case WM_PAINT:
        paint(status);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_NCHITTEST:
        return hit_test(status, lparam);
    default: {
        LRESULT answer = message(status, msg, wparam, lparam);

        return answer != -1 ? answer : DefWindowProcA(window, msg, wparam, lparam);
    }
    }
}

BOOL views_register_status(HINSTANCE instance)
{
    WNDCLASSA status_class;
    char *fill = (char *) &status_class;

    for (unsigned index = 0; index < sizeof(status_class); index++) {
        fill[index] = 0;
    }
    status_class.lpfnWndProc = status_procedure;
    status_class.cbWndExtra = 4;
    status_class.hInstance = instance;
    status_class.hCursor = LoadCursorA(0, IDC_ARROW);
    status_class.lpszClassName = "msctls_statusbar32";

    return RegisterClassA(&status_class) != 0;
}

HWND status_make(HWND parent, UINT id, HINSTANCE instance)
{
    return CreateWindowExA(0, "msctls_statusbar32", "",
                           WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | SBARS_SIZEGRIP, 0, 0, 0, 0,
                           parent, (HMENU) (DWORD) id, instance, 0);
}

int status_height(void)
{
    return STATUS_HEIGHT;
}
