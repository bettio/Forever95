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
 * Enhanced metafiles, whole:
 *
 *   - Q113EMF (/emf) and Q113EMG (/emg): the records each call writes, a
 *     metafile a call, with the header's bounds; lines and shapes, then text,
 *     bitmaps, regions, paths and the DC's state.
 *   - Q113EMQ (/emq): the metafile DC itself, the header for every size of
 *     buffer, the frame given and not, the description, copies, bits and files.
 *   - Q113EMP (/emp): playing one: the pixels for several rectangles, what the
 *     DC keeps afterwards, and what EnumEnhMetaFile hands its callback.
 *   - Q113EMW (/emw): a Windows metafile's bits turned into an enhanced one,
 *     as a viewer opens a .WMF, and back.
 */

#include "PROBEPX.H"

#define Q113_MARK 0x5A5A5A5AUL
#define Q113_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q113_ROOM 16384

static DWORD q113_room[Q113_ROOM / sizeof(DWORD)];
static BYTE q113_wmf[8192];

static void q113_arm(void)
{
    SetLastError(Q113_MARK);
}

static void q113_line(const char *tag, const char *name, DWORD answer)
{
    DWORD error = GetLastError();

    probe_start(tag);
    probe_str("f", name);
    probe_hex("r", answer);
    if (error == Q113_MARK) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static void q113_answer(const char *tag, const char *name, DWORD answer)
{
    q113_line(tag, name, answer);
    probe_end();
}

/* A record's own bytes after its type and size: up to 16 of them, then a CRC of them all. */
static void q113_record(const char *name, DWORD number, const DWORD *record)
{
    static const char *const keys[4] = {"a", "b", "c", "d"};
    DWORD words = record[1] / 4;
    DWORD row;
    DWORD index;

    probe_start("rec");
    probe_str("f", name);
    probe_u32("i", number);
    probe_u32("t", record[0]);
    probe_u32("cb", record[1]);
    if (words > 2) {
        probe_hex("crc", probe_crc32(0, record + 2, record[1] - 8));
    }
    probe_end();
    /* Three lines of four words show every argument of the plain records. */
    for (row = 0; row < 3 && 2 + row * 4 < words; row++) {
        probe_start("arg");
        probe_u32("i", number);
        for (index = 0; index < 4 && 2 + row * 4 + index < words; index++) {
            probe_hex(keys[index], record[2 + row * 4 + index]);
        }
        probe_end();
    }
}

static void q113_header(const char *name, const ENHMETAHEADER *header)
{
    probe_start("head");
    probe_str("f", name);
    probe_u32("cb", header->nSize);
    probe_rect("bounds", (const RECT *) &header->rclBounds);
    probe_u32("bytes", header->nBytes);
    probe_u32("n", header->nRecords);
    probe_u32("h", header->nHandles);
    probe_u32("p", header->nPalEntries);
    probe_end();
}

/* Everything a header holds, for the few metafiles where all of it matters. */
static void q113_whole_header(const char *name, const ENHMETAHEADER *header)
{
    q113_header(name, header);
    probe_start("head2");
    probe_rect("frame", (const RECT *) &header->rclFrame);
    probe_hex("sig", header->dSignature);
    probe_hex("ver", header->nVersion);
    probe_u32("dc", header->nDescription);
    probe_u32("do", header->offDescription);
    probe_point("dev", header->szlDevice.cx, header->szlDevice.cy);
    probe_point("mm", header->szlMillimeters.cx, header->szlMillimeters.cy);
    probe_u32("res", header->sReserved);
    probe_end();
}

static DWORD q113_bits(HENHMETAFILE metafile)
{
    DWORD size = GetEnhMetaFileBits(metafile, 0, NULL);

    if (size == 0 || size > sizeof(q113_room)) {
        return 0;
    }

    return GetEnhMetaFileBits(metafile, size, (BYTE *) q113_room);
}

/* The records between the header and the last, a metafile's own two. */
static void q113_records(const char *name, HENHMETAFILE metafile, int all)
{
    DWORD size = q113_bits(metafile);
    DWORD at = 0;
    DWORD number = 0;

    if (size == 0) {
        q113_answer("bits", name, 0);
        return;
    }
    while (at + 8 <= size) {
        const DWORD *record = q113_room + at / 4;

        if (record[1] < 8 || (record[1] & 3) != 0) {
            break;
        }
        if (number == 0) {
            q113_header(name, (const ENHMETAHEADER *) record);
        } else if (all || record[0] != EMR_EOF) {
            q113_record(name, number, record);
        }
        number++;
        at += record[1];
    }
}

static HDC q113_open(const RECT *frame)
{
    return CreateEnhMetaFileA(NULL, NULL, frame, NULL);
}

/* ---- the calls recorded ------------------------------------------------ */

typedef void (*Q113Draw)(HDC dc);

typedef struct Q113Case
{
    const char *name;
    Q113Draw draw;
} Q113Case;

static const POINT q113_points[7] = {{5, 5},   {40, 8}, {35, 30}, {10, 25},
                                     {60, 60}, {80, 5}, {90, 40}};

static void q113_nothing(HDC dc)
{
    (void) dc;
}

static void q113_move(HDC dc)
{
    MoveToEx(dc, 10, 11, NULL);
}

static void q113_line_to(HDC dc)
{
    MoveToEx(dc, 10, 11, NULL);
    LineTo(dc, 50, 31);
}

static void q113_lines(HDC dc)
{
    MoveToEx(dc, 10, 11, NULL);
    LineTo(dc, 50, 31);
    LineTo(dc, 20, 41);
}

static void q113_rectangle(HDC dc)
{
    Rectangle(dc, 5, 6, 45, 36);
}

static void q113_ellipse(HDC dc)
{
    Ellipse(dc, 5, 6, 45, 36);
}

static void q113_round(HDC dc)
{
    RoundRect(dc, 5, 6, 45, 36, 8, 10);
}

static void q113_arc(HDC dc)
{
    Arc(dc, 5, 6, 45, 36, 45, 20, 5, 20);
}

static void q113_pie(HDC dc)
{
    Pie(dc, 5, 6, 45, 36, 45, 20, 5, 20);
}

static void q113_chord(HDC dc)
{
    Chord(dc, 5, 6, 45, 36, 45, 20, 5, 20);
}

static void q113_polyline(HDC dc)
{
    Polyline(dc, q113_points, 4);
}

static void q113_polygon(HDC dc)
{
    Polygon(dc, q113_points, 4);
}

static void q113_polygon_far(HDC dc)
{
    static const POINT far_points[3] = {{0, 0}, {70000, 10}, {10, 70000}};

    Polygon(dc, far_points, 3);
}

static void q113_polypolygon(HDC dc)
{
    static const int counts[2] = {4, 3};

    PolyPolygon(dc, q113_points, counts, 2);
}

static void q113_polypolyline(HDC dc)
{
    static const DWORD counts[2] = {4, 3};

    PolyPolyline(dc, q113_points, counts, 2);
}

static void q113_bezier(HDC dc)
{
    PolyBezier(dc, q113_points, 4);
}

static void q113_line_list(HDC dc)
{
    MoveToEx(dc, 1, 2, NULL);
    PolylineTo(dc, q113_points, 3);
}

static void q113_pixel(HDC dc)
{
    SetPixel(dc, 7, 8, RGB(255, 0, 0));
}

static void q113_pen(HDC dc)
{
    HPEN pen = CreatePen(PS_DASH, 3, RGB(1, 2, 3));
    HGDIOBJ old = SelectObject(dc, pen);

    Rectangle(dc, 5, 6, 45, 36);
    SelectObject(dc, old);
    DeleteObject(pen);
}

static void q113_brush(HDC dc)
{
    HBRUSH brush = CreateHatchBrush(HS_CROSS, RGB(1, 2, 3));
    HGDIOBJ old = SelectObject(dc, brush);

    Rectangle(dc, 5, 6, 45, 36);
    SelectObject(dc, old);
    DeleteObject(brush);
}

static void q113_twice(HDC dc)
{
    HBRUSH brush = CreateSolidBrush(RGB(1, 2, 3));
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(4, 5, 6));

    SelectObject(dc, brush);
    SelectObject(dc, pen);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    SelectObject(dc, brush);
    SelectObject(dc, GetStockObject(BLACK_PEN));
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    DeleteObject(brush);
    DeleteObject(pen);
}

static void q113_pattern(HDC dc)
{
    static const WORD bits[8] = {0x0F, 0x0F, 0x0F, 0x0F, 0xF0, 0xF0, 0xF0, 0xF0};
    HBITMAP bitmap = CreateBitmap(8, 8, 1, 1, bits);
    HBRUSH brush = CreatePatternBrush(bitmap);
    HGDIOBJ old = SelectObject(dc, brush);

    Rectangle(dc, 5, 6, 45, 36);
    SelectObject(dc, old);
    DeleteObject(brush);
    DeleteObject(bitmap);
}

static void q113_fill_rect(HDC dc)
{
    HBRUSH brush = CreateSolidBrush(RGB(1, 2, 3));
    RECT rect;

    SetRect(&rect, 5, 6, 45, 36);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

static void q113_patblt(HDC dc)
{
    PatBlt(dc, 5, 6, 40, 30, PATCOPY);
    PatBlt(dc, 5, 6, 40, 30, BLACKNESS);
}

static const Q113Case q113_first[] = {
    {"nothing", q113_nothing},     {"move", q113_move},
    {"line", q113_line_to},        {"lines", q113_lines},
    {"rectangle", q113_rectangle}, {"ellipse", q113_ellipse},
    {"round", q113_round},         {"arc", q113_arc},
    {"pie", q113_pie},             {"chord", q113_chord},
    {"polyline", q113_polyline},   {"polygon", q113_polygon},
    {"far", q113_polygon_far},     {"polypolygon", q113_polypolygon},
    {"polypolyline", q113_polypolyline}, {"bezier", q113_bezier},
    {"polylineto", q113_line_list}, {"pixel", q113_pixel},
    {"pen", q113_pen},             {"brush", q113_brush},
    {"twice", q113_twice},         {"pattern", q113_pattern},
    {"fillrect", q113_fill_rect},  {"patblt", q113_patblt},
};

static HFONT q113_font(void)
{
    LOGFONTA font;

    probe_zero(&font, sizeof(font));
    font.lfHeight = -13;
    font.lfWeight = 400;
    lstrcpyA(font.lfFaceName, "MS Sans Serif");

    return CreateFontIndirectA(&font);
}

static void q113_text(HDC dc)
{
    TextOutA(dc, 10, 12, "Ab", 2);
}

static void q113_text_rect(HDC dc)
{
    static const int gaps[2] = {9, 11};
    RECT rect;

    SetRect(&rect, 5, 6, 65, 36);
    ExtTextOutA(dc, 10, 12, ETO_OPAQUE | ETO_CLIPPED, &rect, "Ab", 2, gaps);
}

static void q113_text_font(HDC dc)
{
    HFONT font = q113_font();
    HGDIOBJ old = SelectObject(dc, font);

    SetTextAlign(dc, TA_CENTER | TA_BASELINE);
    TextOutA(dc, 10, 12, "Ab", 2);
    SelectObject(dc, old);
    DeleteObject(font);
}

static void q113_draw_text(HDC dc)
{
    RECT rect;

    SetRect(&rect, 5, 6, 65, 36);
    DrawTextA(dc, "Ab", 2, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void q113_state(HDC dc)
{
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(1, 2, 3));
    SetBkColor(dc, RGB(4, 5, 6));
    SetROP2(dc, R2_XORPEN);
    SetPolyFillMode(dc, WINDING);
    SetStretchBltMode(dc, COLORONCOLOR);
    SetTextAlign(dc, TA_RIGHT);
    SetBrushOrgEx(dc, 3, 4, NULL);
}

static void q113_state_same(HDC dc)
{
    SetBkMode(dc, OPAQUE);
    SetTextColor(dc, RGB(0, 0, 0));
    SetROP2(dc, R2_COPYPEN);
}

static void q113_mapping(HDC dc)
{
    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowOrgEx(dc, 1, 2, NULL);
    SetWindowExtEx(dc, 200, 100, NULL);
    SetViewportOrgEx(dc, 3, 4, NULL);
    SetViewportExtEx(dc, 100, 100, NULL);
    ScaleWindowExtEx(dc, 1, 2, 1, 2, NULL);
    Rectangle(dc, 5, 6, 45, 36);
}

static void q113_save(HDC dc)
{
    SaveDC(dc);
    SetBkMode(dc, TRANSPARENT);
    RestoreDC(dc, -1);
}

static void q113_clip(HDC dc)
{
    HRGN region = CreateRectRgn(2, 3, 20, 30);

    IntersectClipRect(dc, 1, 2, 50, 60);
    ExcludeClipRect(dc, 5, 5, 10, 10);
    OffsetClipRgn(dc, 1, 1);
    SelectClipRgn(dc, region);
    SelectClipRgn(dc, NULL);
    ExtSelectClipRgn(dc, region, RGN_XOR);
    DeleteObject(region);
}

static void q113_region(HDC dc)
{
    HRGN region = CreateRectRgn(2, 3, 20, 30);

    FillRgn(dc, region, (HBRUSH) GetStockObject(GRAY_BRUSH));
    FrameRgn(dc, region, (HBRUSH) GetStockObject(BLACK_BRUSH), 1, 2);
    PaintRgn(dc, region);
    InvertRgn(dc, region);
    DeleteObject(region);
}

static void q113_path(HDC dc)
{
    BeginPath(dc);
    MoveToEx(dc, 1, 2, NULL);
    LineTo(dc, 30, 20);
    LineTo(dc, 5, 40);
    CloseFigure(dc);
    EndPath(dc);
    StrokeAndFillPath(dc);
}

static HDC q113_source(HBITMAP *bitmap)
{
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);

    *bitmap = CreateBitmap(4, 4, 1, 1, NULL);
    ReleaseDC(NULL, screen);
    SelectObject(memory, *bitmap);
    PatBlt(memory, 0, 0, 4, 4, WHITENESS);
    PatBlt(memory, 1, 1, 2, 2, BLACKNESS);

    return memory;
}

static void q113_bitblt(HDC dc)
{
    HBITMAP bitmap;
    HDC source = q113_source(&bitmap);

    BitBlt(dc, 5, 6, 4, 4, source, 0, 0, SRCCOPY);
    DeleteDC(source);
    DeleteObject(bitmap);
}

static void q113_stretchblt(HDC dc)
{
    HBITMAP bitmap;
    HDC source = q113_source(&bitmap);

    StretchBlt(dc, 5, 6, 12, 8, source, 0, 0, 4, 4, SRCAND);
    DeleteDC(source);
    DeleteObject(bitmap);
}

typedef struct Q113Dib
{
    BITMAPINFOHEADER head;
    RGBQUAD colours[2];
    DWORD rows[4];
} Q113Dib;

static void q113_dib(Q113Dib *dib)
{
    probe_zero(dib, sizeof(*dib));
    dib->head.biSize = sizeof(dib->head);
    dib->head.biWidth = 4;
    dib->head.biHeight = 4;
    dib->head.biPlanes = 1;
    dib->head.biBitCount = 1;
    dib->colours[1].rgbRed = 0xFF;
    dib->rows[0] = 0x90;
    dib->rows[1] = 0x60;
    dib->rows[2] = 0x60;
    dib->rows[3] = 0x90;
}

static void q113_stretch_dib(HDC dc)
{
    static Q113Dib dib;

    q113_dib(&dib);
    StretchDIBits(dc, 5, 6, 12, 8, 0, 0, 4, 4, dib.rows, (const BITMAPINFO *) &dib, DIB_RGB_COLORS,
                  SRCCOPY);
}

static void q113_device_dib(HDC dc)
{
    static Q113Dib dib;

    q113_dib(&dib);
    SetDIBitsToDevice(dc, 5, 6, 4, 4, 0, 0, 0, 4, dib.rows, (const BITMAPINFO *) &dib,
                      DIB_RGB_COLORS);
}

static void q113_comment(HDC dc)
{
    GdiComment(dc, 5, (const BYTE *) "hello");
}

static void q113_flood(HDC dc)
{
    ExtFloodFill(dc, 5, 6, RGB(1, 2, 3), FLOODFILLBORDER);
}

static const Q113Case q113_other[] = {
    {"text", q113_text},           {"text_rect", q113_text_rect},
    {"text_font", q113_text_font}, {"drawtext", q113_draw_text},
    {"state", q113_state},         {"state_same", q113_state_same},
    {"mapping", q113_mapping},     {"save", q113_save},
    {"clip", q113_clip},           {"region", q113_region},
    {"path", q113_path},           {"bitblt", q113_bitblt},
    {"stretchblt", q113_stretchblt}, {"stretchdib", q113_stretch_dib},
    {"devicedib", q113_device_dib}, {"comment", q113_comment},
    {"flood", q113_flood},
};

static void q113_cases(const Q113Case *cases, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        HDC dc = q113_open(NULL);
        HENHMETAFILE metafile;

        if (dc == NULL) {
            q113_answer("open", cases[index].name, 0);
            return;
        }
        cases[index].draw(dc);
        metafile = CloseEnhMetaFile(dc);
        if (metafile == NULL) {
            q113_answer("close", cases[index].name, 0);
            continue;
        }
        q113_records(cases[index].name, metafile, index == 0);
        DeleteEnhMetaFile(metafile);
    }
}

static void q113_emf_entry(void)
{
    probe_phase("shapes");
    q113_cases(q113_first, Q113_COUNT_OF(q113_first));
}

static void q113_emg_entry(void)
{
    probe_phase("others");
    q113_cases(q113_other, Q113_COUNT_OF(q113_other));
}

/* ---- /emq ------------------------------------------------------------- */

static void q113_caps(const char *name, HDC dc)
{
    probe_start("dc");
    probe_str("f", name);
    probe_u32("type", GetObjectType(dc));
    probe_u32("tech", (DWORD) GetDeviceCaps(dc, TECHNOLOGY));
    probe_point("res", GetDeviceCaps(dc, HORZRES), GetDeviceCaps(dc, VERTRES));
    probe_point("mm", GetDeviceCaps(dc, HORZSIZE), GetDeviceCaps(dc, VERTSIZE));
    probe_u32("bpp", (DWORD) GetDeviceCaps(dc, BITSPIXEL));
    probe_point("dpi", GetDeviceCaps(dc, LOGPIXELSX), GetDeviceCaps(dc, LOGPIXELSY));
    probe_u32("map", (DWORD) GetMapMode(dc));
    probe_end();
}

static HENHMETAFILE q113_simple(const char *path, const RECT *frame, const char *description)
{
    HDC dc = CreateEnhMetaFileA(NULL, path, frame, description);

    if (dc == NULL) {
        return NULL;
    }
    Rectangle(dc, 5, 6, 45, 36);

    return CloseEnhMetaFile(dc);
}

static void q113_sizes(HENHMETAFILE metafile)
{
    static const DWORD sizes[] = {0, 1, 8, 40, 87, 88, 99, 100, 108, 200};
    DWORD index;
    char name[16];

    for (index = 0; index < Q113_COUNT_OF(sizes); index++) {
        DWORD byte;
        DWORD last = 0;
        BYTE *bytes = (BYTE *) q113_room;

        for (byte = 0; byte < 256; byte++) {
            bytes[byte] = 0xA5;
        }
        wsprintfA(name, "size_%lu", sizes[index]);
        q113_arm();
        q113_line("get", name,
                  GetEnhMetaFileHeader(metafile, sizes[index], (ENHMETAHEADER *) q113_room));
        for (byte = 0; byte < 256; byte++) {
            last = bytes[byte] != 0xA5 ? byte + 1 : last;
        }
        probe_u32("last", last);
        probe_end();
    }
    q113_arm();
    q113_answer("get", "null", GetEnhMetaFileHeader(metafile, 0, NULL));
}

static void q113_emq_entry(void)
{
    static const char description[] = "Maker\0Title\0";
    char path[MAX_PATH];
    char other[MAX_PATH];
    HENHMETAFILE metafile;
    HENHMETAFILE copy;
    RECT frame;
    HDC dc;
    DWORD size;
    BYTE *bytes = (BYTE *) q113_room;

    if (GetTempPathA(MAX_PATH - 16, path) == 0) {
        path[0] = '\0';
    }
    lstrcpyA(other, path);
    lstrcatA(path, "Q113E.EMF");
    lstrcatA(other, "Q113F.EMF");
    DeleteFileA(path);
    DeleteFileA(other);
    probe_phase("dc");
    dc = GetDC(NULL);
    q113_caps("screen", dc);
    ReleaseDC(NULL, dc);
    dc = q113_open(NULL);
    q113_caps("metafile", dc);
    q113_arm();
    metafile = CloseEnhMetaFile(dc);
    q113_answer("dc", "close", metafile != NULL);
    probe_start("kind");
    probe_u32("type", GetObjectType(metafile));
    probe_u32("dc", GetObjectType(dc));
    probe_end();
    DeleteEnhMetaFile(metafile);

    probe_phase("header");
    metafile = q113_simple(NULL, NULL, NULL);
    q113_bits(metafile);
    q113_whole_header("no_frame", (const ENHMETAHEADER *) q113_room);
    q113_sizes(metafile);
    DeleteEnhMetaFile(metafile);
    SetRect(&frame, 100, 200, 3000, 2500);
    metafile = q113_simple(NULL, &frame, description);
    size = q113_bits(metafile);
    q113_whole_header("framed", (const ENHMETAHEADER *) q113_room);
    probe_start("body");
    probe_hex("crc", probe_crc32(0, q113_room, size));
    probe_u32("cb", size);
    probe_end();
    probe_phase("description");
    q113_arm();
    q113_answer("desc", "size", GetEnhMetaFileDescriptionA(metafile, 0, NULL));
    bytes[0] = 0xA5;
    q113_arm();
    q113_line("desc", "get", GetEnhMetaFileDescriptionA(metafile, 64, (char *) bytes));
    probe_str("t", (const char *) bytes);
    probe_end();
    bytes[0] = 0xA5;
    bytes[4] = 0xA5;
    q113_arm();
    q113_line("desc", "short", GetEnhMetaFileDescriptionA(metafile, 4, (char *) bytes));
    probe_hex("b", bytes[0]);
    probe_hex("b4", bytes[4]);
    probe_end();
    q113_arm();
    q113_answer("pal", "size", GetEnhMetaFilePaletteEntries(metafile, 0, NULL));
    q113_arm();
    q113_answer("bits", "size", GetEnhMetaFileBits(metafile, 0, NULL));
    q113_arm();
    q113_answer("bits", "short", GetEnhMetaFileBits(metafile, size - 1, bytes));
    probe_phase("copy");
    q113_arm();
    copy = CopyEnhMetaFileA(metafile, NULL);
    q113_line("copy", "memory", copy != NULL);
    probe_u32("same", copy == metafile);
    probe_u32("cb", GetEnhMetaFileBits(copy, 0, NULL));
    probe_end();
    DeleteEnhMetaFile(copy);
    q113_arm();
    copy = CopyEnhMetaFileA(metafile, path);
    q113_answer("copy", "file", copy != NULL);
    DeleteEnhMetaFile(copy);
    DeleteEnhMetaFile(metafile);
    q113_arm();
    metafile = GetEnhMetaFileA(path);
    q113_line("open", "copied", metafile != NULL);
    probe_u32("cb", GetEnhMetaFileBits(metafile, 0, NULL));
    probe_end();
    q113_arm();
    q113_answer("open", "deleted", (DWORD) DeleteEnhMetaFile(metafile));
    probe_phase("file");
    metafile = q113_simple(other, NULL, NULL);
    q113_line("file", "made", metafile != NULL);
    probe_u32("there", GetFileAttributesA(other) != 0xFFFFFFFFUL);
    probe_end();
    DeleteEnhMetaFile(metafile);
    probe_start("file");
    probe_u32("left", GetFileAttributesA(other) != 0xFFFFFFFFUL);
    probe_end();
    q113_arm();
    q113_answer("file", "no_folder",
                CreateEnhMetaFileA(NULL, "C:\\Q113NONE\\A.EMF", NULL, NULL) != NULL);
    DeleteFileA(path);
    DeleteFileA(other);
}

/* ---- /emp ------------------------------------------------------------- */

static HENHMETAFILE q113_picture(const RECT *frame)
{
    HDC dc = q113_open(frame);
    HBRUSH brush = CreateSolidBrush(RGB(255, 0, 0));
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(0, 0, 255));

    SelectObject(dc, brush);
    SelectObject(dc, pen);
    Rectangle(dc, 0, 0, 24, 16);
    Ellipse(dc, 4, 4, 20, 12);
    SetBkMode(dc, TRANSPARENT);
    MoveToEx(dc, 0, 0, NULL);
    LineTo(dc, 24, 16);
    SelectObject(dc, GetStockObject(BLACK_PEN));
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    DeleteObject(pen);
    DeleteObject(brush);

    return CloseEnhMetaFile(dc);
}

static HDC q113_canvas(HBITMAP *bitmap)
{
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);

    *bitmap = CreateCompatibleBitmap(screen, 72, 48);
    ReleaseDC(NULL, screen);
    SelectObject(memory, *bitmap);
    PatBlt(memory, 0, 0, 72, 48, WHITENESS);

    return memory;
}

static void q113_play(const char *name, HENHMETAFILE metafile, int left, int top, int right,
                      int bottom, int rows)
{
    HBITMAP bitmap;
    HDC dc = q113_canvas(&bitmap);
    RECT rect;
    POINT at;

    SetRect(&rect, left, top, right, bottom);
    MoveToEx(dc, 7, 9, NULL);
    q113_arm();
    q113_line("play", name, (DWORD) PlayEnhMetaFile(dc, metafile, &rect));
    GetCurrentPositionEx(dc, &at);
    probe_point("at", at.x, at.y);
    probe_u32("bk", (DWORD) GetBkMode(dc));
    probe_u32("map", (DWORD) GetMapMode(dc));
    probe_u32("pen", SelectObject(dc, GetStockObject(BLACK_PEN)) == GetStockObject(BLACK_PEN));
    probe_end();
    probe_px_dc(name, dc, 0, 0, 72, rows);
    DeleteDC(dc);
    DeleteObject(bitmap);
}

typedef struct Q113Seen
{
    DWORD count;
    DWORD stop_at;
    int play;
} Q113Seen;

static int CALLBACK q113_enum(HDC dc, HANDLETABLE *table, const ENHMETARECORD *record, int handles,
                              LPARAM parameter)
{
    Q113Seen *seen = (Q113Seen *) parameter;

    seen->count++;
    probe_start("enum");
    probe_u32("i", seen->count);
    probe_u32("t", record->iType);
    probe_u32("cb", record->nSize);
    probe_u32("n", (DWORD) handles);
    probe_set("h0", table->objectHandle[0]);
    probe_set("h1", handles > 1 ? table->objectHandle[1] : NULL);
    probe_set("h2", handles > 2 ? table->objectHandle[2] : NULL);
    if (seen->play) {
        probe_u32("r", (DWORD) PlayEnhMetaFileRecord(dc, table, record, (UINT) handles));
    }
    probe_end();

    return seen->stop_at == 0 || seen->count < seen->stop_at ? 0x55 : 0;
}

static void q113_emp_entry(void)
{
    HENHMETAFILE metafile = q113_picture(NULL);
    HENHMETAFILE framed;
    HBITMAP bitmap;
    Q113Seen seen;
    RECT rect;
    HDC dc;

    probe_phase("play");
    q113_play("same", metafile, 0, 0, 24, 16, 20);
    q113_play("twice", metafile, 0, 0, 48, 32, 36);
    q113_play("moved", metafile, 10, 5, 34, 21, 24);
    q113_play("flipped", metafile, 48, 0, 0, 32, 36);
    q113_play("flat", metafile, 0, 0, 60, 8, 10);
    probe_phase("frame");
    SetRect(&rect, 0, 0, 1270, 1270);
    framed = q113_picture(&rect);
    q113_play("framed", framed, 0, 0, 48, 48, 48);
    DeleteEnhMetaFile(framed);
    probe_phase("enum");
    dc = q113_canvas(&bitmap);
    SetRect(&rect, 0, 0, 24, 16);
    probe_zero(&seen, sizeof(seen));
    seen.play = 1;
    q113_arm();
    q113_answer("enumr", "all",
                (DWORD) EnumEnhMetaFile(dc, metafile, (ENHMFENUMPROC) q113_enum, &seen, &rect));
    probe_px_dc("enumerated", dc, 0, 0, 72, 18);
    probe_zero(&seen, sizeof(seen));
    seen.stop_at = 2;
    q113_arm();
    q113_answer("enumr", "stopped",
                (DWORD) EnumEnhMetaFile(dc, metafile, (ENHMFENUMPROC) q113_enum, &seen, &rect));
    probe_zero(&seen, sizeof(seen));
    seen.stop_at = 1;
    q113_arm();
    q113_answer("enumr", "no_dc",
                (DWORD) EnumEnhMetaFile(NULL, metafile, (ENHMFENUMPROC) q113_enum, &seen, NULL));
    DeleteDC(dc);
    DeleteObject(bitmap);
    DeleteEnhMetaFile(metafile);
}

/* ---- /emw ------------------------------------------------------------- */

static DWORD q113_make_wmf(int mapped)
{
    HDC dc = CreateMetaFileA(NULL);
    HMETAFILE metafile;
    HBRUSH brush;
    DWORD size;

    if (mapped) {
        SetWindowOrgEx(dc, 0, 0, NULL);
        SetWindowExtEx(dc, 240, 160, NULL);
    }
    brush = CreateSolidBrush(RGB(255, 0, 0));
    SelectObject(dc, brush);
    Rectangle(dc, 10, 10, 200, 100);
    MoveToEx(dc, 0, 0, NULL);
    LineTo(dc, 239, 159);
    TextOutA(dc, 20, 30, "Ab", 2);
    metafile = CloseMetaFile(dc);
    DeleteObject(brush);
    size = GetMetaFileBitsEx(metafile, sizeof(q113_wmf), q113_wmf);
    DeleteMetaFile(metafile);

    return size;
}

static void q113_convert(const char *name, DWORD size, const METAFILEPICT *picture, int records)
{
    HENHMETAFILE metafile;
    HDC screen = GetDC(NULL);

    q113_arm();
    metafile = SetWinMetaFileBits(size, q113_wmf, NULL, picture);
    q113_answer("conv", name, metafile != NULL);
    if (metafile != NULL) {
        if (records) {
            q113_records(name, metafile, 1);
        }
        q113_bits(metafile);
        q113_whole_header(name, (const ENHMETAHEADER *) q113_room);
        q113_arm();
        q113_answer("back", name, GetWinMetaFileBits(metafile, 0, NULL, MM_ANISOTROPIC, screen));
        q113_play(name, metafile, 0, 0, 72, 48, 48);
        DeleteEnhMetaFile(metafile);
    }
    ReleaseDC(NULL, screen);
}

static void q113_emw_entry(void)
{
    METAFILEPICT picture;
    DWORD size;

    probe_phase("mapped");
    size = q113_make_wmf(1);
    probe_start("wmf");
    probe_u32("cb", size);
    probe_hex("crc", probe_crc32(0, q113_wmf, size));
    probe_end();
    q113_convert("null", size, NULL, 1);
    picture.hMF = NULL;
    picture.mm = MM_ANISOTROPIC;
    picture.xExt = 2400;
    picture.yExt = 1600;
    q113_convert("sized", size, &picture, 1);
    picture.xExt = 0;
    picture.yExt = 0;
    q113_convert("no_size", size, &picture, 0);
    picture.xExt = -300;
    picture.yExt = -200;
    q113_convert("ratio", size, &picture, 0);
    probe_phase("plain");
    size = q113_make_wmf(0);
    picture.mm = MM_TEXT;
    picture.xExt = 240;
    picture.yExt = 160;
    q113_convert("text", size, &picture, 1);
}

typedef struct Q113Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q113Entry;

static const Q113Entry q113_entries[] = {
    {"/emf", "Q113EMF", q113_emf_entry}, {"/emg", "Q113EMG", q113_emg_entry},
    {"/emq", "Q113EMQ", q113_emq_entry}, {"/emp", "Q113EMP", q113_emp_entry},
    {"/emw", "Q113EMW", q113_emw_entry},
};

void w95t_entry(void)
{
    DWORD index;

    for (index = 0; index < Q113_COUNT_OF(q113_entries); index++) {
        if (probe_has_argument(q113_entries[index].argument)) {
            break;
        }
    }
    if (index == Q113_COUNT_OF(q113_entries)) {
        index = 0;
    }
    probe_begin(q113_entries[index].id);
    probe_no_fault_box();
    q113_entries[index].run();
    probe_finish();
}
