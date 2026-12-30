/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's, KEYBOARD's and KERNEL's small calls that programs made with Visual
 * Basic name, each with an answer to hold: a class's words, a window's
 * children walked, its points and its update region, a posted message's time
 * and place, a task's own messages, keys, carets, cursors, text with tabs,
 * grayed text, an icon and a dialog made from memory, a menu tracked, whose
 * keys come from outside (tests/input_events/w16_small.script), and pointers
 * checked against their segments.
 */
#include "kit.h"

const char w16_name[] = "W16SMALL";

#define CHILD_FIRST 21
#define TASK_MESSAGE (WM_USER + 5)

static char text[32];
static char order[32];
static int walked;
static HINSTANCE instance;
static int menu_messages;

/* The headers give it no answer. */
int FAR PASCAL MapPoints(HWND from, HWND to, POINT FAR *points, UINT count);
#pragma aux MapPoints "MAPWINDOWPOINTS"

LRESULT FAR PASCAL __export W16SmallProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ENTERIDLE && wp == MSGF_MENU) {
        menu_messages++;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

BOOL FAR PASCAL __export W16SmallChild(HWND hwnd, LPARAM lp)
{
    order[walked++] = (char) ('a' + (int) GetWindowWord(hwnd, GWW_ID) - CHILD_FIRST);
    order[walked] = 0;

    return walked != (int) LOWORD(lp);
}

BOOL FAR PASCAL __export W16SmallGray(HDC hdc, LPARAM lp, int count)
{
    w16_line("gray_call");
    w16_dec("dc", hdc != NULL);
    w16_hex("data", (DWORD) lp, 8);
    w16_dec("count", count);
    w16_flush();
    TextOut(hdc, 0, 0, "XX", 2);

    return TRUE;
}

BOOL FAR PASCAL __export W16SmallDialog(HWND dialog, UINT msg, WPARAM wp, LPARAM lp)
{
    (void) wp;
    if (msg == WM_INITDIALOG) {
        w16_line("dialog_call");
        w16_hex("param", (DWORD) lp, 8);
        w16_dec("item", GetDlgItemText(dialog, 9, text, sizeof(text)));
        w16_text("text", text);
        GetWindowText(dialog, text, sizeof(text));
        w16_text("title", text);
        w16_flush();
        EndDialog(dialog, 7);
        return TRUE;
    }

    return FALSE;
}

static void class_words(HWND hwnd, HBRUSH brush, HCURSOR cursor, WNDPROC proc)
{
    w16_line("class");
    w16_hex("style", GetClassWord(hwnd, GCW_STYLE), 4);
    w16_dec("cls", GetClassWord(hwnd, GCW_CBCLSEXTRA));
    w16_dec("wnd", GetClassWord(hwnd, GCW_CBWNDEXTRA));
    w16_dec("brush", GetClassWord(hwnd, GCW_HBRBACKGROUND) == (WORD) brush);
    w16_dec("cursor", GetClassWord(hwnd, GCW_HCURSOR) == (WORD) cursor);
    w16_dec("icon", GetClassWord(hwnd, GCW_HICON));
    w16_dec("module", GetClassWord(hwnd, GCW_HMODULE) == (WORD) GetModuleHandle("W16SMALL"));
    w16_dec("proc", GetClassLong(hwnd, GCL_WNDPROC) == (LONG) proc);
    w16_hex("menu", GetClassLong(hwnd, GCL_MENUNAME), 8);
    w16_dec("extra", GetClassWord(hwnd, 0));
    w16_dec("bad", GetClassWord(0, GCW_STYLE));
    w16_flush();
}

static void children(HWND hwnd, HWND first)
{
    walked = 0;
    order[0] = 0;
    w16_line("children");
    w16_dec("answer", EnumChildWindows(hwnd, W16SmallChild, 0L));
    w16_text("order", order);
    walked = 0;
    order[0] = 0;
    w16_dec("stopped", EnumChildWindows(hwnd, W16SmallChild, 2L));
    w16_text("part", order);
    walked = 0;
    order[0] = 0;
    w16_dec("none", EnumChildWindows(first, W16SmallChild, 0L));
    w16_dec("walked", walked);
    w16_flush();
}

static void places(HWND hwnd)
{
    HRGN region = CreateRectRgn(0, 0, 0, 0);
    HRGN expected = CreateRectRgn(5, 6, 20, 30);
    RECT rc;
    POINT points[2];
    int answer;

    points[0].x = 1;
    points[0].y = 2;
    points[1].x = 3;
    points[1].y = -4;
    answer = MapPoints(hwnd, NULL, points, 2);
    w16_line("map");
    w16_dec("answer", answer);
    w16_dec("x0", points[0].x);
    w16_dec("y0", points[0].y);
    w16_dec("x1", points[1].x);
    w16_dec("y1", points[1].y);
    MapPoints(NULL, hwnd, points, 2);
    w16_dec("back_x", points[1].x);
    w16_dec("back_y", points[1].y);
    w16_flush();

    ValidateRect(hwnd, NULL);
    w16_line("update");
    w16_dec("none", GetUpdateRgn(hwnd, region, FALSE));
    SetRect(&rc, 5, 6, 20, 30);
    InvalidateRect(hwnd, &rc, FALSE);
    w16_dec("kind", GetUpdateRgn(hwnd, region, FALSE));
    w16_dec("differs", CombineRgn(region, region, expected, RGN_XOR) != NULLREGION);
    w16_flush();
    ValidateRect(hwnd, NULL);
    DeleteObject(expected);
    DeleteObject(region);
}

static void messages(HWND hwnd)
{
    MSG msg;
    POINT pt;

    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessage(&msg);
    }
    SetCursorPos(100, 120);
    PostMessage(hwnd, WM_USER, 0, 0L);
    GetMessage(&msg, hwnd, WM_USER, WM_USER);
    w16_line("posted");
    w16_dec("pos", GetMessagePos() == MAKELONG(msg.pt.x, msg.pt.y));
    w16_dec("time", GetMessageTime() == (LONG) msg.time);
    GetCursorPos(&pt);
    w16_dec("x", pt.x);
    w16_dec("y", pt.y);
    w16_flush();

    w16_line("task");
    w16_dec("own", GetWindowTask(hwnd) == GetCurrentTask());
    w16_dec("none", GetWindowTask(NULL) == NULL);
    w16_dec("posted", PostAppMessage(GetCurrentTask(), TASK_MESSAGE, 0x1234, 0x56789ABCL));
    GetMessage(&msg, NULL, TASK_MESSAGE, TASK_MESSAGE);
    w16_hex("hwnd", (WORD) msg.hwnd, 4);
    w16_hex("wparam", msg.wParam, 4);
    w16_hex("lparam", msg.lParam, 8);
    w16_flush();
}

static void keys(void)
{
    static BYTE state[256];
    BYTE was;

    w16_line("keys");
    GetKeyboardState(state);
    was = state['G'];
    state['G'] = 0x81;
    SetKeyboardState(state);
    w16_hex("state", (WORD) GetKeyState('G'), 4);
    state['G'] = 0;
    GetKeyboardState(state);
    w16_hex("read", state['G'], 2);
    state['G'] = was;
    SetKeyboardState(state);
    w16_hex("async", (WORD) GetAsyncKeyState('G'), 4);
    w16_hex("a", VkKeyScan('a'), 4);
    w16_hex("A", VkKeyScan('A'), 4);
    w16_hex("bang", VkKeyScan('!'), 4);
    w16_hex("none", VkKeyScan(0xE9), 4);
    w16_dec("page", GetKBCodePage());
    w16_flush();

    w16_line("alnum");
    w16_dec("a", IsCharAlphaNumeric('a') != 0);
    w16_dec("five", IsCharAlphaNumeric('5') != 0);
    w16_dec("under", IsCharAlphaNumeric('_') != 0);
    w16_dec("e_acute", IsCharAlphaNumeric((char) 0xE9) != 0);
    w16_flush();
}

static void pointers(HWND hwnd)
{
    HCURSOR wait = LoadCursor(NULL, IDC_WAIT);
    HCURSOR was = SetCursor(wait);
    UINT blink = GetCaretBlinkTime();
    POINT pt;
    RECT rc;

    w16_line("caret");
    CreateCaret(hwnd, NULL, 2, 10);
    SetCaretPos(7, 9);
    GetCaretPos(&pt);
    w16_dec("x", pt.x);
    w16_dec("y", pt.y);
    DestroyCaret();
    SetCaretBlinkTime(400);
    w16_dec("blink", GetCaretBlinkTime());
    SetCaretBlinkTime(blink);
    w16_dec("back", GetCaretBlinkTime() == blink);
    w16_dec("click", GetDoubleClickTime());
    w16_dec("cursor", GetCursor() == wait);
    SetCursor(was);
    w16_flush();

    SetRect(&rc, 40, 50, 60, 70);
    w16_line("clip");
    ClipCursor(&rc);
    SetCursorPos(0, 0);
    GetCursorPos(&pt);
    w16_dec("left", pt.x);
    w16_dec("top", pt.y);
    SetCursorPos(200, 200);
    GetCursorPos(&pt);
    w16_dec("right", pt.x);
    w16_dec("bottom", pt.y);
    ClipCursor(NULL);
    SetCursorPos(200, 210);
    GetCursorPos(&pt);
    w16_dec("free_x", pt.x);
    w16_dec("free_y", pt.y);
    w16_flush();
}

static int black(HDC hdc, int right, int bottom)
{
    int count = 0;
    int x;
    int y;

    for (y = 0; y < bottom; y++) {
        for (x = 0; x < right; x++) {
            count += GetPixel(hdc, x, y) == RGB(0, 0, 0);
        }
    }

    return count;
}

static void drawing(HWND hwnd)
{
    HDC screen = GetDC(hwnd);
    HDC hdc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 200, 40);
    HBITMAP was = SelectObject(hdc, bitmap);
    static BYTE and_bits[128];
    static BYTE xor_bits[128];
    int stops[2];
    HICON icon;
    int at;

    PatBlt(hdc, 0, 0, 200, 40, WHITENESS);
    SelectObject(hdc, GetStockObject(ANSI_VAR_FONT));
    stops[0] = 50;
    stops[1] = 90;
    w16_line("tabs");
    w16_hex("one", GetTabbedTextExtent(hdc, "ab\tcd\te", 7, 1, stops), 8);
    w16_hex("two", GetTabbedTextExtent(hdc, "ab\tcd\te", 7, 2, stops), 8);
    w16_hex("out", TabbedTextOut(hdc, 0, 0, "ab\tcd\te", 7, 2, stops, 0), 8);
    w16_hex("origin", TabbedTextOut(hdc, 10, 20, "ab\tcd", 5, 2, stops, 3), 8);
    w16_flush();

    PatBlt(hdc, 0, 0, 200, 40, WHITENESS);
    at = GrayString(hdc, GetStockObject(BLACK_BRUSH), W16SmallGray, 0x12345678L, 5, 4, 2, 12, 10);
    w16_line("gray");
    w16_dec("answer", at);
    w16_dec("dots", black(hdc, 40, 20));
    w16_dec("outside", black(hdc, 4, 20) + black(hdc, 40, 2));
    w16_flush();

    for (at = 0; at < 128; at++) {
        and_bits[at] = at < 64 ? 0x00 : 0xFF;
        xor_bits[at] = (at & 3) < 2 ? 0xFF : 0x00;
    }
    icon = CreateIcon(instance, 32, 32, 1, 1, and_bits, xor_bits);
    PatBlt(hdc, 0, 0, 200, 40, WHITENESS);
    PatBlt(hdc, 0, 0, 200, 18, BLACKNESS);
    w16_line("icon");
    w16_dec("made", icon != NULL);
    w16_dec("drawn", DrawIcon(hdc, 0, 0, icon));
    w16_hex("white", GetPixel(hdc, 3, 3), 6);
    w16_hex("black", GetPixel(hdc, 20, 3), 6);
    w16_hex("turned", GetPixel(hdc, 3, 17), 6);
    w16_hex("kept", GetPixel(hdc, 20, 17), 6);
    w16_hex("turned2", GetPixel(hdc, 3, 20), 6);
    w16_hex("kept2", GetPixel(hdc, 20, 20), 6);
    w16_dec("gone", DestroyIcon(icon));
    w16_flush();

    SelectObject(hdc, was);
    DeleteObject(bitmap);
    DeleteDC(hdc);
    ReleaseDC(hwnd, screen);
}

/* A dialog template of Windows 3.x with one static control, in words of an odd-sized byte stream. */
static HGLOBAL dialog_block(void)
{
    static const BYTE bytes[] = {
        0, 0, 0xC8, 0x90, 1, 10, 0, 10, 0, 80, 0, 40, 0,     /* style, one item, place */
        0, 0, 'S', 'm', 'a', 'l', 'l', 0,                    /* no menu, class; the title */
        5, 0, 5, 0, 40, 0, 10, 0, 9, 0, 0, 0, 0, 0x50,       /* the item: place, id, style */
        0x82, 'i', 't', 'e', 'm', 0, 0};                     /* STATIC, its text, no data */
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, sizeof(bytes));
    LPBYTE to = (LPBYTE) GlobalLock(block);
    int at;

    for (at = 0; at < sizeof(bytes); at++) {
        to[at] = bytes[at];
    }
    GlobalUnlock(block);

    return block;
}

static void modal(HWND hwnd)
{
    HGLOBAL block = dialog_block();
    HMENU popup = CreatePopupMenu();
    MSG msg;
    int answer;

    answer = DialogBoxIndirectParam(instance, block, hwnd, W16SmallDialog, 0x00C0FFEEL);
    w16_line("dialog");
    w16_dec("answer", answer);
    w16_dec("freed", GlobalFree(block) == NULL);
    w16_flush();

    AppendMenu(popup, MF_STRING, 31, "One");
    AppendMenu(popup, MF_STRING, 32, "Two");
    ShowWindow(hwnd, SW_SHOWNORMAL);
    SetActiveWindow(hwnd);
    SetFocus(hwnd);
    answer = TrackPopupMenu(popup, 0, 60, 60, 0, hwnd, NULL);
    w16_line("track");
    w16_dec("answer", answer != 0);
    w16_dec("idle", menu_messages > 0);
    w16_dec("command", PeekMessage(&msg, hwnd, WM_COMMAND, WM_COMMAND, PM_REMOVE));
    w16_dec("id", msg.wParam);
    w16_flush();
    DestroyMenu(popup);
}

static void checks(void)
{
    HGLOBAL block = GlobalAlloc(GMEM_FIXED, 64);
    LPSTR at = (LPSTR) GlobalLock(block);
    DWORD size = GlobalSize(block);
    LPSTR code = (LPSTR) checks;

    w16_line("read");
    w16_dec("all", IsBadReadPtr(at, (UINT) size));
    w16_dec("past", IsBadReadPtr(at, (UINT) size + 1));
    w16_dec("last", IsBadReadPtr(at + size - 1, 1));
    w16_dec("beyond", IsBadReadPtr(at + size, 1));
    w16_dec("beyond_0", IsBadReadPtr(at + size, 0));
    w16_dec("null", IsBadReadPtr(NULL, 1));
    w16_dec("null_0", IsBadReadPtr(NULL, 0));
    w16_dec("code", IsBadReadPtr(code, 1));
    w16_flush();
    w16_line("write");
    w16_dec("all", IsBadWritePtr(at, (UINT) size));
    w16_dec("past", IsBadWritePtr(at, (UINT) size + 1));
    w16_dec("null", IsBadWritePtr(NULL, 1));
    w16_dec("code", IsBadWritePtr(code, 1));
    w16_flush();
    w16_line("code");
    w16_dec("code", IsBadCodePtr((FARPROC) code));
    w16_dec("data", IsBadCodePtr((FARPROC) at));
    w16_dec("null", IsBadCodePtr(NULL));
    w16_flush();
    GlobalFree(block);
}

int w16_main(void)
{
    WNDCLASS wc = {0};
    HWND hwnd;
    HWND first;

    instance = (HINSTANCE) w16_init[5];
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = W16SmallProc;
    wc.cbClsExtra = 4;
    wc.cbWndExtra = 6;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(NULL, IDC_CROSS);
    wc.hbrBackground = GetStockObject(LTGRAY_BRUSH);
    wc.lpszClassName = "W16Small";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16Small", "Small", WS_POPUP, 10, 20, 200, 150, NULL, NULL, instance, NULL);
    first = CreateWindow("STATIC", "", WS_CHILD, 0, 0, 50, 50, hwnd, CHILD_FIRST, instance, NULL);
    CreateWindow("STATIC", "", WS_CHILD, 0, 0, 9, 9, first, CHILD_FIRST + 1, instance, NULL);
    CreateWindow("STATIC", "", WS_CHILD, 60, 0, 50, 50, hwnd, CHILD_FIRST + 2, instance, NULL);

    class_words(hwnd, wc.hbrBackground, wc.hCursor, W16SmallProc);
    children(hwnd, first);
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    UpdateWindow(hwnd);
    places(hwnd);
    messages(hwnd);
    keys();
    pointers(hwnd);
    drawing(hwnd);
    modal(hwnd);
    checks();
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
