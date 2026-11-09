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
 * The console window's toolbar, as Windows 95's (K01): a band 28 rows high
 * across the top of the client, under an etched line, holding the font size
 * list and seven buttons, 23 by 22, each with a 16 by 16 picture from the
 * program's BITMAP 1, eight side by side: Mark, Copy and Paste together,
 * Full screen, Properties and Background together, and Font. Copy is
 * grayed, nothing being marked, and Background is down, the program going
 * on in the background. A grayed picture shows its ink, every pixel neither
 * face nor white, embossed; a button that is down is sunken, its face a
 * dither of white and face that shows through its picture's face and white,
 * the picture a pixel further in (K01, to the pixel). The buttons do nothing
 * yet, and the list holds only Auto, drawn where the list draws its items
 * (PROVISIONAL: Windows 95's list draws them itself, further right).
 */

#include "view.h"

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

#define FONTS_ID 1
#define FONTS_TOP 5
#define FONTS_WIDTH 92
#define FONTS_DROPPED 150
/* Its selection field, which makes the box 19 high with its edge (K01). */
#define FONTS_FIELD 13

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

void toolbar_create(HWND window, HINSTANCE instance)
{
    read_pictures(instance);
    fonts = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST,
                            0, FONTS_TOP, FONTS_WIDTH, FONTS_DROPPED, window, (HMENU) FONTS_ID,
                            instance, 0);
    SendMessageA(fonts, WM_SETFONT, (WPARAM) GetStockObject(DEFAULT_GUI_FONT), FALSE);
    SendMessageA(fonts, CB_SETITEMHEIGHT, (WPARAM) -1, FONTS_FIELD);
    SendMessageA(fonts, CB_ADDSTRING, 0, (LPARAM) "Auto");
    SendMessageA(fonts, CB_SETCURSEL, 0, 0);
}

void toolbar_paint(HWND window, HDC dc, const RECT *area)
{
    RECT band;
    unsigned int index;

    if (!shown || area->top >= VIEW_BAND_HEIGHT) {
        return;
    }
    GetClientRect(window, &band);
    band.bottom = VIEW_BAND_HEIGHT;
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

BOOL toolbar_shown(void)
{
    return shown;
}

void toolbar_toggle(HWND window)
{
    RECT frame;
    int change = shown ? -VIEW_BAND_HEIGHT : VIEW_BAND_HEIGHT;

    shown = !shown;
    CheckMenuItem(GetSystemMenu(window, FALSE), VIEW_COMMAND_TOOLBAR,
                  MF_BYCOMMAND | (shown ? MF_CHECKED : MF_UNCHECKED));
    ShowWindow(fonts, shown ? SW_SHOW : SW_HIDE);
    GetWindowRect(window, &frame);
    SetWindowPos(window, 0, 0, 0, frame.right - frame.left, frame.bottom - frame.top + change,
                 SWP_NOMOVE | SWP_NOZORDER);
    InvalidateRect(window, 0, TRUE);
}
