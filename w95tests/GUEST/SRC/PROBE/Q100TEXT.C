/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * What WordPad, RICHED32 and Paint's text tool ask of fonts and text, where
 * this system answers from the SDK or stands raster faces in for Windows 95's
 * TrueType families:
 *
 *   - abc:   for MS Sans Serif 8, Arial (and bold), Courier New, Times New
 *            Roman, Courier and the System font: the face GetTextFaceA names,
 *            GetTextMetricsA, GetCharWidthA, GetCharABCWidthsA for A to C and a
 *            space, GetCharWidth32A (by name), and
 *            GetOutlineTextMetricsA's size, a short buffer and every field,
 *            the four names at their offsets;
 *   - faces: GetTextFaceA after CreateFontA of fifteen names, real, old
 *            (Helv, Tms Rmn), missing and empty, and with short buffers;
 *   - enum:  EnumFontFamiliesExA (by name: VC2's headers predate it) for
 *            every character set: each family's order, type, set, full name,
 *            style and script, its LOGFONTA and TEXTMETRIC, and for a TrueType
 *            face the NEWTEXTMETRICA's own fields and the signature (zeros for
 *            the others, which are handed a TEXTMETRIC only);
 *            then for the ANSI, symbol and OEM sets, for Arial, MS Sans
 *            Serif, Courier New, Times New Roman and a missing face, with
 *            dwFlags 1 and with a callback answering 0 at its third call;
 *            EnumFontFamiliesA's answer for every family and for none;
 *   - extra: SetTextCharacterExtra's answers and its effect on TextOutA,
 *            DrawTextA, ExtTextOutA with advances and the extents;
 *            SetTextJustification with a break extra that shares evenly and
 *            one that does not, the same line drawn twice, more breaks than
 *            spaces, a negative extra, a text with no breaks, and both
 *            together; the columns each draw inks are a hex mask, its leftmost
 *            pixel in the top bit;
 *   - invrgn: InvertRgn of a region of two rectangles over four colours, in
 *            a memory DC, again, through a clip, with a window origin, with an
 *            empty region, and on a window DC;
 *   - upcol: UpdateColors on the True Colour screen's DCs.
 * Pictures are Q100GDI's pic, cols and b lines; the last error is read right
 * after each call. A reversed range for GetCharABCWidthsA (a count of -1), a
 * break count of 0 and a brush for InvertRgn's region are bad input to 16-bit
 * GDI: Q100GBAD tries them on the throwaway copy. Needs no input; its one window
 * is above every other.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define QT_ID "Q100TEXT"
#define QT_SENTINEL 0x7474UL
#define QT_RECORDS 80
#define QT_OTM 1024
#define QT_WIN_X 420
#define QT_WIN_Y 340
#define QT_CLASS "W95T_Q100T"
#define QT_TEXT "ab cd ef"
#define QT_TEXT_W 200
#define QT_TEXT_H 16
#define QT_PIXELS (QT_TEXT_W * QT_TEXT_H)
#define QT_HEX_MAX 24
#define QT_ROWS_LINE 10
#define QT_REGION_DATA 4096

typedef struct QtFontSignature
{
    DWORD usb[4];
    DWORD csb[2];
} QtFontSignature;

/* ENUMLOGFONTEXA and NEWTEXTMETRICEXA, which VC2's WINGDI.H lacks. */
typedef struct QtEnumLogFontEx
{
    LOGFONTA font;
    BYTE full[LF_FULLFACESIZE];
    BYTE style[LF_FACESIZE];
    BYTE script[LF_FACESIZE];
} QtEnumLogFontEx;

typedef struct QtNewTextMetricEx
{
    NEWTEXTMETRICA metric;
    QtFontSignature signature;
} QtNewTextMetricEx;

typedef int(CALLBACK *QtFamilyProc)(const QtEnumLogFontEx *font, const QtNewTextMetricEx *metric,
                                    DWORD type, LPARAM data);
typedef int(WINAPI *QtEnumFamiliesEx)(HDC dc, LOGFONTA *font, QtFamilyProc proc, LPARAM data,
                                      DWORD flags);
typedef int(WINAPI *QtGetExtra)(HDC dc);
typedef BOOL(WINAPI *QtCharWidth32)(HDC dc, UINT first, UINT last, INT *widths);

typedef struct QtRecord
{
    char full[LF_FULLFACESIZE + 1];
    char style[LF_FACESIZE + 1];
    char script[LF_FACESIZE + 1];
    LOGFONTA font;
    NEWTEXTMETRICA metric;
    QtFontSignature signature;
    DWORD type;
} QtRecord;

typedef struct QtFont
{
    const char *name;
    const char *face;
    int height;
    int weight;
} QtFont;

/* ---- state ------------------------------------------------------------------------------ */

static HINSTANCE qt_instance;
static HDC qt_screen;
static HDC qt_mem;
static HBITMAP qt_mem_default;
static HBITMAP qt_bitmap;
static long qt_w;
static long qt_h;
static HWND qt_win;
static DWORD qt_started;
static int qt_late_said;
static QtRecord qt_records[QT_RECORDS];
static DWORD qt_record_count;
static DWORD qt_calls;
static DWORD qt_stop_at;
static DWORD qt_otm[QT_OTM / 4];
static DWORD qt_px[QT_PIXELS];
static DWORD qt_before[QT_PIXELS];
static BYTE qt_region_data[QT_REGION_DATA];
static char qt_values[QT_ROWS_LINE][QT_HEX_MAX + 2];
static char qt_previous[QT_HEX_MAX + 2];
static char qt_row_text[QT_HEX_MAX + 2];

static const char *const qt_keys[QT_ROWS_LINE] = {"0", "1", "2", "3", "4",
                                                  "5", "6", "7", "8", "9"};

static const QtFont qt_fonts[] = {
    {"mss8", "MS Sans Serif", -11, FW_NORMAL}, {"arial", "Arial", -13, FW_NORMAL},
    {"arialb", "Arial", -13, FW_BOLD},        {"cnew", "Courier New", -13, FW_NORMAL},
    {"times", "Times New Roman", -16, FW_NORMAL}, {"courier", "Courier", -13, FW_NORMAL},
    {"system", NULL, 0, 0},
};

static const char *const qt_faces[] = {
    "Arial",        "Courier New", "Times New Roman", "MS Sans Serif", "Helv",
    "Tms Rmn",      "NoSuchFace",  "",                "MS Shell Dlg",  "Arial Bold",
    "arial",        "Symbol",      "Wingdings",       "Marlett",       "Small Fonts",
};

/* ---- helpers ---------------------------------------------------------------------------- */

static FARPROC qt_proc_of(const char *module, const char *name)
{
    HMODULE handle = GetModuleHandleA(module);

    return handle != NULL ? GetProcAddress(handle, name) : NULL;
}

static void qt_arm(void)
{
    SetLastError(QT_SENTINEL);
}

static void qt_error(DWORD error)
{
    if (error == QT_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void qt_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static int qt_late(const char *at)
{
    if (GetTickCount() - qt_started < 30000) {
        return 0;
    }
    if (!qt_late_said) {
        probe_start("late");
        probe_str("at", at);
        probe_end();
        qt_late_said = 1;
    }
    return 1;
}

static void qt_copy(char *target, const char *source, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && source[index] != '\0'; index++) {
        target[index] = source[index];
    }
    target[index] = '\0';
}

static void qt_bytes(void *target, const void *source, DWORD size)
{
    BYTE *to = (BYTE *) target;
    const BYTE *from = (const BYTE *) source;
    DWORD index;

    for (index = 0; index < size; index++) {
        to[index] = from[index];
    }
}

static int qt_same_text(const char *one, const char *other)
{
    DWORD index;

    for (index = 0; one[index] != '\0' || other[index] != '\0'; index++) {
        if (one[index] != other[index]) {
            return 0;
        }
    }
    return 1;
}

static void qt_hex(char *out, DWORD value, int digits)
{
    static const char table[] = "0123456789ABCDEF";
    int index;

    for (index = 0; index < digits; index++) {
        out[index] = table[(value >> (4 * (digits - 1 - index))) & 0xF];
    }
}

static void qt_set_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static void qt_fill(HDC dc, long left, long top, long right, long bottom, COLORREF colour)
{
    HBRUSH brush = CreateSolidBrush(colour);
    RECT rect;

    qt_set_rect(&rect, left, top, right, bottom);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

static void qt_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* "a,b,c" into @p out. */
static void qt_triple(char *out, long first, long second, long third)
{
    long values[3];
    int used = 0;
    int index;

    values[0] = first;
    values[1] = second;
    values[2] = third;
    for (index = 0; index < 3; index++) {
        char digits[12];
        int count = 0;
        DWORD magnitude = (DWORD) values[index];


        if (index > 0) {
            out[used++] = ',';
        }
        if (values[index] < 0) {
            out[used++] = '-';
            magnitude = (DWORD) 0 - magnitude;
        }
        do {
            digits[count++] = (char) ('0' + magnitude % 10);
            magnitude /= 10;
        } while (magnitude != 0 && count < 11);
        while (count > 0) {
            out[used++] = digits[--count];
        }
    }
    out[used] = '\0';
}

static HFONT qt_font(const QtFont *spec)
{
    if (spec->face == NULL) {
        return (HFONT) GetStockObject(SYSTEM_FONT);
    }
    return CreateFontA(spec->height, 0, 0, 0, spec->weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, spec->face);
}

static void qt_font_done(const QtFont *spec, HFONT font)
{
    if (spec->face != NULL && font != NULL) {
        DeleteObject(font);
    }
}

/* ---- canvases and pictures (as Q100GDI's) --------------------------------------------------- */

static void qt_canvas(long width, long height)
{
    qt_bitmap = CreateCompatibleBitmap(qt_screen, width, height);
    qt_w = width;
    qt_h = height;
    SelectObject(qt_mem, qt_bitmap);
    SelectClipRgn(qt_mem, NULL);
    SetWindowOrgEx(qt_mem, 0, 0, NULL);
    qt_fill(qt_mem, 0, 0, width, height, RGB(255, 255, 255));
    SetBkMode(qt_mem, TRANSPARENT);
    SetTextColor(qt_mem, RGB(0, 0, 0));
    SetTextAlign(qt_mem, TA_LEFT | TA_TOP | TA_NOUPDATECP);
}

static void qt_canvas_end(void)
{
    SelectClipRgn(qt_mem, NULL);
    SetWindowOrgEx(qt_mem, 0, 0, NULL);
    SelectObject(qt_mem, GetStockObject(SYSTEM_FONT));
    SelectObject(qt_mem, qt_mem_default);
    DeleteObject(qt_bitmap);
    qt_bitmap = NULL;
}

static void qt_read(void)
{
    BITMAPINFOHEADER header;
    long index;
    int lines;

    for (index = 0; index < qt_w * qt_h; index++) {
        qt_px[index] = 0x00FF00FFUL;
    }
    SelectObject(qt_mem, qt_mem_default);
    probe_zero(&header, sizeof(header));
    header.biSize = sizeof(BITMAPINFOHEADER);
    header.biWidth = qt_w;
    header.biHeight = -qt_h;
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biCompression = BI_RGB;
    lines = GetDIBits(qt_screen, qt_bitmap, 0, (UINT) qt_h, qt_px, (BITMAPINFO *) &header,
                      DIB_RGB_COLORS);
    SelectObject(qt_mem, qt_bitmap);
    for (index = 0; index < qt_w * qt_h; index++) {
        qt_px[index] &= 0x00FFFFFFUL;
    }
    if (lines != qt_h) {
        probe_start("rd");
        probe_s32("lines", lines);
        probe_end();
    }
}

static void qt_snapshot(void)
{
    long index;

    for (index = 0; index < qt_w * qt_h; index++) {
        qt_before[index] = qt_px[index];
    }
}

static int qt_changed(long index)
{
    return qt_px[index] != qt_before[index];
}

static void qt_colours(const char *name)
{
    static const char *const keys[4] = {"c0", "c1", "c2", "c3"};
    DWORD colour[4];
    DWORD count[4];
    DWORD used = 0;
    DWORD rest = 0;
    long index;
    DWORD slot;

    for (index = 0; index < qt_w * qt_h; index++) {
        for (slot = 0; slot < used; slot++) {
            if (colour[slot] == qt_px[index]) {
                break;
            }
        }
        if (slot < used) {
            count[slot]++;
        } else if (used < 4) {
            colour[used] = qt_px[index];
            count[used] = 1;
            used++;
        } else {
            rest++;
        }
    }
    probe_start("cols");
    probe_str("f", name);
    for (slot = 0; slot < used; slot++) {
        char text[20];
        char digits[12];
        DWORD value = count[slot];
        int length = 7;
        int count_digits = 0;

        qt_hex(text, colour[slot], 6);
        text[6] = '*';
        do {
            digits[count_digits++] = (char) ('0' + value % 10);
            value /= 10;
        } while (value != 0 && count_digits < 11);
        while (count_digits > 0) {
            text[length++] = digits[--count_digits];
        }
        text[length] = '\0';
        probe_str(keys[slot], text);
    }
    probe_u32("rest", rest);
    probe_end();
}

static void qt_row_hex(long y, long left, long right, char *out)
{
    static const char digits[] = "0123456789ABCDEF";
    long count = (right - left + 3) / 4;
    long digit;

    for (digit = 0; digit < count; digit++) {
        DWORD nibble = 0;
        long bit;

        for (bit = 0; bit < 4; bit++) {
            long x = left + digit * 4 + bit;

            if (x < right && qt_changed(y * qt_w + x)) {
                nibble |= 8UL >> bit;
            }
        }
        out[digit] = digits[nibble];
    }
    out[count] = '\0';
}

static int qt_blank(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        if (text[index] != '0') {
            return 0;
        }
    }
    return 1;
}

static void qt_rows(const char *name, const RECT *box)
{
    long right = box->right - box->left > QT_HEX_MAX * 4 ? box->left + QT_HEX_MAX * 4 : box->right;
    long digits = (right - box->left + 3) / 4;
    long per_line = 87 / (digits + 4);
    long first = box->top;
    long used = 0;
    long y;
    int have_previous = 0;

    if (per_line > QT_ROWS_LINE) {
        per_line = QT_ROWS_LINE;
    }
    if (per_line < 1) {
        per_line = 1;
    }
    for (y = box->top; y < box->bottom; y++) {
        long key;

        qt_row_hex(y, box->left, right, qt_row_text);
        if (have_previous && qt_same_text(qt_row_text, qt_previous)) {
            qt_copy(qt_values[used], "-", sizeof(qt_values[used]));
        } else if (qt_blank(qt_row_text)) {
            qt_copy(qt_values[used], "0", sizeof(qt_values[used]));
        } else {
            qt_copy(qt_values[used], qt_row_text, sizeof(qt_values[used]));
        }
        qt_copy(qt_previous, qt_row_text, sizeof(qt_previous));
        have_previous = 1;
        used++;
        if (used < per_line && y + 1 < box->bottom) {
            continue;
        }
        probe_start("b");
        probe_str("f", name);
        probe_s32("x", box->left);
        probe_s32("y", first);
        for (key = 0; key < used; key++) {
            probe_str(qt_keys[key], qt_values[key]);
        }
        probe_end();
        first = y + 1;
        used = 0;
    }
}

/* The pixels the call changed since the snapshot: pic, cols and rows. */
static void qt_pic(const char *name, long answer)
{
    RECT box;
    DWORD count = 0;
    long x;
    long y;

    qt_set_rect(&box, qt_w, qt_h, 0, 0);
    for (y = 0; y < qt_h; y++) {
        for (x = 0; x < qt_w; x++) {
            if (!qt_changed(y * qt_w + x)) {
                continue;
            }
            count++;
            box.left = x < box.left ? x : box.left;
            box.top = y < box.top ? y : box.top;
            box.right = x + 1 > box.right ? x + 1 : box.right;
            box.bottom = y + 1 > box.bottom ? y + 1 : box.bottom;
        }
    }
    if (count == 0) {
        qt_set_rect(&box, 0, 0, 0, 0);
    }
    probe_start("pic");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_u32("n", count);
    probe_rect("box", &box);
    probe_hex("crc", probe_crc32(0, qt_px, (DWORD) (qt_w * qt_h) * sizeof(DWORD)));
    probe_end();
    qt_colours(name);
    if (count != 0) {
        qt_rows(name, &box);
    }
}

static void qt_region_lines(const char *name, HRGN region)
{
    static const char *const keys[3] = {"r0", "r1", "r2"};
    RGNDATA *data = (RGNDATA *) qt_region_data;
    RECT box;
    int type = -1;
    DWORD count = 0;
    DWORD index;

    qt_set_rect(&box, 0, 0, 0, 0);
    if (region != NULL) {
        DWORD size = GetRegionData(region, 0, NULL);

        type = GetRgnBox(region, &box);
        if (size != 0 && size <= QT_REGION_DATA && GetRegionData(region, size, data) != 0) {
            count = data->rdh.nCount;
        }
    }
    probe_start("rgn");
    probe_str("f", name);
    probe_s32("type", type);
    probe_rect("box", &box);
    probe_u32("n", count);
    probe_end();
    for (index = 0; index < count && index < 12; index += 3) {
        const RECT *rects = (const RECT *) data->Buffer;
        DWORD column;

        probe_start("rects");
        probe_str("f", name);
        probe_u32("at", index);
        for (column = 0; column < 3 && index + column < count; column++) {
            probe_rect(keys[column], &rects[index + column]);
        }
        probe_end();
    }
}

static LRESULT CALLBACK qt_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}


/* A window case's precondition: the window up, where it was put, and in front at its middle
 * (top 1, or 2 when a child of it is). */
static void qt_window_line(const char *name, HWND window)
{
    RECT rect;
    POINT middle;
    POINT origin;
    HWND front;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    GetWindowRect(window, &rect);
    origin.x = origin.y = 0;
    ClientToScreen(window, &origin);
    middle.x = (rect.left + rect.right) / 2;
    middle.y = (rect.top + rect.bottom) / 2;
    front = WindowFromPoint(middle);
    probe_start("win");
    probe_str("f", name);
    probe_u32("vis", IsWindowVisible(window) != 0);
    probe_rect("r", &rect);
    probe_point("cl", origin.x, origin.y);
    probe_u32("top", front == window ? 1 : (front != NULL && IsChild(window, front) ? 2 : 0));
    probe_end();
}

/* ---- abc: the measures of each font ---------------------------------------------------------- */

static void qt_metric_lines(const char *name, HDC dc)
{
    TEXTMETRICA metric;
    char face[40];
    int got;

    probe_zero(&metric, sizeof(metric));
    GetTextMetricsA(dc, &metric);
    face[0] = '\0';
    got = GetTextFaceA(dc, sizeof(face), face);
    probe_start("tm");
    probe_str("f", name);
    probe_s32("fr", got);
    probe_str("face", face);
    probe_s32("h", metric.tmHeight);
    probe_s32("as", metric.tmAscent);
    probe_s32("il", metric.tmInternalLeading);
    probe_s32("ac", metric.tmAveCharWidth);
    probe_s32("mc", metric.tmMaxCharWidth);
    probe_end();
    probe_start("tm2");
    probe_str("f", name);
    probe_s32("wt", metric.tmWeight);
    probe_s32("oh", metric.tmOverhang);
    probe_u32("pf", metric.tmPitchAndFamily);
    probe_u32("cs", metric.tmCharSet);
    probe_u32("fc", metric.tmFirstChar);
    probe_u32("lc", metric.tmLastChar);
    probe_u32("dc", metric.tmDefaultChar);
    probe_u32("bc", metric.tmBreakChar);
    probe_s32("ax", metric.tmDigitizedAspectX);
    probe_end();
}

static void qt_abc_line(const char *name, const char *what, HDC dc, UINT first, UINT last)
{
    static const char *const keys[3] = {"a0", "a1", "a2"};
    ABC abc[3];
    char text[3][40];
    DWORD error;
    BOOL answer;
    DWORD index;

    for (index = 0; index < 3; index++) {
        abc[index].abcA = -99;
        abc[index].abcB = 99;
        abc[index].abcC = -99;
    }
    qt_arm();
    answer = GetCharABCWidthsA(dc, first, last, abc);
    error = GetLastError();
    probe_start("abc");
    probe_str("f", name);
    probe_str("w", what);
    probe_s32("r", (long) answer);
    qt_error(error);
    for (index = 0; index < 3; index++) {
        qt_triple(text[index], abc[index].abcA, (long) abc[index].abcB, abc[index].abcC);
        probe_str(keys[index], text[index]);
    }
    probe_end();
}

static void qt_width_lines(const char *name, HDC dc)
{
    QtCharWidth32 width32 = (QtCharWidth32) qt_proc_of("GDI32.DLL", "GetCharWidth32A");
    INT widths[3];
    char text[40];
    DWORD error;
    BOOL answer;

    widths[0] = widths[1] = widths[2] = -1;
    answer = GetCharWidthA(dc, 'A', 'C', widths);
    qt_triple(text, widths[0], widths[1], widths[2]);
    probe_start("cw");
    probe_str("f", name);
    probe_s32("r", (long) answer);
    probe_str("w", text);
    probe_end();
    if (width32 == NULL) {
        probe_start("cw32");
        probe_str("f", name);
        probe_str("missing", "GetCharWidth32A");
        probe_end();
        return;
    }
    widths[0] = widths[1] = widths[2] = -1;
    qt_arm();
    answer = width32(dc, 'A', 'C', widths);
    error = GetLastError();
    qt_triple(text, widths[0], widths[1], widths[2]);
    probe_start("cw32");
    probe_str("f", name);
    probe_s32("r", (long) answer);
    qt_error(error);
    probe_str("w", text);
    probe_end();
}

/* The text at offset @p offset of the outline metrics, if it lies inside @p size. */
static const char *qt_otm_text(DWORD offset, UINT size)
{
    if (offset == 0 || offset >= size) {
        return "-";
    }
    return (const char *) qt_otm + offset;
}

static void qt_otm_lines(const char *name, HDC dc)
{
    OUTLINETEXTMETRICA *otm = (OUTLINETEXTMETRICA *) qt_otm;
    BYTE *bytes = (BYTE *) qt_otm;
    char panose[24];
    char text[40];
    UINT size;
    UINT answer;
    DWORD error;
    DWORD index;
    DWORD upto = 0;

    qt_arm();
    size = GetOutlineTextMetricsA(dc, 0, NULL);
    error = GetLastError();
    for (index = 0; index < QT_OTM; index++) {
        bytes[index] = 0xEE;
    }
    qt_arm();
    answer = GetOutlineTextMetricsA(dc, 100, otm);
    for (index = 0; index < QT_OTM; index++) {
        if (bytes[index] != 0xEE) {
            upto = index + 1;
        }
    }
    probe_start("otm");
    probe_str("f", name);
    probe_u32("sz", size);
    qt_error(error);
    probe_u32("r100", answer);
    probe_u32("upto", upto);
    probe_end();
    if (size == 0 || size > QT_OTM) {
        return;
    }
    for (index = 0; index < QT_OTM; index++) {
        bytes[index] = 0xEE;
    }
    qt_arm();
    answer = GetOutlineTextMetricsA(dc, size, otm);
    error = GetLastError();
    probe_start("otm1");
    probe_str("f", name);
    probe_u32("r", answer);
    qt_error(error);
    probe_u32("os", otm->otmSize);
    probe_u32("em", otm->otmEMSquare);
    probe_s32("asc", otm->otmAscent);
    probe_s32("desc", otm->otmDescent);
    probe_u32("gap", otm->otmLineGap);
    probe_u32("cap", otm->otmsCapEmHeight);
    probe_u32("xh", otm->otmsXHeight);
    probe_end();
    qt_triple(text, otm->otmMacAscent, otm->otmMacDescent, (long) otm->otmMacLineGap);
    probe_start("otm2");
    probe_str("f", name);
    probe_rect("box", &otm->otmrcFontBox);
    probe_str("mac", text);
    probe_u32("ppem", otm->otmusMinimumPPEM);
    probe_s32("ital", otm->otmItalicAngle);
    probe_end();
    probe_start("otm2b");
    probe_str("f", name);
    probe_hex("sel", otm->otmfsSelection);
    probe_hex("type", otm->otmfsType);
    probe_end();
    probe_start("otm3");
    probe_str("f", name);
    probe_point("sl", otm->otmsCharSlopeRise, otm->otmsCharSlopeRun);
    probe_point("sub", otm->otmptSubscriptSize.x, otm->otmptSubscriptSize.y);
    probe_point("subo", otm->otmptSubscriptOffset.x, otm->otmptSubscriptOffset.y);
    probe_point("sup", otm->otmptSuperscriptSize.x, otm->otmptSuperscriptSize.y);
    probe_point("supo", otm->otmptSuperscriptOffset.x, otm->otmptSuperscriptOffset.y);
    probe_end();
    for (index = 0; index < 10; index++) {
        qt_hex(panose + index * 2, ((const BYTE *) &otm->otmPanoseNumber)[index], 2);
    }
    panose[20] = '\0';
    probe_start("otm4");
    probe_str("f", name);
    probe_point("so", (long) otm->otmsStrikeoutSize, otm->otmsStrikeoutPosition);
    probe_point("us", otm->otmsUnderscoreSize, otm->otmsUnderscorePosition);
    probe_u32("fill", otm->otmFiller);
    probe_str("pan", panose);
    probe_s32("th", otm->otmTextMetrics.tmHeight);
    probe_s32("ta", otm->otmTextMetrics.tmAveCharWidth);
    probe_end();
    probe_start("otmo");
    probe_str("f", name);
    probe_u32("fam", (DWORD) otm->otmpFamilyName);
    probe_u32("face", (DWORD) otm->otmpFaceName);
    probe_u32("sty", (DWORD) otm->otmpStyleName);
    probe_u32("full", (DWORD) otm->otmpFullName);
    probe_hex("crc", probe_crc32(0, qt_otm, answer != 0 && answer <= QT_OTM ? answer : size));
    probe_end();
    probe_start("otmn");
    probe_str("f", name);
    probe_str("fam", qt_otm_text((DWORD) otm->otmpFamilyName, size));
    probe_str("face", qt_otm_text((DWORD) otm->otmpFaceName, size));
    probe_end();
    probe_start("otmn2");
    probe_str("f", name);
    probe_str("sty", qt_otm_text((DWORD) otm->otmpStyleName, size));
    probe_str("full", qt_otm_text((DWORD) otm->otmpFullName, size));
    probe_end();
}

static void qt_abc_phase(void)
{
    DWORD index;

    qt_phase("abc");
    for (index = 0; index < sizeof(qt_fonts) / sizeof(qt_fonts[0]); index++) {
        const QtFont *spec = &qt_fonts[index];
        HFONT font = qt_font(spec);
        HGDIOBJ old;

        if (qt_late("abc")) {
            return;
        }
        old = SelectObject(qt_mem, font);
        qt_metric_lines(spec->name, qt_mem);
        qt_width_lines(spec->name, qt_mem);
        qt_abc_line(spec->name, "AC", qt_mem, 'A', 'C');
        qt_abc_line(spec->name, "sp", qt_mem, ' ', ' ');
        qt_otm_lines(spec->name, qt_mem);
        SelectObject(qt_mem, old);
        qt_font_done(spec, font);
    }
}

/* ---- faces ---------------------------------------------------------------------------------- */

static void qt_face_phase(void)
{
    TEXTMETRICA metric;
    char face[40];
    DWORD index;
    HFONT font;
    HGDIOBJ old;
    int got;

    qt_phase("faces");
    for (index = 0; index < sizeof(qt_faces) / sizeof(qt_faces[0]); index++) {
        font = CreateFontA(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                           DEFAULT_PITCH | FF_DONTCARE, qt_faces[index]);
        old = SelectObject(qt_mem, font);
        face[0] = '\0';
        got = GetTextFaceA(qt_mem, sizeof(face), face);
        probe_zero(&metric, sizeof(metric));
        GetTextMetricsA(qt_mem, &metric);
        probe_start("face");
        probe_str("ask", qt_faces[index][0] != '\0' ? qt_faces[index] : "-");
        probe_s32("r", got);
        probe_str("got", face);
        probe_u32("pf", metric.tmPitchAndFamily);
        probe_u32("cs", metric.tmCharSet);
        probe_s32("h", metric.tmHeight);
        probe_s32("ac", metric.tmAveCharWidth);
        probe_end();
        if (index == 0) {
            char little[8];

            little[0] = little[1] = little[2] = little[3] = 'x';
            little[4] = '\0';
            got = GetTextFaceA(qt_mem, 4, little);
            probe_start("face4");
            probe_s32("r", got);
            probe_str("got", little);
            probe_s32("r0", GetTextFaceA(qt_mem, 0, NULL));
            probe_end();
        }
        SelectObject(qt_mem, old);
        DeleteObject(font);
    }
}

/* ---- enum: EnumFontFamiliesExA --------------------------------------------------------------- */

static void qt_field(char *target, const BYTE *source, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && source[index] != 0; index++) {
        target[index] = (char) source[index];
    }
    target[index] = '\0';
}

static int CALLBACK qt_family_ex(const QtEnumLogFontEx *font, const QtNewTextMetricEx *metric,
                                 DWORD type, LPARAM data)
{
    (void) data;
    qt_calls++;
    if (qt_record_count < QT_RECORDS) {
        QtRecord *record = &qt_records[qt_record_count++];

        qt_field(record->full, font->full, sizeof(record->full));
        qt_field(record->style, font->style, sizeof(record->style));
        qt_field(record->script, font->script, sizeof(record->script));
        qt_bytes(&record->font, &font->font, sizeof(record->font));
        /* Only a TrueType face is handed a NEWTEXTMETRICEX; any other a TEXTMETRIC, and
         * what lies after it is not the font's. */
        probe_zero(&record->metric, sizeof(record->metric));
        probe_zero(&record->signature, sizeof(record->signature));
        if ((type & TRUETYPE_FONTTYPE) != 0) {
            qt_bytes(&record->metric, &metric->metric, sizeof(record->metric));
            qt_bytes(&record->signature, &metric->signature, sizeof(record->signature));
        } else {
            qt_bytes(&record->metric, &metric->metric, sizeof(TEXTMETRICA));
        }
        record->type = type;
    }
    return qt_calls == qt_stop_at ? 0 : 1;
}

static int CALLBACK qt_family(const LOGFONTA *font, const TEXTMETRICA *metric, DWORD type,
                              LPARAM data)
{
    (void) font;
    (void) metric;
    (void) type;
    (void) data;
    qt_calls++;
    return 1;
}

/* A record's order line: face, type, set, style and script. */
static void qt_order_line(const char *name, DWORD index, const QtRecord *record)
{
    probe_start("fo");
    probe_str("e", name);
    probe_u32("i", index);
    probe_str("face", record->font.lfFaceName);
    probe_u32("t", record->type);
    probe_u32("cs", record->font.lfCharSet);
    probe_str("sty", record->style);
    probe_end();
}

static void qt_detail_lines(DWORD index, const QtRecord *record)
{
    const LOGFONTA *font = &record->font;
    const NEWTEXTMETRICA *metric = &record->metric;
    char first[24];

    probe_start("fx2");
    probe_u32("i", index);
    probe_str("full", record->full);
    probe_str("scr", record->script);
    probe_u32("fl", (DWORD) lstrlenA(record->full));
    probe_end();
    probe_start("fxl");
    probe_u32("i", index);
    probe_s32("h", font->lfHeight);
    probe_s32("w", font->lfWidth);
    probe_s32("esc", font->lfEscapement);
    probe_s32("wt", font->lfWeight);
    probe_u32("it", font->lfItalic);
    probe_u32("op", font->lfOutPrecision);
    probe_u32("cp", font->lfClipPrecision);
    probe_u32("q", font->lfQuality);
    probe_u32("pf", font->lfPitchAndFamily);
    probe_end();
    probe_start("fxm");
    probe_u32("i", index);
    probe_s32("th", metric->tmHeight);
    probe_s32("as", metric->tmAscent);
    probe_s32("de", metric->tmDescent);
    probe_s32("il", metric->tmInternalLeading);
    probe_s32("el", metric->tmExternalLeading);
    probe_s32("ac", metric->tmAveCharWidth);
    probe_s32("mc", metric->tmMaxCharWidth);
    probe_s32("wt", metric->tmWeight);
    probe_s32("oh", metric->tmOverhang);
    probe_end();
    qt_triple(first, metric->tmFirstChar, metric->tmLastChar, metric->tmDefaultChar);
    probe_start("fxn");
    probe_u32("i", index);
    probe_str("ch", first);
    probe_u32("bc", metric->tmBreakChar);
    probe_u32("pf", metric->tmPitchAndFamily);
    probe_u32("cs", metric->tmCharSet);
    probe_hex("ntm", metric->ntmFlags);
    probe_u32("em", metric->ntmSizeEM);
    probe_u32("cell", metric->ntmCellHeight);
    probe_u32("aw", metric->ntmAvgWidth);
    probe_point("dx", metric->tmDigitizedAspectX, metric->tmDigitizedAspectY);
    probe_end();
    probe_start("fxs");
    probe_u32("i", index);
    probe_hex("u0", record->signature.usb[0]);
    probe_hex("u1", record->signature.usb[1]);
    probe_hex("u2", record->signature.usb[2]);
    probe_hex("u3", record->signature.usb[3]);
    probe_hex("c0", record->signature.csb[0]);
    probe_hex("c1", record->signature.csb[1]);
    probe_end();
}

static void qt_enum_case(QtEnumFamiliesEx enumerate, const char *name, BYTE charset,
                         const char *face, DWORD flags, DWORD stop_at, int detail)
{
    LOGFONTA asked;
    DWORD error;
    DWORD index;
    int answer;

    probe_zero(&asked, sizeof(asked));
    asked.lfCharSet = charset;
    qt_copy(asked.lfFaceName, face, sizeof(asked.lfFaceName));
    qt_record_count = 0;
    qt_calls = 0;
    qt_stop_at = stop_at;
    qt_arm();
    answer = enumerate(qt_screen, &asked, qt_family_ex, 0, flags);
    error = GetLastError();
    probe_start("fxe");
    probe_str("e", name);
    probe_s32("r", answer);
    qt_error(error);
    probe_u32("calls", qt_calls);
    probe_end();
    for (index = 0; index < qt_record_count; index++) {
        qt_order_line(name, index, &qt_records[index]);
        if (detail) {
            qt_detail_lines(index, &qt_records[index]);
        }
    }
}

static void qt_enum_phase(void)
{
    QtEnumFamiliesEx enumerate =
        (QtEnumFamiliesEx) qt_proc_of("GDI32.DLL", "EnumFontFamiliesExA");
    int answer;

    qt_phase("enum");
    qt_calls = 0;
    answer = EnumFontFamiliesA(qt_screen, NULL, (FONTENUMPROC) qt_family, 0);
    probe_start("efa");
    probe_str("e", "all");
    probe_s32("r", answer);
    probe_u32("calls", qt_calls);
    probe_end();
    qt_calls = 0;
    answer = EnumFontFamiliesA(qt_screen, "NoSuchFace", (FONTENUMPROC) qt_family, 0);
    probe_start("efa");
    probe_str("e", "none");
    probe_s32("r", answer);
    probe_u32("calls", qt_calls);
    probe_end();
    if (enumerate == NULL) {
        probe_start("fxe");
        probe_str("missing", "EnumFontFamiliesExA");
        probe_end();
        return;
    }
    qt_enum_case(enumerate, "all", DEFAULT_CHARSET, "", 0, 0, 1);
    qt_enum_case(enumerate, "ansi", ANSI_CHARSET, "", 0, 0, 0);
    qt_enum_case(enumerate, "symbol", SYMBOL_CHARSET, "", 0, 0, 0);
    qt_enum_case(enumerate, "oem", OEM_CHARSET, "", 0, 0, 0);
    qt_enum_case(enumerate, "arial", DEFAULT_CHARSET, "Arial", 0, 0, 1);
    qt_enum_case(enumerate, "mss", DEFAULT_CHARSET, "MS Sans Serif", 0, 0, 0);
    qt_enum_case(enumerate, "cnew", DEFAULT_CHARSET, "Courier New", 0, 0, 0);
    qt_enum_case(enumerate, "times", DEFAULT_CHARSET, "Times New Roman", 0, 0, 0);
    qt_enum_case(enumerate, "nosuch", DEFAULT_CHARSET, "NoSuchFace", 0, 0, 0);
    qt_enum_case(enumerate, "flags1", DEFAULT_CHARSET, "Arial", 1, 0, 0);
    qt_enum_case(enumerate, "stop3", DEFAULT_CHARSET, "", 0, 3, 0);
}

/* ---- extra: SetTextCharacterExtra and SetTextJustification ------------------------------ */

/* Which columns hold ink, a hex mask in three values, and how wide the text says it is. */
static void qt_columns(const char *name, long answer)
{
    static const char *const keys[3] = {"m0", "m1", "m2"};
    char text[3][25];
    long first = -1;
    long last = -1;
    long x;

    for (x = 0; x < QT_TEXT_W; x += 4) {
        DWORD nibble = 0;
        long bit;

        for (bit = 0; bit < 4; bit++) {
            long y;

            for (y = 0; y < QT_TEXT_H; y++) {
                if (qt_px[y * QT_TEXT_W + x + bit] != 0x00FFFFFFUL) {
                    nibble |= 8UL >> bit;
                    if (first < 0) {
                        first = x + bit;
                    }
                    last = x + bit;
                    break;
                }
            }
        }
        qt_hex(text[x / 96] + (x % 96) / 4, nibble, 1);
    }
    text[0][24] = '\0';
    text[1][24] = '\0';
    text[2][(QT_TEXT_W - 192) / 4] = '\0';
    probe_start("cm");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_point("ink", first, last);
    probe_end();
    probe_start("cm2");
    probe_str("f", name);
    probe_str(keys[0], text[0]);
    probe_str(keys[1], text[1]);
    probe_str(keys[2], text[2]);
    probe_end();
}

/* The text drawn by @p how (0 TextOutA, 1 DrawTextA, 2 ExtTextOutA with 9-pixel advances). */
static void qt_text_case(const char *name, const char *text, int how)
{
    static const INT advances[8] = {9, 9, 9, 9, 9, 9, 9, 9};
    RECT rect;
    SIZE wide;
    SIZE narrow;
    long answer;
    int length = lstrlenA(text);

    qt_fill(qt_mem, 0, 0, QT_TEXT_W, QT_TEXT_H, RGB(255, 255, 255));
    qt_set_rect(&rect, 0, 0, QT_TEXT_W, QT_TEXT_H);
    if (how == 1) {
        answer = DrawTextA(qt_mem, text, length, &rect, DT_SINGLELINE | DT_NOCLIP | DT_NOPREFIX);
    } else if (how == 2) {
        answer = ExtTextOutA(qt_mem, 0, 0, 0, NULL, text, (UINT) length, advances);
    } else {
        answer = TextOutA(qt_mem, 0, 0, text, length);
    }
    wide.cx = narrow.cx = -1;
    GetTextExtentPoint32A(qt_mem, text, length, &wide);
    GetTextExtentPointA(qt_mem, text, length, &narrow);
    qt_set_rect(&rect, 0, 0, 0, 0);
    DrawTextA(qt_mem, text, length, &rect, DT_SINGLELINE | DT_CALCRECT | DT_NOPREFIX);
    qt_read();
    qt_columns(name, answer);
    probe_start("cx");
    probe_str("f", name);
    probe_s32("e32", wide.cx);
    probe_s32("e16", narrow.cx);
    probe_s32("dt", rect.right - rect.left);
    probe_end();
}

static void qt_extra_phase(void)
{
    static const int extras[4] = {0, 1, 3, -1};
    static const char *const names[4] = {"ex0", "ex1", "ex3", "exm1"};
    QtGetExtra get_extra = (QtGetExtra) qt_proc_of("GDI32.DLL", "GetTextCharacterExtra");
    HFONT font = CreateFontA(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, "MS Sans Serif");
    DWORD index;
    DWORD error;
    BOOL answer;

    qt_phase("extra");
    qt_canvas(QT_TEXT_W, QT_TEXT_H);
    SelectObject(qt_mem, font);
    probe_start("xget");
    probe_s32("get", get_extra != NULL ? get_extra(qt_mem) : -999);
    probe_s32("set3", SetTextCharacterExtra(qt_mem, 3));
    probe_s32("get3", get_extra != NULL ? get_extra(qt_mem) : -999);
    probe_s32("setm2", SetTextCharacterExtra(qt_mem, -2));
    probe_s32("getm2", get_extra != NULL ? get_extra(qt_mem) : -999);
    probe_s32("set0", SetTextCharacterExtra(qt_mem, 0));
    probe_end();
    for (index = 0; index < 4; index++) {
        SetTextCharacterExtra(qt_mem, extras[index]);
        qt_text_case(names[index], QT_TEXT, 0);
    }
    SetTextCharacterExtra(qt_mem, 3);
    qt_text_case("dt3", QT_TEXT, 1);
    qt_text_case("edx3", QT_TEXT, 2);
    SetTextCharacterExtra(qt_mem, 0);

    qt_arm();
    answer = SetTextJustification(qt_mem, 10, 2);
    error = GetLastError();
    probe_start("tj");
    probe_str("f", "j10");
    probe_s32("r", (long) answer);
    qt_error(error);
    probe_end();
    qt_text_case("j10", QT_TEXT, 0);
    SetTextJustification(qt_mem, 11, 2);
    qt_text_case("j11", QT_TEXT, 0);
    qt_text_case("j11b", QT_TEXT, 0);
    SetTextJustification(qt_mem, 11, 3);
    qt_text_case("j11c", QT_TEXT, 0);
    SetTextJustification(qt_mem, -4, 2);
    qt_text_case("jneg", QT_TEXT, 0);
    SetTextJustification(qt_mem, 10, 2);
    SetTextCharacterExtra(qt_mem, 2);
    qt_text_case("jext", QT_TEXT, 0);
    SetTextCharacterExtra(qt_mem, 0);
    SetTextJustification(qt_mem, 10, 2);
    qt_text_case("jnospc", "abcdef", 0);
    SetTextJustification(qt_mem, 10, 2);
    qt_text_case("jdt", QT_TEXT, 1);
    SetTextJustification(qt_mem, 0, 0);
    qt_text_case("jreset", QT_TEXT, 0);
    qt_canvas_end();
    DeleteObject(font);
}

/* ---- invrgn: InvertRgn -------------------------------------------------------------------- */

static const COLORREF qt_bands[4] = {RGB(255, 255, 255), RGB(0, 0, 0), RGB(255, 0, 0),
                                     RGB(0x12, 0x34, 0x56)};

static void qt_bands_on(HDC dc)
{
    long band;

    for (band = 0; band < 4; band++) {
        qt_fill(dc, band * 8, 0, band * 8 + 8, 16, qt_bands[band]);
    }
}

/* Two rectangles side by side whose rows overlap: three bands of rectangles. */
static HRGN qt_two_rects(void)
{
    HRGN region = CreateRectRgn(2, 2, 10, 8);
    HRGN second = CreateRectRgn(14, 6, 30, 12);

    CombineRgn(region, region, second, RGN_OR);
    DeleteObject(second);
    return region;
}

/* @p kind: 0 plain, 1 twice, 2 through a clip, 3 a window origin, 4 empty. */
static void qt_invert_case(const char *name, int kind)
{
    HRGN region = kind == 4 ? CreateRectRgn(0, 0, 0, 0) : qt_two_rects();
    HRGN clip;
    DWORD error;
    BOOL answer;

    qt_canvas(32, 16);
    qt_bands_on(qt_mem);
    qt_read();
    qt_snapshot();
    if (kind == 2) {
        clip = CreateRectRgn(0, 0, 16, 16);
        SelectClipRgn(qt_mem, clip);
        DeleteObject(clip);
    }
    if (kind == 3) {
        SetWindowOrgEx(qt_mem, 5, 0, NULL);
    }
    qt_arm();
    answer = InvertRgn(qt_mem, region);
    error = GetLastError();
    if (kind == 1) {
        answer = InvertRgn(qt_mem, region) && answer;
    }
    probe_start("inv");
    probe_str("f", name);
    probe_s32("r", (long) answer);
    qt_error(error);
    probe_end();
    if (kind == 0) {
        qt_region_lines(name, region);
    }
    qt_read();
    qt_pic(name, (long) answer);
    qt_canvas_end();
    DeleteObject(region);
}

static void qt_invert_phase(void)
{
    HRGN region;
    HDC dc;
    BOOL answer;

    qt_phase("invrgn");
    qt_invert_case("mem", 0);
    qt_invert_case("twice", 1);
    qt_invert_case("clip", 2);
    qt_invert_case("org", 3);
    qt_invert_case("empty", 4);
    dc = GetDC(qt_win);
    qt_bands_on(dc);
    ReleaseDC(qt_win, dc);
    qt_canvas(32, 16);
    dc = GetDC(qt_win);
    BitBlt(qt_mem, 0, 0, 32, 16, dc, 0, 0, SRCCOPY);
    region = qt_two_rects();
    answer = InvertRgn(dc, region);
    qt_read();
    qt_snapshot();
    BitBlt(qt_mem, 0, 0, 32, 16, dc, 0, 0, SRCCOPY);
    ReleaseDC(qt_win, dc);
    qt_read();
    probe_start("inv");
    probe_str("f", "win");
    probe_s32("r", (long) answer);
    probe_end();
    qt_pic("win", (long) answer);
    qt_canvas_end();
    DeleteObject(region);
    InvalidateRect(qt_win, NULL, TRUE);
    UpdateWindow(qt_win);
    qt_pump();
}

/* ---- upcol: UpdateColors ------------------------------------------------------------------ */

static void qt_update_line(const char *name, HDC dc)
{
    DWORD error;
    BOOL answer;

    qt_arm();
    answer = UpdateColors(dc);
    error = GetLastError();
    probe_start("upc");
    probe_str("f", name);
    probe_s32("r", (long) answer);
    qt_error(error);
    probe_end();
}

static void qt_update_phase(void)
{
    static PALETTEENTRY entries[4] = {{0x10, 0x20, 0x30, 0}, {0x40, 0x50, 0x60, 0},
                                      {0x70, 0x80, 0x90, 0}, {0xA0, 0xB0, 0xC0, 0}};
    struct
    {
        WORD version;
        WORD count;
        PALETTEENTRY entries[4];
    } logical;
    HPALETTE palette;
    HPALETTE old;
    COLORREF before;
    HDC dc;
    DWORD index;

    qt_phase("upcol");
    dc = GetDC(qt_win);
    qt_fill(dc, 0, 0, 32, 16, RGB(0x12, 0x34, 0x56));
    before = GetPixel(dc, 4, 4);
    qt_update_line("win", dc);
    probe_start("upcpx");
    probe_hex("before", before);
    probe_hex("after", GetPixel(dc, 4, 4));
    probe_end();
    logical.version = 0x300;
    logical.count = 4;
    for (index = 0; index < 4; index++) {
        logical.entries[index] = entries[index];
    }
    palette = CreatePalette((LOGPALETTE *) &logical);
    old = SelectPalette(dc, palette, FALSE);
    probe_start("upcreal");
    probe_u32("r", RealizePalette(dc));
    probe_end();
    qt_update_line("winpal", dc);
    SelectPalette(dc, old, FALSE);
    ReleaseDC(qt_win, dc);
    if (palette != NULL) {
        DeleteObject(palette);
    }
    qt_update_line("screen", qt_screen);
    qt_update_line("mem", qt_mem);
    qt_update_line("null", NULL);
    InvalidateRect(qt_win, NULL, TRUE);
    UpdateWindow(qt_win);
    qt_pump();
}

/* ---- the program ------------------------------------------------------------------------ */

void w95t_entry(void)
{
    WNDCLASSA wc;

    probe_no_fault_box();
    probe_begin(QT_ID);
    probe_in_init(QT_ID);
    qt_started = GetTickCount();
    qt_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_in_park();
    qt_screen = GetDC(NULL);
    qt_mem = CreateCompatibleDC(qt_screen);
    qt_mem_default = (HBITMAP) GetCurrentObject(qt_mem, OBJ_BITMAP);
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = qt_window_proc;
    wc.hInstance = qt_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = QT_CLASS;
    RegisterClassA(&wc);
    qt_win = CreateWindowExA(WS_EX_TOPMOST, QT_CLASS, "", WS_POPUP | WS_VISIBLE, QT_WIN_X, QT_WIN_Y,
                             32, 16, NULL, NULL, qt_instance, NULL);
    UpdateWindow(qt_win);
    qt_pump();
    qt_window_line("w", qt_win);

    qt_abc_phase();
    qt_face_phase();
    qt_enum_phase();
    qt_extra_phase();
    qt_invert_phase();
    qt_update_phase();

    DestroyWindow(qt_win);
    qt_pump();
    DeleteDC(qt_mem);
    ReleaseDC(NULL, qt_screen);
    probe_env("end");
    probe_finish();
}
