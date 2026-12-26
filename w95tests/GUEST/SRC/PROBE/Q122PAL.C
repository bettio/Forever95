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
 * A DirectDraw screen of 256 colours and its palettes, at 640x480 in exclusive
 * mode. It changes the screen, so it runs on a throwaway copy. One entry,
 * Q122PAL:
 *
 *   - caps: GetDeviceCaps before the mode, in it and after it; the palette
 *     messages the window gets around the mode and around SetPalette;
 *   - make: CreatePalette with the flags 4, 44h, 4Ch, 40h, 0, 1 and 14h, with
 *     no table and no place for the answer, at the normal level too; GetCaps;
 *     entries 0, 1, 9, 10, 245, 246 and 255 as GetEntries gives them;
 *   - set: a chain of one back buffer: GetPalette with none, SetPalette on the
 *     front, the back buffer and a surface in system memory, and with NULL;
 *     the palette's count after each;
 *   - show: a ramp of all 256 indexes, held for a picture; SetEntries of all
 *     of them with nothing drawn, held; of a part; past the end; the system's
 *     palette after each;
 *   - flip: the back buffer given a palette of its own, a flip, held;
 *   - gone: the palette released while the screen has it, held; the chain
 *     released.
 */

#include "Q122KIT.H"

#define Q122P_SEEN_MAX 12

static UINT q122p_seen[Q122P_SEEN_MAX];
static DWORD q122p_seen_count;

static LRESULT CALLBACK q122p_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_QUERYNEWPALETTE || message == WM_PALETTEISCHANGING ||
        message == WM_PALETTECHANGED || message == WM_SYSCOLORCHANGE || message == 0x007E) {
        if (q122p_seen_count < Q122P_SEEN_MAX) {
            q122p_seen[q122p_seen_count] = message;
        }
        q122p_seen_count++;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The palette, colour and display messages since the last call. */
static void q122p_messages(const char *name)
{
    DWORD index;
    DWORD kept = q122p_seen_count < Q122P_SEEN_MAX ? q122p_seen_count : Q122P_SEEN_MAX;

    for (index = 0; index < kept; index++) {
        probe_start("msg");
        probe_str("c", name);
        probe_u32("i", index);
        probe_hex("m", q122p_seen[index]);
        probe_end();
    }
    probe_start("msgs");
    probe_str("c", name);
    probe_u32("n", q122p_seen_count);
    probe_end();
    q122p_seen_count = 0;
}

static void q122p_caps(const char *name)
{
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);

    probe_start("caps");
    probe_str("c", name);
    probe_s32("bpp", GetDeviceCaps(screen, BITSPIXEL));
    probe_s32("pl", GetDeviceCaps(screen, PLANES));
    probe_s32("nc", GetDeviceCaps(screen, NUMCOLORS));
    probe_hex("ras", (DWORD) GetDeviceCaps(screen, RASTERCAPS));
    probe_s32("size", GetDeviceCaps(screen, SIZEPALETTE));
    probe_s32("res", GetDeviceCaps(screen, NUMRESERVED));
    probe_s32("cres", GetDeviceCaps(screen, COLORRES));
    probe_end();
    probe_start("mcaps");
    probe_str("c", name);
    probe_s32("bpp", GetDeviceCaps(memory, BITSPIXEL));
    probe_hex("ras", (DWORD) GetDeviceCaps(memory, RASTERCAPS));
    probe_u32("use", GetSystemPaletteUse(screen));
    probe_end();
    DeleteDC(memory);
    ReleaseDC(NULL, screen);
}

static void q122p_entries_line(const char *tag, const char *name, long answer,
                               const PALETTEENTRY *entries)
{
    static const int picked[7] = {0, 1, 9, 10, 245, 246, 255};
    static const char *const keys[7] = {"e0", "e1", "e9", "e10", "e245", "e246", "e255"};
    int index;

    probe_start(tag);
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    for (index = 0; index < 4; index++) {
        probe_hex(keys[index], *(const DWORD *) &entries[picked[index]]);
    }
    probe_end();
    probe_start(tag);
    probe_str("c", name);
    for (index = 4; index < 7; index++) {
        probe_hex(keys[index], *(const DWORD *) &entries[picked[index]]);
    }
    probe_hex("crc", probe_crc32(0, entries, 256 * sizeof(PALETTEENTRY)));
    probe_end();
}

static void q122p_entries(const char *name, void *palette)
{
    static PALETTEENTRY entries[256];
    long answer;

    probe_zero(entries, sizeof(entries));
    answer = Q106_CALL4(palette, Q122_PL_GETENTRIES, 0, 0, 256, entries);
    q122p_entries_line("ent", name, answer, entries);
}

static void q122p_system(const char *name)
{
    static PALETTEENTRY entries[256];
    HDC screen = GetDC(NULL);
    long answer;

    probe_zero(entries, sizeof(entries));
    answer = (long) GetSystemPaletteEntries(screen, 0, 256, entries);
    ReleaseDC(NULL, screen);
    q122p_entries_line("sys", name, answer, entries);
}

static void q122p_make_one(const char *name, DWORD flags)
{
    void *palette = q122_palette(name, flags, 0);
    DWORD caps = Q122_MARKER;
    long answer;

    if (palette == NULL) {
        return;
    }
    answer = Q106_CALL1(palette, Q122_PL_GETCAPS, &caps);
    probe_start("pcaps");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("caps", caps);
    probe_end();
    q122p_entries(name, palette);
    q122_answer("prel", name, Q106_RELEASE(palette));
}

static void q122p_make(void)
{
    void *out = (void *) Q122_MARKER;
    long answer;

    q122p_make_one("f4", Q122_PCAPS_8BIT);
    q122p_make_one("f44", Q122_PCAPS_8BIT | Q122_PCAPS_ALLOW256);
    q122p_make_one("f4c", Q122_PCAPS_8BIT | Q122_PCAPS_ALLOW256 | Q122_PCAPS_INITIALIZE);
    q122p_make_one("f14", Q122_PCAPS_8BIT | Q122_PCAPS_PRIMARY);
    q122p_make_one("f40", Q122_PCAPS_ALLOW256);
    q122p_make_one("f0", 0);
    q122p_make_one("f1", Q122_PCAPS_4BIT);
    answer = Q106_CALL4(q122_dd, Q106_DD_CREATEPALETTE, Q122_PCAPS_8BIT, NULL, &out, NULL);
    q122_answer("palbad", "notable", answer);
}

/* What GetPalette says, and whether it is @p expected. */
static void q122p_get(const char *name, void *surface, void *expected)
{
    void *out = (void *) Q122_MARKER;
    long answer = Q106_CALL1(surface, Q122_SF_GETPALETTE, &out);

    probe_start("getpal");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_u32("same", (DWORD) (out == expected));
    probe_u32("kept", (DWORD) (out == (void *) Q122_MARKER));
    probe_set("o", out);
    probe_end();
    if (answer == 0 && out != NULL && out != (void *) Q122_MARKER) {
        Q106_RELEASE(out);
    }
}

static void q122p_set(const char *name, void *surface, void *palette, void *counted)
{
    q122_answer("setpal", name, Q106_CALL1(surface, Q122_SF_SETPALETTE, palette));
    q122_count(name, counted);
    q122p_get(name, surface, palette);
}

/* Each column its index: 640 pixels over 256, two and a half each, on every row. */
static void q122p_ramp(void *surface)
{
    DWORD pitch;
    DWORD x;
    DWORD y;
    long answer;
    BYTE *bytes = q122_lock(surface, &pitch, &answer);

    if (bytes != NULL) {
        for (y = 0; y < 480; y++) {
            for (x = 0; x < 640; x++) {
                bytes[y * pitch + x] = (BYTE) (x * 2 / 5);
            }
        }
        Q106_CALL1(surface, Q106_SF_UNLOCK, NULL);
    }
    q122_answer("ramp", "all", answer);
}

static void q122p_show(void *front, void *palette)
{
    static PALETTEENTRY entries[256];
    long answer;
    int index;

    q122_answer("fill", "wide", q122_fill(front, NULL, 0x12345678UL));
    q122_row("fill", front, 0, 0);
    q122p_ramp(front);
    q122_row("ramp", front, 0, 479);
    q122_hold("ramp");
    q122p_system("ramp");
    for (index = 0; index < 256; index++) {
        entries[index].peRed = (BYTE) (index < 128 ? 255 : 0);
        entries[index].peGreen = (BYTE) index;
        entries[index].peBlue = 0;
        entries[index].peFlags = 0;
    }
    q122p_seen_count = 0;
    answer = Q106_CALL4(palette, Q122_PL_SETENTRIES, 0, 0, 256, entries);
    q122_answer("setent", "all", answer);
    q122_hold("setall");
    q122p_messages("setall");
    q122p_system("setall");
    q122p_entries("setall", palette);
    for (index = 0; index < 16; index++) {
        entries[index].peRed = 0;
        entries[index].peGreen = 0;
        entries[index].peBlue = 255;
    }
    q122_answer("setent", "part", Q106_CALL4(palette, Q122_PL_SETENTRIES, 0, 100, 16, entries));
    q122_hold("setpart");
    q122_answer("setent", "past", Q106_CALL4(palette, Q122_PL_SETENTRIES, 0, 250, 16, entries));
    q122_answer("setent", "none", Q106_CALL4(palette, Q122_PL_SETENTRIES, 0, 0, 0, entries));
    q122_answer("setent", "flag", Q106_CALL4(palette, Q122_PL_SETENTRIES, 1, 0, 1, entries));
    q122_answer("getent", "past", Q106_CALL4(palette, Q122_PL_GETENTRIES, 0, 250, 16, entries));
    q122p_system("bad");
}

static void q122p_screen(void)
{
    void *front = q122_surface("chain", Q122_CHAIN, 0, 0);
    void *system = q122_surface("sys", Q122_SYSTEM, 64, 8);
    void *back = NULL;
    void *palette;
    void *second;
    DWORD wanted = Q106_DDSCAPS_BACKBUFFER;

    if (front == NULL || system == NULL) {
        return;
    }
    q122_answer("att", "back", Q106_CALL2(front, Q106_SF_GETATTACHEDSURFACE, &wanted, &back));
    q122p_get("none", front, NULL);
    q122p_get("sysnone", system, NULL);
    q122p_system("nopal");
    palette = q122_palette("p1", Q122_PCAPS_8BIT | Q122_PCAPS_ALLOW256, 0);
    second = q122_palette("p2", Q122_PCAPS_8BIT, 1);
    if (palette == NULL || second == NULL || back == NULL) {
        return;
    }
    q122_count("p1", palette);
    q122p_seen_count = 0;
    q122p_set("front", front, palette, palette);
    q122_pump(200);
    q122p_messages("front");
    q122p_get("backafter", back, palette);
    q122p_set("again", front, palette, palette);
    q122p_set("sys", system, palette, palette);
    q122p_set("sysnull", system, NULL, palette);
    q122p_set("sysnull2", system, NULL, palette);
    q122p_show(front, palette);

    q122_phase("flip");
    q122p_set("back", back, second, second);
    q122p_ramp(back);
    q122p_system("before");
    q122_answer("flip", "one", Q106_CALL2(front, Q106_SF_FLIP, NULL, Q106_DDFLIP_WAIT));
    q122_hold("flip");
    q122p_system("flipped");
    q122p_get("front", front, palette);
    q122p_get("back", back, second);

    q122_phase("gone");
    q122p_set("noallow", front, second, second);
    q122_hold("noallow");
    q122p_system("noallow");
    q122_answer("prel", "p1", Q106_RELEASE(palette));
    q122_answer("prel", "p2", Q106_RELEASE(second));
    q122_hold("released");
    q122p_system("released");
    q122p_get("released", front, second);
    q122_answer("srel", "sys", Q106_RELEASE(system));
    q122_answer("srel", "back", Q106_RELEASE(back));
    q122_answer("srel", "front", Q106_RELEASE(front));
    q122p_system("nochain");
}

void w95t_entry(void)
{
    probe_no_fault_box();
    q122_instance = GetModuleHandleA(NULL);
    probe_begin("Q122PAL");
    probe_in_init("Q122PAL");
    probe_env("start");
    q122_make_window("Q122PAL", q122p_proc);
    q122p_caps("desktop");
    if (q122_open()) {
        q122_phase("normal");
        q122_answer("palbad", "nolevel",
                    Q106_CALL4(q122_dd, Q106_DD_CREATEPALETTE, Q122_PCAPS_8BIT, NULL, NULL, NULL));
        Q106_CALL2(q122_dd, Q106_DD_SETCOOPERATIVELEVEL, q122_window, Q106_DDSCL_NORMAL);
        q122p_make_one("nf44", Q122_PCAPS_8BIT | Q122_PCAPS_ALLOW256);
        q122_phase("make");
        q122p_seen_count = 0;
        if (q122_take_screen()) {
            q122p_messages("mode");
            q122p_caps("mode");
            q122p_system("mode");
            q122p_make();
            q122_phase("set");
            q122p_screen();
        }
        q122_phase("back");
        q122p_seen_count = 0;
        q122_close();
        q122p_messages("back");
        q122p_caps("back");
    }
    DestroyWindow(q122_window);
    q122_pump(200);
    probe_env("end");
    probe_finish();
}
