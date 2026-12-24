/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "checklist.h"
#include "f95setup.h"

/* A row's pieces, from its left: the check box, the picture, and the name, which is selected. */
#define CHECK_LEFT 3
#define CHECK_SIZE 13
#define PICTURE_LEFT 21
#define PICTURE_SIZE 16
#define NAME_LEFT 40
#define NAME_INDENT 3
#define SIZE_INDENT 5
#define NAME_ROOM 64

/*
 * The system's check boxes, all in one picture: a clear one and a checked one
 * begin its first row, and the gray check is the third of its third row.
 */
#define OBM_CHECKBOXES 32759
#define GRAY_CHECK_COLUMN 2
#define GRAY_CHECK_ROW 2

static HBITMAP boxes;
/* The list box's own procedure, one for all of them. */
static WNDPROC list_proc;

/* Below the last row there is no box: a list with fewer rows than it shows is not scrolled. */
static BOOL on_check_box(HWND list, LPARAM place)
{
    return LOWORD(place) < PICTURE_LEFT &&
           HIWORD(place) / SETUP_ROW_HEIGHT < SendMessageA(list, LB_GETCOUNT, 0, 0);
}

static void tell_dialog(HWND list)
{
    WPARAM notice = (WPARAM) (WORD) GetWindowLongA(list, GWL_ID) | (WPARAM) SETUP_LBN_CHECK << 16;

    SendMessageA(GetParent(list), WM_COMMAND, notice, (LPARAM) list);
}

static LRESULT WINAPI check_proc(HWND list, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (on_check_box(list, lparam)) {
            /* The row is selected first; a second quick press is another press here. */
            CallWindowProcA(list_proc, list, WM_LBUTTONDOWN, wparam, lparam);
            tell_dialog(list);
            return 0;
        }
        break;
    case WM_KEYDOWN:
        if (wparam == VK_SPACE) {
            tell_dialog(list);
            return 0;
        }
        break;
    default:
        break;
    }

    return CallWindowProcA(list_proc, list, message, wparam, lparam);
}

void setup_checklist_start(HWND list)
{
    if (boxes == 0) {
        boxes = LoadBitmapA(0, MAKEINTRESOURCEA(OBM_CHECKBOXES));
    }
    list_proc = (WNDPROC) SetWindowLongA(list, GWL_WNDPROC, (LONG) check_proc);
}

void setup_checklist_end(void)
{
    if (boxes != 0) {
        DeleteObject(boxes);
        boxes = 0;
    }
}

static void draw_check_box(HDC dc, int x, int y, setup_choice_t choice)
{
    HDC source = CreateCompatibleDC(dc);
    HGDIOBJ before = SelectObject(source, boxes);
    BOOL gray = choice == SetupChoicePart;
    int column = gray ? GRAY_CHECK_COLUMN : choice != SetupChoiceNone;
    int row = gray ? GRAY_CHECK_ROW : 0;

    BitBlt(dc, x, y, CHECK_SIZE, CHECK_SIZE, source, column * CHECK_SIZE, row * CHECK_SIZE,
           SRCCOPY);
    SelectObject(source, before);
    DeleteDC(source);
}

void setup_checklist_draw(HINSTANCE instance, const DRAWITEMSTRUCT *item, const SetupRow *row)
{
    RECT clear = item->rcItem;
    RECT name = item->rcItem;
    BOOL selected = (item->itemState & ODS_SELECTED) != 0;
    char text[NAME_ROOM] = "";

    clear.right = clear.left + NAME_LEFT;
    name.left += NAME_LEFT;
    FillRect(item->hDC, &clear, GetSysColorBrush(COLOR_WINDOW));
    FillRect(item->hDC, &name, GetSysColorBrush(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    draw_check_box(item->hDC, clear.left + CHECK_LEFT,
                   clear.top + (SETUP_ROW_HEIGHT - CHECK_SIZE) / 2, row->choice);
    if (row->picture != 0) {
        HICON picture =
            LoadImageA(instance, row->picture, IMAGE_ICON, PICTURE_SIZE, PICTURE_SIZE, LR_SHARED);

        if (picture != 0) {
            DrawIconEx(item->hDC, clear.left + PICTURE_LEFT,
                       clear.top + (SETUP_ROW_HEIGHT - PICTURE_SIZE) / 2, picture, PICTURE_SIZE,
                       PICTURE_SIZE, 0, 0, DI_NORMAL);
        }
    }
    if (SendMessageA(item->hwndItem, LB_GETTEXTLEN, item->itemID, 0) < NAME_ROOM) {
        SendMessageA(item->hwndItem, LB_GETTEXT, item->itemID, (LPARAM) text);
    }
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    name.left += NAME_INDENT;
    name.right -= SIZE_INDENT;
    DrawTextA(item->hDC, text, -1, &name, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    DrawTextA(item->hDC, row->size, -1, &name, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_RIGHT);
    if ((item->itemState & ODS_FOCUS) != 0) {
        name.left -= NAME_INDENT;
        name.right += SIZE_INDENT;
        /* Dots: the text's colour goes on every second pixel, where black changes nothing. */
        SetTextColor(item->hDC, 0);
        DrawFocusRect(item->hDC, &name);
    }
}
