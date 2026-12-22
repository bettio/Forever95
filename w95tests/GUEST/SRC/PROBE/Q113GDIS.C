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
 * GDI32's small calls that viewers, players and MFC's programs ask for:
 *
 *   - Q113GDI (/gdi): DeleteObject given a DC, CreateBrushIndirect for every
 *     style, CreateDIBPatternBrushPt, CreatePolyPolygonRgn, SetICMMode and
 *     ResetDCA.
 *   - Q113EMFN (/emfn): what the enhanced metafile calls answer when the
 *     handle, the file or the bits are not a metafile.
 */

#include "PROBEPX.H"

#define Q113_MARK 0x5A5A5A5AUL
#define Q113_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

typedef struct Q113Dib
{
    BITMAPINFOHEADER head;
    RGBQUAD colours[2];
    DWORD rows[8];
} Q113Dib;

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

static FARPROC q113_find(const char *name)
{
    FARPROC found = GetProcAddress(GetModuleHandleA("GDI32"), name);

    probe_start("proc");
    probe_str("f", name);
    probe_u32("r", found != NULL);
    probe_end();

    return found;
}

/* ---- /gdi ------------------------------------------------------------- */

/* A DC given to DeleteObject: is it gone, and is the bitmap it held free again? */
static void q113_delete(const char *name, HDC dc, HBITMAP held)
{
    HDC other = CreateCompatibleDC(NULL);
    HGDIOBJ was;
    DWORD kind;
    DWORD still;

    q113_arm();
    kind = (DWORD) DeleteObject(dc);
    q113_line("del", name, kind);
    still = GetObjectType(dc);
    probe_u32("type", still);
    probe_u32("caps", (DWORD) GetDeviceCaps(dc, BITSPIXEL) != 0);
    if (held != NULL) {
        was = SelectObject(other, held);
        probe_u32("held", was != NULL);
        SelectObject(other, was);
    }
    probe_end();
    q113_arm();
    q113_answer("dc2", name, (DWORD) DeleteDC(dc));
    DeleteDC(other);
}

static void q113_deletes(void)
{
    HDC screen = GetDC(NULL);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 8, 8);
    HDC memory = CreateCompatibleDC(NULL);

    SelectObject(memory, bitmap);
    q113_delete("memory", memory, bitmap);
    q113_delete("memory_bare", CreateCompatibleDC(NULL), NULL);
    q113_delete("display", CreateDCA("DISPLAY", NULL, NULL, NULL), NULL);
    q113_delete("information", CreateICA("DISPLAY", NULL, NULL, NULL), NULL);
    q113_arm();
    q113_answer("del", "bitmap", (DWORD) DeleteObject(bitmap));
    q113_arm();
    q113_answer("del", "null", (DWORD) DeleteObject(NULL));
    q113_arm();
    q113_answer("del", "bad", (DWORD) DeleteObject((HGDIOBJ) 0x1234));
    ReleaseDC(NULL, screen);
}

/* The DCs USER32 keeps and lends out. They come last: a refusal is not certain. */
static void q113_delete_lent(void)
{
    HDC screen = GetDC(NULL);
    HWND window = CreateWindowExA(0, "STATIC", "", WS_POPUP | WS_VISIBLE, 10, 10, 20, 20, NULL,
                                  NULL, GetModuleHandleA(NULL), NULL);
    HDC own = GetDC(window);

    q113_arm();
    q113_answer("del", "window", (DWORD) DeleteObject(own));
    probe_start("left");
    probe_u32("type", GetObjectType(own));
    probe_u32("rel", (DWORD) ReleaseDC(window, own));
    probe_end();
    q113_arm();
    q113_answer("del", "screen", (DWORD) DeleteObject(screen));
    probe_start("left");
    probe_u32("type", GetObjectType(screen));
    probe_u32("rel", (DWORD) ReleaseDC(NULL, screen));
    probe_end();
    DestroyWindow(window);
}

/* The brush read back, and the 16x8 pixels it fills over white. */
static void q113_brush(const char *name, HBRUSH brush)
{
    LOGBRUSH back;
    HDC screen;
    HDC memory;
    HBITMAP bitmap;
    HGDIOBJ old;
    RECT all;

    q113_line("brush", name, brush != NULL);
    if (brush == NULL) {
        probe_end();
        return;
    }
    probe_zero(&back, sizeof(back));
    probe_u32("get", (DWORD) GetObjectA(brush, sizeof(back), &back));
    probe_u32("s", back.lbStyle);
    probe_hex("c", back.lbColor);
    if (back.lbStyle == BS_SOLID || back.lbStyle == BS_HOLLOW || back.lbStyle == BS_HATCHED) {
        probe_hex("h", (DWORD) back.lbHatch);
    } else {
        probe_set("h", (const void *) back.lbHatch);
    }
    probe_end();
    screen = GetDC(NULL);
    memory = CreateCompatibleDC(screen);
    bitmap = CreateCompatibleBitmap(screen, 16, 8);
    old = SelectObject(memory, bitmap);
    SetRect(&all, 0, 0, 16, 8);
    PatBlt(memory, 0, 0, 16, 8, WHITENESS);
    SetTextColor(memory, RGB(255, 0, 0));
    SetBkColor(memory, RGB(0, 255, 0));
    FillRect(memory, &all, brush);
    probe_px_dc(name, memory, 0, 0, 16, 8);
    SelectObject(memory, old);
    DeleteObject(bitmap);
    DeleteDC(memory);
    ReleaseDC(NULL, screen);
    DeleteObject(brush);
}

/* An 8x8 pattern of one bit, two colours of its own: yellow and blue. */
static void q113_dib(Q113Dib *dib)
{
    DWORD row;

    probe_zero(dib, sizeof(*dib));
    dib->head.biSize = sizeof(dib->head);
    dib->head.biWidth = 8;
    dib->head.biHeight = 8;
    dib->head.biPlanes = 1;
    dib->head.biBitCount = 1;
    dib->colours[0].rgbBlue = 0xFF;
    dib->colours[1].rgbRed = 0xFF;
    dib->colours[1].rgbGreen = 0xFF;
    for (row = 0; row < 8; row++) {
        dib->rows[row] = 0x80UL >> row;
    }
}

static void q113_brushes(void)
{
    typedef HBRUSH(WINAPI * Q113Indirect)(LOGBRUSH *);
    typedef HBRUSH(WINAPI * Q113Packed)(const void *, UINT);
    static const WORD bits[8] = {0x0F, 0x0F, 0x0F, 0x0F, 0xF0, 0xF0, 0xF0, 0xF0};
    Q113Indirect indirect = (Q113Indirect) q113_find("CreateBrushIndirect");
    Q113Packed packed = (Q113Packed) q113_find("CreateDIBPatternBrushPt");
    static Q113Dib dib;
    HBITMAP bitmap = CreateBitmap(8, 8, 1, 1, bits);
    HGLOBAL global;
    LOGBRUSH brush;
    DWORD *words;
    DWORD index;
    char name[16];

    if (indirect == NULL || packed == NULL) {
        return;
    }
    brush.lbStyle = BS_SOLID;
    brush.lbColor = RGB(0, 0, 255);
    brush.lbHatch = 0;
    q113_arm();
    q113_brush("solid", indirect(&brush));
    brush.lbHatch = 5;
    q113_arm();
    q113_brush("solid_hatch", indirect(&brush));
    brush.lbStyle = BS_HOLLOW;
    q113_arm();
    q113_brush("hollow", indirect(&brush));
    for (index = 0; index < 8; index++) {
        brush.lbStyle = BS_HATCHED;
        brush.lbColor = RGB(0, 0, 255);
        brush.lbHatch = (LONG) index;
        wsprintfA(name, "hatch%lu", index);
        q113_arm();
        q113_brush(name, indirect(&brush));
    }
    brush.lbStyle = BS_PATTERN;
    brush.lbHatch = (LONG) bitmap;
    q113_arm();
    q113_brush("pattern", indirect(&brush));
    brush.lbHatch = 0x1234;
    q113_arm();
    q113_brush("pattern_bad", indirect(&brush));
    q113_dib(&dib);
    brush.lbStyle = BS_DIBPATTERNPT;
    brush.lbColor = DIB_RGB_COLORS;
    brush.lbHatch = (LONG) &dib;
    q113_arm();
    q113_brush("dib_pointer", indirect(&brush));
    global = GlobalAlloc(GMEM_MOVEABLE, sizeof(dib));
    words = (DWORD *) GlobalLock(global);
    for (index = 0; index < sizeof(dib) / sizeof(DWORD); index++) {
        words[index] = ((const DWORD *) &dib)[index];
    }
    GlobalUnlock(global);
    brush.lbStyle = BS_DIBPATTERN;
    brush.lbHatch = (LONG) global;
    q113_arm();
    q113_brush("dib_global", indirect(&brush));
    GlobalFree(global);
    for (index = 4; index < 10; index++) {
        if (index == BS_DIBPATTERN || index == BS_DIBPATTERNPT) {
            continue;
        }
        brush.lbStyle = index;
        brush.lbColor = RGB(0, 0, 255);
        brush.lbHatch = 0;
        wsprintfA(name, "style%lu", index);
        q113_arm();
        q113_brush(name, indirect(&brush));
    }
    q113_arm();
    q113_brush("packed", packed(&dib, DIB_RGB_COLORS));
    DeleteObject(bitmap);
}

static void q113_region(const char *name, HRGN region)
{
    static BYTE room[4096];
    RGNDATA *data = (RGNDATA *) room;
    RECT box;

    q113_line("poly", name, region != NULL);
    if (region != NULL) {
        SetRectEmpty(&box);
        probe_s32("k", GetRgnBox(region, &box));
        probe_rect("box", &box);
        if (GetRegionData(region, sizeof(room), data) != 0) {
            probe_u32("n", data->rdh.nCount);
            probe_hex("crc", probe_crc32(0, data->Buffer, data->rdh.nCount * sizeof(RECT)));
        }
        DeleteObject(region);
    }
    probe_end();
}

static void q113_regions(void)
{
    typedef HRGN(WINAPI * Q113PolyPolygon)(const POINT *, const int *, int, int);
    static const POINT squares[12] = {{0, 0},   {40, 0},  {40, 40}, {0, 40},  {10, 10}, {30, 10},
                                      {30, 30}, {10, 30}, {60, 0},  {90, 20}, {60, 40}, {55, 20}};
    static const int two[2] = {4, 4};
    static const int three[3] = {4, 4, 4};
    static const int small[2] = {2, 4};
    static const int one[1] = {1};
    Q113PolyPolygon make = (Q113PolyPolygon) q113_find("CreatePolyPolygonRgn");

    if (make == NULL) {
        return;
    }
    q113_arm();
    q113_region("alternate", make(squares, two, 2, ALTERNATE));
    q113_arm();
    q113_region("winding", make(squares, two, 2, WINDING));
    q113_arm();
    q113_region("three", make(squares, three, 3, ALTERNATE));
    q113_arm();
    q113_region("single", make(squares, two, 1, ALTERNATE));
    q113_arm();
    q113_region("polygon", CreatePolygonRgn(squares, 4, ALTERNATE));
    q113_arm();
    q113_region("two_points", make(squares, small, 2, ALTERNATE));
    q113_arm();
    q113_region("one_point", make(squares, one, 1, ALTERNATE));
    q113_arm();
    q113_region("none", make(squares, two, 0, ALTERNATE));
    q113_arm();
    q113_region("mode_0", make(squares, two, 2, 0));
    q113_arm();
    q113_region("mode_3", make(squares, two, 2, 3));
}

static void q113_modes(void)
{
    typedef int(WINAPI * Q113Icm)(HDC, int);
    typedef HDC(WINAPI * Q113Reset)(HDC, const DEVMODEA *);
    Q113Icm icm = (Q113Icm) q113_find("SetICMMode");
    Q113Reset reset = (Q113Reset) q113_find("ResetDCA");
    static DEVMODEA mode;
    HDC screen = GetDC(NULL);
    HDC made = CreateDCA("DISPLAY", NULL, NULL, NULL);
    HDC memory = CreateCompatibleDC(NULL);
    HDC answer;
    int value;
    char name[16];

    if (icm != NULL) {
        for (value = 0; value < 6; value++) {
            wsprintfA(name, "mode_%d", value);
            q113_arm();
            q113_answer("icm", name, (DWORD) icm(screen, value));
        }
        q113_arm();
        q113_answer("icm", "query_after", (DWORD) icm(screen, 3));
        icm(screen, 1);
        q113_arm();
        q113_answer("icm", "memory", (DWORD) icm(memory, 3));
        q113_arm();
        q113_answer("icm", "null", (DWORD) icm(NULL, 3));
        q113_arm();
        q113_answer("icm", "bad", (DWORD) icm((HDC) 0x1234, 1));
    }
    if (reset != NULL) {
        probe_zero(&mode, sizeof(mode));
        mode.dmSize = sizeof(mode);
        q113_arm();
        answer = reset(made, &mode);
        q113_line("reset", "display", answer != NULL);
        probe_u32("same", answer == made);
        probe_end();
        q113_arm();
        answer = reset(screen, &mode);
        q113_line("reset", "screen", answer != NULL);
        probe_u32("same", answer == screen);
        probe_end();
        q113_arm();
        answer = reset(memory, &mode);
        q113_line("reset", "memory", answer != NULL);
        probe_u32("same", answer == memory);
        probe_end();
        q113_arm();
        q113_answer("reset", "null_mode", reset(made, NULL) != NULL);
        q113_arm();
        q113_answer("reset", "null", reset(NULL, &mode) != NULL);
        q113_arm();
        q113_answer("reset", "bad", reset((HDC) 0x1234, &mode) != NULL);
    }
    DeleteDC(memory);
    DeleteDC(made);
    ReleaseDC(NULL, screen);
}

static void q113_gdi_entry(void)
{
    probe_phase("delete");
    q113_deletes();
    probe_phase("brush");
    q113_brushes();
    probe_phase("region");
    q113_regions();
    probe_phase("mode");
    q113_modes();
    probe_phase("lent");
    q113_delete_lent();
}

/* ---- /emfn ------------------------------------------------------------ */

typedef BOOL(WINAPI *Q113PlayEnhMetaFile)(HDC, HENHMETAFILE, const RECT *);
typedef UINT(WINAPI *Q113GetEnhMetaFileHeader)(HENHMETAFILE, UINT, ENHMETAHEADER *);
typedef UINT(WINAPI *Q113GetEnhMetaFilePaletteEntries)(HENHMETAFILE, UINT, PALETTEENTRY *);
typedef UINT(WINAPI *Q113GetEnhMetaFileBits)(HENHMETAFILE, UINT, BYTE *);
typedef UINT(WINAPI *Q113GetEnhMetaFileDescriptionA)(HENHMETAFILE, UINT, char *);
typedef HENHMETAFILE(WINAPI *Q113CopyEnhMetaFileA)(HENHMETAFILE, const char *);
typedef BOOL(WINAPI *Q113DeleteEnhMetaFile)(HENHMETAFILE);
typedef HENHMETAFILE(WINAPI *Q113GetEnhMetaFileA)(const char *);
typedef HENHMETAFILE(WINAPI *Q113GetEnhMetaFileW)(const WCHAR *);
typedef HENHMETAFILE(WINAPI *Q113CloseEnhMetaFile)(HDC);
typedef HENHMETAFILE(WINAPI *Q113SetEnhMetaFileBits)(UINT, const BYTE *);
typedef HENHMETAFILE(WINAPI *Q113SetWinMetaFileBits)(UINT, const BYTE *, HDC, const METAFILEPICT *);

static Q113PlayEnhMetaFile q113_emf_play;
static Q113GetEnhMetaFileHeader q113_emf_header;
static Q113GetEnhMetaFilePaletteEntries q113_emf_palette;
static Q113GetEnhMetaFileBits q113_emf_bits;
static Q113GetEnhMetaFileDescriptionA q113_emf_description;
static Q113CopyEnhMetaFileA q113_emf_copy;
static Q113DeleteEnhMetaFile q113_emf_delete;
static Q113GetEnhMetaFileA q113_emf_open;
static Q113GetEnhMetaFileW q113_emf_open_wide;
static Q113CloseEnhMetaFile q113_emf_close;
static Q113SetEnhMetaFileBits q113_emf_set;
static Q113SetWinMetaFileBits q113_emf_set_win;

/* Not every machine this runs on has all of them: a call that is missing is left out. */
static void q113_find_all(void)
{
    q113_emf_play = (Q113PlayEnhMetaFile) q113_find("PlayEnhMetaFile");
    q113_emf_header = (Q113GetEnhMetaFileHeader) q113_find("GetEnhMetaFileHeader");
    q113_emf_palette = (Q113GetEnhMetaFilePaletteEntries) q113_find("GetEnhMetaFilePaletteEntries");
    q113_emf_bits = (Q113GetEnhMetaFileBits) q113_find("GetEnhMetaFileBits");
    q113_emf_description = (Q113GetEnhMetaFileDescriptionA) q113_find("GetEnhMetaFileDescriptionA");
    q113_emf_copy = (Q113CopyEnhMetaFileA) q113_find("CopyEnhMetaFileA");
    q113_emf_delete = (Q113DeleteEnhMetaFile) q113_find("DeleteEnhMetaFile");
    q113_emf_open = (Q113GetEnhMetaFileA) q113_find("GetEnhMetaFileA");
    q113_emf_open_wide = (Q113GetEnhMetaFileW) q113_find("GetEnhMetaFileW");
    q113_emf_close = (Q113CloseEnhMetaFile) q113_find("CloseEnhMetaFile");
    q113_emf_set = (Q113SetEnhMetaFileBits) q113_find("SetEnhMetaFileBits");
    q113_emf_set_win = (Q113SetWinMetaFileBits) q113_find("SetWinMetaFileBits");
}

static void q113_not_one(const char *name, HENHMETAFILE metafile)
{
    static BYTE room[256];
    char label[24];
    HDC screen = GetDC(NULL);
    RECT rect;
    HENHMETAFILE copy;

    SetRect(&rect, 0, 0, 10, 10);
    wsprintfA(label, "%s_play", name);
    q113_arm();
    q113_answer("emf", label, (DWORD) q113_emf_play(screen, metafile, &rect));
    wsprintfA(label, "%s_header", name);
    q113_arm();
    q113_answer("emf", label, q113_emf_header(metafile, sizeof(room), (ENHMETAHEADER *) room));
    wsprintfA(label, "%s_header0", name);
    q113_arm();
    q113_answer("emf", label, q113_emf_header(metafile, 0, NULL));
    wsprintfA(label, "%s_palette", name);
    q113_arm();
    q113_answer("emf", label, q113_emf_palette(metafile, 4, (PALETTEENTRY *) room));
    if (q113_emf_bits != NULL) {
        wsprintfA(label, "%s_bits", name);
        q113_arm();
        q113_answer("emf", label, q113_emf_bits(metafile, 0, NULL));
    }
    if (q113_emf_description != NULL) {
        wsprintfA(label, "%s_descr", name);
        q113_arm();
        q113_answer("emf", label, q113_emf_description(metafile, 0, NULL));
    }
    if (q113_emf_copy != NULL) {
        wsprintfA(label, "%s_copy", name);
        q113_arm();
        copy = q113_emf_copy(metafile, NULL);
        q113_answer("emf", label, copy != NULL);
    }
    wsprintfA(label, "%s_delete", name);
    q113_arm();
    q113_answer("emf", label, (DWORD) q113_emf_delete(metafile));
    ReleaseDC(NULL, screen);
}

static void q113_file(const char *name, const char *path)
{
    HENHMETAFILE metafile;

    q113_arm();
    metafile = q113_emf_open(path);
    q113_answer("file", name, metafile != NULL);
    if (metafile != NULL) {
        q113_emf_delete(metafile);
    }
}

static void q113_emfn_entry(void)
{
    static BYTE junk[128];
    static const WCHAR wide[] = {'C', ':', '\\', 'A', '.', 'E', 'M', 'F', 0};
    char path[MAX_PATH];
    HPEN pen = CreatePen(PS_SOLID, 1, 0);
    HDC memory = CreateCompatibleDC(NULL);
    HANDLE file;
    DWORD written;
    DWORD index;

    probe_phase("handle");
    q113_find_all();
    if (q113_emf_play == NULL || q113_emf_header == NULL || q113_emf_palette == NULL ||
        q113_emf_delete == NULL || q113_emf_open == NULL || q113_emf_open_wide == NULL ||
        q113_emf_close == NULL || q113_emf_set_win == NULL) {
        return;
    }
    q113_not_one("null", NULL);
    q113_not_one("bad", (HENHMETAFILE) 0x1234);
    q113_not_one("pen", (HENHMETAFILE) pen);
    q113_arm();
    q113_answer("emf", "still_pen", GetObjectType(pen));
    q113_arm();
    q113_answer("emf", "close_memory", q113_emf_close(memory) != NULL);
    q113_arm();
    q113_answer("emf", "close_null", q113_emf_close(NULL) != NULL);
    probe_phase("bits");
    for (index = 0; index < sizeof(junk); index++) {
        junk[index] = (BYTE) (index * 7);
    }
    if (q113_emf_set != NULL) {
        q113_arm();
        q113_answer("bits", "set_junk", q113_emf_set(sizeof(junk), junk) != NULL);
        q113_arm();
        q113_answer("bits", "set_empty", q113_emf_set(0, junk) != NULL);
    }
    probe_phase("file");
    if (GetTempPathA(MAX_PATH - 16, path) == 0) {
        path[0] = '\0';
    }
    lstrcatA(path, "Q113J.EMF");
    DeleteFileA(path);
    q113_file("missing", path);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    q113_file("empty_open", path);
    WriteFile(file, junk, sizeof(junk), &written, NULL);
    CloseHandle(file);
    q113_file("junk", path);
    DeleteFileA(path);
    q113_arm();
    q113_answer("file", "null", q113_emf_open(NULL) != NULL);
    q113_arm();
    q113_answer("file", "wide", q113_emf_open_wide(wide) != NULL);
    probe_phase("windows");
    q113_arm();
    q113_answer("bits", "win_empty", q113_emf_set_win(0, junk, NULL, NULL) != NULL);
    q113_arm();
    q113_answer("bits", "win_junk", q113_emf_set_win(sizeof(junk), junk, NULL, NULL) != NULL);
    DeleteDC(memory);
    DeleteObject(pen);
}

typedef struct Q113Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q113Entry;

static const Q113Entry q113_entries[] = {
    {"/gdi", "Q113GDI", q113_gdi_entry},
    {"/emfn", "Q113EMFN", q113_emfn_entry},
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
