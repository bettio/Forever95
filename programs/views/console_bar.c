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
 * A console window's toolbar, as Windows 95's (K01): a band 28 rows high
 * across the top of the client, under an etched line, holding the font size
 * list and seven buttons, 23 by 22, each with a 16 by 16 picture from the
 * program's BITMAP 1, eight side by side: Mark, Copy and Paste together,
 * Full screen, Properties and Background together, and Font. Copy is
 * grayed, nothing being marked, and Background is down, the program going
 * on in the background. A grayed picture shows its ink, every pixel neither
 * face nor white, embossed; a button that is down is sunken, its face a
 * dither of white and face that shows through its picture's face and white,
 * the picture a pixel further in (K01, to the pixel). The buttons do nothing
 * yet.
 *
 * The font list is Windows 95's (D2): a drop-down list this window draws,
 * Auto and fourteen cells, eleven of them showing when it is down. A cell
 * chosen there, by the pointer or by keys, is the text's from the moment
 * the list goes up.
 *
 * The system menu's items are Windows 95's too (K03): Close shows no
 * accelerator, and after it come Edit, which opens Mark, Copy, Paste and
 * Scroll, Toolbar, checked while the toolbar shows, a separator and
 * Properties. Edit's items are grayed, since nothing here marks, copies,
 * pastes or scrolls yet, and Properties opens nothing (PROVISIONAL).
 */

#include "console_bar.h"

#include "font_list.h"

#define BUTTON_TOP 4
#define BUTTON_WIDTH 23
#define BUTTON_HEIGHT 22
#define PICTURE_SIZE 16
#define PICTURES 8

/* A button's face, inside its edge, where its picture goes. */
#define FACE_INSET 2
#define FACE_WIDTH (BUTTON_WIDTH - 2 * FACE_INSET)
#define FACE_HEIGHT (BUTTON_HEIGHT - 2 * FACE_INSET)

/* The pictures' own face and white, which a grayed or down button treats apart. */
#define PICTURE_FACE 0xC0C0C0UL
#define PICTURE_WHITE 0xFFFFFFUL

#define FONTS_TOP 5
#define FONTS_WIDTH 92
/* The box with its list down, which leaves the list 145 rows: eleven items (D2). */
#define FONTS_DROPPED 164
/* An item's height, in the list and in the field: the box is 19 high with its edge (K01). */
#define FONTS_ITEM_HEIGHT 13

/*
 * Where an item's parts are drawn (D2, to the pixel). Auto and the mark of
 * a TrueType cell go by the item's left; a cell's numbers and the x between
 * them stand where the list's tab stops put them, counted from the left of
 * whatever is drawn in, the list and the field alike: each number ends at
 * its stop.
 */
#define AUTO_LEFT 20
#define MARK_LEFT 3
#define WIDTH_RIGHT 38
#define BY_LEFT 45
#define HEIGHT_RIGHT 68

typedef enum
{
    ButtonUp,
    ButtonGrayed,
    ButtonDown
} button_state_t;

typedef struct
{
    int left;
    int picture;
    button_state_t state;
} Button;

static const Button buttons[] = {
    {100, 0, ButtonUp}, {123, 1, ButtonGrayed}, {146, 2, ButtonUp}, {177, 5, ButtonUp},
    {208, 4, ButtonUp}, {231, 7, ButtonDown},   {262, 3, ButtonUp},
};

static BOOL shown = TRUE;
static HWND fonts;

/* The strip's colours, 0x00RRGGBB, top row first. */
static DWORD pictures[PICTURE_SIZE][PICTURES * PICTURE_SIZE];

/* One button's face as a 32-bit DIB, bottom row first. */
static DWORD face_pixels[FACE_HEIGHT * FACE_WIDTH];
static const BITMAPINFOHEADER face_info = {
    sizeof(BITMAPINFOHEADER), FACE_WIDTH, FACE_HEIGHT, 1, 32, BI_RGB, 0, 0, 0, 0, 0,
};

/* The strip, a 4-bit or 8-bit DIB as a resource compiler keeps a BITMAP. */
static void read_pictures(HINSTANCE instance)
{
    HANDLE found = FindResourceA(instance, MAKEINTRESOURCEA(1), RT_BITMAP);
    const BITMAPINFOHEADER *header =
        found != 0 ? (const BITMAPINFOHEADER *) LockResource(LoadResource(instance, found)) : 0;
    int x;
    int y;

    if (header == 0 || header->biCompression != BI_RGB ||
        (header->biBitCount != 4 && header->biBitCount != 8) ||
        header->biWidth < PICTURES * PICTURE_SIZE || header->biHeight < PICTURE_SIZE) {
        return;
    }

    const RGBQUAD *colors = (const RGBQUAD *) ((const BYTE *) header + header->biSize);
    DWORD used = header->biClrUsed != 0 ? header->biClrUsed : 1UL << header->biBitCount;
    const BYTE *bits = (const BYTE *) (colors + used);
    DWORD stride = ((DWORD) header->biWidth * header->biBitCount + 31) / 32 * 4;

    for (y = 0; y < PICTURE_SIZE; y++) {
        const BYTE *row = bits + (DWORD) (header->biHeight - 1 - y) * stride;

        for (x = 0; x < PICTURES * PICTURE_SIZE; x++) {
            BYTE index = header->biBitCount == 8 ? row[x] : (BYTE) ((row[x / 2] >> (x % 2 != 0 ? 0 : 4)) & 0x0F);
            const RGBQUAD *color = &colors[index < used ? index : 0];

            pictures[y][x] = ((DWORD) color->rgbRed << 16) | ((DWORD) color->rgbGreen << 8) |
                             color->rgbBlue;
        }
    }
}

/* A system colour as a 32-bit DIB's pixel. */
static DWORD pixel_of(int index)
{
    DWORD color = GetSysColor(index);

    return ((color & 0xFF) << 16) | (color & 0xFF00) | ((color >> 16) & 0xFF);
}

static void put(int x, int y, DWORD color)
{
    face_pixels[(FACE_HEIGHT - 1 - y) * FACE_WIDTH + x] = color;
}

/*
 * The dither's white falls where the client's x and y add up odd, which put
 * it on K01's even screen pixels (PROVISIONAL: whether it follows the
 * window or the screen was not measured).
 */
static BOOL dither_white(int x, int y)
{
    return (x + y) % 2 != 0;
}

static void draw_face(HDC dc, const Button *button)
{
    DWORD face = pixel_of(COLOR_3DFACE);
    DWORD white = pixel_of(COLOR_3DHILIGHT);
    DWORD shadow = pixel_of(COLOR_3DSHADOW);
    int left = button->left + FACE_INSET;
    int top = BUTTON_TOP + FACE_INSET;
    int inset = button->state == ButtonDown ? 2 : 1;
    int pass;
    int x;
    int y;

    for (y = 0; y < FACE_HEIGHT; y++) {
        for (x = 0; x < FACE_WIDTH; x++) {
            put(x, y, button->state == ButtonDown && dither_white(left + x, top + y) ? white : face);
        }
    }

    /* Grayed, the ink goes down twice: in white a pixel down and right, then in shadow. */
    for (pass = 0; pass < (button->state == ButtonGrayed ? 2 : 1); pass++) {
        for (y = 0; y < PICTURE_SIZE; y++) {
            for (x = 0; x < PICTURE_SIZE; x++) {
                DWORD color = pictures[y][button->picture * PICTURE_SIZE + x];
                BOOL ink = color != PICTURE_FACE && color != PICTURE_WHITE;

                if (button->state == ButtonGrayed && ink) {
                    put(inset + x + 1 - pass, inset + y + 1 - pass, pass == 0 ? white : shadow);
                } else if (button->state == ButtonDown && ink) {
                    put(inset + x, inset + y, color);
                } else if (button->state == ButtonUp && color != PICTURE_FACE) {
                    put(inset + x, inset + y, color);
                }
            }
        }
    }

    SetDIBitsToDevice(dc, left, top, FACE_WIDTH, FACE_HEIGHT, 0, 0, 0, FACE_HEIGHT, face_pixels,
                      (const BITMAPINFO *) &face_info, DIB_RGB_COLORS);
}

void console_bar_create(HWND window, HINSTANCE instance, int chosen)
{
    int item;

    read_pictures(instance);
    fonts = CreateWindowExA(0, "COMBOBOX", "",
                            WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST |
                                CBS_OWNERDRAWFIXED | CBS_SORT | CBS_HASSTRINGS,
                            0, FONTS_TOP, FONTS_WIDTH, FONTS_DROPPED, window,
                            (HMENU) CONSOLE_BAR_FONTS, instance, 0);
    SendMessageA(fonts, WM_SETFONT, (WPARAM) GetStockObject(DEFAULT_GUI_FONT), FALSE);
    /*
     * Windows 95's list is sorted and has its items in this order, "Auto"
     * first by the byte its text starts with. Each item is put at its place
     * here, because the order must not hang on where a sort puts a control
     * character.
     */
    for (item = 0; item < font_list_count(); item++) {
        char text[FONT_LIST_TEXT_SIZE];
        LRESULT placed;

        font_list_text(item, text);
        placed = SendMessageA(fonts, CB_INSERTSTRING, (WPARAM) item, (LPARAM) text);
        if (placed != CB_ERR) {
            SendMessageA(fonts, CB_SETITEMDATA, (WPARAM) placed, (LPARAM) font_list_data(item));
        }
    }
    SendMessageA(fonts, CB_SETCURSEL, (WPARAM) chosen, 0);
}

void console_bar_menu(HWND window)
{
    HMENU system = GetSystemMenu(window, FALSE);
    HMENU edit = CreatePopupMenu();

    ModifyMenuA(system, SC_CLOSE, MF_BYCOMMAND | MF_STRING, SC_CLOSE, "&Close");
    AppendMenuA(edit, MF_GRAYED, CONSOLE_BAR_MARK, "Mar&k");
    AppendMenuA(edit, MF_GRAYED, CONSOLE_BAR_COPY, "Cop&y\tEnter");
    AppendMenuA(edit, MF_GRAYED, CONSOLE_BAR_PASTE, "&Paste");
    AppendMenuA(edit, MF_GRAYED, CONSOLE_BAR_SCROLL, "Scro&ll");
    AppendMenuA(system, MF_POPUP, (UINT) edit, "&Edit");
    AppendMenuA(system, MF_CHECKED, CONSOLE_BAR_TOOLBAR, "&Toolbar");
    AppendMenuA(system, MF_SEPARATOR, 0, 0);
    AppendMenuA(system, MF_STRING, CONSOLE_BAR_PROPERTIES, "&Properties");
}

BOOL console_bar_measure_item(MEASUREITEMSTRUCT *item)
{
    if (item->CtlType != ODT_COMBOBOX || item->CtlID != CONSOLE_BAR_FONTS) {
        return FALSE;
    }
    item->itemHeight = FONTS_ITEM_HEIGHT;

    return TRUE;
}

/*
 * The mark of a cell Windows 95 draws in a TrueType face: two letters T,
 * one behind the other, in a drawing of my own. Windows 95's is a picture
 * of the same size in the same place.
 */
static void draw_mark(HDC dc, int left, int top)
{
    static const struct
    {
        BYTE left;
        BYTE top;
        BYTE right;
        BYTE bottom;
        BOOL front;
    } strokes[] = {
        {0, 1, 7, 3, FALSE},
        {2, 3, 5, 8, FALSE},
        {5, 4, 12, 6, TRUE},
        {7, 6, 10, 11, TRUE},
    };
    unsigned int index;

    for (index = 0; index < sizeof(strokes) / sizeof(strokes[0]); index++) {
        RECT stroke = {left + strokes[index].left, top + strokes[index].top,
                       left + strokes[index].right, top + strokes[index].bottom};

        FillRect(dc, &stroke,
                 GetSysColorBrush(strokes[index].front ? COLOR_WINDOWTEXT : COLOR_3DSHADOW));
    }
}

/* A number of one or two digits, ending at @p right. */
static void draw_number(HDC dc, int right, int top, int number)
{
    char text[2];
    int length = 0;
    SIZE extent;

    if (number >= 10) {
        text[length++] = (char) ('0' + number / 10);
    }
    text[length++] = (char) ('0' + number % 10);
    if (GetTextExtentPoint32A(dc, text, length, &extent)) {
        TextOutA(dc, right - extent.cx, top, text, length);
    }
}

/*
 * A selected item is drawn in the highlight's colours, and its mark as
 * everywhere (PROVISIONAL: D2 has no picture of a marked item selected).
 * The focus rectangle is drawn in the colours the list handed over, which
 * make its dots: in the text's own it would be a whole line.
 */
BOOL console_bar_draw_item(const DRAWITEMSTRUCT *item)
{
    BOOL selected = (item->itemState & ODS_SELECTED) != 0;
    const FontListCell *cell;

    if (item->CtlType != ODT_COMBOBOX || item->CtlID != CONSOLE_BAR_FONTS) {
        return FALSE;
    }
    FillRect(item->hDC, &item->rcItem, GetSysColorBrush(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    if ((int) item->itemID >= 0 && (int) item->itemID < font_list_count()) {
        int mode = SetBkMode(item->hDC, TRANSPARENT);
        COLORREF color =
            SetTextColor(item->hDC, GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));

        cell = font_list_cell((int) item->itemID);
        if (cell == 0) {
            TextOutA(item->hDC, item->rcItem.left + AUTO_LEFT, item->rcItem.top, "Auto", 4);
        } else {
            if (cell->truetype) {
                draw_mark(item->hDC, item->rcItem.left + MARK_LEFT, item->rcItem.top);
            }
            draw_number(item->hDC, WIDTH_RIGHT, item->rcItem.top, cell->width);
            TextOutA(item->hDC, BY_LEFT, item->rcItem.top, "x", 1);
            draw_number(item->hDC, HEIGHT_RIGHT, item->rcItem.top, cell->height);
        }
        SetTextColor(item->hDC, color);
        SetBkMode(item->hDC, mode);
    }
    if ((item->itemState & ODS_FOCUS) != 0) {
        DrawFocusRect(item->hDC, &item->rcItem);
    }

    return TRUE;
}

/*
 * The list tells that its selection ended chosen before it goes up, and
 * that is when a choice counts (PROVISIONAL: D2 saw the window change as
 * the list went up, not which notice Windows 95 goes by; a selection set
 * and a CBN_SELCHANGE posted changed nothing there, as here). Once the
 * list is up the field shows the choice in force, whatever the list was
 * left at, and the keys are the console's again.
 */
int console_bar_command(HWND window, WPARAM wparam, int chosen)
{
    if (LOWORD(wparam) != CONSOLE_BAR_FONTS) {
        return CB_ERR;
    }
    switch (HIWORD(wparam)) {
    case CBN_SELENDOK:
        return (int) SendMessageA(fonts, CB_GETCURSEL, 0, 0);
    case CBN_CLOSEUP:
        if (SendMessageA(fonts, CB_GETCURSEL, 0, 0) != chosen) {
            SendMessageA(fonts, CB_SETCURSEL, (WPARAM) chosen, 0);
        }
        SetFocus(window);
        return CB_ERR;
    default:
        return CB_ERR;
    }
}

void console_bar_paint(HWND window, HDC dc, const RECT *area)
{
    RECT band;
    unsigned int index;

    if (!shown || area->top >= CONSOLE_BAR_HEIGHT) {
        return;
    }
    GetClientRect(window, &band);
    band.bottom = CONSOLE_BAR_HEIGHT;
    DrawEdge(dc, &band, EDGE_ETCHED, BF_TOP);

    for (index = 0; index < sizeof(buttons) / sizeof(buttons[0]); index++) {
        const Button *button = &buttons[index];
        RECT edge = {button->left, BUTTON_TOP, button->left + BUTTON_WIDTH,
                     BUTTON_TOP + BUTTON_HEIGHT};

        DrawEdge(dc, &edge, button->state == ButtonDown ? EDGE_SUNKEN : EDGE_RAISED,
                 BF_RECT | BF_SOFT);
        draw_face(dc, button);
    }
}

BOOL console_bar_shown(void)
{
    return shown;
}

void console_bar_show(HWND window, BOOL show)
{
    shown = show;
    CheckMenuItem(GetSystemMenu(window, FALSE), CONSOLE_BAR_TOOLBAR,
                  MF_BYCOMMAND | (show ? MF_CHECKED : MF_UNCHECKED));
    ShowWindow(fonts, show ? SW_SHOW : SW_HIDE);
}
