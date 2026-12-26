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
 * GDI32's calls that Visual Basic's runtimes import and no probe has asked, and
 * three questions the first runs of its programs raised:
 *
 *   - Q119GDI (/gdi): SetBitmapDimensionEx and GetBitmapDimensionEx, SetPixelV,
 *     Pie for angles all round, slices thin and whole, and pens of three widths.
 *   - Q119PTH (/path): BeginPath, EndPath, WidenPath and PathToRegion: the
 *     order they may come in, what each figure gives, and the regions; and
 *     ExtCreateRegion.
 *   - Q119ODD (/odd): CreateIcon's planes and depth with other bits above
 *     them, and boxes wider than 4096 pixels with a pen two pixels wide.
 *   - Q119DCS (/dcs): how many memory DCs, and how many saved states, there can
 *     be. Last of all: it takes what GDI has.
 *
 * The calls are taken with GetProcAddress, so that the program starts where they
 * are not there and says so.
 */

#include "PROBEPX.H"

#define Q119_MARK 0x5A5A5A5AUL
#define Q119_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q119_SIZE 40

static void q119_arm(void)
{
    SetLastError(Q119_MARK);
}

static void q119_error(void)
{
    DWORD error = GetLastError();

    if (error == Q119_MARK) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static FARPROC q119_find(const char *name)
{
    FARPROC call = GetProcAddress(GetModuleHandle("GDI32.DLL"), name);

    if (call == NULL) {
        probe_start("absent");
        probe_str("f", name);
        probe_end();
    }
    return call;
}

typedef BOOL(WINAPI *Q119SetDimension)(HBITMAP, int, int, SIZE *);
typedef BOOL(WINAPI *Q119GetDimension)(HBITMAP, SIZE *);
typedef BOOL(WINAPI *Q119SetPixelV)(HDC, int, int, COLORREF);
typedef BOOL(WINAPI *Q119Pie)(HDC, int, int, int, int, int, int, int, int);
typedef BOOL(WINAPI *Q119Path)(HDC);
typedef HRGN(WINAPI *Q119PathRegion)(HDC);
typedef HRGN(WINAPI *Q119ExtCreate)(const XFORM *, DWORD, const RGNDATA *);

static HDC q119_dc;
static HBITMAP q119_bitmap;

static void q119_open(void)
{
    HDC screen = GetDC(NULL);

    q119_dc = CreateCompatibleDC(screen);
    q119_bitmap = CreateCompatibleBitmap(screen, Q119_SIZE, Q119_SIZE);
    SelectObject(q119_dc, q119_bitmap);
    PatBlt(q119_dc, 0, 0, Q119_SIZE, Q119_SIZE, WHITENESS);
    ReleaseDC(NULL, screen);
}

static void q119_close(void)
{
    DeleteDC(q119_dc);
    DeleteObject(q119_bitmap);
}

static void q119_picture(const char *name)
{
    GdiFlush();
    probe_px_dc(name, q119_dc, 0, 0, Q119_SIZE, Q119_SIZE);
    PatBlt(q119_dc, 0, 0, Q119_SIZE, Q119_SIZE, WHITENESS);
}

static void q119_dimension(Q119GetDimension get, const char *name, HBITMAP bitmap)
{
    SIZE size = {-77, -77};
    BOOL answer;

    q119_arm();
    answer = get(bitmap, &size);
    probe_start("dim");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_point("is", size.cx, size.cy);
    q119_error();
    probe_end();
}

static void q119_dimensions(void)
{
    Q119SetDimension set = (Q119SetDimension) q119_find("SetBitmapDimensionEx");
    Q119GetDimension get = (Q119GetDimension) q119_find("GetBitmapDimensionEx");
    SIZE old = {-77, -77};
    BOOL answer;

    probe_phase("dimension");
    if (get == NULL) {
        return;
    }
    q119_dimension(get, "new", q119_bitmap);
    if (set != NULL) {
        q119_arm();
        answer = set(q119_bitmap, 120, -450, &old);
        probe_start("setdim");
        probe_s32("r", answer);
        probe_point("old", old.cx, old.cy);
        q119_error();
        probe_end();
        q119_dimension(get, "set", q119_bitmap);
        answer = set(q119_bitmap, 70000, 7, &old);
        probe_start("setdim");
        probe_s32("r", answer);
        probe_point("old", old.cx, old.cy);
        probe_end();
        q119_dimension(get, "large", q119_bitmap);
    }
    q119_dimension(get, "null", NULL);
    q119_dimension(get, "a pen", (HBITMAP) GetStockObject(BLACK_PEN));
}

static void q119_pixels(void)
{
    Q119SetPixelV set = (Q119SetPixelV) q119_find("SetPixelV");
    static const POINT points[] = {{3, 4}, {-1, 4}, {40, 4}, {4, 40}, {39, 39}};
    DWORD index;

    probe_phase("pixelv");
    if (set == NULL) {
        return;
    }
    for (index = 0; index < Q119_COUNT_OF(points); index++) {
        BOOL answer;

        q119_arm();
        answer = set(q119_dc, points[index].x, points[index].y, RGB(255, 0, 0));
        probe_start("setv");
        probe_point("p", points[index].x, points[index].y);
        probe_s32("r", answer);
        q119_error();
        probe_hex("is", GetPixel(q119_dc, points[index].x, points[index].y));
        probe_end();
    }
    q119_arm();
    probe_start("setv");
    probe_s32("none", set(NULL, 1, 1, 0));
    q119_error();
    probe_end();
    PatBlt(q119_dc, 0, 0, Q119_SIZE, Q119_SIZE, WHITENESS);
}

static void q119_pies(void)
{
    Q119Pie pie = (Q119Pie) q119_find("Pie");
    static const struct
    {
        const char *name;
        int box[4];
        int start[2];
        int end[2];
        int width;
    } slices[] = {
        {"quarter", {2, 2, 38, 34}, {38, 18}, {20, 2}, 0},
        {"rest", {2, 2, 38, 34}, {20, 2}, {38, 18}, 0},
        {"thin", {2, 2, 38, 34}, {38, 12}, {38, 10}, 0},
        {"same", {2, 2, 38, 34}, {38, 12}, {38, 12}, 0},
        {"half", {2, 2, 38, 34}, {40, 18}, {0, 18}, 0},
        {"odd", {3, 5, 30, 36}, {1, 1}, {39, 39}, 0},
        {"wide", {4, 4, 36, 32}, {36, 30}, {4, 8}, 3},
        {"wide2", {4, 4, 36, 32}, {36, 30}, {4, 8}, 2},
        {"swapped", {36, 32, 4, 4}, {36, 18}, {20, 4}, 0},
        {"small", {10, 10, 15, 14}, {15, 12}, {12, 10}, 0},
        {"line", {5, 10, 35, 11}, {35, 10}, {5, 10}, 0},
        {"empty", {10, 10, 10, 30}, {10, 10}, {12, 30}, 0},
    };
    DWORD index;

    probe_phase("pie");
    if (pie == NULL) {
        return;
    }
    for (index = 0; index < Q119_COUNT_OF(slices); index++) {
        HPEN pen = CreatePen(PS_SOLID, slices[index].width, RGB(0, 0, 0));
        HGDIOBJ old_pen = SelectObject(q119_dc, pen);
        HGDIOBJ old_brush = SelectObject(q119_dc, GetStockObject(LTGRAY_BRUSH));
        POINT where = {-77, -77};
        BOOL answer;

        MoveToEx(q119_dc, 1, 2, NULL);
        q119_arm();
        answer = pie(q119_dc, slices[index].box[0], slices[index].box[1], slices[index].box[2],
                     slices[index].box[3], slices[index].start[0], slices[index].start[1],
                     slices[index].end[0], slices[index].end[1]);
        probe_start("pie");
        probe_str("f", slices[index].name);
        probe_s32("r", answer);
        q119_error();
        GetCurrentPositionEx(q119_dc, &where);
        probe_point("at", where.x, where.y);
        probe_end();
        q119_picture(slices[index].name);
        SelectObject(q119_dc, old_pen);
        SelectObject(q119_dc, old_brush);
        DeleteObject(pen);
    }
    {
        HGDIOBJ old_pen = SelectObject(q119_dc, GetStockObject(NULL_PEN));
        HGDIOBJ old_brush = SelectObject(q119_dc, GetStockObject(LTGRAY_BRUSH));

        pie(q119_dc, 2, 2, 38, 34, 38, 18, 20, 2);
        q119_picture("nopen");
        SelectObject(q119_dc, GetStockObject(BLACK_PEN));
        SelectObject(q119_dc, GetStockObject(NULL_BRUSH));
        pie(q119_dc, 2, 2, 38, 34, 38, 18, 20, 2);
        q119_picture("nobrush");
        SelectObject(q119_dc, old_pen);
        SelectObject(q119_dc, old_brush);
    }
}

static void q119_gdi_entry(void)
{
    probe_env("start");
    q119_open();
    q119_dimensions();
    q119_pixels();
    q119_pies();
    q119_close();
}

/* Paths and regions made of data. */

static DWORD q119_data[2048];

static void q119_region(const char *name, HRGN region)
{
    RECT box = {-77, -77, -77, -77};
    RGNDATA *data = (RGNDATA *) q119_data;
    DWORD size;
    DWORD index;
    const RECT *rects;
    int kind;

    probe_start("rgn");
    probe_str("f", name);
    if (region == NULL) {
        probe_str("r", "null");
        q119_error();
        probe_end();
        return;
    }
    kind = GetRgnBox(region, &box);
    size = GetRegionData(region, 0, NULL);
    probe_s32("k", kind);
    probe_rect("box", &box);
    probe_u32("cb", size);
    if (size > sizeof(q119_data)) {
        probe_end();
        DeleteObject(region);
        return;
    }
    GetRegionData(region, size, data);
    rects = (const RECT *) data->Buffer;
    probe_u32("n", data->rdh.nCount);
    probe_hex("crc", probe_crc32(0, rects, data->rdh.nCount * sizeof(RECT)));
    probe_end();
    for (index = 0; index < data->rdh.nCount && index < 48; index++) {
        if (index % 4 == 0) {
            probe_start("rects");
            probe_u32("i", index);
        }
        probe_rect("r", &rects[index]);
        if (index % 4 == 3 || index == data->rdh.nCount - 1 || index == 47) {
            probe_end();
        }
    }
    DeleteObject(region);
}

static void q119_step(const char *name, BOOL answer)
{
    probe_start("step");
    probe_str("f", name);
    probe_s32("r", answer);
    q119_error();
    probe_end();
}

typedef void (*Q119Figure)(void);

static void q119_rectangle(void)
{
    Rectangle(q119_dc, 5, 6, 30, 25);
}

static void q119_two_rectangles(void)
{
    Rectangle(q119_dc, 5, 6, 30, 25);
    Rectangle(q119_dc, 10, 10, 20, 20);
}

static void q119_ellipse(void)
{
    Ellipse(q119_dc, 5, 6, 30, 25);
}

static void q119_rounded(void)
{
    RoundRect(q119_dc, 5, 6, 30, 25, 9, 7);
}

static void q119_triangle(void)
{
    MoveToEx(q119_dc, 4, 4, NULL);
    LineTo(q119_dc, 34, 9);
    LineTo(q119_dc, 12, 33);
}

static void q119_polygon(void)
{
    static const POINT points[] = {{4, 4}, {34, 9}, {12, 33}};

    Polygon(q119_dc, points, 3);
}

static void q119_polyline(void)
{
    static const POINT points[] = {{4, 4}, {34, 9}, {12, 33}};

    Polyline(q119_dc, points, 3);
}

static void q119_curve(void)
{
    static const POINT points[] = {{4, 30}, {10, 0}, {30, 0}, {36, 30}};

    PolyBezier(q119_dc, points, 4);
}

static void q119_line(void)
{
    MoveToEx(q119_dc, 6, 20, NULL);
    LineTo(q119_dc, 30, 20);
}

static void q119_text(void)
{
    TextOut(q119_dc, 3, 3, "A", 1);
}

static const struct
{
    const char *name;
    Q119Figure draw;
} q119_figures[] = {
    {"rect", q119_rectangle}, {"two", q119_two_rectangles}, {"ellipse", q119_ellipse},
    {"round", q119_rounded},  {"open", q119_triangle},      {"polygon", q119_polygon},
    {"poly", q119_polyline},  {"curve", q119_curve},        {"line", q119_line},
    {"text", q119_text},
};

static void q119_paths(void)
{
    Q119Path begin = (Q119Path) q119_find("BeginPath");
    Q119Path end = (Q119Path) q119_find("EndPath");
    Q119Path widen = (Q119Path) q119_find("WidenPath");
    Q119PathRegion to_region = (Q119PathRegion) q119_find("PathToRegion");
    static const int widths[] = {0, 1, 5};
    static const char *const width_names[] = {"wide0", "wide1", "wide5"};
    DWORD index;
    DWORD width;

    if (begin == NULL || end == NULL || widen == NULL || to_region == NULL) {
        return;
    }
    probe_phase("order");
    q119_arm();
    q119_step("end first", end(q119_dc));
    q119_arm();
    q119_step("widen first", widen(q119_dc));
    q119_arm();
    q119_region("none", to_region(q119_dc));
    q119_arm();
    q119_step("begin", begin(q119_dc));
    q119_arm();
    q119_step("begin again", begin(q119_dc));
    q119_rectangle();
    q119_arm();
    q119_region("open", to_region(q119_dc));
    q119_arm();
    q119_step("end", end(q119_dc));
    q119_arm();
    q119_step("end again", end(q119_dc));
    q119_arm();
    q119_region("path", to_region(q119_dc));
    q119_arm();
    q119_region("path gone", to_region(q119_dc));
    begin(q119_dc);
    q119_arm();
    q119_step("end empty", end(q119_dc));
    q119_arm();
    q119_region("empty", to_region(q119_dc));
    q119_arm();
    q119_step("no dc", begin(NULL));

    probe_phase("figures");
    for (index = 0; index < Q119_COUNT_OF(q119_figures); index++) {
        begin(q119_dc);
        q119_figures[index].draw();
        end(q119_dc);
        q119_arm();
        q119_region(q119_figures[index].name, to_region(q119_dc));
    }
    q119_picture("drawn");
    probe_phase("winding");
    SetPolyFillMode(q119_dc, WINDING);
    begin(q119_dc);
    q119_two_rectangles();
    end(q119_dc);
    q119_region("two", to_region(q119_dc));
    SetPolyFillMode(q119_dc, ALTERNATE);

    for (width = 0; width < Q119_COUNT_OF(widths); width++) {
        HPEN pen = CreatePen(PS_SOLID, widths[width], RGB(0, 0, 0));
        HGDIOBJ old = SelectObject(q119_dc, pen);

        probe_phase(width_names[width]);
        for (index = 0; index < Q119_COUNT_OF(q119_figures) - 1; index++) {
            BOOL answer;

            begin(q119_dc);
            q119_figures[index].draw();
            end(q119_dc);
            q119_arm();
            answer = widen(q119_dc);
            q119_step(q119_figures[index].name, answer);
            q119_arm();
            q119_region(q119_figures[index].name, to_region(q119_dc));
        }
        SelectObject(q119_dc, old);
        DeleteObject(pen);
    }
}

static void q119_made(Q119ExtCreate create, const char *name, const XFORM *transform, DWORD size,
                      DWORD header_size, DWORD kind, DWORD count, DWORD bytes)
{
    static DWORD words[8 + 12];
    RGNDATA *data = (RGNDATA *) words;
    RECT *rects = (RECT *) data->Buffer;

    data->rdh.dwSize = header_size;
    data->rdh.iType = kind;
    data->rdh.nCount = count;
    data->rdh.nRgnSize = bytes;
    SetRect(&data->rdh.rcBound, 1, 2, 60, 70);
    SetRect(&rects[0], 1, 2, 11, 12);
    SetRect(&rects[1], 21, 2, 31, 12);
    SetRect(&rects[2], 5, 30, 60, 70);
    q119_arm();
    q119_region(name, create(transform, size, data));
}

static DWORD q119_float(int number)
{
    /* The bits of 0, 1, 2 and -1 as floats, which this program does not compute. */
    switch (number) {
    case 1:
        return 0x3F800000UL;
    case 2:
        return 0x40000000UL;
    case -1:
        return 0xBF800000UL;
    default:
        return 0;
    }
}

static void q119_transform(XFORM *transform, int a, int b, int c, int d)
{
    DWORD *words = (DWORD *) transform;

    words[0] = q119_float(a);
    words[1] = q119_float(b);
    words[2] = q119_float(c);
    words[3] = q119_float(d);
    words[4] = q119_float(0);
    words[5] = q119_float(1);
}

static void q119_regions(void)
{
    Q119ExtCreate create = (Q119ExtCreate) q119_find("ExtCreateRegion");
    XFORM transform;

    probe_phase("data");
    if (create == NULL) {
        return;
    }
    q119_made(create, "three", NULL, 80, 32, RDH_RECTANGLES, 3, 48);
    q119_made(create, "size 0", NULL, 0, 32, RDH_RECTANGLES, 3, 48);
    q119_made(create, "short", NULL, 60, 32, RDH_RECTANGLES, 3, 48);
    q119_made(create, "no bytes", NULL, 80, 32, RDH_RECTANGLES, 3, 0);
    q119_made(create, "header 28", NULL, 80, 28, RDH_RECTANGLES, 3, 48);
    q119_made(create, "kind 2", NULL, 80, 32, 2, 3, 48);
    q119_made(create, "none", NULL, 32, 32, RDH_RECTANGLES, 0, 0);
    q119_made(create, "one", NULL, 80, 32, RDH_RECTANGLES, 1, 16);
    q119_transform(&transform, 1, 0, 0, 1);
    q119_made(create, "identity", &transform, 80, 32, RDH_RECTANGLES, 3, 48);
    q119_transform(&transform, 2, 0, 0, 1);
    q119_made(create, "twice", &transform, 80, 32, RDH_RECTANGLES, 3, 48);
    q119_transform(&transform, -1, 0, 0, 2);
    q119_made(create, "mirrored", &transform, 80, 32, RDH_RECTANGLES, 3, 48);
    q119_arm();
    q119_region("no data", create(NULL, 32, NULL));
}

static void q119_path_entry(void)
{
    probe_env("start");
    q119_open();
    q119_paths();
    q119_regions();
    q119_close();
}

/* The oddities. */

static void q119_icon(const char *name, DWORD planes, DWORD depth)
{
    typedef HICON(WINAPI * Q119CreateIcon)(HINSTANCE, int, int, DWORD, DWORD, const BYTE *,
                                           const BYTE *);
    /* Not by its prototype, which cuts both to a byte before the call. */
    Q119CreateIcon create =
        (Q119CreateIcon) GetProcAddress(GetModuleHandle("USER32.DLL"), "CreateIcon");
    static BYTE masks[32 * 4 * 24];
    ICONINFO info;
    BITMAP object;
    HICON icon;

    q119_arm();
    icon = create(GetModuleHandle(NULL), 32, 32, planes, depth, masks, masks);
    probe_start("icon");
    probe_str("f", name);
    probe_set("r", icon);
    q119_error();
    if (icon != NULL) {
        probe_zero(&info, sizeof(info));
        probe_zero(&object, sizeof(object));
        GetIconInfo(icon, &info);
        probe_set("colour", info.hbmColor);
        if (info.hbmColor != NULL) {
            GetObject(info.hbmColor, sizeof(object), &object);
            probe_point("is", object.bmPlanes, object.bmBitsPixel);
            DeleteObject(info.hbmColor);
        }
        if (info.hbmMask != NULL) {
            DeleteObject(info.hbmMask);
        }
        DestroyIcon(icon);
    }
    probe_end();
}

static void q119_wide(const char *name, int left, int right, int width)
{
    HPEN pen = CreatePen(PS_SOLID, width, RGB(0, 0, 0));
    HGDIOBJ old_pen = SelectObject(q119_dc, pen);
    HGDIOBJ old_brush = SelectObject(q119_dc, GetStockObject(LTGRAY_BRUSH));
    RECT all;
    BOOL answer;

    q119_arm();
    answer = Rectangle(q119_dc, left, 5, right, 30);
    probe_start("wide");
    probe_str("f", name);
    probe_s32("r", answer);
    q119_error();
    probe_end();
    GdiFlush();
    SetRect(&all, 0, 0, Q119_SIZE, Q119_SIZE);
    probe_px_ink(name, q119_dc, &all, RGB(255, 255, 255));
    probe_px_dc(name, q119_dc, 0, 0, 8, Q119_SIZE);
    PatBlt(q119_dc, 0, 0, Q119_SIZE, Q119_SIZE, WHITENESS);
    SelectObject(q119_dc, old_pen);
    SelectObject(q119_dc, old_brush);
    DeleteObject(pen);
}

static void q119_odd_entry(void)
{
    q119_open();
    probe_phase("icons");
    q119_icon("1 1", 1, 1);
    q119_icon("1 24", 1, GetDeviceCaps(q119_dc, BITSPIXEL));
    q119_icon("junk above", 0x12340001UL, 0x56780000UL + (DWORD) GetDeviceCaps(q119_dc, BITSPIXEL));
    q119_icon("second byte", 0x0101UL, 0x0100UL + (DWORD) GetDeviceCaps(q119_dc, BITSPIXEL));
    q119_icon("0 0", 0, 0);
    probe_phase("wide");
    q119_wide("near", 3, 100, 2);
    q119_wide("w5000", 3, 5000, 2);
    q119_wide("w20000", 3, 20000, 2);
    q119_wide("w32767", 3, 32767, 2);
    q119_wide("both", -20000, 12000, 2);
    q119_wide("past", -20000, 20000, 2);
    q119_wide("thin", 3, 32767, 1);
    q119_close();
}

/* As many DCs as there can be. */

#define Q119_DCS_MOST 4096

static HDC q119_many[Q119_DCS_MOST];

static void q119_dcs_entry(void)
{
    HDC screen = GetDC(NULL);
    HDC dc;
    DWORD count = 0;
    DWORD index;
    DWORD deleted = 0;
    int level = 0;

    probe_phase("many");
    q119_arm();
    while (count < Q119_DCS_MOST) {
        dc = CreateCompatibleDC(screen);
        if (dc == NULL) {
            break;
        }
        q119_many[count++] = dc;
    }
    for (index = 0; index < count; index++) {
        deleted += DeleteDC(q119_many[index]) ? 1 : 0;
    }
    /* The number is the machine's; that they came and went is not. */
    probe_start("dcs");
    probe_u32("n", count);
    probe_s32("over32", count > 32);
    probe_s32("over200", count > 200);
    probe_s32("gone", deleted == count);
    probe_end();
    probe_phase("saved");
    dc = CreateCompatibleDC(screen);
    while (level < 2000) {
        int answer = SaveDC(dc);

        if (answer == 0) {
            break;
        }
        level = answer;
    }
    probe_start("levels");
    probe_s32("n", level);
    probe_s32("over100", level > 100);
    probe_s32("restored", RestoreDC(dc, 1));
    probe_s32("gone", DeleteDC(dc));
    probe_end();
    ReleaseDC(NULL, screen);
}

typedef struct Q119Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q119Entry;

static const Q119Entry q119_entries[] = {
    {"/gdi", "Q119GDI", q119_gdi_entry},
    {"/path", "Q119PTH", q119_path_entry},
    {"/odd", "Q119ODD", q119_odd_entry},
    {"/dcs", "Q119DCS", q119_dcs_entry},
};

void w95t_entry(void)
{
    DWORD index;

    for (index = 0; index < Q119_COUNT_OF(q119_entries); index++) {
        if (probe_has_argument(q119_entries[index].argument)) {
            break;
        }
    }
    if (index == Q119_COUNT_OF(q119_entries)) {
        index = 0;
    }
    probe_begin(q119_entries[index].id);
    probe_no_fault_box();
    q119_entries[index].run();
    probe_finish();
}
