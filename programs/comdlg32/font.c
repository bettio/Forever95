/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ChooseFontA's box. This is a 32-bit dialog laid out as Windows 95's
 * (401x344), behaving as it was measured to (86R:326-522; 99C:107-237): the
 * families the screen has, their styles and sizes, the effects and the sample;
 * the hook sees WM_INITDIALOG first, with a copy of the caller's structure,
 * and every message after it before the box does. Flags gain 0x20000000
 * whatever the answer (99C:138, 189, 217, 243).
 *
 * The families are this system's, which are not Windows 95's: its font table
 * has no TrueType face, and the families GDI reports as TrueType are drawn
 * with raster faces (ADR-256). The line under the sample says a TrueType
 * family is one, as Windows 95's does (WP12), and is empty for a raster one
 * (Q86RISK r40), in my words.
 */

#include "comdlg32.h"

#define CHOOSEFONT_SIZE 60

#define HEAP_ZERO_MEMORY_FLAG 0x00000008UL
#define BST_UNCHECKED_STATE 0
#define DWL_MSGRESULT_INDEX 0
#define MB_ICONINFORMATION_FLAG 0x0040U

#define CF_SCREENFONTS 0x00000001UL
#define CF_SHOWHELP 0x00000004UL
#define CF_ENABLEHOOK 0x00000008UL
#define CF_ENABLETEMPLATE 0x00000010UL
#define CF_ENABLETEMPLATEHANDLE 0x00000020UL
#define CF_INITTOLOGFONTSTRUCT 0x00000040UL
#define CF_USESTYLE 0x00000080UL
#define CF_EFFECTS 0x00000100UL
#define CF_APPLY 0x00000200UL
#define CF_NOVECTORFONTS 0x00000800UL
#define CF_NOSIMULATIONS 0x00001000UL
#define CF_LIMITSIZE 0x00002000UL
#define CF_FIXEDPITCHONLY 0x00004000UL
#define CF_SCALABLEONLY 0x00020000UL
#define CF_TTONLY 0x00040000UL
#define OEM_CHARSET 255
/* What the 16-bit box adds on its way back (99C:138). */
#define CF_RETURNED 0x20000000UL

#define BOLD_FONTTYPE 0x0100
#define ITALIC_FONTTYPE 0x0200
#define REGULAR_FONTTYPE 0x0400
#define SCREEN_FONTTYPE 0x2000
#define RASTER_FONTTYPE 0x0001
#define TRUETYPE_FONTTYPE 0x0004

#define WM_CHOOSEFONT_GETLOGFONT (0x0400 + 1)
#define WM_MEASUREITEM_MESSAGE 0x002C
#define WM_GETFONT_MESSAGE 0x0031
#define WM_NCDESTROY_MESSAGE 0x0082
#define SYSTEM_FONT_OBJECT 13
#define CBS_KIND_MASK 0x0003
#define CBS_DROPDOWNLIST_KIND 0x0003
/* The tick and the TrueType mark beside a family are 12 high: no row is less (PROVISIONAL). */
#define ROW_BITMAP_HEIGHT 12
#define WM_DRAWITEM_MESSAGE 0x002B
#define ODS_SELECTED_STATE 0x0001
#define ODS_FOCUS_STATE 0x0010

/* The controls, as font.dlg numbers them. */
#define ID_FAMILY 1136
#define ID_STYLE 1137
#define ID_SIZE 1138
#define ID_COLOR 1139
#define ID_SCRIPT 1140
#define ID_STRIKEOUT 1040
#define ID_UNDERLINE 1041
#define ID_EFFECTS 1072
#define ID_SAMPLE_GROUP 1073
#define ID_SAMPLE 1092
#define ID_DESCRIPTION 1093
#define ID_COLOR_LABEL 1091
#define ID_APPLY 1026
#define PSH_HELP 1038

#define CBN_SELCHANGE_CODE 1
#define CB_ADDSTRING_MESSAGE 0x0143
#define CB_RESETCONTENT_MESSAGE 0x014B
#define CB_SETITEMDATA_MESSAGE 0x0151
#define CB_GETITEMDATA_MESSAGE 0x0150
#define CB_GETCURSEL_MESSAGE 0x0147
#define CB_SETCURSEL_MESSAGE 0x014E
#define CB_FINDSTRINGEXACT_MESSAGE 0x0158
#define CB_GETLBTEXT_MESSAGE 0x0148
#define CB_GETCOUNT_MESSAGE 0x0146
#define CB_INSERTSTRING_MESSAGE 0x014A
#define CB_SETEDITSEL_MESSAGE 0x0142
#define WM_GETTEXT_MESSAGE 0x000D

#define LF_FACESIZE 32
#define FAMILIES_MAX 64
#define SIZES_MAX 32
#define FIXED_PITCH_BIT 0x01

typedef UINT(WINAPI *LPCFHOOKPROC)(HWND, UINT, WPARAM, LPARAM);

typedef struct
{
    LONG lfHeight;
    LONG lfWidth;
    LONG lfEscapement;
    LONG lfOrientation;
    LONG lfWeight;
    BYTE lfItalic;
    BYTE lfUnderline;
    BYTE lfStrikeOut;
    BYTE lfCharSet;
    BYTE lfOutPrecision;
    BYTE lfClipPrecision;
    BYTE lfQuality;
    BYTE lfPitchAndFamily;
    char lfFaceName[LF_FACESIZE];
} LOGFONTA;

typedef struct
{
    DWORD lStructSize;
    HWND hwndOwner;
    HDC hDC;
    LOGFONTA *lpLogFont;
    int iPointSize;
    DWORD Flags;
    COLORREF rgbColors;
    LPARAM lCustData;
    LPCFHOOKPROC lpfnHook;
    const char *lpTemplateName;
    HINSTANCE hInstance;
    char *lpszStyle;
    WORD nFontType;
    WORD missing_alignment;
    int nSizeMin;
    int nSizeMax;
} CHOOSEFONTA;

typedef int(WINAPI *FONTENUMPROCA)(const LOGFONTA *, const TEXTMETRICA *, DWORD, LPARAM);

__declspec(dllimport) int WINAPI EnumFontFamiliesA(HDC hdc, const char *lpszFamily,
                                                   FONTENUMPROCA lpEnumFontFamProc, LPARAM lParam);
__declspec(dllimport) HGDIOBJ WINAPI CreateFontIndirectA(const LOGFONTA *lplf);

typedef struct
{
    char name[LF_FACESIZE];
    DWORD type;
    BYTE pitch_and_family;
} FontFamily;

typedef struct
{
    CHOOSEFONTA *caller;
    CHOOSEFONTA told;
    LPCFHOOKPROC hook;
    HWND box;
    FontFamily families[FAMILIES_MAX];
    int family_count;
    int sizes[SIZES_MAX];
    int size_count;
    BOOL ready;
    BOOL prompted;
    /* Whether a family's sizes were ever listed, which leaves the last error 0. */
    BOOL sized;
    HGDIOBJ sample;
    /* What each style's item holds: the font it stands for (86R:402-405: d=big). */
    LOGFONTA style_fonts[4];
} FontBox;

/* The 16 colours Effects offers, with the names it shows them by (86R:435-451). */
static const struct
{
    COLORREF color;
    const char *name;
} effect_colors[16] = {
    {0x000000, "Black"},  {0x000080, "Maroon"}, {0x008000, "Green"},   {0x008080, "Olive"},
    {0x800000, "Navy"},   {0x800080, "Purple"}, {0x808000, "Teal"},    {0x808080, "Gray"},
    {0xC0C0C0, "Silver"}, {0x0000FF, "Red"},    {0x00FF00, "Lime"},    {0x00FFFF, "Yellow"},
    {0xFF0000, "Blue"},   {0xFF00FF, "Fuchsia"}, {0xFFFF00, "Aqua"},   {0xFFFFFF, "White"},
};

/* A scalable face's sizes; a raster face offers the ones it has (86R:410-416: 8 to 24). */
static const int scalable_sizes[] = {8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72};

static const char *const styles[4] = {"Regular", "Italic", "Bold", "Bold Italic"};

static FontBox *making;

static FontBox *font_of(HWND box)
{
    return (FontBox *) GetPropA(box, "F95FontBox");
}

static void zero_memory(void *to, DWORD size)
{
    BYTE *at = (BYTE *) to;

    while (size-- != 0) {
        *at++ = 0;
    }
}

static void copy_face(char *to, const char *from)
{
    int length = 0;

    while (from[length] != '\0' && length < LF_FACESIZE - 1) {
        to[length] = from[length];
        length++;
    }
    to[length] = '\0';
}

/* ---- the families ------------------------------------------------------------------------- */

static int WINAPI family_found(const LOGFONTA *font, const TEXTMETRICA *metrics, DWORD type,
                               LPARAM parameter)
{
    FontBox *state = (FontBox *) parameter;
    DWORD flags = state->caller->Flags;

    (void) metrics;
    if (state->family_count == FAMILIES_MAX) {
        return 0;
    }
    if ((flags & CF_TTONLY) != 0 && (type & TRUETYPE_FONTTYPE) == 0) {
        return 1;
    }
    if ((flags & CF_SCALABLEONLY) != 0 && (type & TRUETYPE_FONTTYPE) == 0) {
        return 1;
    }
    if ((flags & CF_FIXEDPITCHONLY) != 0 && (font->lfPitchAndFamily & FIXED_PITCH_BIT) == 0) {
        return 1;
    }
    /*
     * CF_NOVECTORFONTS, which is CF_NOOEMFONTS too, leaves out the OEM_CHARSET
     * families: WordPad's Font box, which asks it, listed neither Terminal nor
     * Modern, both listed for the screen's fonts (CC:215-228, WP2:154-166).
     * PROVISIONAL: the reference had no vector face of another charset, so
     * whether a vector face is left out for being one is not known.
     */
    if ((flags & CF_NOVECTORFONTS) != 0 && font->lfCharSet == OEM_CHARSET) {
        return 1;
    }
    for (int index = 0; index < state->family_count; index++) {
        if (lstrcmpiA(state->families[index].name, font->lfFaceName) == 0) {
            return 1;
        }
    }

    FontFamily *family = &state->families[state->family_count++];

    copy_face(family->name, font->lfFaceName);
    family->type = type;
    family->pitch_and_family = font->lfPitchAndFamily;

    return 1;
}

/* A raster face's strike, as a size in points: its cell less its internal leading. */
static int WINAPI size_found(const LOGFONTA *font, const TEXTMETRICA *metrics, DWORD type,
                             LPARAM parameter)
{
    FontBox *state = (FontBox *) parameter;
    int points = ((metrics->tmHeight - metrics->tmInternalLeading) * 72 + 48) / 96;

    (void) font;
    (void) type;
    if (state->size_count == SIZES_MAX) {
        return 0;
    }
    for (int index = 0; index < state->size_count; index++) {
        if (state->sizes[index] == points) {
            return 1;
        }
    }
    state->sizes[state->size_count++] = points;

    return 1;
}

static const FontFamily *chosen_family(const FontBox *state)
{
    int index = (int) SendDlgItemMessageA(state->box, ID_FAMILY, CB_GETCURSEL_MESSAGE, 0, 0);
    char name[LF_FACESIZE];

    if (index < 0 || SendDlgItemMessageA(state->box, ID_FAMILY, CB_GETLBTEXT_MESSAGE, (WPARAM) index,
                                         (LPARAM) name) <= 0) {
        return NULL;
    }
    for (int family = 0; family < state->family_count; family++) {
        if (lstrcmpiA(state->families[family].name, name) == 0) {
            return &state->families[family];
        }
    }

    return NULL;
}

static BOOL size_allowed(const FontBox *state, int points)
{
    const CHOOSEFONTA *caller = state->caller;

    return (caller->Flags & CF_LIMITSIZE) == 0 ||
           (points >= caller->nSizeMin && points <= caller->nSizeMax);
}

/* The sizes of the family chosen, the size typed kept where it can be. */
static void fill_sizes(FontBox *state)
{
    const FontFamily *family = chosen_family(state);
    HWND list = GetDlgItem(state->box, ID_SIZE);
    char typed[16];

    typed[0] = '\0';
    GetWindowTextA(list, typed, sizeof(typed));
    state->size_count = 0;
    state->sized = state->sized || family != NULL;
    if (family != NULL && (family->type & TRUETYPE_FONTTYPE) == 0) {
        HDC dc = GetDC(0);

        EnumFontFamiliesA(dc, family->name, size_found, (LPARAM) state);
        ReleaseDC(0, dc);
    } else if (family != NULL) {
        for (unsigned index = 0; index < sizeof(scalable_sizes) / sizeof(scalable_sizes[0]);
             index++) {
            state->sizes[state->size_count++] = scalable_sizes[index];
        }
    }
    for (int index = 1; index < state->size_count; index++) {
        for (int back = index; back > 0 && state->sizes[back - 1] > state->sizes[back]; back--) {
            int size = state->sizes[back];

            state->sizes[back] = state->sizes[back - 1];
            state->sizes[back - 1] = size;
        }
    }
    SendMessageA(list, CB_RESETCONTENT_MESSAGE, 0, 0);
    for (int index = 0, place = 0; index < state->size_count; index++) {
        char text[8];
        int at;

        if (!size_allowed(state, state->sizes[index])) {
            continue;
        }
        /*
         * In order of size, each at its own place, which the list's CBS_SORT
         * leaves alone (99C:155-157: 8, 10, 12).
         */
        wsprintfA(text, "%d", state->sizes[index]);
        at = (int) SendMessageA(list, CB_INSERTSTRING_MESSAGE, (WPARAM) place++, (LPARAM) text);
        SendMessageA(list, CB_SETITEMDATA_MESSAGE, (WPARAM) at, (LPARAM) state->sizes[index]);
    }
    if (typed[0] != '\0') {
        int at = (int) SendMessageA(list, CB_FINDSTRINGEXACT_MESSAGE, (WPARAM) -1, (LPARAM) typed);

        if (at >= 0) {
            SendMessageA(list, CB_SETCURSEL_MESSAGE, (WPARAM) at, 0);
        } else {
            SetWindowTextA(list, typed);
        }
    }
}

static void fill_styles(FontBox *state)
{
    HWND list = GetDlgItem(state->box, ID_STYLE);
    int kept = (int) SendMessageA(list, CB_GETCURSEL_MESSAGE, 0, 0);

    SendMessageA(list, CB_RESETCONTENT_MESSAGE, 0, 0);
    for (int index = 0; index < 4; index++) {
        LOGFONTA *font = &state->style_fonts[index];
        int at = (int) SendMessageA(list, CB_ADDSTRING_MESSAGE, 0, (LPARAM) styles[index]);

        zero_memory(font, sizeof(*font));
        font->lfWeight = index >= 2 ? 700 : 400;
        font->lfItalic = (BYTE) (index == 1 || index == 3);
        SendMessageA(list, CB_SETITEMDATA_MESSAGE, (WPARAM) at, (LPARAM) font);
    }
    SendMessageA(list, CB_SETCURSEL_MESSAGE, (WPARAM) (kept >= 0 ? kept : 0), 0);
}

/* The styles' fonts given up as the box ends, each item told deleted (86R:471-474). */
static void drop_styles(const FontBox *state)
{
    SendDlgItemMessageA(state->box, ID_STYLE, CB_RESETCONTENT_MESSAGE, 0, 0);
}

/* ---- the font ----------------------------------------------------------------------------- */

static int chosen_size(const FontBox *state)
{
    char text[16];
    int points = 0;

    text[0] = '\0';
    GetDlgItemTextA(state->box, ID_SIZE, text, sizeof(text));
    for (const char *at = text; *at >= '0' && *at <= '9'; at++) {
        points = points * 10 + (*at - '0');
    }

    return points;
}

/* The LOGFONT the box stands for (99C:128-140: Arial Bold 12 is -16, 700, 3, 1, 0x22). */
static void make_logfont(const FontBox *state, LOGFONTA *out)
{
    const FontFamily *family = chosen_family(state);
    int style = (int) SendDlgItemMessageA(state->box, ID_STYLE, CB_GETCURSEL_MESSAGE, 0, 0);
    int points = chosen_size(state);

    zero_memory(out, sizeof(*out));
    out->lfHeight = -((points * 96 + 36) / 72);
    out->lfWeight = style == 2 || style == 3 ? 700 : 400;
    out->lfItalic = (BYTE) (style == 1 || style == 3);
    out->lfUnderline = (BYTE) (IsDlgButtonChecked(state->box, ID_UNDERLINE) == BST_CHECKED);
    out->lfStrikeOut = (BYTE) (IsDlgButtonChecked(state->box, ID_STRIKEOUT) == BST_CHECKED);
    out->lfOutPrecision = 3;
    out->lfQuality = 1;
    if (family != NULL) {
        out->lfPitchAndFamily = family->pitch_and_family;
        copy_face(out->lfFaceName, family->name);
    }
}

/* The line under the sample, saying whether the family is TrueType. */
static void describe_family(const FontBox *state)
{
    const FontFamily *family = chosen_family(state);
    char words[64];

    words[0] = '\0';
    if (family != NULL && (family->type & TRUETYPE_FONTTYPE) != 0) {
        LoadStringA(comdlg32_instance, COMDLG32_STRING_TRUETYPE, words, sizeof(words));
    }
    SetDlgItemTextA(state->box, ID_DESCRIPTION, words);
}

static void show_sample(FontBox *state)
{
    LOGFONTA font;
    RECT area;

    make_logfont(state, &font);
    if (state->sample != 0) {
        DeleteObject(state->sample);
    }
    state->sample = CreateFontIndirectA(&font);
    GetWindowRect(GetDlgItem(state->box, ID_SAMPLE), &area);
    MapWindowPoints(0, state->box, (POINT *) &area, 2);
    InvalidateRect(state->box, &area, TRUE);
}

static void draw_sample(const FontBox *state, HDC dc)
{
    RECT area;
    RECT frame;
    SIZE size;
    HGDIOBJ old;
    int color = (int) SendDlgItemMessageA(state->box, ID_COLOR, CB_GETCURSEL_MESSAGE, 0, 0);

    GetWindowRect(GetDlgItem(state->box, ID_SAMPLE), &area);
    MapWindowPoints(0, state->box, (POINT *) &area, 2);
    /* The sample's place is framed sunken, as Windows 95's box frames it (run 12's WP12). */
    frame = area;
    DrawEdge(dc, &frame, EDGE_SUNKEN, BF_RECT);
    old = SelectObject(dc, state->sample != 0 ? state->sample : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color >= 0 && color < 16 ? effect_colors[color].color : 0);
    GetTextExtentPoint32A(dc, "AaBbYyZz", 8, &size);
    TextOutA(dc, area.left + (area.right - area.left - size.cx) / 2,
             area.top + (area.bottom - area.top - size.cy) / 2, "AaBbYyZz", 8);
    SelectObject(dc, old);
}

/* A list's row: its text, a colour's swatch before the name in Effects' Color. */
static void draw_item(const FontBox *state, const DRAWITEMSTRUCT *draw)
{
    char text[LF_FACESIZE];
    RECT area = draw->rcItem;
    BOOL chosen = (draw->itemState & ODS_SELECTED_STATE) != 0;

    (void) state;
    FillRect(draw->hDC, &area, GetSysColorBrush(chosen ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    if ((int) draw->itemID < 0) {
        return;
    }
    text[0] = '\0';
    SendMessageA(draw->hwndItem, CB_GETLBTEXT_MESSAGE, draw->itemID, (LPARAM) text);
    SetBkMode(draw->hDC, TRANSPARENT);
    SetTextColor(draw->hDC, GetSysColor(chosen ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    if (draw->CtlID == ID_COLOR) {
        RECT swatch = {area.left + 2, area.top + 2, area.left + 24, area.bottom - 2};
        HBRUSH brush = CreateSolidBrush((COLORREF) draw->itemData);

        FillRect(draw->hDC, &swatch, brush);
        DeleteObject(brush);
        FrameRect(draw->hDC, &swatch, (HBRUSH) GetStockObject(BLACK_BRUSH));
        area.left += 28;
    } else {
        area.left += 2;
    }
    TextOutA(draw->hDC, area.left, area.top, text, lstrlenA(text));
    if ((draw->itemState & ODS_FOCUS_STATE) != 0) {
        DrawFocusRect(draw->hDC, &draw->rcItem);
    }
}

/* ---- the box ------------------------------------------------------------------------------ */

static void hide(HWND box, int id)
{
    HWND control = GetDlgItem(box, id);

    if (control != 0) {
        ShowWindow(control, SW_HIDE);
        EnableWindow(control, FALSE);
    }
}

static void set_up(FontBox *state)
{
    CHOOSEFONTA *caller = state->caller;
    HWND box = state->box;
    HDC dc = GetDC(0);
    HWND families = GetDlgItem(box, ID_FAMILY);

    EnumFontFamiliesA(dc, NULL, family_found, (LPARAM) state);
    ReleaseDC(0, dc);
    for (int index = 0; index < state->family_count; index++) {
        int at = (int) SendMessageA(families, CB_ADDSTRING_MESSAGE, 0,
                                    (LPARAM) state->families[index].name);

        /* Each family's item data is its kind, as the screen's (99C:206-237: 0x2004, 0x2001). */
        SendMessageA(families, CB_SETITEMDATA_MESSAGE, (WPARAM) at,
                     (LPARAM) (SCREEN_FONTTYPE | (state->families[index].type & 0xFF)));
    }
    fill_styles(state);
    if ((caller->Flags & CF_EFFECTS) != 0) {
        for (int index = 0; index < 16; index++) {
            int at = (int) SendDlgItemMessageA(box, ID_COLOR, CB_ADDSTRING_MESSAGE, 0,
                                               (LPARAM) effect_colors[index].name);

            SendDlgItemMessageA(box, ID_COLOR, CB_SETITEMDATA_MESSAGE, (WPARAM) at,
                                (LPARAM) effect_colors[index].color);
            if (effect_colors[index].color == caller->rgbColors) {
                SendDlgItemMessageA(box, ID_COLOR, CB_SETCURSEL_MESSAGE, (WPARAM) at, 0);
            }
        }
    } else {
        hide(box, ID_EFFECTS);
        hide(box, ID_STRIKEOUT);
        hide(box, ID_UNDERLINE);
        hide(box, ID_COLOR_LABEL);
        hide(box, ID_COLOR);
    }
    SendDlgItemMessageA(box, ID_SCRIPT, CB_ADDSTRING_MESSAGE, 0, (LPARAM) "Western");
    SendDlgItemMessageA(box, ID_SCRIPT, CB_SETCURSEL_MESSAGE, 0, 0);
    if ((caller->Flags & CF_APPLY) == 0) {
        hide(box, ID_APPLY);
    }
    if ((caller->Flags & CF_SHOWHELP) == 0) {
        hide(box, PSH_HELP);
    }

    /* The caller's font, when its face is offered; nothing chosen otherwise (99C:206-237). */
    if ((caller->Flags & CF_INITTOLOGFONTSTRUCT) != 0 && caller->lpLogFont != NULL) {
        const LOGFONTA *font = caller->lpLogFont;
        int at = (int) SendMessageA(families, CB_FINDSTRINGEXACT_MESSAGE, (WPARAM) -1,
                                    (LPARAM) font->lfFaceName);
        int style = (font->lfWeight >= 600 ? 2 : 0) + (font->lfItalic != 0 ? 1 : 0);
        LONG height = font->lfHeight < 0 ? -font->lfHeight : font->lfHeight;
        char size[8];

        if (at >= 0) {
            SendMessageA(families, CB_SETCURSEL_MESSAGE, (WPARAM) at, 0);
            SendDlgItemMessageA(box, ID_STYLE, CB_SETCURSEL_MESSAGE, (WPARAM) style, 0);
            fill_sizes(state);
            if (height != 0) {
                wsprintfA(size, "%d", (int) ((height * 72 + 48) / 96));
                at = (int) SendDlgItemMessageA(box, ID_SIZE, CB_FINDSTRINGEXACT_MESSAGE,
                                               (WPARAM) -1, (LPARAM) size);
                if (at >= 0) {
                    SendDlgItemMessageA(box, ID_SIZE, CB_SETCURSEL_MESSAGE, (WPARAM) at, 0);
                } else {
                    SetDlgItemTextA(box, ID_SIZE, size);
                }
            }
        }
        CheckDlgButton(box, ID_UNDERLINE, font->lfUnderline != 0 ? BST_CHECKED : BST_UNCHECKED_STATE);
        CheckDlgButton(box, ID_STRIKEOUT, font->lfStrikeOut != 0 ? BST_CHECKED : BST_UNCHECKED_STATE);
    }
    describe_family(state);
    show_sample(state);
}

/* The size outside CF_LIMITSIZE's range is refused with Windows 95's box (99C:155-182). */
static BOOL size_refused(FontBox *state)
{
    char words[160];
    char text[200];
    int points = chosen_size(state);

    if (size_allowed(state, points) && points > 0) {
        return FALSE;
    }
    words[0] = '\0';
    LoadStringA(comdlg32_instance, COMDLG32_STRING_FONT_SIZE, words, sizeof(words));
    wsprintfA(text, words, state->caller->nSizeMin, state->caller->nSizeMax);
    MessageBoxA(state->box, text, "Font", MB_OK | MB_ICONINFORMATION_FLAG);
    state->prompted = TRUE;

    /*
     * Back at the size, its text chosen (99C:178-180: the families'
     * CBN_SETFOCUS and CBN_KILLFOCUS, then the size's CBN_SETFOCUS).
     */
    SetFocus(GetDlgItem(state->box, ID_SIZE));
    SendDlgItemMessageA(state->box, ID_SIZE, CB_SETEDITSEL_MESSAGE, 0, MAKELPARAM(0, -1));

    return TRUE;
}

static void accept(FontBox *state)
{
    CHOOSEFONTA *caller = state->caller;
    const FontFamily *family = chosen_family(state);
    int style = (int) SendDlgItemMessageA(state->box, ID_STYLE, CB_GETCURSEL_MESSAGE, 0, 0);
    int color = (int) SendDlgItemMessageA(state->box, ID_COLOR, CB_GETCURSEL_MESSAGE, 0, 0);
    WORD type = SCREEN_FONTTYPE;

    if (family == NULL || size_refused(state)) {
        return;
    }
    if (caller->lpLogFont != NULL) {
        make_logfont(state, caller->lpLogFont);
    }
    caller->iPointSize = chosen_size(state) * 10;
    type |= (WORD) (style == 2 || style == 3 ? BOLD_FONTTYPE : 0);
    type |= (WORD) (style == 1 || style == 3 ? ITALIC_FONTTYPE : 0);
    type |= (WORD) (style == 0 ? REGULAR_FONTTYPE : 0);
    type |= (WORD) (family->type & 0xFF);
    caller->nFontType = type;
    if ((caller->Flags & CF_EFFECTS) != 0 && color >= 0 && color < 16) {
        caller->rgbColors = effect_colors[color].color;
    }
    if ((caller->Flags & CF_USESTYLE) != 0 && caller->lpszStyle != NULL && style >= 0) {
        lstrcpyA(caller->lpszStyle, styles[style]);
    }
    drop_styles(state);
    EndDialog(state->box, TRUE);
}

/*
 * A list's rows are as high as the dialog's font, its field a pixel more, or
 * two with an edit in it (86R:382-462: ih=13, eh=15 for the families, styles
 * and sizes, 14 for the colours and the scripts); the font is asked of the
 * box each time (86R:326-342: GETFONT after each WM_MEASUREITEM).
 */
static void measure(HWND box, MEASUREITEMSTRUCT *measured)
{
    HGDIOBJ font = (HGDIOBJ) SendMessageA(box, WM_GETFONT_MESSAGE, 0, 0);
    HDC dc = GetDC(box);
    HGDIOBJ old = SelectObject(dc, font != 0 ? font : GetStockObject(SYSTEM_FONT_OBJECT));
    TEXTMETRICA metrics;
    int height = 13;

    if (GetTextMetricsA(dc, &metrics)) {
        height = metrics.tmHeight;
    }
    SelectObject(dc, old);
    ReleaseDC(box, dc);
    if (measured->itemID == (UINT) -1) {
        HWND list = GetDlgItem(box, (int) measured->CtlID);
        BOOL edit = (GetWindowLongA(list, GWL_STYLE) & CBS_KIND_MASK) != CBS_DROPDOWNLIST_KIND;

        measured->itemHeight = (UINT) (height + (edit ? 2 : 1));
    } else {
        measured->itemHeight = (UINT) (height > ROW_BITMAP_HEIGHT ? height : ROW_BITMAP_HEIGHT);
    }
}

static BOOL WINAPI font_procedure(HWND box, UINT message, WPARAM wparam, LPARAM lparam)
{
    FontBox *state = font_of(box);

    /*
     * The hook hears every message from the box's making, its font and its
     * lists' measures before its own WM_INITDIALOG (86R:326-344).
     */
    if (state == NULL && making != NULL && message != WM_INITDIALOG) {
        if (making->hook != NULL && making->hook(box, message, wparam, lparam) != 0) {
            return TRUE;
        }
        if (message == WM_MEASUREITEM_MESSAGE) {
            measure(box, (MEASUREITEMSTRUCT *) lparam);
            return TRUE;
        }
        return FALSE;
    }

    if (message == WM_INITDIALOG) {
        state = making;
        making = NULL;
        if (state == NULL) {
            return FALSE;
        }
        state->box = box;
        SetPropA(box, "F95FontBox", (HANDLE) state);
        set_up(state);
        state->ready = TRUE;
        if (state->hook != NULL) {
            state->told = *state->caller;
            state->hook(box, message, wparam, (LPARAM) &state->told);
        }
        /*
         * The dialog manager gives the focus to the families, their edit
         * taking it, and asks the default button after (99C:120: 1001;
         * 86R:349-350: CBN_SETFOCUS, then DM_GETDEFID).
         */
        return TRUE;
    }
    if (state == NULL || !state->ready) {
        return FALSE;
    }
    if (state->hook != NULL && state->hook(box, message, wparam, lparam) != 0) {
        return TRUE;
    }
    switch (message) {
    case WM_COMMAND: {
        int id = (int) (wparam & 0xFFFF);
        int code = (int) (wparam >> 16);

        if (id == IDOK) {
            accept(state);
        } else if (id == IDCANCEL) {
            drop_styles(state);
            EndDialog(box, FALSE);
        } else if (id == ID_FAMILY && code == CBN_SELCHANGE_CODE) {
            fill_sizes(state);
            describe_family(state);
            show_sample(state);
        } else if ((id == ID_STYLE || id == ID_SIZE || id == ID_COLOR) &&
                   code == CBN_SELCHANGE_CODE) {
            show_sample(state);
        } else if (id == ID_STRIKEOUT || id == ID_UNDERLINE) {
            show_sample(state);
        }
        return TRUE;
    }
    case WM_DRAWITEM_MESSAGE:
        draw_item(state, (const DRAWITEMSTRUCT *) lparam);
        return TRUE;
    case WM_CHOOSEFONT_GETLOGFONT:
        if (lparam != 0) {
            make_logfont(state, (LOGFONTA *) lparam);
        }
        SetWindowLongA(box, DWL_MSGRESULT_INDEX, 0);
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(box, &paint);

        draw_sample(state, dc);
        EndPaint(box, &paint);
        return TRUE;
    }
    case WM_DESTROY:
        if (state->sample != 0) {
            DeleteObject(state->sample);
            state->sample = 0;
        }
        return FALSE;
    /* The hook hears the lists' items deleted as they go, up to WM_NCDESTROY (86R:482-518). */
    case WM_NCDESTROY_MESSAGE:
        RemovePropA(box, "F95FontBox");
        return FALSE;
    default:
        return FALSE;
    }
}

/*
 * #3. A structure of another size is refused (CDERR_STRUCTSIZE); the box runs
 * modal over its owner and answers TRUE with the font written back, or FALSE
 * with nothing but Flags' 0x20000000.
 */
BOOL WINAPI ChooseFontA(void *lpcf)
{
    CHOOSEFONTA *caller = (CHOOSEFONTA *) lpcf;
    FontBox *state;
    const void *dialog = NULL;
    HINSTANCE instance = comdlg32_instance;
    DWORD error;
    int answer;

    if (caller == NULL || caller->lStructSize != CHOOSEFONT_SIZE) {
        comdlg32_error = CDERR_STRUCTSIZE;
        return FALSE;
    }
    if ((caller->Flags & CF_ENABLETEMPLATEHANDLE) != 0) {
        dialog = (const void *) caller->hInstance;
        instance = 0;
    } else {
        HINSTANCE from =
            (caller->Flags & CF_ENABLETEMPLATE) != 0 ? caller->hInstance : comdlg32_instance;
        const char *name = (caller->Flags & CF_ENABLETEMPLATE) != 0 ? caller->lpTemplateName
                                                                    : MAKEINTRESOURCEA(1543);
        HANDLE found = FindResourceA(from, name, RT_DIALOG);
        HANDLE loaded = found != 0 ? LoadResource(from, found) : 0;

        dialog = loaded != 0 ? LockResource(loaded) : NULL;
        instance = from;
    }
    if (dialog == NULL) {
        comdlg32_error = CDERR_FINDRESFAILURE;
        return FALSE;
    }
    state = (FontBox *) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY_FLAG, sizeof(FontBox));
    if (state == NULL) {
        comdlg32_error = CDERR_MEMALLOCFAILURE;
        return FALSE;
    }
    state->caller = caller;
    state->hook = (caller->Flags & CF_ENABLEHOOK) != 0 ? caller->lpfnHook : NULL;
    comdlg32_error = 0;
    error = GetLastError();
    making = state;
    answer = DialogBoxIndirectParamA(instance, dialog, caller->hwndOwner, font_procedure, 0);
    making = NULL;

    /*
     * 0 after OK or a refusal's box, or once a family's sizes were listed;
     * as it was after a Cancel in a box that never chose a family (99C:137,
     * 188, 216, 242; 86R:519).
     */
    SetLastError(answer == TRUE || state->prompted || state->sized ? 0 : error);
    HeapFree(GetProcessHeap(), 0, state);
    caller->Flags |= CF_RETURNED;

    return answer == TRUE ? TRUE : FALSE;
}
