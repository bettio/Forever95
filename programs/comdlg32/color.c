/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ChooseColorA's box. This is a 32-bit dialog laid out as Windows 95's
 * (225x324 folded, 453x324 open, at 3,0 from the owner's client corner) and
 * behaving as it was measured to (86R:146-312; 99C:10-105). The hook is the
 * box's procedure as a 16-bit hook was: it sees WM_INITDIALOG first, with a
 * copy of the caller's structure, and every message after it before the box
 * does; COLOROKSTRING asks it before OK closes the box.
 */

#include "comdlg32.h"

#define CHOOSECOLOR_SIZE 36

#define COLOR_BTNFACE COLOR_3DFACE
#define BF_ADJUST 0x2000
#define EM_LIMITTEXT 0x00C5
#define HEAP_ZERO_MEMORY 0x00000008UL

#define CC_RGBINIT 0x00000001UL
#define CC_FULLOPEN 0x00000002UL
#define CC_PREVENTFULLOPEN 0x00000004UL
#define CC_SHOWHELP 0x00000008UL
#define CC_ENABLEHOOK 0x00000010UL
#define CC_ENABLETEMPLATE 0x00000020UL
#define CC_ENABLETEMPLATEHANDLE 0x00000040UL

#define COLOROKSTRING "commdlg_ColorOK"
#define SETRGBSTRING "commdlg_SetRGBColor"
#define HELPMSGSTRING "commdlg_help"

/* The controls, as color.dlg numbers them. */
#define ID_BASIC 720
#define ID_CUSTOM 721
#define ID_DEFINE 719
#define ID_MATRIX 710
#define ID_LUM_BAR 702
#define ID_SAMPLE 709
#define ID_SOLID 713
#define ID_HUE 703
#define ID_SAT 704
#define ID_LUM 705
#define ID_RED 706
#define ID_GREEN 707
#define ID_BLUE 708
#define ID_ADD 712
#define PSH_HELP 1038

#define BASIC_COLUMNS 8
#define BASIC_ROWS 6
#define CUSTOM_ROWS 2
#define CUSTOM_COUNT 16

/* Windows 95's HLS: 0-239 for the hue, 0-240 for the rest. */
#define HLS_MAX 240
#define RGB_MAX 255

/* The folded box's width, and the open one's, frame included (86R:146-204, 254-312). */
#define FOLDED_WIDTH 225
#define OPEN_WIDTH 453

#define EN_CHANGE_CODE 0x0300
#define SWP_NOREDRAW_FLAG 0x0008
#define RDW_INVALIDATE_FLAG 0x0001
#define RDW_ERASE_FLAG 0x0004
#define RDW_FRAME_FLAG 0x0400
#define RDW_ALLCHILDREN_FLAG 0x0080
#define WS_TABSTOP_STYLE 0x00010000L
#define EN_LIMIT 3
#define WM_GETDLGCODE_MESSAGE 0x0087
#define DLGC_WANTARROWS_CODE 0x0001
#define VK_LEFT_KEY 0x25
#define VK_UP_KEY 0x26
#define VK_RIGHT_KEY 0x27
#define VK_DOWN_KEY 0x28
#define VK_SPACE_KEY 0x20
#define WM_SETFOCUS_MESSAGE 0x0007
#define WM_KILLFOCUS_MESSAGE 0x0008

typedef UINT(WINAPI *LPCCHOOKPROC)(HWND, UINT, WPARAM, LPARAM);

typedef struct
{
    DWORD lStructSize;
    HWND hwndOwner;
    HWND hInstance;
    COLORREF rgbResult;
    COLORREF *lpCustColors;
    DWORD Flags;
    LPARAM lCustData;
    LPCCHOOKPROC lpfnHook;
    const char *lpTemplateName;
} CHOOSECOLORA;

typedef struct
{
    CHOOSECOLORA *caller;
    CHOOSECOLORA told;
    LPCCHOOKPROC hook;
    HWND box;
    COLORREF current;
    int hue;
    int sat;
    int lum;
    int basic_focus;
    int basic_chosen;
    int custom_focus;
    int custom_chosen;
    int custom_next;
    COLORREF custom[CUSTOM_COUNT];
    BOOL full;
    BOOL setting;
    BOOL ready;
    /* Set once OK or Cancel ended the box: the hook hears no more (99C:30-32: COLOROK, no WM_DESTROY). */
    BOOL ended;
    UINT ok_message;
    UINT setrgb_message;
    UINT help_message;
    WNDPROC static_procedure;
} ColorBox;

/* Windows 95's 48 basic colours, by rows (86R:153; 99C:25-34: RGB(0,128,0) is row 3's third). */
static const COLORREF basic_colors[BASIC_ROWS * BASIC_COLUMNS] = {
    0x008080FF, 0x0080FFFF, 0x0080FF80, 0x0080FF00, 0x00FFFF80, 0x00FF8000, 0x00C080FF, 0x00FF80FF,
    0x000000FF, 0x0000FFFF, 0x0000FF80, 0x0040FF00, 0x00FFFF00, 0x00C08000, 0x00C08080, 0x00FF00FF,
    0x00404080, 0x004080FF, 0x0000FF00, 0x00808000, 0x00804000, 0x00FF8080, 0x00400080, 0x008000FF,
    0x00000080, 0x000080FF, 0x00008000, 0x00408000, 0x00FF0000, 0x00A00000, 0x00800080, 0x00FF0080,
    0x00000040, 0x00004080, 0x00004000, 0x00404000, 0x00800000, 0x00400000, 0x00400040, 0x00800040,
    0x00000000, 0x00008080, 0x00408080, 0x00808080, 0x00808040, 0x00C0C0C0, 0x00400040, 0x00FFFFFF,
};

/* The box being made, until WM_INITDIALOG hands its window over; then each box by its window. */
static ColorBox *making;

static ColorBox *color_of(HWND box)
{
    return (ColorBox *) GetPropA(box, "F95ColorBox");
}

/* ---- HLS ---------------------------------------------------------------------------------- */

enum
{
    HueSixth = HLS_MAX / 6,
    HueThird = HLS_MAX / 3,
    HueOfGrey = 2 * HueThird,
    LumMiddle = HLS_MAX / 2
};

static int divide_rounded(int numerator, int denominator)
{
    return (numerator + denominator / 2) / denominator;
}

/*
 * The box's numbers are whole and each is the nearest one (99C:58, 70:
 * RGB(0,128,0) is 80, 240, 60; RGB(10,20,30) is 140, 120, 19).
 */
static void to_hls(COLORREF color, int *hue, int *sat, int *lum)
{
    int parts[3];

    for (int i = 0; i < 3; i++) {
        parts[i] = (int) ((color >> (8 * i)) & 0xFFU);
    }

    int largest = 0;
    int smallest = 0;

    /* Strict comparison, so that of equal parts the first on the circle gives the base hue. */
    for (int i = 1; i < 3; i++) {
        if (parts[i] > parts[largest]) {
            largest = i;
        }
        if (parts[i] < parts[smallest]) {
            smallest = i;
        }
    }

    int max = parts[largest];
    int sum = max + parts[smallest];
    int spread = max - parts[smallest];

    *lum = divide_rounded(HLS_MAX * sum, 2 * RGB_MAX);

    if (spread == 0) {
        *sat = 0;
        *hue = HueOfGrey;
        return;
    }

    int sat_range = (*lum <= LumMiddle) ? sum : 2 * RGB_MAX - sum;

    *sat = divide_rounded(HLS_MAX * spread, sat_range);

    int before = parts[(largest + 2) % 3];
    int after = parts[(largest + 1) % 3];
    int angle = largest * HueThird;

    /* Each distance is rounded by itself; rounding their difference could give another hue. */
    angle += divide_rounded(HueSixth * (max - before), spread);
    angle -= divide_rounded(HueSixth * (max - after), spread);
    if (angle < 0) {
        angle += HLS_MAX;
    }
    *hue = angle;
}

static int level_to_part(int level)
{
    return divide_rounded(level * RGB_MAX, HLS_MAX);
}

static COLORREF from_hls(int hue, int sat, int lum)
{
    if (sat == 0) {
        int grey = lum * RGB_MAX / HLS_MAX;

        return RGB(grey, grey, grey);
    }

    int reach = divide_rounded(lum * sat, HLS_MAX);

    /* Subtracting after the rounding matters: a half has to go down in the upper range. */
    if (lum > LumMiddle) {
        reach = sat - reach;
    }

    int angle = hue % HLS_MAX;
    int sixth = angle / HueSixth;
    int steps = angle % HueSixth;

    /* In every second sixth the part on its way is falling, so its low end lies ahead. */
    if (sixth % 2 != 0) {
        steps = HueSixth - steps;
    }

    int low = lum - reach;
    int strongest = level_to_part(lum + reach);
    int weakest = level_to_part(low);
    int between = level_to_part(low + divide_rounded(2 * reach * steps, HueSixth));

    switch (sixth) {
    case 0:
        return RGB(strongest, between, weakest);
    case 1:
        return RGB(between, strongest, weakest);
    case 2:
        return RGB(weakest, strongest, between);
    case 3:
        return RGB(weakest, between, strongest);
    case 4:
        return RGB(between, weakest, strongest);
    default:
        break;
    }

    return RGB(strongest, weakest, between);
}

/* ---- drawing ------------------------------------------------------------------------------ */

static void control_rect(const ColorBox *state, int id, RECT *out)
{
    HWND control = GetDlgItem(state->box, id);

    GetWindowRect(control, out);
    MapWindowPoints(0, state->box, (POINT *) out, 2);
}

static void fill(HDC dc, const RECT *rect, COLORREF color)
{
    HBRUSH brush = CreateSolidBrush(color);

    FillRect(dc, rect, brush);
    DeleteObject(brush);
}

/* A grid's cell, from its control's client rectangle. */
static void cell_rect(const RECT *area, int rows, int index, RECT *out)
{
    int width = (area->right - area->left) / BASIC_COLUMNS;
    int height = (area->bottom - area->top) / rows;
    int column = index % BASIC_COLUMNS;
    int row = index / BASIC_COLUMNS;

    out->left = area->left + column * width;
    out->top = area->top + row * height;
    out->right = out->left + width;
    out->bottom = out->top + height;
}

static void draw_grid(const ColorBox *state, HWND control, HDC dc)
{
    RECT area;
    BOOL basic = GetDlgCtrlID(control) == ID_BASIC;
    int rows = basic ? BASIC_ROWS : CUSTOM_ROWS;
    int focus = basic ? state->basic_focus : state->custom_focus;
    int chosen = basic ? state->basic_chosen : state->custom_chosen;
    BOOL focused = GetFocus() == control;

    GetClientRect(control, &area);
    fill(dc, &area, GetSysColor(COLOR_BTNFACE));
    for (int index = 0; index < rows * BASIC_COLUMNS; index++) {
        RECT cell;
        RECT swatch;

        cell_rect(&area, rows, index, &cell);
        swatch = cell;
        InflateRect(&swatch, -3, -3);
        if (index == chosen) {
            RECT frame = swatch;

            InflateRect(&frame, 2, 2);
            fill(dc, &frame, RGB(0, 0, 0));
        }
        DrawEdge(dc, &swatch, EDGE_SUNKEN, BF_RECT | BF_ADJUST);
        fill(dc, &swatch, basic ? basic_colors[index] : state->custom[index]);
        if (focused && index == focus) {
            RECT frame = cell;

            InflateRect(&frame, -1, -1);
            DrawFocusRect(dc, &frame);
        }
    }
}

/* The colours of the hue and saturation, a block at a time, at the middle luminosity. */
static void draw_matrix(const ColorBox *state, HDC dc)
{
    RECT area;
    int width;
    int height;

    control_rect(state, ID_MATRIX, &area);
    InflateRect(&area, -1, -1);
    width = area.right - area.left;
    height = area.bottom - area.top;
    for (int y = 0; y < height; y += 4) {
        for (int x = 0; x < width; x += 4) {
            RECT block = {area.left + x, area.top + y, area.left + x + 4, area.top + y + 4};
            int hue = x * (HLS_MAX - 1) / (width > 1 ? width - 1 : 1);
            int sat = HLS_MAX - y * HLS_MAX / (height > 1 ? height - 1 : 1);

            if (block.right > area.right) {
                block.right = area.right;
            }
            if (block.bottom > area.bottom) {
                block.bottom = area.bottom;
            }
            fill(dc, &block, from_hls(hue, sat, HLS_MAX / 2));
        }
    }

    /* The cross where the colour is. */
    int x = area.left + state->hue * (width - 1) / (HLS_MAX - 1);
    int y = area.top + (HLS_MAX - state->sat) * (height - 1) / HLS_MAX;
    RECT bar = {x - 1, y - 9, x + 1, y - 3};

    fill(dc, &bar, RGB(0, 0, 0));
    bar = (RECT) {x - 1, y + 3, x + 1, y + 9};
    fill(dc, &bar, RGB(0, 0, 0));
    bar = (RECT) {x - 9, y - 1, x - 3, y + 1};
    fill(dc, &bar, RGB(0, 0, 0));
    bar = (RECT) {x + 3, y - 1, x + 9, y + 1};
    fill(dc, &bar, RGB(0, 0, 0));
}

/* The luminosities of the hue and saturation, white at the top, and the arrow at the colour's. */
static void draw_lum_bar(const ColorBox *state, HDC dc)
{
    RECT area;
    RECT arrow_area;
    int height;

    control_rect(state, ID_LUM_BAR, &area);
    InflateRect(&area, -1, -1);
    height = area.bottom - area.top;
    for (int y = 0; y < height; y += 2) {
        RECT band = {area.left, area.top + y, area.right, area.top + y + 2};

        fill(dc, &band, from_hls(state->hue, state->sat, HLS_MAX - y * HLS_MAX / height));
    }
    arrow_area = (RECT) {area.right + 2, area.top - 6, area.right + 12, area.bottom + 6};
    fill(dc, &arrow_area, GetSysColor(COLOR_BTNFACE));

    int y = area.top + (HLS_MAX - state->lum) * (height - 1) / HLS_MAX;

    for (int step = 0; step < 6; step++) {
        RECT line = {area.right + 2 + step, y - step, area.right + 3 + step, y + step + 1};

        fill(dc, &line, RGB(0, 0, 0));
    }
}

static void draw_sample(const ColorBox *state, HDC dc)
{
    RECT area;

    control_rect(state, ID_SAMPLE, &area);
    InflateRect(&area, -1, -1);
    fill(dc, &area, state->current);
}

static void redraw(ColorBox *state, int id)
{
    HWND control = GetDlgItem(state->box, id);

    if (control != 0) {
        InvalidateRect(control, NULL, TRUE);
    }
}

static void redraw_open_half(ColorBox *state)
{
    RECT area;

    if (!state->full) {
        return;
    }
    control_rect(state, ID_MATRIX, &area);
    InvalidateRect(state->box, &area, FALSE);
    control_rect(state, ID_LUM_BAR, &area);
    area.right += 14;
    area.top -= 8;
    area.bottom += 8;
    InvalidateRect(state->box, &area, FALSE);
    control_rect(state, ID_SAMPLE, &area);
    InvalidateRect(state->box, &area, FALSE);
}

/* ---- the colour ---------------------------------------------------------------------------- */

/*
 * The six edits, the RGB three first: each SetDlgItemInt sends its EN_UPDATE
 * and EN_CHANGE, which the hook sees (99C:50-75).
 */
static void show_numbers(ColorBox *state, BOOL with_rgb)
{
    state->setting = TRUE;
    if (with_rgb) {
        SetDlgItemInt(state->box, ID_RED, GetRValue(state->current), FALSE);
        SetDlgItemInt(state->box, ID_GREEN, GetGValue(state->current), FALSE);
        SetDlgItemInt(state->box, ID_BLUE, GetBValue(state->current), FALSE);
    }
    SetDlgItemInt(state->box, ID_HUE, (UINT) state->hue, FALSE);
    SetDlgItemInt(state->box, ID_SAT, (UINT) state->sat, FALSE);
    SetDlgItemInt(state->box, ID_LUM, (UINT) state->lum, FALSE);
    state->setting = FALSE;
}

static void choose(ColorBox *state, COLORREF color)
{
    state->current = color;
    to_hls(color, &state->hue, &state->sat, &state->lum);
    if (state->full) {
        show_numbers(state, TRUE);
    }
    redraw_open_half(state);
}

/* An edit typed into: the colour from it, the other kind of number shown again. */
static void number_changed(ColorBox *state, int id)
{
    BOOL read = FALSE;
    UINT value = GetDlgItemInt(state->box, id, &read, FALSE);

    if (state->setting || !read) {
        return;
    }
    if (id == ID_RED || id == ID_GREEN || id == ID_BLUE) {
        int red = GetRValue(state->current);
        int green = GetGValue(state->current);
        int blue = GetBValue(state->current);

        value = value > 255 ? 255 : value;
        if (id == ID_RED) {
            red = (int) value;
        } else if (id == ID_GREEN) {
            green = (int) value;
        } else {
            blue = (int) value;
        }
        state->current = RGB(red, green, blue);
        to_hls(state->current, &state->hue, &state->sat, &state->lum);
        show_numbers(state, FALSE);
    } else {
        if (id == ID_HUE) {
            state->hue = (int) (value > HLS_MAX - 1 ? HLS_MAX - 1 : value);
        } else if (id == ID_SAT) {
            state->sat = (int) (value > HLS_MAX ? HLS_MAX : value);
        } else {
            state->lum = (int) (value > HLS_MAX ? HLS_MAX : value);
        }
        state->current = from_hls(state->hue, state->sat, state->lum);
        state->setting = TRUE;
        SetDlgItemInt(state->box, ID_RED, GetRValue(state->current), FALSE);
        SetDlgItemInt(state->box, ID_GREEN, GetGValue(state->current), FALSE);
        SetDlgItemInt(state->box, ID_BLUE, GetBValue(state->current), FALSE);
        state->setting = FALSE;
    }
    redraw_open_half(state);
}

/*
 * The open half's numbers and Add, there folded too but outside the box and
 * disabled; its pictures and their labels stay enabled (86R:167-204).
 */
static const int open_half[] = {723,   ID_HUE,   724, ID_SAT,  725,    ID_LUM,  726,
                                ID_RED, 727,     ID_GREEN, 728, ID_BLUE, ID_ADD, ID_SOLID};

static void open_up(ColorBox *state, BOOL full)
{
    RECT box;

    state->full = full;
    for (unsigned index = 0; index < sizeof(open_half) / sizeof(open_half[0]); index++) {
        HWND control = GetDlgItem(state->box, open_half[index]);

        if (control != 0) {
            EnableWindow(control, full);
        }
    }
    GetWindowRect(state->box, &box);
    if (box.right - box.left != (full ? OPEN_WIDTH : FOLDED_WIDTH)) {
        SetWindowPos(state->box, 0, box.left, box.top, full ? OPEN_WIDTH : FOLDED_WIDTH,
                     box.bottom - box.top, SWP_NOZORDER | SWP_NOREDRAW_FLAG | SWP_NOACTIVATE);
        /*
         * Opened while it shows, by Define Custom Colors, the box draws the
         * half it gained, the matrix there among it, as Paint's Edit Colors
         * did on Windows 95 (run 12's PA34; PROVISIONAL: which messages
         * draw it is not measured).
         */
        if (IsWindowVisible(state->box)) {
            RedrawWindow(state->box, NULL, NULL,
                         RDW_INVALIDATE_FLAG | RDW_ERASE_FLAG | RDW_FRAME_FLAG |
                             RDW_ALLCHILDREN_FLAG);
        }
    }
    if (full) {
        EnableWindow(GetDlgItem(state->box, ID_DEFINE), FALSE);
        show_numbers(state, TRUE);
    }
}

/* ---- the grids' keys --------------------------------------------------------------------- */

static LRESULT WINAPI grid_procedure(HWND control, UINT message, WPARAM wparam, LPARAM lparam)
{
    ColorBox *state = color_of(GetParent(control));
    BOOL basic = GetDlgCtrlID(control) == ID_BASIC;

    if (state == NULL) {
        return DefWindowProcA(control, message, wparam, lparam);
    }
    switch (message) {
    case WM_GETDLGCODE_MESSAGE:
        return DLGC_WANTARROWS_CODE;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(control, &paint);

        draw_grid(state, control, dc);
        EndPaint(control, &paint);
        return 0;
    }
    case WM_SETFOCUS_MESSAGE:
    case WM_KILLFOCUS_MESSAGE:
        InvalidateRect(control, NULL, FALSE);
        break;
    case WM_KEYDOWN: {
        int rows = basic ? BASIC_ROWS : CUSTOM_ROWS;
        int *focus = basic ? &state->basic_focus : &state->custom_focus;
        int column = *focus % BASIC_COLUMNS;
        int row = *focus / BASIC_COLUMNS;

        /* The arrows move the focus frame only; Space picks its colour (99C:20-34). */
        if (wparam == VK_LEFT_KEY) {
            column = (column + BASIC_COLUMNS - 1) % BASIC_COLUMNS;
        } else if (wparam == VK_RIGHT_KEY) {
            column = (column + 1) % BASIC_COLUMNS;
        } else if (wparam == VK_UP_KEY) {
            row = (row + rows - 1) % rows;
        } else if (wparam == VK_DOWN_KEY) {
            row = (row + 1) % rows;
        } else if (wparam == VK_SPACE_KEY) {
            if (basic) {
                state->basic_chosen = *focus;
                state->custom_chosen = -1;
                choose(state, basic_colors[*focus]);
            } else {
                state->custom_chosen = *focus;
                state->basic_chosen = -1;
                choose(state, state->custom[*focus]);
            }
            redraw(state, ID_BASIC);
            redraw(state, ID_CUSTOM);
            return 0;
        } else {
            break;
        }
        *focus = row * BASIC_COLUMNS + column;
        InvalidateRect(control, NULL, FALSE);
        return 0;
    }
    default:
        break;
    }

    return CallWindowProcA(state->static_procedure, control, message, wparam, lparam);
}

/* A click: a grid's colour, the matrix's hue and saturation, the bar's luminosity. */
static void clicked(ColorBox *state, POINT at)
{
    RECT area;

    for (int grid = 0; grid < 2; grid++) {
        int id = grid == 0 ? ID_BASIC : ID_CUSTOM;
        int rows = grid == 0 ? BASIC_ROWS : CUSTOM_ROWS;

        control_rect(state, id, &area);
        if (!PtInRect(&area, at)) {
            continue;
        }
        for (int index = 0; index < rows * BASIC_COLUMNS; index++) {
            RECT cell;
            RECT inside = {0, 0, area.right - area.left, area.bottom - area.top};
            POINT local = {at.x - area.left, at.y - area.top};

            cell_rect(&inside, rows, index, &cell);
            if (PtInRect(&cell, local)) {
                SetFocus(GetDlgItem(state->box, id));
                if (grid == 0) {
                    state->basic_focus = state->basic_chosen = index;
                    state->custom_chosen = -1;
                    choose(state, basic_colors[index]);
                } else {
                    state->custom_focus = state->custom_chosen = index;
                    state->basic_chosen = -1;
                    choose(state, state->custom[index]);
                }
                redraw(state, ID_BASIC);
                redraw(state, ID_CUSTOM);
                return;
            }
        }
    }
    if (!state->full) {
        return;
    }
    control_rect(state, ID_MATRIX, &area);
    if (PtInRect(&area, at)) {
        int width = area.right - area.left - 2;
        int height = area.bottom - area.top - 2;

        state->hue = (at.x - area.left - 1) * (HLS_MAX - 1) / (width > 1 ? width - 1 : 1);
        state->sat = HLS_MAX - (at.y - area.top - 1) * HLS_MAX / (height > 1 ? height - 1 : 1);
        state->hue = state->hue < 0 ? 0 : state->hue > HLS_MAX - 1 ? HLS_MAX - 1 : state->hue;
        state->sat = state->sat < 0 ? 0 : state->sat > HLS_MAX ? HLS_MAX : state->sat;
        state->current = from_hls(state->hue, state->sat, state->lum);
        show_numbers(state, TRUE);
        redraw_open_half(state);
        return;
    }
    control_rect(state, ID_LUM_BAR, &area);
    area.right += 12;
    if (PtInRect(&area, at)) {
        int height = area.bottom - area.top - 2;

        state->lum = HLS_MAX - (at.y - area.top - 1) * HLS_MAX / (height > 1 ? height - 1 : 1);
        state->lum = state->lum < 0 ? 0 : state->lum > HLS_MAX ? HLS_MAX : state->lum;
        state->current = from_hls(state->hue, state->sat, state->lum);
        show_numbers(state, TRUE);
        redraw_open_half(state);
    }
}

/* ---- the box ------------------------------------------------------------------------------ */

static void set_up(ColorBox *state)
{
    CHOOSECOLORA *caller = state->caller;
    HWND box = state->box;

    for (int index = 0; index < CUSTOM_COUNT; index++) {
        state->custom[index] = caller->lpCustColors != NULL ? caller->lpCustColors[index]
                                                            : RGB(255, 255, 255);
    }
    state->current = (caller->Flags & CC_RGBINIT) != 0 ? caller->rgbResult : RGB(0, 0, 0);
    to_hls(state->current, &state->hue, &state->sat, &state->lum);
    state->basic_focus = 0;
    state->basic_chosen = -1;
    state->custom_chosen = -1;
    for (int index = 0; index < BASIC_ROWS * BASIC_COLUMNS; index++) {
        if (basic_colors[index] == state->current) {
            state->basic_focus = state->basic_chosen = index;
            break;
        }
    }
    for (int id = ID_HUE; id <= ID_BLUE; id++) {
        SendDlgItemMessageA(box, id, EM_LIMITTEXT, EN_LIMIT, 0);
    }
    if ((caller->Flags & CC_SHOWHELP) == 0) {
        ShowWindow(GetDlgItem(box, PSH_HELP), SW_HIDE);
        EnableWindow(GetDlgItem(box, PSH_HELP), FALSE);
    }
    if ((caller->Flags & CC_PREVENTFULLOPEN) != 0) {
        EnableWindow(GetDlgItem(box, ID_DEFINE), FALSE);
    }
    state->static_procedure = (WNDPROC) GetWindowLongA(GetDlgItem(box, ID_BASIC), GWL_WNDPROC);
    SetWindowLongA(GetDlgItem(box, ID_BASIC), GWL_WNDPROC, (LONG) grid_procedure);
    SetWindowLongA(GetDlgItem(box, ID_CUSTOM), GWL_WNDPROC, (LONG) grid_procedure);

    /* The solid colour's button is only its mnemonic: no tab stop (86R:173, 281). */
    HWND solid = GetDlgItem(box, ID_SOLID);

    SetWindowLongA(solid, GWL_STYLE, GetWindowLongA(solid, GWL_STYLE) & ~WS_TABSTOP_STYLE);
}

static void accept(ColorBox *state)
{
    CHOOSECOLORA *caller = state->caller;

    if (state->hook != NULL) {
        state->told = *caller;
        state->told.rgbResult = state->current;
        if (state->hook(state->box, state->ok_message, 0, (LPARAM) &state->told) != 0) {
            return;
        }
    }
    caller->rgbResult = state->current;
    if (caller->lpCustColors != NULL) {
        for (int index = 0; index < CUSTOM_COUNT; index++) {
            caller->lpCustColors[index] = state->custom[index];
        }
    }
    state->ended = TRUE;
    EndDialog(state->box, TRUE);
}

static BOOL WINAPI color_procedure(HWND box, UINT message, WPARAM wparam, LPARAM lparam)
{
    ColorBox *state = color_of(box);
    BOOL answer;

    if (message == WM_INITDIALOG) {
        state = making;
        making = NULL;
        if (state == NULL) {
            return FALSE;
        }
        state->box = box;
        SetPropA(box, "F95ColorBox", (HANDLE) state);
        set_up(state);

        /* The hook hears the box folded or opened, then its own WM_INITDIALOG (86R:130-134). */
        state->ready = TRUE;
        open_up(state, (state->caller->Flags & CC_FULLOPEN) != 0);

        /* Opened from the start, the numbers are told twice (86R:218-241; PROVISIONAL why). */
        if (state->full) {
            show_numbers(state, TRUE);
        }
        answer = TRUE;
        if (state->hook != NULL) {
            state->told = *state->caller;
            answer = state->hook(box, message, wparam, (LPARAM) &state->told) != 0;
        }
        /*
         * The box shows itself straight after the hook's WM_INITDIALOG and
         * answers TRUE, so the dialog manager gives the basic colours the
         * focus and asks the default button after (86R:130-142, 99C:18: 720;
         * the order of run 12's Q100CFND dm1): MFC, which centres a box still
         * hidden after its WM_INITDIALOG, left Paint's Edit Colors where its
         * template put it (PA33). A hook's FALSE is the box's answer
         * (PROVISIONAL: no probe's hook answered FALSE).
         */
        ShowWindow(box, SW_SHOW);
        return answer;
    }
    if (state == NULL || !state->ready) {
        return FALSE;
    }
    if (state->hook != NULL && !state->ended && state->hook(box, message, wparam, lparam) != 0) {
        return TRUE;
    }
    if (message == state->setrgb_message) {
        choose(state, (COLORREF) lparam);
        redraw(state, ID_BASIC);
        return TRUE;
    }
    switch (message) {
    case WM_COMMAND: {
        int id = (int) (wparam & 0xFFFF);
        int code = (int) (wparam >> 16);

        if (id == IDOK) {
            accept(state);
        } else if (id == IDCANCEL) {
            state->ended = TRUE;
            EndDialog(box, FALSE);
        } else if (id == ID_DEFINE) {
            open_up(state, TRUE);
            SetFocus(GetDlgItem(box, ID_HUE));
        } else if (id == ID_ADD) {
            /*
             * The first slot takes the first colour added (99C:94, 105); the
             * next one each after it, round to the first (PROVISIONAL: no
             * box added two).
             */
            state->custom[state->custom_next] = state->current;
            state->custom_next = (state->custom_next + 1) % CUSTOM_COUNT;
            redraw(state, ID_CUSTOM);
        } else if (id == PSH_HELP) {
            SendMessageA(state->caller->hwndOwner, state->help_message, (WPARAM) box,
                         (LPARAM) state->caller);
        } else if (id >= ID_HUE && id <= ID_BLUE && code == EN_CHANGE_CODE) {
            number_changed(state, id);
        }
        return TRUE;
    }
    case WM_LBUTTONDOWN: {
        POINT at = {(short) (lparam & 0xFFFF), (short) (lparam >> 16)};

        clicked(state, at);
        return TRUE;
    }
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(box, &paint);

        if (state->full) {
            draw_matrix(state, dc);
            draw_lum_bar(state, dc);
            draw_sample(state, dc);
        }
        EndPaint(box, &paint);
        return TRUE;
    }
    case WM_DESTROY:
        RemovePropA(box, "F95ColorBox");
        return FALSE;
    default:
        return FALSE;
    }
}

/*
 * #1. A structure of another size is refused as Windows 95 refuses it
 * (CDERR_STRUCTSIZE); the box runs modal over its owner and answers TRUE with
 * the colour and the custom colours written back, or FALSE with nothing.
 */
BOOL WINAPI ChooseColorA(void *lpcc)
{
    CHOOSECOLORA *caller = (CHOOSECOLORA *) lpcc;
    ColorBox *state;
    const void *dialog = NULL;
    HINSTANCE instance = comdlg32_instance;
    DWORD error;
    int answer;

    if (caller == NULL || caller->lStructSize != CHOOSECOLOR_SIZE) {
        comdlg32_error = CDERR_STRUCTSIZE;
        return FALSE;
    }
    if ((caller->Flags & CC_ENABLETEMPLATEHANDLE) != 0) {
        dialog = (const void *) caller->hInstance;
        instance = 0;
    } else {
        HINSTANCE from = (caller->Flags & CC_ENABLETEMPLATE) != 0 ? (HINSTANCE) caller->hInstance
                                                                  : comdlg32_instance;
        const char *name = (caller->Flags & CC_ENABLETEMPLATE) != 0 ? caller->lpTemplateName
                                                                    : "CHOOSECOLOR";
        HANDLE found = FindResourceA(from, name, RT_DIALOG);
        HANDLE loaded = found != 0 ? LoadResource(from, found) : 0;

        dialog = loaded != 0 ? LockResource(loaded) : NULL;
        instance = from;
    }
    if (dialog == NULL) {
        comdlg32_error = CDERR_FINDRESFAILURE;
        return FALSE;
    }
    state = (ColorBox *) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(ColorBox));
    if (state == NULL) {
        comdlg32_error = CDERR_MEMALLOCFAILURE;
        return FALSE;
    }
    state->caller = caller;
    state->hook = (caller->Flags & CC_ENABLEHOOK) != 0 ? caller->lpfnHook : NULL;
    state->ok_message = RegisterWindowMessageA(COLOROKSTRING);
    state->setrgb_message = RegisterWindowMessageA(SETRGBSTRING);
    state->help_message = RegisterWindowMessageA(HELPMSGSTRING);
    comdlg32_error = 0;
    error = GetLastError();
    making = state;
    answer = DialogBoxIndirectParamA(instance, dialog, caller->hwndOwner, color_procedure, 0);
    making = NULL;
    HeapFree(GetProcessHeap(), 0, state);

    /* The last error is 0 after the box, OK or Cancel (99C:32, 103; 86R:210, 318). */
    (void) error;
    SetLastError(0);

    return answer == TRUE ? TRUE : FALSE;
}
