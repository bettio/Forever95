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
 * GDI on a DirectDraw surface of 256 colours, at 640x480 in exclusive mode. It
 * changes the screen, so it runs on a throwaway copy. One entry, Q124DC, on
 * the primary, on a surface in system memory with a palette and on one with
 * none:
 *
 *   - GetDC, a second one, Lock, Blt and ReleaseDC of another DC meanwhile;
 *   - what the DC is: its depth, its palette caps, the bitmap in it and that
 *     bitmap's colours, its clip box, its colours;
 *   - the indexes SetPixel leaves for eight colours: four RGB ones, of them
 *     two the palette has, PALETTERGB, PALETTEINDEX and DIBINDEX; a brush's,
 *     a stock brush's; TextOut's, counted;
 *   - Lock after ReleaseDC, and whether the surface's memory moved;
 *   - IDirectDrawSurface2 and 3 asked of the surface.
 *
 * Nothing is printed while a DC is out: Windows 95 may hold its lock then.
 */

#include "Q122KIT.H"

#define Q124_COLOURS 8

static LRESULT CALLBACK q124_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The distinct bytes of a rectangle, and how many of each of the first four. */
static void q124_ink(const char *name, void *surface, DWORD top, DWORD bottom, DWORD width)
{
    static DWORD counts[256];
    static const char *const keys[4] = {"v0", "v1", "v2", "v3"};
    DWORD pitch;
    DWORD x;
    DWORD y;
    DWORD kinds = 0;
    long answer;
    BYTE *bytes;

    probe_zero(counts, sizeof(counts));
    bytes = q122_lock(surface, &pitch, &answer);
    if (bytes != NULL) {
        for (y = top; y < bottom; y++) {
            for (x = 0; x < width; x++) {
                counts[bytes[y * pitch + x]]++;
            }
        }
        Q106_CALL1(surface, Q106_SF_UNLOCK, NULL);
    }
    probe_start("ink");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    for (x = 0; x < 256; x++) {
        if (counts[x] != 0) {
            if (kinds < 4) {
                probe_hex(keys[kinds], x << 16 | (counts[x] & 0xFFFF));
            }
            kinds++;
        }
    }
    probe_u32("kinds", kinds);
    probe_end();
}

static void q124_one(const char *name, void *surface)
{
    static const COLORREF colours[Q124_COLOURS] = {
        0x000000FFUL, 0x00FFFFFFUL, 0x0078D728UL, 0x00F0AF50UL,
        0x0278D728UL, 0x01000028UL, 0x010000F0UL, 0x10FF0028UL};
    static PALETTEENTRY table[256];
    HDC dc = (HDC) Q122_MARKER;
    HDC other = (HDC) Q122_MARKER;
    HDC screen = GetDC(NULL);
    BITMAP shape;
    RECT box;
    RECT area;
    HBRUSH brush;
    HGDIOBJ held;
    DWORD before;
    DWORD after;
    DWORD pitch;
    DWORD index;
    long got;
    long twice;
    long locked;
    long filled;
    long wrong;
    long given;
    long again;
    long answer;
    long shaped = 0;
    long coloured = 0;
    long bits = 0;
    long planes = 0;
    long raster = 0;
    COLORREF text = 0;
    COLORREF back = 0;
    int region = 0;

    q122_fill(surface, NULL, 0xEEEEEEEEUL);
    before = (DWORD) q122_lock(surface, &pitch, &answer);
    if (answer == 0) {
        Q106_CALL1(surface, Q106_SF_UNLOCK, NULL);
    }
    probe_zero(&shape, sizeof(shape));
    probe_zero(&box, sizeof(box));
    probe_zero(table, sizeof(table));
    got = Q106_CALL1(surface, Q106_SF_GETDC, &dc);
    if (got != 0) {
        ReleaseDC(NULL, screen);
        q122_answer("getdc", name, got);
        return;
    }
    twice = Q106_CALL1(surface, Q106_SF_GETDC, &other);
    q122_describe(0, 0);
    locked = Q106_CALL4(surface, Q106_SF_LOCK, NULL, q122_desc, 0, NULL);
    if (locked == 0) {
        Q106_CALL1(surface, Q106_SF_UNLOCK, NULL);
    }
    SetRect(&area, 0, 6, 16, 7);
    filled = q122_fill(surface, &area, 0x77777777UL);
    wrong = Q106_CALL1(surface, Q122_SF_RELEASEDC, screen);
    bits = GetDeviceCaps(dc, BITSPIXEL);
    planes = GetDeviceCaps(dc, SIZEPALETTE);
    raster = GetDeviceCaps(dc, RASTERCAPS);
    held = GetCurrentObject(dc, OBJ_BITMAP);
    if (held != NULL) {
        shaped = GetObjectA(held, sizeof(shape), &shape);
    }
    coloured = (long) GetDIBColorTable(dc, 0, 256, (RGBQUAD *) table);
    region = GetClipBox(dc, &box);
    text = GetTextColor(dc);
    back = GetBkColor(dc);
    for (index = 0; index < Q124_COLOURS; index++) {
        SetPixel(dc, (int) index, 0, colours[index]);
    }
    brush = CreateSolidBrush(0x0078D728UL);
    SetRect(&area, 0, 2, 8, 3);
    FillRect(dc, &area, brush);
    DeleteObject(brush);
    brush = CreateSolidBrush(0x01000028UL);
    SetRect(&area, 8, 2, 16, 3);
    FillRect(dc, &area, brush);
    DeleteObject(brush);
    SetRect(&area, 0, 3, 8, 4);
    FillRect(dc, &area, (HBRUSH) GetStockObject(WHITE_BRUSH));
    SetRect(&area, 8, 3, 16, 4);
    FillRect(dc, &area, (HBRUSH) GetStockObject(LTGRAY_BRUSH));
    SelectObject(dc, GetStockObject(ANSI_VAR_FONT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, 0x0078D728UL);
    TextOutA(dc, 0, 10, "Text", 4);
    SetBkMode(dc, OPAQUE);
    SetBkColor(dc, 0x01000010UL);
    SetTextColor(dc, 0x00FFFFFFUL);
    TextOutA(dc, 0, 30, "Text", 4);
    given = Q106_CALL1(surface, Q122_SF_RELEASEDC, dc);
    again = Q106_CALL1(surface, Q122_SF_RELEASEDC, dc);
    after = (DWORD) q122_lock(surface, &pitch, &answer);
    if (answer == 0) {
        Q106_CALL1(surface, Q106_SF_UNLOCK, NULL);
    }
    ReleaseDC(NULL, screen);

    probe_start("getdc");
    probe_str("c", name);
    probe_hex("r", (DWORD) got);
    probe_hex("twice", (DWORD) twice);
    probe_u32("same", (DWORD) (other == dc));
    probe_hex("lock", (DWORD) locked);
    probe_hex("fill", (DWORD) filled);
    probe_end();
    probe_start("reldc");
    probe_str("c", name);
    probe_hex("wrong", (DWORD) wrong);
    probe_hex("r", (DWORD) given);
    probe_hex("again", (DWORD) again);
    probe_hex("lock", (DWORD) answer);
    probe_u32("moved", (DWORD) (after != before));
    probe_end();
    probe_start("dc");
    probe_str("c", name);
    probe_s32("bpp", bits);
    probe_s32("size", planes);
    probe_hex("ras", (DWORD) raster);
    probe_s32("rgn", region);
    probe_rect("box", &box);
    probe_hex("text", text);
    probe_hex("back", back);
    probe_end();
    probe_start("bmp");
    probe_str("c", name);
    probe_set("h", held);
    probe_s32("got", shaped);
    probe_s32("w", shape.bmWidth);
    probe_s32("h", shape.bmHeight);
    probe_s32("bits", shape.bmBitsPixel);
    probe_set("mem", shape.bmBits);
    probe_s32("tab", coloured);
    probe_hex("t40", *(DWORD *) &table[40]);
    probe_end();
    q122_row(name, surface, 0, 0);
    q122_row(name, surface, 0, 2);
    q122_row(name, surface, 0, 3);
    q122_row(name, surface, 0, 6);
    q124_ink(name, surface, 10, 26, 60);
    q124_ink(name, surface, 30, 46, 60);
}

static void q124_ask(const char *name, void *surface, const Q106Guid *wanted)
{
    void *out = (void *) Q122_MARKER;
    long answer = Q106_QI(surface, wanted, &out);

    probe_start("qi");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_set("o", out);
    probe_u32("self", (DWORD) (out == surface));
    if (answer == 0 && out != NULL && out != (void *) Q122_MARKER) {
        probe_s32("n", Q106_RELEASE(out));
    }
    probe_end();
}

void w95t_entry(void)
{
    static const Q106Guid second = Q106_IID_SURFACE2;
    static const Q106Guid third = Q106_IID_SURFACE3;
    void *primary;
    void *with;
    void *without;
    void *palette;

    probe_no_fault_box();
    q122_instance = GetModuleHandleA(NULL);
    probe_begin("Q124DC");
    probe_in_init("Q124DC");
    probe_env("start");
    q122_make_window("Q124DC", q124_proc);
    if (q122_open() && q122_take_screen()) {
        q122_phase("made");
        primary = q122_surface("primary", Q122_PRIMARY, 0, 0);
        with = q122_surface("with", Q122_SYSTEM, 64, 48);
        without = q122_surface("without", Q122_SYSTEM, 64, 48);
        palette = q122_palette("p", Q122_PCAPS_8BIT | Q122_PCAPS_ALLOW256, 0);
        if (primary != NULL && with != NULL && without != NULL && palette != NULL) {
            q122_answer("setpal", "primary",
                        Q106_CALL1(primary, Q122_SF_SETPALETTE, palette));
            q122_answer("setpal", "with", Q106_CALL1(with, Q122_SF_SETPALETTE, palette));
            q122_count("pal", palette);
            q124_ask("second", primary, &second);
            q124_ask("third", primary, &third);
            q122_phase("system");
            q124_one("with", with);
            q122_phase("bare");
            q124_one("without", without);
            q122_phase("screen");
            q124_one("primary", primary);
            q122_hold("primary");
        }
        q122_phase("back");
        q122_close();
    }
    DestroyWindow(q122_window);
    q122_pump(200);
    probe_env("end");
    probe_finish();
}
