/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The calls the corpus of 16-bit programs makes most, past those of a
 * window's life: USER's global atoms, properties, scroll bars, a menu made
 * item by item, the system menu, AdjustWindowRect, carets; GDI's PatBlt,
 * shapes, clips, map modes, StretchBlt, fonts and brushes made from their
 * parts and read back, MulDiv, alignment and the default palette.
 */
#include "kit.h"

const char w16_name[] = "W16MORE";

static char text[32];

LRESULT FAR PASCAL __export W16MoreProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void user(HWND hwnd)
{
    ATOM atom = GlobalAddAtom("W16More");
    HMENU bar = CreateMenu();
    HMENU popup = CreatePopupMenu();
    RECT rc;
    POINT pt;
    int low = -1;
    int high = -1;

    w16_line("atoms");
    w16_dec("string_atom", atom >= 0xC000);
    w16_dec("found", GlobalFindAtom("W16More") == atom);
    w16_dec("name_length", GlobalGetAtomName(atom, text, sizeof(text)));
    w16_text("name", text);
    w16_dec("deleted", GlobalDeleteAtom(atom));
    w16_flush();

    w16_line("props");
    w16_dec("set", SetProp(hwnd, "W16Prop", (HANDLE) 0x1234));
    w16_hex("got", (WORD) GetProp(hwnd, "W16Prop"), 4);
    w16_hex("removed", (WORD) RemoveProp(hwnd, "W16Prop"), 4);
    w16_hex("gone", (WORD) GetProp(hwnd, "W16Prop"), 4);
    w16_flush();

    SetScrollRange(hwnd, SB_HORZ, 0, 100, FALSE);
    w16_line("scroll");
    w16_dec("was", SetScrollPos(hwnd, SB_HORZ, 40, FALSE));
    w16_dec("pos", GetScrollPos(hwnd, SB_HORZ));
    GetScrollRange(hwnd, SB_HORZ, &low, &high);
    w16_dec("low", low);
    w16_dec("high", high);
    w16_flush();

    w16_line("menus");
    w16_dec("appended", AppendMenu(popup, MF_STRING, 11, "One"));
    w16_dec("inserted", InsertMenu(popup, 0, MF_BYPOSITION | MF_STRING, 10, "Zero"));
    w16_dec("modified", ModifyMenu(popup, 11, MF_BYCOMMAND | MF_STRING, 12, "Twelve"));
    w16_dec("popup", AppendMenu(bar, MF_POPUP, (UINT) popup, "&Pop"));
    w16_dec("count", GetMenuItemCount(popup));
    w16_dec("first", GetMenuItemID(popup, 0));
    w16_dec("second", GetMenuItemID(popup, 1));
    w16_dec("length", GetMenuString(popup, 12, text, sizeof(text), MF_BYCOMMAND));
    w16_text("text", text);
    w16_flush();
    w16_line("menus_after");
    w16_dec("sub_is_popup", GetSubMenu(bar, 0) == popup);
    w16_dec("deleted", DeleteMenu(popup, 10, MF_BYCOMMAND));
    w16_dec("left", GetMenuItemCount(popup));
    w16_dec("removed", RemoveMenu(bar, 0, MF_BYPOSITION));
    w16_dec("bar_left", GetMenuItemCount(bar));
    w16_dec("popup_kept", GetMenuItemCount(popup));
    w16_dec("system", GetSystemMenu(hwnd, FALSE) != NULL);
    w16_dec("checkmark", GetMenuCheckMarkDimensions() != 0);
    w16_flush();
    DestroyMenu(popup);
    DestroyMenu(bar);

    SetRect(&rc, 0, 0, 100, 100);
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    w16_line("window");
    w16_dec("left_out", rc.left < 0);
    w16_dec("caption_above", rc.top < rc.left);
    w16_dec("right_out", rc.right > 100);
    w16_dec("last_popup_self", GetLastActivePopup(hwnd) == hwnd);
    pt.x = 1;
    pt.y = 1;
    w16_dec("point_self", ChildWindowFromPoint(hwnd, pt) == hwnd);
    w16_dec("redrawn", RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE));
    w16_dec("queue", SetMessageQueue(16));
    CreateCaret(hwnd, NULL, 2, 10);
    SetCaretPos(5, 6);
    ShowCaret(hwnd);
    HideCaret(hwnd);
    DestroyCaret();
    GetCursorPos(&pt);
    w16_dec("cursor_on_screen", pt.x >= 0 && pt.y >= 0);
    w16_flush();
}

static void gdi(void)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HDC big = CreateCompatibleDC(screen);
    HBITMAP surface = CreateBitmap(20, 20, 1, 32, NULL);
    HBITMAP stretched = CreateBitmap(40, 40, 1, 32, NULL);
    HGDIOBJ old = SelectObject(dc, surface);
    HGDIOBJ old_big = SelectObject(big, stretched);
    static POINT triangle[3] = {{2, 18}, {8, 12}, {14, 18}};
    static LOGBRUSH solid = {BS_SOLID, RGB(4, 5, 6), 0};
    static LOGPEN wide = {PS_SOLID, {2, 0}, RGB(7, 8, 9)};
    PALETTEENTRY entries[2];
    LOGBRUSH brush16;
    LOGPEN pen16;
    LOGFONT font16;
    BITMAP shape16;
    HBITMAP compatible;
    HBRUSH brush;
    HPEN pen;
    HFONT font;
    RECT rc;

    w16_line("shapes");
    w16_dec("black", PatBlt(dc, 0, 0, 20, 20, BLACKNESS));
    w16_dec("rectangle", Rectangle(dc, 2, 2, 10, 10));
    w16_hex("edge", GetPixel(dc, 2, 2), 8);
    w16_hex("inside", GetPixel(dc, 5, 5), 8);
    w16_hex("outside", GetPixel(dc, 11, 11), 8);
    w16_flush();
    w16_line("shapes_more");
    w16_dec("ellipse", Ellipse(dc, 12, 2, 20, 10));
    w16_hex("ellipse_middle", GetPixel(dc, 16, 6), 8);
    w16_dec("round", RoundRect(dc, 12, 12, 20, 20, 4, 4));
    w16_dec("polygon", Polygon(dc, triangle, 3));
    w16_dec("polyline", Polyline(dc, triangle, 3));
    w16_flush();

    w16_line("clip");
    w16_dec("box_kind", GetClipBox(dc, &rc));
    w16_dec("box_right", rc.right);
    w16_dec("box_bottom", rc.bottom);
    w16_dec("intersected", IntersectClipRect(dc, 0, 0, 10, 10));
    GetClipBox(dc, &rc);
    w16_dec("now_right", rc.right);
    SetRect(&rc, 12, 12, 15, 15);
    w16_dec("rect_out", RectVisible(dc, &rc));
    SetRect(&rc, 5, 5, 8, 8);
    w16_dec("rect_in", RectVisible(dc, &rc));
    w16_dec("point_out", PtVisible(dc, 15, 15));
    w16_dec("map_was", SetMapMode(dc, MM_TEXT));
    w16_dec("map", GetMapMode(dc));
    w16_flush();

    w16_line("stretch");
    w16_dec("mode_was", SetStretchBltMode(big, COLORONCOLOR));
    w16_dec("stretched", StretchBlt(big, 0, 0, 40, 40, dc, 0, 0, 20, 20, SRCCOPY));
    w16_hex("doubled_edge", GetPixel(big, 4, 4), 8);
    w16_hex("doubled_inside", GetPixel(big, 10, 10), 8);
    compatible = CreateCompatibleBitmap(dc, 8, 8);
    GetObject(compatible, sizeof(shape16), &shape16);
    w16_dec("compatible_bits", shape16.bmBitsPixel);
    w16_flush();

    font = CreateFont(-13, 0, 0, 0, 700, 1, 0, 0, ANSI_CHARSET, 0, 0, 0, VARIABLE_PITCH | FF_SWISS,
                      "Arial");
    GetObject(font, sizeof(font16), &font16);
    brush = CreateHatchBrush(HS_CROSS, RGB(1, 2, 3));
    GetObject(brush, sizeof(brush16), &brush16);
    w16_line("objects");
    w16_dec("font_height", font16.lfHeight);
    w16_dec("font_weight", font16.lfWeight);
    w16_dec("font_italic", font16.lfItalic);
    w16_text("font_face", font16.lfFaceName);
    w16_flush();
    w16_line("brushes");
    w16_dec("hatch_style", brush16.lbStyle);
    w16_hex("hatch_color", brush16.lbColor, 8);
    w16_dec("hatch", brush16.lbHatch);
    DeleteObject(brush);
    brush = CreateBrushIndirect(&solid);
    GetObject(brush, sizeof(brush16), &brush16);
    w16_dec("solid_style", brush16.lbStyle);
    w16_hex("solid_color", brush16.lbColor, 8);
    pen = CreatePenIndirect(&wide);
    GetObject(pen, sizeof(pen16), &pen16);
    w16_dec("pen_width", pen16.lopnWidth.x);
    w16_hex("pen_color", pen16.lopnColor, 8);
    w16_flush();

    w16_line("misc");
    w16_dec("muldiv", MulDiv(10, 3, 4));
    w16_dec("align_was", SetTextAlign(dc, TA_CENTER));
    w16_dec("align", GetTextAlign(dc));
    w16_hex("nearest", GetNearestColor(dc, RGB(1, 2, 3)), 8);
    w16_dec("rop_was", SetROP2(dc, R2_NOT));
    w16_dec("entries", GetPaletteEntries(GetStockObject(DEFAULT_PALETTE), 0, 2, entries));
    w16_dec("second_red", entries[1].peRed);
    w16_flush();

    DeleteObject(font);
    DeleteObject(brush);
    DeleteObject(pen);
    DeleteObject(compatible);
    SelectObject(dc, old);
    SelectObject(big, old_big);
    DeleteObject(surface);
    DeleteObject(stretched);
    DeleteDC(dc);
    DeleteDC(big);
    ReleaseDC(NULL, screen);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc;
    HWND hwnd;

    wc.style = 0;
    wc.lpfnWndProc = W16MoreProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16MORE";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16MORE", "More", WS_OVERLAPPEDWINDOW | WS_HSCROLL, 10, 10, 200, 120,
                        NULL, NULL, instance, NULL);
    user(hwnd);
    gdi();
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("unregistered", UnregisterClass("W16MORE", instance));
    w16_flush();
    return 16;
}
