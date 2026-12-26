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
 * Drawing on a DirectDraw screen of 256 colours, 640x480 in exclusive mode: a
 * plain primary surface, colour keys, BltFast and clippers. It changes the
 * screen, so it runs on a throwaway copy. One entry, Q123KEY:
 *
 *   - primary: the primary with no back buffer: its description, its lock and
 *     what is in it at first, a fill, held for a picture; a second primary;
 *   - key: GetColorKey with none, SetColorKey for the source (8), the
 *     destination (2), neither (0), a range, NULL; Blt with DDBLT_KEYSRC
 *     without a key and with one; a stretch with one;
 *   - fast: BltFast plain, keyed, waiting, with a flag it has not, with no
 *     source rectangle, past each edge, from outside the source, onto its own
 *     surface, from an 8-bit surface in system memory onto the screen;
 *   - clip: a clipper's counts, window and list; Blt through it over a window
 *     lying on ours, and past an edge; BltFast onto a surface that has one;
 *     SetClipper(NULL) twice; Blt past an edge with none;
 *   - list: a clipper with a list of two rectangles and no window.
 *
 * The small surfaces are 16x4: the source's pixel is row * 16 + column, the
 * destination's EEh.
 */

#include "Q122KIT.H"

#define Q123_WIDE 16
#define Q123_HIGH 4

typedef long(WINAPI *Q123CreateClipper)(DWORD flags, void **out, void *outer);

static void *q123_primary;
static void *q123_source;
static void *q123_target;

static LRESULT CALLBACK q123_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q123_reset(void)
{
    DWORD pitch;
    DWORD x;
    DWORD y;
    long answer;
    BYTE *bytes = q122_lock(q123_source, &pitch, &answer);

    if (bytes != NULL) {
        for (y = 0; y < Q123_HIGH; y++) {
            for (x = 0; x < Q123_WIDE; x++) {
                bytes[y * pitch + x] = (BYTE) (y * 16 + x);
            }
        }
        Q106_CALL1(q123_source, Q106_SF_UNLOCK, NULL);
    }
    q122_fill(q123_target, NULL, 0xEEEEEEEEUL);
}

static void q123_rows(const char *name)
{
    q122_row(name, q123_target, 0, 0);
    q122_row(name, q123_target, 0, 1);
    q122_row(name, q123_target, 0, 3);
}

static void q123_primary_phase(void)
{
    DWORD caps = Q122_MARKER;
    DWORD pitch;
    DWORD first = 0;
    DWORD second;
    long answer;
    long again;
    BYTE *bytes;
    void *other;

    q123_primary = q122_surface("primary", Q122_PRIMARY, 0, 0);
    if (q123_primary == NULL) {
        return;
    }
    q122_describe(0, 0);
    answer = Q106_CALL1(q123_primary, Q106_SF_GETSURFACEDESC, q122_desc);
    Q106_CALL1(q123_primary, Q106_SF_GETCAPS, &caps);
    probe_start("desc");
    probe_hex("r", (DWORD) answer);
    probe_hex("fl", q122_desc[Q106_SD_FLAGS]);
    probe_u32("w", q122_desc[Q106_SD_WIDTH]);
    probe_u32("h", q122_desc[Q106_SD_HEIGHT]);
    probe_u32("pi", q122_desc[Q106_SD_PITCH]);
    probe_hex("caps", caps);
    probe_end();
    bytes = q122_lock(q123_primary, &pitch, &answer);
    again = 0;
    if (bytes != NULL) {
        first = *(DWORD *) bytes;
        q122_describe(0, 0);
        again = Q106_CALL4(q123_primary, Q106_SF_LOCK, NULL, q122_desc, 0, NULL);
        Q106_CALL1(q123_primary, Q106_SF_UNLOCK, NULL);
    }
    probe_start("plock");
    probe_hex("r", (DWORD) answer);
    probe_u32("pi", pitch);
    probe_hex("w", first);
    probe_hex("again", (DWORD) again);
    probe_end();
    q122_answer("fill", "primary", q122_fill(q123_primary, NULL, 0x99999999UL));
    q122_row("primary", q123_primary, 0, 0);
    q122_hold("primary");
    other = q122_surface("second", Q122_PRIMARY, 0, 0);
    if (other != NULL) {
        Q106_RELEASE(other);
    }
    second = (DWORD) Q106_CALL2(q123_primary, Q106_SF_FLIP, NULL, Q106_DDFLIP_WAIT);
    q122_answer("flip", "nochain", (long) second);
}

static void q123_get_key(const char *name, void *surface, DWORD which)
{
    DWORD key[2];
    long answer;

    key[0] = Q122_MARKER;
    key[1] = Q122_MARKER;
    answer = Q106_CALL2(surface, Q106_SF_GETCOLORKEY, which, key);
    probe_start("getkey");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("lo", key[0]);
    probe_hex("hi", key[1]);
    probe_end();
}

static void q123_set_key(const char *name, void *surface, DWORD which, DWORD low, DWORD high)
{
    DWORD key[2];

    key[0] = low;
    key[1] = high;
    q122_answer("setkey", name, Q106_CALL2(surface, Q106_SF_SETCOLORKEY, which, key));
    q123_get_key(name, surface, Q106_DDCKEY_SRCBLT);
}

static long q123_blt(RECT *to, void *source, RECT *from, DWORD flags)
{
    return Q106_CALL5(q123_target, Q106_SF_BLT, to, source, from, flags | Q106_DDBLT_WAIT, NULL);
}

static void q123_key_phase(void)
{
    RECT half;

    q123_reset();
    q123_get_key("none", q123_source, Q106_DDCKEY_SRCBLT);
    q122_answer("blt", "nokey", q123_blt(NULL, q123_source, NULL, Q106_DDBLT_KEYSRC));
    q123_set_key("src5", q123_source, Q106_DDCKEY_SRCBLT, 5, 5);
    q122_answer("blt", "key5", q123_blt(NULL, q123_source, NULL, Q106_DDBLT_KEYSRC));
    q123_rows("key5");
    q123_reset();
    q122_answer("blt", "unasked", q123_blt(NULL, q123_source, NULL, 0));
    q123_rows("unasked");
    q123_reset();
    SetRect(&half, 0, 0, 8, 2);
    q122_answer("blt", "stretch", q123_blt(NULL, q123_source, &half, Q106_DDBLT_KEYSRC));
    q123_rows("stretch");
    q123_set_key("range", q123_source, Q106_DDCKEY_SRCBLT, 2, 9);
    q123_set_key("space", q123_source, Q106_DDCKEY_SRCBLT | Q106_DDCKEY_COLORSPACE, 2, 9);
    q123_set_key("down", q123_source, Q106_DDCKEY_SRCBLT, 9, 2);
    q123_set_key("wide", q123_source, Q106_DDCKEY_SRCBLT, 0x12345607UL, 0x12345607UL);
    q123_reset();
    q122_answer("blt", "wide", q123_blt(NULL, q123_source, NULL, Q106_DDBLT_KEYSRC));
    q123_rows("wide");
    q123_set_key("zero", q123_source, 0, 3, 3);
    q123_set_key("dest", q123_source, 2, 4, 4);
    q123_get_key("dest2", q123_source, 2);
    q122_answer("setkey", "null",
                Q106_CALL2(q123_source, Q106_SF_SETCOLORKEY, Q106_DDCKEY_SRCBLT, NULL));
    q123_get_key("null", q123_source, Q106_DDCKEY_SRCBLT);
}

static void q123_fast(const char *name, DWORD x, DWORD y, void *source, RECT *from, DWORD flags)
{
    q123_reset();
    q122_answer("fast", name,
                Q106_CALL5(q123_target, Q106_SF_BLTFAST, x, y, source, from, flags));
    q123_rows(name);
}

static void q123_fast_phase(void)
{
    RECT part;
    RECT outside;
    RECT empty;

    SetRect(&part, 4, 1, 12, 3);
    SetRect(&outside, 12, 1, 20, 3);
    SetRect(&empty, 4, 1, 4, 3);
    q123_fast("plain", 0, 0, q123_source, NULL, 0);
    q123_fast("part", 2, 1, q123_source, &part, Q122_FAST_WAIT);
    q123_fast("nokey", 0, 0, q123_source, NULL, Q122_FAST_SRCKEY | Q122_FAST_WAIT);
    q123_set_key("fast", q123_source, Q106_DDCKEY_SRCBLT, 0x15, 0x15);
    q123_fast("keyed", 0, 0, q123_source, NULL, Q122_FAST_SRCKEY | Q122_FAST_WAIT);
    q123_fast("keyoff", 0, 0, q123_source, NULL, Q122_FAST_WAIT);
    q123_fast("dest", 0, 0, q123_source, NULL, Q122_FAST_DESTKEY);
    q123_fast("flag", 0, 0, q123_source, NULL, 0x100);
    q123_fast("right", 10, 0, q123_source, &part, Q122_FAST_WAIT);
    q123_fast("below", 0, 3, q123_source, &part, Q122_FAST_WAIT);
    q123_fast("left", (DWORD) -1, 0, q123_source, &part, Q122_FAST_WAIT);
    q123_fast("outside", 0, 0, q123_source, &outside, Q122_FAST_WAIT);
    q123_fast("empty", 0, 0, q123_source, &empty, Q122_FAST_WAIT);
    /*
     * No BltFast from no surface at all: it faults inside DirectX, and Windows 95
     * does not come back.
     */
    q122_answer("fast", "self",
                Q106_CALL5(q123_target, Q106_SF_BLTFAST, 2, 0, q123_target, &part, 0));
    q122_answer("fast", "screen", Q106_CALL5(q123_primary, Q106_SF_BLTFAST, 32, 0, q123_source,
                                             NULL, Q122_FAST_SRCKEY | Q122_FAST_WAIT));
    q122_row("screen", q123_primary, 32, 1);
}

static void q123_clip_state(const char *name, void *clipper)
{
    static DWORD list[40];
    DWORD size = sizeof(list);
    DWORD changed = Q122_MARKER;
    HWND held = (HWND) Q122_MARKER;
    long window = Q106_CALL1(clipper, Q122_CL_GETHWND, &held);
    long moved = Q106_CALL1(clipper, Q122_CL_ISCHANGED, &changed);
    long answer;

    probe_zero(list, sizeof(list));
    answer = Q106_CALL3(clipper, Q122_CL_GETCLIPLIST, NULL, list, &size);
    probe_start("cl");
    probe_str("c", name);
    probe_hex("w", (DWORD) window);
    probe_u32("ours", (DWORD) (held == q122_window));
    probe_hex("ch", (DWORD) moved);
    probe_hex("chg", changed);
    probe_end();
    probe_start("cll");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_u32("size", size);
    probe_u32("n", list[2]);
    probe_rect("bound", (const RECT *) &list[4]);
    probe_rect("first", (const RECT *) &list[8]);
    probe_end();
}

static void q123_get_clipper(const char *name, void *expected)
{
    void *out = (void *) Q122_MARKER;
    long answer = Q106_CALL1(q123_primary, Q122_SF_GETCLIPPER, &out);

    probe_start("getclip");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_u32("same", (DWORD) (out == expected));
    probe_set("o", out);
    probe_end();
    if (answer == 0 && out != NULL && out != (void *) Q122_MARKER) {
        Q106_RELEASE(out);
    }
}

/* A fill of the screen from 90 to 170 across, over a window at 100..160, in rows 90 to 130. */
static void q123_clip_fill(const char *name, DWORD value)
{
    RECT over;

    SetRect(&over, 90, 90, 170, 130);
    q122_answer("clfill", name, q122_fill(q123_primary, &over, value));
    q122_row(name, q123_primary, 86, 110);
    q122_row(name, q123_primary, 94, 110);
    q122_row(name, q123_primary, 152, 110);
}

static void q123_clip_phase(void)
{
    static DWORD list[16];
    void *clipper = (void *) Q122_MARKER;
    HWND over;
    RECT past;
    Q123CreateClipper create =
        (Q123CreateClipper) GetProcAddress(q122_dll, "DirectDrawCreateClipper");
    long answer = Q106_CALL3(q122_dd, Q106_DD_CREATECLIPPER, 1, &clipper, NULL);

    q122_answer("clip", "flag", answer);
    if (answer == 0) {
        Q106_RELEASE(clipper);
    }
    answer = Q106_CALL3(q122_dd, Q106_DD_CREATECLIPPER, 0, &clipper, NULL);
    q122_answer("clip", "make", answer);
    if (answer != 0) {
        return;
    }
    q122_count("clip", clipper);
    q123_get_clipper("none", NULL);
    q123_clip_state("new", clipper);
    q122_answer("setclip", "bare", Q106_CALL1(q123_primary, Q122_SF_SETCLIPPER, clipper));
    q123_clip_fill("bare", 0x11111111UL);
    q122_answer("sethwnd", "flag", Q106_CALL2(clipper, Q122_CL_SETHWND, 1, q122_window));
    q122_answer("sethwnd", "ours", Q106_CALL2(clipper, Q122_CL_SETHWND, 0, q122_window));
    q123_clip_state("ours", clipper);
    q122_answer("setclip", "ours", Q106_CALL1(q123_primary, Q122_SF_SETCLIPPER, clipper));
    q122_count("attached", clipper);
    q123_get_clipper("ours", clipper);
    q123_clip_fill("alone", 0x22222222UL);
    over = CreateWindowExA(WS_EX_TOPMOST, "Q122", "over", WS_POPUP | WS_VISIBLE, 100, 100, 60, 20,
                           q122_window, NULL, q122_instance, NULL);
    q122_pump(300);
    q123_clip_state("over", clipper);
    q123_clip_fill("over", 0x33333333UL);
    q122_hold("over");
    SetRect(&past, 600, 10, 700, 20);
    q122_answer("clfill", "past", q122_fill(q123_primary, &past, 0x44444444UL));
    q122_row("past", q123_primary, 592, 12);
    q122_answer("fast", "clipped", Q106_CALL5(q123_primary, Q106_SF_BLTFAST, 0, 0, q123_source,
                                              NULL, Q122_FAST_WAIT));
    q122_answer("setclip", "null", Q106_CALL1(q123_primary, Q122_SF_SETCLIPPER, NULL));
    q122_answer("setclip", "null2", Q106_CALL1(q123_primary, Q122_SF_SETCLIPPER, NULL));
    q122_count("off", clipper);
    q123_get_clipper("off", NULL);
    q123_clip_fill("off", 0x55555555UL);
    q122_answer("clfill", "offpast", q122_fill(q123_primary, &past, 0x66666666UL));
    DestroyWindow(over);
    q122_answer("clrel", "one", Q106_RELEASE(clipper));

    q122_phase("list");
    answer = create != NULL ? create(0, &clipper, NULL) : -1;
    q122_answer("clip", "export", answer);
    if (answer != 0) {
        return;
    }
    list[0] = 32;
    list[1] = RDH_RECTANGLES;
    list[2] = 2;
    list[3] = 32;
    SetRect((RECT *) &list[4], 90, 100, 170, 130);
    SetRect((RECT *) &list[8], 90, 100, 98, 130);
    SetRect((RECT *) &list[12], 156, 100, 170, 130);
    q122_answer("setlist", "two", Q106_CALL2(clipper, Q122_CL_SETCLIPLIST, list, 0));
    q123_clip_state("two", clipper);
    q122_answer("setclip", "two", Q106_CALL1(q123_primary, Q122_SF_SETCLIPPER, clipper));
    q123_clip_fill("two", 0x77777777UL);
    q122_answer("setclip", "off", Q106_CALL1(q123_primary, Q122_SF_SETCLIPPER, NULL));
    q122_answer("clrel", "two", Q106_RELEASE(clipper));
}

void w95t_entry(void)
{
    void *palette;

    probe_no_fault_box();
    q122_instance = GetModuleHandleA(NULL);
    probe_begin("Q123KEY");
    probe_in_init("Q123KEY");
    probe_env("start");
    q122_make_window("Q123KEY", q123_proc);
    if (q122_open() && q122_take_screen()) {
        q122_phase("primary");
        q123_primary_phase();
        q123_source = q122_surface("source", Q122_SYSTEM, Q123_WIDE, Q123_HIGH);
        q123_target = q122_surface("target", Q122_SYSTEM, Q123_WIDE, Q123_HIGH);
        palette = q122_palette("p", Q122_PCAPS_8BIT | Q122_PCAPS_ALLOW256, 0);
        if (q123_primary != NULL && q123_source != NULL && q123_target != NULL) {
            if (palette != NULL) {
                q122_answer("setpal", "p",
                            Q106_CALL1(q123_primary, Q122_SF_SETPALETTE, palette));
                q122_count("pal", palette);
            }
            q122_phase("key");
            q123_key_phase();
            q122_phase("fast");
            q123_fast_phase();
            q122_phase("clip");
            q123_clip_phase();
        }
        q122_phase("back");
        q122_close();
    }
    DestroyWindow(q122_window);
    q122_pump(200);
    probe_env("end");
    probe_finish();
}
