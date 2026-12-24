/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The picture in a window (ADR-362). On Windows 95 that window is the
 * console's own, so this one is made to look like it: the band with the font
 * list, and under it the picture with every pixel as large as on the whole
 * screen, in a sunken edge, with scroll bars for what does not fit (D3). A
 * mode of VESA's has no picture in a window, only the words that say where
 * there is one; and once the program has ended there is nothing at all.
 *
 * The font list and the band are the console's still, whose text they are
 * about: what is chosen here is chosen there.
 */
#include "dosview.h"

#include "console_bar.h"

#define PANE_CLASS "DosPicture"

#define HWND_NOTOPMOST ((HWND) (-2))
#define SM_CXVSCROLL 2
#define SM_CYHSCROLL 3
#define WS_HSCROLL 0x00100000UL
#define WM_ERASEBKGND 0x0014U
#define WM_HSCROLL 0x0114U
#define WHITE_BRUSH 0
#define SYSTEM_FONT 13
#define DT_WORDBREAK 0x0010U

/* The pane's edge, on each side. */
#define EDGE 2
/* What a scroll bar's arrow goes (PROVISIONAL: D3 did not scroll). */
#define LINE 16
/* Where there is no picture to show, the bars are as for one of a VGA's (D3). */
#define NO_PICTURE_WIDTH 640
#define NO_PICTURE_HEIGHT 400

/* The words are our own; Windows 95's are as long, two lines, a blank one, and one more (D3). */
static const char whole_only[] =
    "What this program draws in this display mode can be shown only on the whole screen.\n\n"
    "Press ALT+ENTER to see it there.";

static HWND pane;
/* The console's window, whose band and font list these stand for; 0 for none. */
static HWND twin;
static int font;
/* Whether the window has its frame now. */
static BOOL framed;
/* The pixel at the pane's top left corner. */
static int from_left;
static int from_top;
/* The pixel of the picture the host's program last had the mouse on. */
static int mouse_x = -1;
static int mouse_y = -1;

static void window_extent(int *width_out, int *height_out)
{
    if (picture_kind() == PictureDrawn) {
        picture_extent(width_out, height_out);
    } else {
        *width_out = NO_PICTURE_WIDTH;
        *height_out = NO_PICTURE_HEIGHT;
    }
}

static void say_whole_only(HDC dc, const RECT *client)
{
    RECT words = *client;
    int height;

    SelectObject(dc, GetStockObject(SYSTEM_FONT));
    height = DrawTextA(dc, whole_only, -1, &words, DT_CENTER | DT_WORDBREAK | DT_CALCRECT);
    words.left = client->left;
    words.right = client->right;
    words.top = (client->bottom - height) / 2;
    words.bottom = words.top + height;
    DrawTextA(dc, whole_only, -1, &words, DT_CENTER | DT_WORDBREAK);
}

static void paint(void)
{
    PAINTSTRUCT paint_info;
    HDC dc = BeginPaint(pane, &paint_info);
    RECT client;

    if (picture_kind() == PictureDrawn) {
        picture_paint(dc, -from_left, -from_top);
    } else {
        GetClientRect(pane, &client);
        FillRect(dc, &client, GetStockObject(WHITE_BRUSH));
        if (picture_kind() == PictureWholeOnly) {
            say_whole_only(dc, &client);
        }
    }
    EndPaint(pane, &paint_info);
}

static void scroll(int bar, UINT code)
{
    int *from = bar == SB_HORZ ? &from_left : &from_top;
    SCROLLINFO info;
    int most;
    int to;

    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    if (!GetScrollInfo(pane, bar, &info)) {
        return;
    }
    most = info.nMax + 1 - (int) info.nPage;
    switch (code) {
    case SB_LINEUP:
        to = info.nPos - LINE;
        break;
    case SB_LINEDOWN:
        to = info.nPos + LINE;
        break;
    case SB_PAGEUP:
        to = info.nPos - (int) info.nPage;
        break;
    case SB_PAGEDOWN:
        to = info.nPos + (int) info.nPage;
        break;
    case SB_THUMBPOSITION:
    case SB_THUMBTRACK:
        to = info.nTrackPos;
        break;
    case SB_TOP:
        to = 0;
        break;
    case SB_BOTTOM:
        to = most;
        break;
    default:
        return;
    }
    to = to < most ? to : most;
    to = to > 0 ? to : 0;
    if (to == *from) {
        return;
    }
    *from = to;
    info.fMask = SIF_POS;
    info.nPos = to;
    SetScrollInfo(pane, bar, &info, TRUE);
    InvalidateRect(pane, 0, FALSE);
    UpdateWindow(pane);
}

/*
 * The program has the mouse where the arrow is, and until its buttons are up
 * wherever that goes; but not while its console's window waits for a box.
 */
static void mouse_message(WPARAM wparam, LPARAM lparam)
{
    DWORD now = records_buttons_in(wparam);
    int x;
    int y;

    if (picture_kind() != PictureDrawn || console_box() != 0) {
        return;
    }
    picture_pixel((SHORT) LOWORD(lparam) + from_left, (SHORT) HIWORD(lparam) + from_top, &x, &y);
    if (now != 0 && records_buttons() == 0) {
        SetCapture(pane);
    } else if (now == 0 && records_buttons() != 0) {
        ReleaseCapture();
    }
    if (x != mouse_x || y != mouse_y || now != records_buttons()) {
        mouse_x = x;
        mouse_y = y;
        records_mouse(x, y, now, DOS_VIEW_PLACE);
    }
}

static LRESULT WINAPI pane_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_PAINT:
        paint();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_HSCROLL:
        scroll(SB_HORZ, LOWORD(wparam));
        return 0;
    case WM_VSCROLL:
        scroll(SB_VERT, LOWORD(wparam));
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        mouse_message(wparam, lparam);
        return 0;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

BOOL frame_create(HWND window, HINSTANCE instance, HWND console)
{
    WNDCLASSA class_info = {0};

    twin = console;
    class_info.lpfnWndProc = pane_procedure;
    class_info.hInstance = instance;
    class_info.hCursor = LoadCursorA(0, IDC_ARROW);
    class_info.lpszClassName = PANE_CLASS;
    if (RegisterClassA(&class_info) != 0) {
        pane = CreateWindowExA(WS_EX_CLIENTEDGE, PANE_CLASS, 0, WS_CHILD | WS_HSCROLL | WS_VSCROLL,
                               0, 0, 0, 0, window, 0, instance, 0);
    }
    console_bar_create(window, instance, 0);
    console_bar_show(window, FALSE);
    console_bar_menu(window);

    return pane != 0;
}

void frame_show(HWND window, BOOL show)
{
    HWND fonts = twin != 0 ? GetDlgItem(twin, CONSOLE_BAR_FONTS) : 0;
    BOOL band = TRUE;

    if (show && fonts != 0) {
        band = (GetWindowLongA(fonts, GWL_STYLE) & WS_VISIBLE) != 0;
        font = (int) SendMessageA(fonts, CB_GETCURSEL, 0, 0);
        SendMessageA(GetDlgItem(window, CONSOLE_BAR_FONTS), CB_SETCURSEL, (WPARAM) font, 0);
    }
    framed = show;
    console_bar_show(window, show && band);
    ShowWindow(pane, show ? SW_SHOW : SW_HIDE);
}

void frame_refresh(void)
{
    InvalidateRect(pane, 0, FALSE);
}

/* A bar for what @p size does not show of itself in @p seen; none when it shows it all. */
static void set_bar(int bar, int size, int seen, int *from)
{
    SCROLLINFO info;

    if (*from > size - seen) {
        *from = size - seen;
        frame_refresh();
    }
    info.cbSize = sizeof(info);
    info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    info.nMin = 0;
    info.nMax = size - 1;
    info.nPage = (UINT) seen;
    info.nPos = *from;
    info.nTrackPos = 0;
    SetScrollInfo(pane, bar, &info, TRUE);
}

static int seen_of(int size, int room)
{
    room = room < size ? room : size;

    return room > 0 ? room : 0;
}

/* The pane is as large as the window lets it be, and no larger than the picture. */
void frame_layout(HWND window)
{
    int top = console_bar_shown() ? CONSOLE_BAR_HEIGHT : 0;
    int bar_width = GetSystemMetrics(SM_CXVSCROLL);
    int bar_height = GetSystemMetrics(SM_CYHSCROLL);
    RECT client;
    BOOL down;
    BOOL across;
    int width;
    int height;
    int seen_width;
    int seen_height;

    GetClientRect(window, &client);
    client.right -= 2 * EDGE;
    client.bottom -= top + 2 * EDGE;
    window_extent(&width, &height);
    down = height > client.bottom;
    across = width > client.right - (down ? bar_width : 0);
    down = height > client.bottom - (across ? bar_height : 0);
    seen_width = seen_of(width, client.right - (down ? bar_width : 0));
    seen_height = seen_of(height, client.bottom - (across ? bar_height : 0));
    SetWindowPos(pane, 0, 0, top, seen_width + (down ? bar_width : 0) + 2 * EDGE,
                 seen_height + (across ? bar_height : 0) + 2 * EDGE,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    set_bar(SB_HORZ, width, seen_width, &from_left);
    set_bar(SB_VERT, height, seen_height, &from_top);
}

void frame_draw(void)
{
    HDC dc;

    if (picture_kind() == PictureDrawn) {
        dc = GetDC(pane);
        picture_draw(dc, -from_left, -from_top);
        ReleaseDC(pane, dc);
    }
}

/* The band shown or hidden, here and at the console's, the window growing or shrinking by it. */
static void toggle_band(HWND window)
{
    BOOL show = !console_bar_shown();
    RECT frame;

    if (twin != 0) {
        PostMessageA(twin, WM_SYSCOMMAND, CONSOLE_BAR_TOOLBAR, 0);
    }
    if (!framed) {
        return;
    }
    GetWindowRect(window, &frame);
    console_bar_show(window, show);
    if (!IsZoomed(window)) {
        SetWindowPos(window, 0, 0, 0, frame.right - frame.left,
                     frame.bottom - frame.top + (show ? CONSOLE_BAR_HEIGHT : -CONSOLE_BAR_HEIGHT),
                     SWP_NOMOVE | SWP_NOZORDER);
    }
    frame_layout(window);
    InvalidateRect(window, 0, TRUE);
}

/* A cell chosen for the console's text, which has it as from its own list. */
static void choose_font(HWND window, WPARAM wparam)
{
    int item = console_bar_command(window, wparam, font);
    HWND fonts = twin != 0 ? GetDlgItem(twin, CONSOLE_BAR_FONTS) : 0;

    if (item != CB_ERR && fonts != 0) {
        font = item;
        PostMessageA(fonts, CB_SETCURSEL, (WPARAM) item, 0);
        PostMessageA(twin, WM_COMMAND, CONSOLE_BAR_FONTS | (CBN_SELENDOK << 16), (LPARAM) fonts);
    }
}

static void paint_window(HWND window)
{
    PAINTSTRUCT paint_info;
    HDC dc = BeginPaint(window, &paint_info);

    console_bar_paint(window, dc, &paint_info.rcPaint);
    EndPaint(window, &paint_info);
}

BOOL frame_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam, LRESULT *answer_out)
{
    RECT client;

    *answer_out = 0;
    switch (message) {
    case WM_PAINT:
        if (framed) {
            paint_window(window);
        }
        return framed;
    case WM_ERASEBKGND:
        if (framed) {
            GetClientRect(window, &client);
            FillRect((HDC) wparam, &client, GetSysColorBrush(COLOR_3DFACE));
            *answer_out = TRUE;
        }
        return framed;
    case WM_SIZE:
        if (framed && !IsIconic(window)) {
            frame_layout(window);
        }
        return framed;
    case WM_MEASUREITEM:
        *answer_out = console_bar_measure_item((MEASUREITEMSTRUCT *) lparam);
        return *answer_out != 0;
    case WM_DRAWITEM:
        *answer_out = console_bar_draw_item((const DRAWITEMSTRUCT *) lparam);
        return *answer_out != 0;
    case WM_COMMAND:
        choose_font(window, wparam);
        return TRUE;
    case WM_SYSCOMMAND:
        if (wparam == CONSOLE_BAR_TOOLBAR) {
            toggle_band(window);
            return TRUE;
        }
        /* Properties opens nothing yet, as the console's (PROVISIONAL). */
        return wparam == CONSOLE_BAR_PROPERTIES;
    default:
        return FALSE;
    }
}
