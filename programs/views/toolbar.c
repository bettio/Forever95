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
 * ToolbarWindow32 as a folder window shows it (run 11's SHOTSW5, SHOTSW14,
 * pictures W22-W30): 28 high, an etched divider along its top outside its
 * client unless CCS_NODIVIDER, so that a point COMCTL32's TB_GETITEMRECT
 * gives lands 2 lower (SHOTSW14's pointer at 145, the window at 130), and
 * buttons 23x22 at client y 2 to 24, each a raised face
 * with its 16x16 picture, a separator as wide as its iBitmap says (8 when 0),
 * so that Explorer's twenty entries take 539. A child of the program's, the
 * address box, sits in the first separator's place. A grayed button's picture
 * goes down twice, white a pixel down and right, then in shadow; a checked
 * one is sunken and dithered, as the console window's toolbar draws them
 * (K01). A click tells the parent WM_COMMAND with the button's command. Its
 * tips are asked of the parent with TTN_NEEDTEXTA and shown 17 high, the text
 * and 6 wide, at the pointer and 18 below it, pulled in to end at 639
 * (SW14:32-154), half a second after the pointer rests on a button, and a
 * tenth of one once a tip has shown, until the pointer leaves the toolbar
 * (SHOTSW14: each button's tip read a tick after the pointer came, the
 * separators' none). A window of its own made a tool, the address box, has
 * its tip centred under it (SHOTSW14 b00). It answers
 * COMCTL32's TB_ messages, a probe's pointers into the shared mapping
 * included.
 */

#include "views.h"

#define CCS_TOP_STYLE 0x00000001UL
#define CCS_NODIVIDER_STYLE 0x00000040UL
#define DIVIDER_HEIGHT 2
#define WM_NCCALCSIZE 0x0083U
#define WM_NCPAINT 0x0085U
#define WS_EX_TOOLWINDOW_STYLE 0x00000080UL
#define TOOLBAR_BUTTONS 32
#define WINDOW_TOOLBAR_STATE 0
#define TOOLBAR_HEIGHT 28
#define BUTTON_TOP 2
#define BUTTON_WIDTH 23
#define BUTTON_HEIGHT 22
#define SEPARATOR_WIDTH 8
#define PICTURE_SIZE 16
#define FACE_INSET 2
#define FACE_WIDTH (BUTTON_WIDTH - 2 * FACE_INSET)
#define FACE_HEIGHT (BUTTON_HEIGHT - 2 * FACE_INSET)
/* The strip's own face and white, which a grayed or checked button treats apart. */
#define PICTURE_FACE 0xC0C0C0UL
#define PICTURE_WHITE 0xFFFFFFUL
/* How long the pointer rests on a button before its tip shows, and the tip below it. */
#define TIP_DELAY_MS 500
#define TIP_RESHOW_MS 100
/* What the pointer rests on when it is the window made a tool, not a button. */
#define RESTING_CHILD (-2)
#define TIP_TIMER 1
#define TIP_POLL_MS 100
#define TIP_BELOW 18

#define WM_CREATE 0x0001U
#define WM_ERASEBKGND 0x0014U
#define WM_MOUSEMOVE 0x0200U
#define WM_LBUTTONUP 0x0202U
#define WM_CAPTURECHANGED 0x0215U
#define WS_CLIPSIBLINGS 0x04000000UL
#define COLOR_3DFACE 15
#define COLOR_3DSHADOW 16
#define COLOR_3DHILIGHT 20
#define DIB_RGB_COLORS 0U
#define BI_RGB 0UL

typedef struct
{
    int bitmap;
    int command;
    BYTE state;
    BYTE style;
    DWORD data;
    int string;
} ToolbarButton;

typedef struct
{
    HWND window;
    HWND tip;
    int count;
    ToolbarButton buttons[TOOLBAR_BUTTONS];
    /* The strip's pictures, 0x00RRGGBB, top row first, and how many it holds. */
    DWORD *pictures;
    int pictures_count;
    /* The button pressed and still under the pointer, and the one the pointer rests on. */
    int pressed;
    BOOL press_inside;
    int resting;
    DWORD rested_at;
    BOOL tip_shown;
    /* A tip has shown since the pointer came into the toolbar: the next comes sooner. */
    BOOL reshowing;
    /* The window made a tool, and its procedure before the toolbar listened to it. */
    HWND child_tool;
    WNDPROC child_procedure;
} Toolbar;

static Toolbar *toolbar_of(HWND window)
{
    Toolbar *toolbar = (Toolbar *) GetWindowLongA(window, WINDOW_TOOLBAR_STATE);

    return toolbar != 0 && toolbar->window == window ? toolbar : 0;
}

static int item_width(const ToolbarButton *button)
{
    if ((button->style & TBSTYLE_SEP) != 0) {
        return button->bitmap > 0 ? button->bitmap : SEPARATOR_WIDTH;
    }

    return BUTTON_WIDTH;
}

static RECT item_rect(const Toolbar *toolbar, int index)
{
    RECT rect = {0, BUTTON_TOP, 0, BUTTON_TOP + BUTTON_HEIGHT};

    for (int at = 0; at < index; at++) {
        rect.left += item_width(&toolbar->buttons[at]);
    }
    rect.right = rect.left + item_width(&toolbar->buttons[index]);

    return rect;
}

static int item_at(const Toolbar *toolbar, int x, int y)
{
    for (int index = 0; index < toolbar->count; index++) {
        RECT rect = item_rect(toolbar, index);

        if (x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom &&
            (toolbar->buttons[index].style & TBSTYLE_SEP) == 0) {
            return index;
        }
    }

    return -1;
}

static int index_of(const Toolbar *toolbar, int command)
{
    for (int index = 0; index < toolbar->count; index++) {
        if ((toolbar->buttons[index].style & TBSTYLE_SEP) == 0 &&
            toolbar->buttons[index].command == command) {
            return index;
        }
    }

    return -1;
}

/* The strip, a 4-bit or 8-bit DIB as a resource compiler keeps a BITMAP. */
static void read_pictures(Toolbar *toolbar, HINSTANCE instance, UINT strip)
{
    HANDLE found = strip != 0 ? FindResourceA(instance, MAKEINTRESOURCEA(strip), RT_BITMAP) : 0;
    const BITMAPINFOHEADER *header =
        found != 0 ? (const BITMAPINFOHEADER *) LockResource(LoadResource(instance, found)) : 0;

    if (header == 0 || header->biCompression != BI_RGB ||
        (header->biBitCount != 4 && header->biBitCount != 8) || header->biHeight < PICTURE_SIZE) {
        return;
    }

    int count = (int) header->biWidth / PICTURE_SIZE;
    const RGBQUAD *colors = (const RGBQUAD *) ((const BYTE *) header + header->biSize);
    DWORD used = header->biClrUsed != 0 ? header->biClrUsed : 1UL << header->biBitCount;
    const BYTE *bits = (const BYTE *) (colors + used);
    DWORD stride = ((DWORD) header->biWidth * header->biBitCount + 31) / 32 * 4;
    int width = count * PICTURE_SIZE;

    toolbar->pictures = HeapAlloc(GetProcessHeap(), 0, (DWORD) (width * PICTURE_SIZE) * 4);
    if (toolbar->pictures == 0) {
        return;
    }
    toolbar->pictures_count = count;
    for (int y = 0; y < PICTURE_SIZE; y++) {
        const BYTE *row = bits + (DWORD) (header->biHeight - 1 - y) * stride;

        for (int x = 0; x < width; x++) {
            BYTE index = header->biBitCount == 8
                             ? row[x]
                             : (BYTE) ((row[x / 2] >> (x % 2 != 0 ? 0 : 4)) & 0x0F);
            const RGBQUAD *color = &colors[index < used ? index : 0];

            toolbar->pictures[y * width + x] = ((DWORD) color->rgbRed << 16) |
                                               ((DWORD) color->rgbGreen << 8) | color->rgbBlue;
        }
    }
}

static DWORD pixel_of(int index)
{
    DWORD color = GetSysColor(index);

    return ((color & 0xFF) << 16) | (color & 0xFF00) | ((color >> 16) & 0xFF);
}

static void draw_face(const Toolbar *toolbar, HDC dc, RECT rect, const ToolbarButton *button,
                      DWORD *face_pixels)
{
    static const BITMAPINFOHEADER face_info = {
        sizeof(BITMAPINFOHEADER), FACE_WIDTH, FACE_HEIGHT, 1, 32, BI_RGB, 0, 0, 0, 0, 0,
    };
    BOOL down = (button->state & (TBSTATE_CHECKED | TBSTATE_PRESSED)) != 0;
    BOOL grayed = (button->state & TBSTATE_ENABLED) == 0;
    DWORD face = pixel_of(COLOR_3DFACE);
    DWORD white = pixel_of(COLOR_3DHILIGHT);
    DWORD shadow = pixel_of(COLOR_3DSHADOW);
    int left = rect.left + FACE_INSET;
    int top = rect.top + FACE_INSET;
    int inset = down ? 2 : 1;
    int width = toolbar->pictures_count * PICTURE_SIZE;

    for (int y = 0; y < FACE_HEIGHT; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            BOOL dither = (button->state & TBSTATE_CHECKED) != 0 && (left + x + top + y) % 2 != 0;

            face_pixels[(FACE_HEIGHT - 1 - y) * FACE_WIDTH + x] = dither ? white : face;
        }
    }
    for (int pass = 0; toolbar->pictures != 0 && button->bitmap >= 0 &&
                       button->bitmap < toolbar->pictures_count && pass < (grayed ? 2 : 1);
         pass++) {
        for (int y = 0; y < PICTURE_SIZE; y++) {
            for (int x = 0; x < PICTURE_SIZE; x++) {
                DWORD color = toolbar->pictures[y * width + button->bitmap * PICTURE_SIZE + x];
                BOOL ink = color != PICTURE_FACE && color != PICTURE_WHITE;
                int at_x = inset + x + (grayed ? 1 - pass : 0);
                int at_y = inset + y + (grayed ? 1 - pass : 0);

                if (at_x >= FACE_WIDTH || at_y >= FACE_HEIGHT ||
                    (grayed && !ink) || (!grayed && color == PICTURE_FACE)) {
                    continue;
                }
                face_pixels[(FACE_HEIGHT - 1 - at_y) * FACE_WIDTH + at_x] =
                    grayed ? (pass == 0 ? white : shadow) : color;
            }
        }
    }
    SetDIBitsToDevice(dc, left, top, FACE_WIDTH, FACE_HEIGHT, 0, 0, 0, FACE_HEIGHT, face_pixels,
                      (const BITMAPINFO *) &face_info, DIB_RGB_COLORS);
}

static void paint(Toolbar *toolbar)
{
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(toolbar->window, &paint);
    RECT client;
    DWORD *face_pixels = HeapAlloc(GetProcessHeap(), 0, FACE_WIDTH * FACE_HEIGHT * 4);

    GetClientRect(toolbar->window, &client);
    FillRect(dc, &client, GetSysColorBrush(COLOR_3DFACE));
    for (int index = 0; face_pixels != 0 && index < toolbar->count; index++) {
        const ToolbarButton *button = &toolbar->buttons[index];
        RECT rect = item_rect(toolbar, index);

        if ((button->style & TBSTYLE_SEP) != 0 || (button->state & TBSTATE_HIDDEN) != 0) {
            continue;
        }
        DrawEdge(dc, &rect,
                 (button->state & (TBSTATE_CHECKED | TBSTATE_PRESSED)) != 0 ? EDGE_SUNKEN
                                                                            : EDGE_RAISED,
                 BF_RECT | BF_SOFT);
        draw_face(toolbar, dc, rect, button, face_pixels);
    }
    if (face_pixels != 0) {
        HeapFree(GetProcessHeap(), 0, face_pixels);
    }
    EndPaint(toolbar->window, &paint);
}

static void redraw(Toolbar *toolbar, int index)
{
    RECT rect = item_rect(toolbar, index);

    InvalidateRect(toolbar->window, &rect, TRUE);
}

/* The tip of the button the pointer rests on, asked of the parent. */
static void show_tip(Toolbar *toolbar)
{
    NMTTDISPINFOA info;
    POINT pointer;
    char *fill = (char *) &info;

    if (toolbar->resting == -1 || toolbar->tip == 0) {
        return;
    }
    for (unsigned index = 0; index < sizeof(info); index++) {
        fill[index] = 0;
    }
    info.hdr.hwndFrom = toolbar->window;
    info.hdr.code = TTN_NEEDTEXTA;
    info.lpszText = info.szText;
    if (toolbar->resting == RESTING_CHILD) {
        info.hdr.idFrom = (UINT) toolbar->child_tool;
        info.uFlags = TTF_IDISHWND;
    } else {
        info.hdr.idFrom = (UINT) toolbar->buttons[toolbar->resting].command;
    }
    SendMessageA(GetParent(toolbar->window), WM_NOTIFY, info.hdr.idFrom, (LPARAM) &info);
    if (info.lpszText == 0 || info.lpszText[0] == '\0') {
        return;
    }
    if (toolbar->resting == RESTING_CHILD) {
        RECT tool;

        GetWindowRect(toolbar->child_tool, &tool);
        tips_show_centred(toolbar->tip, info.lpszText, (tool.left + tool.right) / 2, tool.bottom);
    } else {
        GetCursorPos(&pointer);
        tips_show_below(toolbar->tip, info.lpszText, pointer.x, pointer.y + TIP_BELOW);
    }
    toolbar->tip_shown = TRUE;
    toolbar->reshowing = TRUE;
}

static void rest_on(Toolbar *toolbar, int index)
{
    if (index == toolbar->resting) {
        return;
    }
    toolbar->resting = index;
    toolbar->rested_at = GetTickCount();
    if (toolbar->tip_shown) {
        tips_hide(toolbar->tip);
        toolbar->tip_shown = FALSE;
    }
    /* The pointer is watched while it rests on a tool, or until it leaves after a tip. */
    if (index != -1 || toolbar->reshowing) {
        SetTimer(toolbar->window, TIP_TIMER, TIP_POLL_MS, 0);
    } else {
        KillTimer(toolbar->window, TIP_TIMER);
    }
}

/* What the pointer is on, in the toolbar's client: the window made a tool, a button, or -1. */
static int tool_at(Toolbar *toolbar, POINT pointer)
{
    if (toolbar->child_tool != 0 && IsWindowVisible(toolbar->child_tool)) {
        RECT tool;
        POINT on = pointer;

        ClientToScreen(toolbar->window, &on);
        GetWindowRect(toolbar->child_tool, &tool);
        if (on.x >= tool.left && on.x < tool.right && on.y >= tool.top && on.y < tool.bottom) {
            return RESTING_CHILD;
        }
    }

    return item_at(toolbar, pointer.x, pointer.y);
}

/* The window made a tool tells the toolbar where the pointer is, then goes on as it would. */
static LRESULT WINAPI child_tool_procedure(HWND child, UINT msg, WPARAM wparam, LPARAM lparam)
{
    Toolbar *toolbar = toolbar_of(GetParent(child));
    WNDPROC original = toolbar != 0 ? toolbar->child_procedure : 0;

    if (original == 0) {
        return DefWindowProcA(child, msg, wparam, lparam);
    }
    if (msg == WM_MOUSEMOVE && toolbar->pressed < 0) {
        rest_on(toolbar, RESTING_CHILD);
    } else if (msg == WM_LBUTTONDOWN) {
        rest_on(toolbar, -1);
    }

    return CallWindowProcA(original, child, msg, wparam, lparam);
}

void toolbar_tip_child(HWND window, HWND child)
{
    Toolbar *toolbar = toolbar_of(window);

    if (toolbar == 0 || child == 0 || toolbar->child_tool != 0) {
        return;
    }
    toolbar->child_tool = child;
    toolbar->child_procedure = (WNDPROC) GetWindowLongA(child, GWL_WNDPROC);
    SetWindowLongA(child, GWL_WNDPROC, (LONG) child_tool_procedure);
}

static void press(Toolbar *toolbar, int x, int y)
{
    int index = item_at(toolbar, x, y);

    rest_on(toolbar, -1);
    if (index < 0 || (toolbar->buttons[index].state & TBSTATE_ENABLED) == 0) {
        return;
    }
    toolbar->pressed = index;
    toolbar->press_inside = TRUE;
    toolbar->buttons[index].state |= TBSTATE_PRESSED;
    SetCapture(toolbar->window);
    redraw(toolbar, index);
}

static void release(Toolbar *toolbar, int x, int y)
{
    int index = toolbar->pressed;

    if (index < 0) {
        return;
    }
    toolbar->pressed = -1;
    toolbar->buttons[index].state &= (BYTE) ~TBSTATE_PRESSED;
    ReleaseCapture();
    redraw(toolbar, index);
    if (item_at(toolbar, x, y) == index) {
        ToolbarButton *button = &toolbar->buttons[index];

        if ((button->style & TBSTYLE_CHECK) != 0) {
            button->state ^= TBSTATE_CHECKED;
        }
        SendMessageA(GetParent(toolbar->window), WM_COMMAND, (WPARAM) (DWORD) button->command,
                     (LPARAM) toolbar->window);
    }
}

static LRESULT button_message(Toolbar *toolbar, UINT msg, WPARAM wparam, LPARAM lparam)
{
    int index = (msg == TB_GETBUTTON || msg == TB_GETITEMRECT) ? (int) wparam
                                                                : index_of(toolbar, (int) wparam);

    if (index < 0 || index >= toolbar->count) {
        return msg == TB_GETSTATE ? -1 : FALSE;
    }

    ToolbarButton *button = &toolbar->buttons[index];

    switch (msg) {
    case TB_GETBUTTON: {
        TBBUTTON *out = (TBBUTTON *) lparam;

        if (out == 0) {
            return FALSE;
        }
        out->iBitmap = button->bitmap;
        out->idCommand = button->command;
        out->fsState = button->state;
        out->fsStyle = button->style;
        out->bReserved[0] = 0;
        out->bReserved[1] = 0;
        out->dwData = button->data;
        out->iString = button->string;
        return TRUE;
    }
    case TB_GETITEMRECT: {
        RECT *out = (RECT *) lparam;
        RECT rect = item_rect(toolbar, index);

        if (out == 0) {
            return FALSE;
        }
        out->left = rect.left;
        out->top = rect.top;
        out->right = rect.right;
        out->bottom = rect.bottom;
        return TRUE;
    }
    case TB_CHECKBUTTON:
        button->state = (BYTE) (lparam != 0 ? button->state | TBSTATE_CHECKED
                                            : button->state & ~TBSTATE_CHECKED);
        redraw(toolbar, index);
        return TRUE;
    case TB_ENABLEBUTTON:
        button->state = (BYTE) (lparam != 0 ? button->state | TBSTATE_ENABLED
                                            : button->state & ~TBSTATE_ENABLED);
        redraw(toolbar, index);
        return TRUE;
    case TB_ISBUTTONCHECKED:
        return (button->state & TBSTATE_CHECKED) != 0;
    case TB_ISBUTTONENABLED:
        return (button->state & TBSTATE_ENABLED) != 0;
    case TB_GETSTATE:
        return button->state;
    case TB_SETSTATE:
        button->state = (BYTE) lparam;
        redraw(toolbar, index);
        return TRUE;
    case TB_COMMANDTOINDEX:
        return index;
    default:
        return FALSE;
    }
}

/* The divider: a line in shadow, then one in white, as EDGE_ETCHED draws a top. */
static void paint_divider(HWND window)
{
    HDC dc = GetWindowDC(window);
    RECT whole;
    RECT line;

    if (dc == 0) {
        return;
    }
    GetWindowRect(window, &whole);
    line.left = 0;
    line.right = whole.right - whole.left;
    line.top = 0;
    line.bottom = 1;
    FillRect(dc, &line, GetSysColorBrush(COLOR_3DSHADOW));
    line.top = 1;
    line.bottom = DIVIDER_HEIGHT;
    FillRect(dc, &line, GetSysColorBrush(COLOR_3DHILIGHT));
    ReleaseDC(window, dc);
}

static LRESULT WINAPI toolbar_procedure(HWND window, UINT msg, WPARAM wparam, LPARAM lparam)
{
    Toolbar *toolbar = toolbar_of(window);
    int x = (short) (lparam & 0xFFFF);
    int y = (short) ((lparam >> 16) & 0xFFFF);
    BOOL divided = (GetWindowLongA(window, -16) & CCS_NODIVIDER_STYLE) == 0;

    /* Asked before WM_CREATE, so answered whatever the state. */
    if (msg == WM_NCCALCSIZE) {
        LRESULT result = DefWindowProcA(window, msg, wparam, lparam);

        if (divided) {
            ((RECT *) lparam)->top += DIVIDER_HEIGHT;
        }
        return result;
    }
    if (msg == WM_NCPAINT) {
        LRESULT result = DefWindowProcA(window, msg, wparam, lparam);

        if (divided) {
            paint_divider(window);
        }
        return result;
    }

    if (msg == WM_CREATE) {
        Toolbar *made = HeapAlloc(GetProcessHeap(), 0, sizeof(Toolbar));
        char *fill = (char *) made;

        if (made == 0) {
            return -1;
        }
        for (unsigned index = 0; index < sizeof(Toolbar); index++) {
            fill[index] = 0;
        }
        made->window = window;
        made->pressed = -1;
        made->resting = -1;
        SetWindowLongA(window, WINDOW_TOOLBAR_STATE, (LONG) made);
        if ((GetWindowLongA(window, -16) & TBSTYLE_TOOLTIPS) != 0) {
            made->tip = tips_make((HINSTANCE) GetWindowLongA(window, -6), GetParent(window));
        }
        return 0;
    }
    if (toolbar == 0) {
        return DefWindowProcA(window, msg, wparam, lparam);
    }

    switch (msg) {
    case WM_DESTROY:
        /* Its children go after it: the tool gets its own procedure back for its last messages. */
        if (toolbar->child_tool != 0) {
            SetWindowLongA(toolbar->child_tool, GWL_WNDPROC, (LONG) toolbar->child_procedure);
        }
        if (toolbar->tip != 0) {
            DestroyWindow(toolbar->tip);
        }
        if (toolbar->pictures != 0) {
            HeapFree(GetProcessHeap(), 0, toolbar->pictures);
        }
        SetWindowLongA(window, WINDOW_TOOLBAR_STATE, 0);
        HeapFree(GetProcessHeap(), 0, toolbar);
        return 0;
    case WM_PAINT:
        paint(toolbar);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_LBUTTONDOWN:
        press(toolbar, x, y);
        return 0;
    case WM_LBUTTONUP:
        release(toolbar, x, y);
        return 0;
    case WM_MOUSEMOVE:
        if (toolbar->pressed < 0) {
            rest_on(toolbar, item_at(toolbar, x, y));
        }
        return 0;
    case WM_TIMER: {
        POINT pointer;
        RECT client;

        GetCursorPos(&pointer);
        ScreenToClient(window, &pointer);
        GetClientRect(window, &client);
        if (pointer.x < 0 || pointer.y < 0 || pointer.x >= client.right ||
            pointer.y >= client.bottom) {
            toolbar->reshowing = FALSE;
            rest_on(toolbar, -1);
            KillTimer(window, TIP_TIMER);
            return 0;
        }
        rest_on(toolbar, tool_at(toolbar, pointer));
        if (toolbar->resting != -1 && !toolbar->tip_shown &&
            GetTickCount() - toolbar->rested_at >=
                (DWORD) (toolbar->reshowing ? TIP_RESHOW_MS : TIP_DELAY_MS)) {
            show_tip(toolbar);
        }
        return 0;
    }
    case TB_BUTTONCOUNT:
        return toolbar->count;
    case TB_ADDBUTTONSA: {
        const TBBUTTON *added = (const TBBUTTON *) lparam;

        for (WPARAM index = 0; added != 0 && index < wparam && toolbar->count < TOOLBAR_BUTTONS;
             index++) {
            ToolbarButton *button = &toolbar->buttons[toolbar->count++];

            button->bitmap = added[index].iBitmap;
            button->command = added[index].idCommand;
            button->state = added[index].fsState;
            button->style = added[index].fsStyle;
            button->data = added[index].dwData;
            button->string = added[index].iString;
        }
        InvalidateRect(window, 0, TRUE);
        return TRUE;
    }
    case WM_COMMAND:
    case WM_DRAWITEM:
    case WM_MEASUREITEM:
        /* A child's, as the address box's, goes on to the toolbar's parent, as COMCTL32's does. */
        return SendMessageA(GetParent(window), msg, wparam, lparam);
    case TB_GETTOOLTIPS:
        return (LRESULT) toolbar->tip;
    case TB_AUTOSIZE: {
        RECT parent;

        GetClientRect(GetParent(window), &parent);
        MoveWindow(window, 0, 0, parent.right, TOOLBAR_HEIGHT, TRUE);
        return 0;
    }
    case TB_GETBUTTON:
    case TB_GETITEMRECT:
    case TB_CHECKBUTTON:
    case TB_ENABLEBUTTON:
    case TB_ISBUTTONCHECKED:
    case TB_ISBUTTONENABLED:
    case TB_GETSTATE:
    case TB_SETSTATE:
    case TB_COMMANDTOINDEX:
        return button_message(toolbar, msg, wparam, lparam);
    default:
        return DefWindowProcA(window, msg, wparam, lparam);
    }
}

BOOL views_register_toolbar(HINSTANCE instance)
{
    WNDCLASSA toolbar_class;
    char *fill = (char *) &toolbar_class;

    for (unsigned index = 0; index < sizeof(toolbar_class); index++) {
        fill[index] = 0;
    }
    toolbar_class.lpfnWndProc = toolbar_procedure;
    toolbar_class.cbWndExtra = 4;
    toolbar_class.hInstance = instance;
    toolbar_class.hCursor = LoadCursorA(0, IDC_ARROW);
    toolbar_class.lpszClassName = "ToolbarWindow32";

    return RegisterClassA(&toolbar_class) != 0;
}

HWND toolbar_make(HWND parent, UINT id, HINSTANCE instance, UINT strip)
{
    RECT client;
    HWND window;

    GetClientRect(parent, &client);
    /* Explorer's toolbar: CCS_TOP and a tool window's (run 11's SHOTS shotcs: 0x44000101, 0x80). */
    window = CreateWindowExA(WS_EX_TOOLWINDOW_STYLE, "ToolbarWindow32", "",
                             WS_CHILD | WS_CLIPSIBLINGS | TBSTYLE_TOOLTIPS | CCS_TOP_STYLE, 0, 0,
                             client.right, TOOLBAR_HEIGHT, parent, (HMENU) (DWORD) id, instance, 0);
    if (window != 0) {
        read_pictures(toolbar_of(window), instance, strip);
    }

    return window;
}

void toolbar_take_pictures(HWND window, HINSTANCE instance, UINT strip)
{
    Toolbar *toolbar = toolbar_of(window);

    if (toolbar != 0) {
        read_pictures(toolbar, instance, strip);
    }
}

int toolbar_height(void)
{
    return TOOLBAR_HEIGHT;
}
