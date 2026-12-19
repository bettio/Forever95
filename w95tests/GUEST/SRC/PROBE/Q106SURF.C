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
 * DirectDraw's surfaces at DDSCL_NORMAL, the screen unchanged. A console
 * program; one entry, Q106SURF:
 *
 *   - create: CreateSurface before any cooperative level, then its checks
 *     (the structure's size, no caps, no size, a zero width, huge, wide and
 *     tall surfaces, a reserved caps bit), system memory in the screen's
 *     format at 1x1, 1x53, 16x16 and 640x480, the game-like 3D-device caps
 *     (0x2840), formats of 8 bits palettized with and without DDPF_RGB, 555,
 *     565, 24, 32, 4 bits, odd masks, 332, ARGB and a FOURCC, video memory
 *     (0x6040 and plain), the primary and the primary with back buffers;
 *     each surface's description, caps and pixel format; video memory taken
 *     640x480 at a time until it runs out;
 *   - pitch: the pitch and the pointer's low byte for 17 widths at 8, 16, 24
 *     and 32 bits in system memory and 16 bits in video memory;
 *   - lock: Lock's flags (0, WAIT, 0x801, 0x800, READONLY, WRITEONLY and a
 *     bogus bit), the structure's size, a second lock, rectangles (their
 *     pointer against the whole surface's, two at once, outside, inverted,
 *     empty, negative), Unlock's pointers, and the primary and a video-memory
 *     surface, printed only once unlocked;
 *   - fill: DDBLT_COLORFILL with 0x12345678 at 8, 16, 24 and 32 bits: the
 *     bytes written, the padding left, rectangles, a wrong DDBLTFX size and
 *     no DDBLT_WAIT;
 *   - copy: whole and partial copies, a surface onto itself in four
 *     directions, stretches by 2, 1/2, 3/2 and 7/3 with pixels that name
 *     their own coordinates, and refused copies (other formats, rectangles
 *     outside, a key not set, a ROP, a mirror);
 *   - key: DDBLT_KEYSRCOVERRIDE with one value, a range, bits above the
 *     format, 8 bits and a stretch; SetColorKey and GetColorKey;
 *   - refs: a surface's counts, QueryInterface for IUnknown and the surface
 *     interfaces 1, 2, 3, 4 and 7, and GetDDInterface;
 *   - kids: calls that might fault, each in a child of its own, among them a
 *     surface used after its DirectDraw object is released.
 *
 * Nothing is printed while a surface is locked: Windows 95 holds its Win16
 * lock while the primary or a video-memory surface is, and a console's output
 * needs it. Every answer is printed in hex.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "Q106DX.H"

#define Q106S_ID "Q106SURF"
#define Q106S_DESC_DWORDS 32
#define Q106S_MARKER 0x51065106UL
#define Q106S_KIDS 8
#define Q106S_KID_WAIT_MS 3000UL
#define Q106S_VIDEO_MAX 48
#define Q106S_SM (Q106_DDSCAPS_OFFSCREENPLAIN | Q106_DDSCAPS_SYSTEMMEMORY)
#define Q106S_VM (Q106_DDSCAPS_OFFSCREENPLAIN | Q106_DDSCAPS_VIDEOMEMORY)
#define Q106S_WH (Q106_DDSD_CAPS | Q106_DDSD_WIDTH | Q106_DDSD_HEIGHT)
#define Q106S_WHF (Q106S_WH | Q106_DDSD_PIXELFORMAT)
#define Q106S_SRCCOPY 0x00CC0020UL

/* Indexes into q106s_formats. */
#define Q106S_PAL8 1
#define Q106S_X565 3
#define Q106S_X24 4
#define Q106S_X32 5

typedef struct Q106SFormat {
    DWORD flags;
    DWORD fourcc;
    DWORD bits;
    DWORD red;
    DWORD green;
    DWORD blue;
    DWORD alpha;
} Q106SFormat;

typedef struct Q106SCase {
    const char *name;
    DWORD size;
    DWORD fields;
    DWORD caps;
    DWORD width;
    DWORD height;
    DWORD format;
    DWORD backs;
} Q106SCase;

static const Q106SFormat q106s_formats[] = {
    {0, 0, 0, 0, 0, 0, 0},
    {Q106_DDPF_PALETTEINDEXED8 | Q106_DDPF_RGB, 0, 8, 0, 0, 0, 0},
    {Q106_DDPF_RGB, 0, 16, 0x7C00, 0x03E0, 0x001F, 0},
    {Q106_DDPF_RGB, 0, 16, 0xF800, 0x07E0, 0x001F, 0},
    {Q106_DDPF_RGB, 0, 24, 0xFF0000, 0xFF00, 0xFF, 0},
    {Q106_DDPF_RGB, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0},
    {Q106_DDPF_PALETTEINDEXED4 | Q106_DDPF_RGB, 0, 4, 0, 0, 0, 0},
    {Q106_DDPF_RGB, 0, 16, 0xF000, 0x0F00, 0x00F0, 0},
    {Q106_DDPF_FOURCC, 0x32595559UL, 0, 0, 0, 0, 0},
    {Q106_DDPF_PALETTEINDEXED8, 0, 8, 0, 0, 0, 0},
    {Q106_DDPF_RGB, 0, 8, 0xE0, 0x1C, 0x03, 0},
    {Q106_DDPF_RGB | Q106_DDPF_ALPHAPIXELS, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000UL}};

static const Q106SCase q106s_cases[] = {
    {"size0", 0, Q106S_WH, Q106S_SM, 16, 16, 0, 0},
    {"size7c", 0x7C, Q106S_WH, Q106S_SM, 16, 16, 0, 0},
    {"nocaps", Q106_SD_BYTES, Q106_DDSD_WIDTH | Q106_DDSD_HEIGHT, 0, 16, 16, 0, 0},
    {"nosize", Q106_SD_BYTES, Q106_DDSD_CAPS, Q106S_SM, 0, 0, 0, 0},
    {"w0", Q106_SD_BYTES, Q106S_WH, Q106S_SM, 0, 16, 0, 0},
    {"wide", Q106_SD_BYTES, Q106S_WH, Q106S_SM, 8192, 1, 0, 0},
    {"tall", Q106_SD_BYTES, Q106S_WH, Q106S_SM, 1, 8192, 0, 0},
    {"huge", Q106_SD_BYTES, Q106S_WH, Q106S_SM, 0x10000, 0x10000, 0, 0},
    {"bogcaps", Q106_SD_BYTES, Q106S_WH, Q106S_SM | 1, 16, 16, 0, 0},
    {"sm1x1", Q106_SD_BYTES, Q106S_WH, Q106S_SM, 1, 1, 0, 0},
    {"sm1x53", Q106_SD_BYTES, Q106S_WH, Q106S_SM, 1, 53, 0, 0},
    {"sm16", Q106_SD_BYTES, Q106S_WH, Q106S_SM, 16, 16, 0, 0},
    {"sm640", Q106_SD_BYTES, Q106S_WH, Q106S_SM, 640, 480, 0, 0},
    {"sm3d", Q106_SD_BYTES, Q106S_WH, Q106S_SM | Q106_DDSCAPS_3DDEVICE, 64, 53, 0, 0},
    {"plain", Q106_SD_BYTES, Q106S_WH, Q106_DDSCAPS_OFFSCREENPLAIN, 16, 16, 0, 0},
    {"pal8", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 640, 28, 1, 0},
    {"pal8n", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 640, 28, 9, 0},
    {"x555", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 16, 16, 2, 0},
    {"x565", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 16, 16, 3, 0},
    {"x24", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 16, 16, 4, 0},
    {"x32", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 16, 16, 5, 0},
    {"pal4", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 16, 16, 6, 0},
    {"odd16", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 16, 16, 7, 0},
    {"yuy2", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 16, 16, 8, 0},
    {"x332", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 16, 16, 10, 0},
    {"argb", Q106_SD_BYTES, Q106S_WHF, Q106S_SM, 16, 16, 11, 0},
    {"pal8_3d", Q106_SD_BYTES, Q106S_WHF, Q106S_SM | Q106_DDSCAPS_3DDEVICE, 640, 28, 1, 0},
    {"vm3d", Q106_SD_BYTES, Q106S_WH, Q106S_VM | Q106_DDSCAPS_3DDEVICE, 16, 16, 0, 0},
    {"vm16", Q106_SD_BYTES, Q106S_WH, Q106S_VM, 16, 16, 0, 0},
    {"vm565", Q106_SD_BYTES, Q106S_WHF, Q106S_VM, 16, 16, 3, 0},
    {"vmpal8", Q106_SD_BYTES, Q106S_WHF, Q106S_VM, 64, 16, 1, 0},
    {"prim3d", Q106_SD_BYTES, Q106_DDSD_CAPS,
     Q106_DDSCAPS_PRIMARYSURFACE | Q106_DDSCAPS_3DDEVICE, 0, 0, 0, 0},
    {"primsz", Q106_SD_BYTES, Q106S_WH, Q106_DDSCAPS_PRIMARYSURFACE, 16, 16, 0, 0},
    {"primbb", Q106_SD_BYTES, Q106_DDSD_CAPS | Q106_DDSD_BACKBUFFERCOUNT,
     Q106_DDSCAPS_PRIMARYSURFACE | Q106_DDSCAPS_FLIP | Q106_DDSCAPS_COMPLEX, 0, 0, 0, 1}};

static const DWORD q106s_widths[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 31, 33, 639, 640, 641};
static const DWORD q106s_pitch_formats[4] = {Q106S_PAL8, Q106S_X565, Q106S_X24, Q106S_X32};

static const char *const q106s_kid_names[Q106S_KIDS] = {
    "dd-first",   "lock-null",   "fill-nullfx", "create-outer",
    "create-nullout", "create-nulldesc", "copy-nosrc", "after-free"};

static HMODULE q106s_dll;
static Q106DDCreate q106s_create;
static void *q106s_dd;
static void *q106s_dd2;
static DWORD q106s_desc[Q106S_DESC_DWORDS];
static DWORD q106s_lockdesc[Q106S_DESC_DWORDS];
static DWORD q106s_pf[Q106_PF_BYTES / 4];
static DWORD q106s_fx[Q106_FX_DWORDS];
static void *q106s_video[Q106S_VIDEO_MAX];

static void q106s_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q106s_answer(const char *tag, const char *name, long answer)
{
    probe_start(tag);
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_end();
}

static void *q106s_make_case(const Q106SCase *it, long *answer)
{
    void *surface = (void *) Q106S_MARKER;
    const Q106SFormat *format = &q106s_formats[it->format];

    probe_zero(q106s_desc, sizeof(q106s_desc));
    q106s_desc[Q106_SD_SIZE] = it->size;
    q106s_desc[Q106_SD_FLAGS] = it->fields;
    q106s_desc[Q106_SD_WIDTH] = it->width;
    q106s_desc[Q106_SD_HEIGHT] = it->height;
    q106s_desc[Q106_SD_BACKBUFFERS] = it->backs;
    q106s_desc[Q106_SD_CAPS] = it->caps;
    if (it->format != 0) {
        q106s_desc[Q106_SD_PF + Q106_PF_SIZE] = Q106_PF_BYTES;
        q106s_desc[Q106_SD_PF + Q106_PF_FLAGS] = format->flags;
        q106s_desc[Q106_SD_PF + Q106_PF_FOURCC] = format->fourcc;
        q106s_desc[Q106_SD_PF + Q106_PF_BITS] = format->bits;
        q106s_desc[Q106_SD_PF + Q106_PF_R] = format->red;
        q106s_desc[Q106_SD_PF + Q106_PF_G] = format->green;
        q106s_desc[Q106_SD_PF + Q106_PF_B] = format->blue;
        q106s_desc[Q106_SD_PF + Q106_PF_A] = format->alpha;
    }
    *answer = Q106_CALL3(q106s_dd, Q106_DD_CREATESURFACE, q106s_desc, &surface, NULL);
    if (*answer != 0 || surface == (void *) Q106S_MARKER) {
        return NULL;
    }
    return surface;
}

/* A surface in system or video memory, in a format of q106s_formats or the screen's (0). */
static void *q106s_make(DWORD width, DWORD height, DWORD format, DWORD memory)
{
    Q106SCase it;
    long answer;

    it.name = "make";
    it.size = Q106_SD_BYTES;
    it.fields = format != 0 ? Q106S_WHF : Q106S_WH;
    it.caps = memory;
    it.width = width;
    it.height = height;
    it.format = format;
    it.backs = 0;
    return q106s_make_case(&it, &answer);
}

static void q106s_desc_lines(const char *name, const DWORD *desc)
{
    probe_start("sd");
    probe_str("c", name);
    probe_hex("fl", desc[Q106_SD_FLAGS]);
    probe_u32("w", desc[Q106_SD_WIDTH]);
    probe_u32("h", desc[Q106_SD_HEIGHT]);
    probe_s32("pi", (long) desc[Q106_SD_PITCH]);
    probe_u32("bb", desc[Q106_SD_BACKBUFFERS]);
    probe_hex("caps", desc[Q106_SD_CAPS]);
    probe_set("surf", (const void *) desc[Q106_SD_SURFACE]);
    probe_end();
    probe_start("sdpf");
    probe_str("c", name);
    probe_hex("pfl", desc[Q106_SD_PF + Q106_PF_FLAGS]);
    probe_hex("cc", desc[Q106_SD_PF + Q106_PF_FOURCC]);
    probe_u32("bits", desc[Q106_SD_PF + Q106_PF_BITS]);
    probe_hex("r", desc[Q106_SD_PF + Q106_PF_R]);
    probe_hex("g", desc[Q106_SD_PF + Q106_PF_G]);
    probe_hex("b", desc[Q106_SD_PF + Q106_PF_B]);
    probe_end();
}

/* A made surface's description, caps and pixel format. */
static void q106s_describe(const char *name, void *surface)
{
    DWORD caps = Q106S_MARKER;
    long answer;
    DWORD index;
    DWORD same = 1;

    probe_zero(q106s_desc, sizeof(q106s_desc));
    q106s_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    answer = Q106_CALL1(surface, Q106_SF_GETSURFACEDESC, q106s_desc);
    q106s_answer("gsd", name, answer);
    if (answer == 0) {
        q106s_desc_lines(name, q106s_desc);
    }
    probe_zero(q106s_pf, sizeof(q106s_pf));
    q106s_pf[Q106_PF_SIZE] = Q106_PF_BYTES;
    answer = Q106_CALL1(surface, Q106_SF_GETPIXELFORMAT, q106s_pf);
    for (index = 0; index < Q106_PF_BYTES / 4; index++) {
        if (q106s_pf[index] != q106s_desc[Q106_SD_PF + index]) {
            same = 0;
        }
    }
    probe_start("gpf");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_u32("same", same);
    probe_hex("pfl", q106s_pf[Q106_PF_FLAGS]);
    probe_u32("bits", q106s_pf[Q106_PF_BITS]);
    probe_hex("a", q106s_pf[Q106_PF_A]);
    answer = Q106_CALL1(surface, Q106_SF_GETCAPS, &caps);
    probe_hex("rc", (DWORD) answer);
    probe_hex("caps", caps);
    probe_end();
}

static void q106s_release(const char *name, void *surface)
{
    probe_start("rel");
    probe_str("c", name);
    probe_hex("n", (DWORD) Q106_RELEASE(surface));
    probe_end();
}

static void q106s_vidmem(const char *when)
{
    DWORD caps = Q106_DDSCAPS_VIDEOMEMORY;
    DWORD total = Q106S_MARKER;
    DWORD free_bytes = Q106S_MARKER;
    long answer = -1;

    if (q106s_dd2 != NULL) {
        answer = Q106_CALL3(q106s_dd2, Q106_DD2_GETAVAILABLEVIDMEM, &caps, &total, &free_bytes);
    }
    probe_start("vidmem");
    probe_str("at", when);
    probe_hex("r", (DWORD) answer);
    probe_hex("total", total);
    probe_hex("free", free_bytes);
    probe_end();
}

static void q106s_create_phase(void)
{
    static const DWORD primary_caps = Q106_DDSCAPS_PRIMARYSURFACE;
    void *primary = NULL;
    void *second = NULL;
    long answer;
    DWORD index;
    DWORD count = 0;

    q106s_phase("create");
    for (index = 0; index < sizeof(q106s_cases) / sizeof(q106s_cases[0]); index++) {
        void *surface = q106s_make_case(&q106s_cases[index], &answer);

        probe_start("cs");
        probe_str("c", q106s_cases[index].name);
        probe_hex("r", (DWORD) answer);
        probe_set("o", surface);
        probe_end();
        if (surface != NULL) {
            q106s_describe(q106s_cases[index].name, surface);
            q106s_release(q106s_cases[index].name, surface);
        }
    }
    probe_zero(q106s_desc, sizeof(q106s_desc));
    q106s_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    q106s_desc[Q106_SD_FLAGS] = Q106_DDSD_CAPS;
    q106s_desc[Q106_SD_CAPS] = primary_caps;
    answer = Q106_CALL3(q106s_dd, Q106_DD_CREATESURFACE, q106s_desc, &primary, NULL);
    q106s_answer("cs", "prim", answer);
    if (answer == 0 && primary != NULL) {
        q106s_describe("prim", primary);
        q106s_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
        q106s_desc[Q106_SD_FLAGS] = Q106_DDSD_CAPS;
        q106s_desc[Q106_SD_CAPS] = primary_caps;
        answer = Q106_CALL3(q106s_dd, Q106_DD_CREATESURFACE, q106s_desc, &second, NULL);
        probe_start("cs");
        probe_str("c", "prim2");
        probe_hex("r", (DWORD) answer);
        probe_u32("same", (DWORD) (second == primary));
        probe_end();
        if (answer == 0 && second != NULL) {
            q106s_release("prim2", second);
        }
        q106s_release("prim", primary);
    }
    q106s_vidmem("before");
    answer = 0;
    while (count < Q106S_VIDEO_MAX) {
        Q106SCase it;

        it.name = "vm640";
        it.size = Q106_SD_BYTES;
        it.fields = Q106S_WH;
        it.caps = Q106S_VM;
        it.width = 640;
        it.height = 480;
        it.format = 0;
        it.backs = 0;
        q106s_video[count] = q106s_make_case(&it, &answer);
        if (q106s_video[count] == NULL) {
            break;
        }
        count++;
        if (count == 1) {
            q106s_vidmem("one");
        }
    }
    probe_start("vmfull");
    probe_u32("n", count);
    probe_hex("r", (DWORD) answer);
    probe_end();
    q106s_vidmem("full");
    while (count > 0) {
        count--;
        Q106_RELEASE(q106s_video[count]);
        q106s_video[count] = NULL;
    }
    q106s_vidmem("after");
}

/* Lock the whole surface: its pointer, or NULL. */
static BYTE *q106s_lock(void *surface, DWORD flags, long *pitch, long *answer)
{
    probe_zero(q106s_lockdesc, sizeof(q106s_lockdesc));
    q106s_lockdesc[Q106_SD_SIZE] = Q106_SD_BYTES;
    *answer = Q106_CALL4(surface, Q106_SF_LOCK, NULL, q106s_lockdesc, flags, NULL);
    if (*answer != 0) {
        return NULL;
    }
    *pitch = (long) q106s_lockdesc[Q106_SD_PITCH];
    return (BYTE *) q106s_lockdesc[Q106_SD_SURFACE];
}

static void q106s_pitch_line(const char *memory, DWORD bits, DWORD width, void *surface)
{
    long pitch = 0;
    long answer = -1;
    BYTE *bytes = NULL;
    long unlocked = -1;

    if (surface != NULL) {
        bytes = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &answer);
        if (bytes != NULL) {
            unlocked = Q106_CALL1(surface, Q106_SF_UNLOCK, bytes);
        }
    }
    probe_start("pitch");
    probe_str("m", memory);
    probe_u32("b", bits);
    probe_u32("w", width);
    probe_set("o", surface);
    probe_hex("r", (DWORD) answer);
    probe_s32("pi", pitch);
    probe_hex("lo", (DWORD) bytes & 0xFF);
    probe_hex("u", (DWORD) unlocked);
    probe_end();
    if (surface != NULL) {
        Q106_RELEASE(surface);
    }
}

static void q106s_pitch_phase(void)
{
    DWORD format;
    DWORD index;

    q106s_phase("pitch");
    for (format = 0; format < 4; format++) {
        const Q106SFormat *it = &q106s_formats[q106s_pitch_formats[format]];

        for (index = 0; index < sizeof(q106s_widths) / sizeof(q106s_widths[0]); index++) {
            DWORD width = q106s_widths[index];

            q106s_pitch_line("s", it->bits, width,
                             q106s_make(width, 2, q106s_pitch_formats[format], Q106S_SM));
        }
    }
    for (index = 0; index < sizeof(q106s_widths) / sizeof(q106s_widths[0]); index++) {
        DWORD width = q106s_widths[index];

        q106s_pitch_line("v", 16, width, q106s_make(width, 2, Q106S_X565, Q106S_VM));
    }
}

static void q106s_lock_line(const char *name, long answer, long pitch, long offset, long unlocked)
{
    probe_start("lock");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_s32("pi", pitch);
    probe_s32("off", offset);
    probe_hex("u", (DWORD) unlocked);
    probe_end();
}

/* Lock with @p flags and a structure of @p size, then unlock it. */
static void q106s_lock_flags(void *surface, const char *name, DWORD flags, DWORD size)
{
    long answer;
    long unlocked = -1;

    probe_zero(q106s_lockdesc, sizeof(q106s_lockdesc));
    q106s_lockdesc[Q106_SD_SIZE] = size;
    answer = Q106_CALL4(surface, Q106_SF_LOCK, NULL, q106s_lockdesc, flags, NULL);
    if (answer == 0) {
        unlocked = Q106_CALL1(surface, Q106_SF_UNLOCK, q106s_lockdesc[Q106_SD_SURFACE]);
    }
    q106s_lock_line(name, answer, (long) q106s_lockdesc[Q106_SD_PITCH], 0, unlocked);
}

/* Lock @p rect; its pointer's distance from @p base, or 0. */
static long q106s_lock_rect(void *surface, RECT *rect, BYTE *base, BYTE **pointer, long *answer)
{
    probe_zero(q106s_lockdesc, sizeof(q106s_lockdesc));
    q106s_lockdesc[Q106_SD_SIZE] = Q106_SD_BYTES;
    *answer = Q106_CALL4(surface, Q106_SF_LOCK, rect, q106s_lockdesc, Q106_DDLOCK_WAIT, NULL);
    *pointer = (BYTE *) q106s_lockdesc[Q106_SD_SURFACE];
    if (*answer != 0 || base == NULL) {
        return 0;
    }
    return (long) (*pointer - base);
}

static void q106s_lock_one_rect(void *surface, BYTE *base, const char *name, long left, long top,
                                long right, long bottom)
{
    RECT rect;
    BYTE *pointer;
    long answer;
    long offset;
    long unlocked = -1;

    rect.left = left;
    rect.top = top;
    rect.right = right;
    rect.bottom = bottom;
    offset = q106s_lock_rect(surface, &rect, base, &pointer, &answer);
    if (answer == 0) {
        unlocked = Q106_CALL1(surface, Q106_SF_UNLOCK, pointer);
    }
    q106s_lock_line(name, answer, (long) q106s_lockdesc[Q106_SD_PITCH], offset, unlocked);
}

/* The primary or a video-memory surface: everything is printed after Unlock. */
static void q106s_lock_held(void *surface, const char *name, DWORD flags)
{
    long pitch = 0;
    long answer;
    long unlocked = -1;
    DWORD width = 0;
    DWORD height = 0;
    DWORD first = 0;
    BYTE *bytes = q106s_lock(surface, flags, &pitch, &answer);

    if (bytes != NULL) {
        width = q106s_lockdesc[Q106_SD_WIDTH];
        height = q106s_lockdesc[Q106_SD_HEIGHT];
        first = (DWORD) bytes[0] | ((DWORD) bytes[1] << 8);
        unlocked = Q106_CALL1(surface, Q106_SF_UNLOCK, bytes);
    }
    probe_start("lockh");
    probe_str("c", name);
    probe_hex("fl", flags);
    probe_hex("r", (DWORD) answer);
    probe_s32("pi", pitch);
    probe_u32("w", width);
    probe_u32("h", height);
    probe_set("p", bytes);
    probe_hex("u", (DWORD) unlocked);
    probe_end();
    probe_start("tim");
    probe_str("c", name);
    probe_hex("first", first);
    probe_end();
}

static void q106s_lock_phase(void)
{
    static const DWORD primary_caps = Q106_DDSCAPS_PRIMARYSURFACE;
    void *surface = q106s_make(32, 8, Q106S_X565, Q106S_SM);
    void *primary = NULL;
    void *video;
    BYTE *base;
    BYTE *first;
    BYTE *second;
    long pitch = 0;
    long answer;
    long again;
    long offset;
    long offset2;
    long unlocked;
    long unlocked2;
    RECT rect;
    RECT rect2;

    q106s_phase("lock");
    if (surface == NULL) {
        q106s_answer("lock", "nosurface", -1);
        return;
    }
    base = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &answer);
    probe_start("lockw");
    probe_hex("r", (DWORD) answer);
    probe_hex("fl", q106s_lockdesc[Q106_SD_FLAGS]);
    probe_u32("w", q106s_lockdesc[Q106_SD_WIDTH]);
    probe_u32("h", q106s_lockdesc[Q106_SD_HEIGHT]);
    probe_s32("pi", pitch);
    probe_hex("caps", q106s_lockdesc[Q106_SD_CAPS]);
    probe_hex("pfl", q106s_lockdesc[Q106_SD_PF + Q106_PF_FLAGS]);
    probe_end();
    if (base != NULL) {
        q106s_answer("unlock", "whole", Q106_CALL1(surface, Q106_SF_UNLOCK, base));
    }
    q106s_lock_flags(surface, "fl0", 0, Q106_SD_BYTES);
    q106s_lock_flags(surface, "fl801", Q106_DDLOCK_WAIT | Q106_DDLOCK_NOSYSLOCK, Q106_SD_BYTES);
    q106s_lock_flags(surface, "fl800", Q106_DDLOCK_NOSYSLOCK, Q106_SD_BYTES);
    q106s_lock_flags(surface, "read", Q106_DDLOCK_WAIT | Q106_DDLOCK_READONLY, Q106_SD_BYTES);
    q106s_lock_flags(surface, "write", Q106_DDLOCK_WAIT | Q106_DDLOCK_WRITEONLY, Q106_SD_BYTES);
    q106s_lock_flags(surface, "bogus", Q106_DDLOCK_WAIT | 0x40000000UL, Q106_SD_BYTES);
    q106s_lock_flags(surface, "size0", Q106_DDLOCK_WAIT, 0);
    q106s_lock_flags(surface, "size7c", Q106_DDLOCK_WAIT, 0x7C);

    first = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &answer);
    second = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &again);
    unlocked = Q106_CALL1(surface, Q106_SF_UNLOCK, first);
    unlocked2 = Q106_CALL1(surface, Q106_SF_UNLOCK, second);
    probe_start("twice");
    probe_hex("r1", (DWORD) answer);
    probe_hex("r2", (DWORD) again);
    probe_u32("samep", (DWORD) (first == second));
    probe_hex("u1", (DWORD) unlocked);
    probe_hex("u2", (DWORD) unlocked2);
    probe_end();

    rect.left = 2;
    rect.top = 1;
    rect.right = 10;
    rect.bottom = 5;
    rect2.left = 12;
    rect2.top = 1;
    rect2.right = 16;
    rect2.bottom = 3;
    offset = q106s_lock_rect(surface, &rect, base, &first, &answer);
    offset2 = q106s_lock_rect(surface, &rect2, base, &second, &again);
    unlocked = answer == 0 ? Q106_CALL1(surface, Q106_SF_UNLOCK, first) : -1;
    unlocked2 = again == 0 ? Q106_CALL1(surface, Q106_SF_UNLOCK, second) : -1;
    probe_start("rects");
    probe_hex("r1", (DWORD) answer);
    probe_s32("off1", offset);
    probe_hex("r2", (DWORD) again);
    probe_s32("off2", offset2);
    probe_hex("u1", (DWORD) unlocked);
    probe_hex("u2", (DWORD) unlocked2);
    probe_s32("pi", pitch);
    probe_end();
    q106s_lock_one_rect(surface, base, "outside", 30, 0, 40, 4);
    q106s_lock_one_rect(surface, base, "inverted", 10, 5, 2, 1);
    q106s_lock_one_rect(surface, base, "empty", 5, 5, 5, 5);
    q106s_lock_one_rect(surface, base, "negative", -1, 0, 4, 4);
    q106s_lock_one_rect(surface, base, "whole", 0, 0, 32, 8);

    first = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &answer);
    unlocked = Q106_CALL1(surface, Q106_SF_UNLOCK, NULL);
    unlocked2 = Q106_CALL1(surface, Q106_SF_UNLOCK, NULL);
    probe_start("unlocks");
    probe_hex("r", (DWORD) answer);
    probe_hex("null", (DWORD) unlocked);
    probe_hex("notlocked", (DWORD) unlocked2);
    first = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &answer);
    probe_hex("other", (DWORD) Q106_CALL1(surface, Q106_SF_UNLOCK, first + 8));
    probe_hex("right", (DWORD) Q106_CALL1(surface, Q106_SF_UNLOCK, first));
    probe_end();
    Q106_RELEASE(surface);

    probe_zero(q106s_desc, sizeof(q106s_desc));
    q106s_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    q106s_desc[Q106_SD_FLAGS] = Q106_DDSD_CAPS;
    q106s_desc[Q106_SD_CAPS] = primary_caps;
    if (Q106_CALL3(q106s_dd, Q106_DD_CREATESURFACE, q106s_desc, &primary, NULL) == 0 &&
        primary != NULL) {
        q106s_lock_held(primary, "primary", Q106_DDLOCK_WAIT);
        q106s_lock_held(primary, "prim801", Q106_DDLOCK_WAIT | Q106_DDLOCK_NOSYSLOCK);
        Q106_RELEASE(primary);
    }
    video = q106s_make(16, 16, 0, Q106S_VM | Q106_DDSCAPS_3DDEVICE);
    if (video != NULL) {
        q106s_lock_held(video, "video", Q106_DDLOCK_WAIT);
        q106s_lock_held(video, "vid801", Q106_DDLOCK_WAIT | Q106_DDLOCK_NOSYSLOCK);
        Q106_RELEASE(video);
    }
}

/* Every byte of the surface's rows, padding included, set to @p value. */
static void q106s_paint(void *surface, DWORD height, BYTE value)
{
    long pitch = 0;
    long answer;
    BYTE *bytes = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &answer);
    DWORD index;

    if (bytes == NULL) {
        return;
    }
    for (index = 0; index < (DWORD) pitch * height; index++) {
        bytes[index] = value;
    }
    Q106_CALL1(surface, Q106_SF_UNLOCK, bytes);
}

static DWORD q106s_get32(const BYTE *bytes)
{
    return (DWORD) bytes[0] | ((DWORD) bytes[1] << 8) | ((DWORD) bytes[2] << 16) |
           ((DWORD) bytes[3] << 24);
}

/* The CRC of the pixels' bytes and of the padding's, and the first row's 16 bytes. */
static void q106s_examine(const char *tag, const char *name, void *surface, DWORD width,
                          DWORD height, DWORD bytes_per_pixel, long answer)
{
    long pitch = 0;
    long locked;
    BYTE *bytes = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &locked);
    BYTE first[16];
    DWORD pixels = 0;
    DWORD padding = 0;
    DWORD row;
    DWORD index;

    probe_zero(first, sizeof(first));
    if (bytes != NULL) {
        DWORD used = width * bytes_per_pixel;

        for (row = 0; row < height; row++) {
            pixels = probe_crc32(pixels, bytes + row * (DWORD) pitch, used);
            if ((DWORD) pitch > used) {
                padding = probe_crc32(padding, bytes + row * (DWORD) pitch + used,
                                      (DWORD) pitch - used);
            }
        }
        for (index = 0; index < 16; index++) {
            first[index] = bytes[index];
        }
        Q106_CALL1(surface, Q106_SF_UNLOCK, bytes);
    }
    probe_start(tag);
    probe_str("c", name);
    probe_u32("b", bytes_per_pixel * 8);
    probe_hex("r", (DWORD) answer);
    probe_hex("pc", pixels);
    probe_hex("xc", padding);
    probe_end();
    probe_start("bytes");
    probe_str("c", name);
    probe_hex("v0", q106s_get32(first));
    probe_hex("v1", q106s_get32(first + 4));
    probe_hex("v2", q106s_get32(first + 8));
    probe_hex("v3", q106s_get32(first + 12));
    probe_end();
}

static long q106s_fill(void *surface, RECT *rect, DWORD colour, DWORD size, DWORD flags)
{
    probe_zero(q106s_fx, sizeof(q106s_fx));
    q106s_fx[Q106_FX_SIZE] = size;
    q106s_fx[Q106_FX_FILL] = colour;
    return Q106_CALL5(surface, Q106_SF_BLT, rect, NULL, NULL, flags, q106s_fx);
}

static void q106s_fill_phase(void)
{
    static const DWORD fill_flags = Q106_DDBLT_COLORFILL | Q106_DDBLT_WAIT;
    DWORD format;

    q106s_phase("fill");
    for (format = 0; format < 4; format++) {
        DWORD index = q106s_pitch_formats[format];
        DWORD bytes_per_pixel = q106s_formats[index].bits / 8;
        void *surface = q106s_make(16, 4, index, Q106S_SM);
        RECT rect;
        long answer;

        if (surface == NULL) {
            q106s_answer("fill", "nosurface", (long) bytes_per_pixel);
            continue;
        }
        q106s_paint(surface, 4, 0xEE);
        answer = q106s_fill(surface, NULL, 0x12345678UL, Q106_FX_BYTES, fill_flags);
        q106s_examine("fill", "whole", surface, 16, 4, bytes_per_pixel, answer);
        q106s_paint(surface, 4, 0xEE);
        rect.left = 2;
        rect.top = 0;
        rect.right = 6;
        rect.bottom = 2;
        answer = q106s_fill(surface, &rect, 0x0A0B0C0DUL, Q106_FX_BYTES, fill_flags);
        q106s_examine("fill", "rect", surface, 16, 4, bytes_per_pixel, answer);
        q106s_paint(surface, 4, 0xEE);
        rect.left = 3;
        rect.right = 3;
        answer = q106s_fill(surface, &rect, 0x0A0B0C0DUL, Q106_FX_BYTES, fill_flags);
        q106s_examine("fill", "empty", surface, 16, 4, bytes_per_pixel, answer);
        rect.left = 10;
        rect.right = 20;
        answer = q106s_fill(surface, &rect, 0x0A0B0C0DUL, Q106_FX_BYTES, fill_flags);
        q106s_examine("fill", "outside", surface, 16, 4, bytes_per_pixel, answer);
        answer = q106s_fill(surface, NULL, 0x0A0B0C0DUL, 0, fill_flags);
        q106s_examine("fill", "fxsize0", surface, 16, 4, bytes_per_pixel, answer);
        answer = q106s_fill(surface, NULL, 0x0A0B0C0DUL, Q106_FX_BYTES, Q106_DDBLT_COLORFILL);
        q106s_examine("fill", "nowait", surface, 16, 4, bytes_per_pixel, answer);
        Q106_RELEASE(surface);
    }
}

/* A 16-bit surface whose pixels name their coordinates: (y << 8) | x. */
static void q106s_coords(void *surface, DWORD width, DWORD height)
{
    long pitch = 0;
    long answer;
    BYTE *bytes = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &answer);
    DWORD x;
    DWORD y;

    if (bytes == NULL) {
        return;
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            BYTE *at = bytes + y * (DWORD) pitch + x * 2;

            at[0] = (BYTE) x;
            at[1] = (BYTE) y;
        }
    }
    Q106_CALL1(surface, Q106_SF_UNLOCK, bytes);
}

/* "|<key>=" and up to four 16-bit values in hex, joined by dots. */
static void q106s_quad(const char *key, const DWORD *values, DWORD count)
{
    static const char digits[] = "0123456789ABCDEF";
    char text[24];
    DWORD length = 0;
    DWORD index;

    for (index = 0; index < count; index++) {
        if (index > 0) {
            text[length++] = '.';
        }
        text[length++] = digits[(values[index] >> 12) & 0xF];
        text[length++] = digits[(values[index] >> 8) & 0xF];
        text[length++] = digits[(values[index] >> 4) & 0xF];
        text[length++] = digits[values[index] & 0xF];
    }
    text[length] = '\0';
    probe_str(key, text);
}

/* Pixels [x, x + count) of row @p y, 8 or 16 bits each, twelve a line. */
static void q106s_row(const char *name, void *surface, DWORD bytes_per_pixel, DWORD y, DWORD x,
                      DWORD count)
{
    static const char *const keys[3] = {"a", "b", "c"};
    DWORD values[16];
    long pitch = 0;
    long answer;
    BYTE *bytes = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &answer);
    DWORD index;

    if (count > 16) {
        count = 16;
    }
    for (index = 0; index < count; index++) {
        values[index] = Q106S_MARKER;
        if (bytes != NULL) {
            BYTE *at = bytes + y * (DWORD) pitch + (x + index) * bytes_per_pixel;

            values[index] = bytes_per_pixel == 1 ? at[0] : (DWORD) at[0] | ((DWORD) at[1] << 8);
        }
    }
    if (bytes != NULL) {
        Q106_CALL1(surface, Q106_SF_UNLOCK, bytes);
    }
    for (index = 0; index < count; index += 12) {
        DWORD k;

        probe_start("row");
        probe_str("c", name);
        probe_u32("y", y);
        probe_u32("x", x + index);
        for (k = 0; k < 3 && index + k * 4 < count; k++) {
            DWORD left = count - (index + k * 4);

            q106s_quad(keys[k], values + index + k * 4, left < 4 ? left : 4);
        }
        probe_end();
    }
}

static long q106s_blt(void *dst, RECT *to, void *src, RECT *from, DWORD flags, DWORD *fx)
{
    return Q106_CALL5(dst, Q106_SF_BLT, to, src, from, flags, fx);
}

static RECT *q106s_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
    return rect;
}

static void q106s_overlap(void *surface, const char *name, long dx, long dy)
{
    RECT from;
    RECT to;
    long answer;

    q106s_coords(surface, 16, 8);
    q106s_rect(&from, 2, 2, 10, 6);
    q106s_rect(&to, 2 + dx, 2 + dy, 10 + dx, 6 + dy);
    answer = q106s_blt(surface, &to, surface, &from, Q106_DDBLT_WAIT, NULL);
    q106s_answer("ovl", name, answer);
    q106s_row(name, surface, 2, (DWORD) (3 + dy), 0, 16);
    q106s_row(name, surface, 2, 3, 0, 16);
}

static void q106s_stretch(void *dst, void *src, const char *name, long width, long height,
                          long from_width, long from_height)
{
    RECT to;
    RECT from;
    long answer;
    long y;

    q106s_paint(dst, 8, 0xEE);
    answer = q106s_blt(dst, q106s_rect(&to, 0, 0, width, height), src,
                       q106s_rect(&from, 0, 0, from_width, from_height), Q106_DDBLT_WAIT, NULL);
    q106s_answer("str", name, answer);
    for (y = 0; y < height; y++) {
        q106s_row(name, dst, 2, (DWORD) y, 0, (DWORD) width);
    }
}

static void q106s_copy_phase(void)
{
    void *src = q106s_make(16, 8, Q106S_X565, Q106S_SM);
    void *dst = q106s_make(16, 8, Q106S_X565, Q106S_SM);
    void *wide = q106s_make(16, 8, Q106S_X32, Q106S_SM);
    RECT to;
    RECT from;
    long answer;

    q106s_phase("copy");
    if (src == NULL || dst == NULL) {
        q106s_answer("copy", "nosurface", -1);
        return;
    }
    q106s_coords(src, 16, 8);
    q106s_paint(dst, 8, 0xEE);
    answer = q106s_blt(dst, NULL, src, NULL, Q106_DDBLT_WAIT, NULL);
    q106s_examine("copy", "whole", dst, 16, 8, 2, answer);
    q106s_paint(dst, 8, 0xEE);
    answer = q106s_blt(dst, q106s_rect(&to, 4, 2, 8, 5), src, q106s_rect(&from, 1, 1, 5, 4),
                       Q106_DDBLT_WAIT, NULL);
    q106s_answer("copy", "part", answer);
    q106s_row("part", dst, 2, 2, 0, 12);
    q106s_row("part", dst, 2, 4, 0, 12);
    q106s_row("part", dst, 2, 5, 0, 12);
    q106s_overlap(dst, "right", 3, 0);
    q106s_overlap(dst, "left", -2, 0);
    q106s_overlap(dst, "down", 0, 1);
    q106s_overlap(dst, "up", 0, -1);
    q106s_stretch(dst, src, "x2", 8, 4, 4, 2);
    q106s_stretch(dst, src, "half", 4, 2, 8, 4);
    q106s_stretch(dst, src, "x15", 6, 3, 4, 2);
    q106s_stretch(dst, src, "x73", 7, 1, 3, 1);
    q106s_paint(dst, 8, 0xEE);
    if (wide != NULL) {
        answer = q106s_blt(wide, NULL, src, NULL, Q106_DDBLT_WAIT, NULL);
        q106s_answer("refuse", "format", answer);
    }
    answer = q106s_blt(dst, q106s_rect(&to, 0, 0, 10, 4), src, q106s_rect(&from, 10, 0, 20, 4),
                       Q106_DDBLT_WAIT, NULL);
    q106s_answer("refuse", "srcout", answer);
    answer = q106s_blt(dst, q106s_rect(&to, 10, 0, 20, 4), src, q106s_rect(&from, 0, 0, 10, 4),
                       Q106_DDBLT_WAIT, NULL);
    q106s_answer("refuse", "dstout", answer);
    answer = q106s_blt(dst, NULL, src, NULL, Q106_DDBLT_WAIT | Q106_DDBLT_KEYSRC, NULL);
    q106s_examine("refuse", "nokey", dst, 16, 8, 2, answer);
    probe_zero(q106s_fx, sizeof(q106s_fx));
    q106s_fx[Q106_FX_SIZE] = Q106_FX_BYTES;
    q106s_fx[Q106_FX_ROP] = Q106S_SRCCOPY;
    q106s_paint(dst, 8, 0xEE);
    answer = q106s_blt(dst, NULL, src, NULL, Q106_DDBLT_WAIT | Q106_DDBLT_ROP, q106s_fx);
    q106s_examine("refuse", "rop", dst, 16, 8, 2, answer);
    probe_zero(q106s_fx, sizeof(q106s_fx));
    q106s_fx[Q106_FX_SIZE] = Q106_FX_BYTES;
    q106s_fx[Q106_FX_DDFX] = Q106_DDBLTFX_MIRRORLEFTRIGHT;
    q106s_paint(dst, 8, 0xEE);
    answer = q106s_blt(dst, NULL, src, NULL, Q106_DDBLT_WAIT | Q106_DDBLT_DDFX, q106s_fx);
    q106s_answer("refuse", "mirror", answer);
    q106s_row("mirror", dst, 2, 1, 0, 16);
    if (wide != NULL) {
        Q106_RELEASE(wide);
    }
    Q106_RELEASE(dst);
    Q106_RELEASE(src);
}

/* A row of pixels 0 to 15, at 8 or 16 bits. */
static void q106s_ramp(void *surface, DWORD bytes_per_pixel)
{
    long pitch = 0;
    long answer;
    BYTE *bytes = q106s_lock(surface, Q106_DDLOCK_WAIT, &pitch, &answer);
    DWORD x;

    if (bytes == NULL) {
        return;
    }
    for (x = 0; x < 16; x++) {
        bytes[x * bytes_per_pixel] = (BYTE) x;
        if (bytes_per_pixel == 2) {
            bytes[x * 2 + 1] = 0;
        }
    }
    Q106_CALL1(surface, Q106_SF_UNLOCK, bytes);
}

static void q106s_keyed(void *dst, void *src, const char *name, DWORD bytes_per_pixel, DWORD low,
                        DWORD high, long width)
{
    RECT to;
    RECT from;
    long answer;

    q106s_paint(dst, 1, 0xEE);
    probe_zero(q106s_fx, sizeof(q106s_fx));
    q106s_fx[Q106_FX_SIZE] = Q106_FX_BYTES;
    q106s_fx[Q106_FX_CKSRC] = low;
    q106s_fx[Q106_FX_CKSRC + 1] = high;
    answer = q106s_blt(dst, q106s_rect(&to, 0, 0, 16, 1), src, q106s_rect(&from, 0, 0, width, 1),
                       Q106_DDBLT_WAIT | Q106_DDBLT_KEYSRCOVERRIDE, q106s_fx);
    q106s_answer("key", name, answer);
    q106s_row(name, dst, bytes_per_pixel, 0, 0, 16);
}

static void q106s_set_key(void *src, void *dst, const char *name, DWORD flags, DWORD low,
                          DWORD high)
{
    DWORD key[2];
    DWORD got[2];
    long answer;

    key[0] = low;
    key[1] = high;
    got[0] = Q106S_MARKER;
    got[1] = Q106S_MARKER;
    answer = Q106_CALL2(src, Q106_SF_SETCOLORKEY, flags, key);
    probe_start("setkey");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    answer = Q106_CALL2(src, Q106_SF_GETCOLORKEY, Q106_DDCKEY_SRCBLT, got);
    probe_hex("rg", (DWORD) answer);
    probe_hex("lo", got[0]);
    probe_hex("hi", got[1]);
    probe_end();
    q106s_paint(dst, 1, 0xEE);
    answer = q106s_blt(dst, NULL, src, NULL, Q106_DDBLT_WAIT | Q106_DDBLT_KEYSRC, NULL);
    q106s_answer("keysrc", name, answer);
    q106s_row(name, dst, 2, 0, 0, 16);
}

static void q106s_key_phase(void)
{
    void *src = q106s_make(16, 1, Q106S_X565, Q106S_SM);
    void *dst = q106s_make(16, 1, Q106S_X565, Q106S_SM);
    void *src8 = q106s_make(16, 1, Q106S_PAL8, Q106S_SM);
    void *dst8 = q106s_make(16, 1, Q106S_PAL8, Q106S_SM);
    long answer;

    q106s_phase("key");
    if (src == NULL || dst == NULL) {
        q106s_answer("key", "nosurface", -1);
        return;
    }
    q106s_ramp(src, 2);
    q106s_keyed(dst, src, "one", 2, 5, 5, 16);
    q106s_keyed(dst, src, "range", 2, 3, 6, 16);
    q106s_keyed(dst, src, "high", 2, 0x10005UL, 0x10005UL, 16);
    q106s_keyed(dst, src, "stretch", 2, 5, 5, 8);
    if (src8 != NULL && dst8 != NULL) {
        q106s_ramp(src8, 1);
        q106s_keyed(dst8, src8, "eight", 1, 5, 5, 16);
    }
    q106s_set_key(src, dst, "seven", Q106_DDCKEY_SRCBLT, 7, 7);
    q106s_set_key(src, dst, "space", Q106_DDCKEY_SRCBLT | Q106_DDCKEY_COLORSPACE, 3, 6);
    answer = Q106_CALL2(src, Q106_SF_SETCOLORKEY, Q106_DDCKEY_SRCBLT, NULL);
    q106s_answer("setkey", "remove", answer);
    if (src8 != NULL) {
        Q106_RELEASE(src8);
    }
    if (dst8 != NULL) {
        Q106_RELEASE(dst8);
    }
    Q106_RELEASE(dst);
    Q106_RELEASE(src);
}

static void q106s_refs_phase(void)
{
    static const Q106Guid iids[8] = {Q106_IID_UNKNOWN,  Q106_IID_SURFACE,  Q106_IID_SURFACE2,
                                     Q106_IID_SURFACE3, Q106_IID_SURFACE4, Q106_IID_SURFACE7,
                                     Q106_IID_DD,       Q106_IID_MADE_UP};
    static const char *const names[8] = {"unknown", "s1", "s2", "s3", "s4", "s7", "dd", "madeup"};
    void *surface = q106s_make(16, 16, 0, Q106S_SM);
    void *second = NULL;
    DWORD index;

    q106s_phase("refs");
    if (surface == NULL) {
        q106s_answer("refs", "nosurface", -1);
        return;
    }
    q106s_answer("refs", "add", Q106_ADDREF(surface));
    q106s_answer("refs", "rel", Q106_RELEASE(surface));
    for (index = 0; index < 8; index++) {
        void *out = (void *) Q106S_MARKER;
        long answer = Q106_QI(surface, &iids[index], &out);

        probe_start("sqi");
        probe_str("c", names[index]);
        probe_hex("r", (DWORD) answer);
        probe_u32("kept", (DWORD) (out == (void *) Q106S_MARKER));
        probe_set("o", out);
        probe_u32("self", (DWORD) (out == surface));
        if (answer == 0 && out != NULL && out != (void *) Q106S_MARKER) {
            probe_hex("add", (DWORD) Q106_ADDREF(out));
            probe_hex("rel", (DWORD) Q106_RELEASE(out));
            if (index == 2 && second == NULL) {
                second = out;
            } else {
                Q106_RELEASE(out);
            }
        }
        probe_end();
    }
    if (second != NULL) {
        void *dd = (void *) Q106S_MARKER;
        long before = Q106_ADDREF(q106s_dd);
        long answer;
        long after;

        Q106_RELEASE(q106s_dd);
        answer = Q106_CALL1(second, Q106_SF2_GETDDINTERFACE, &dd);
        after = Q106_ADDREF(q106s_dd);
        Q106_RELEASE(q106s_dd);
        probe_start("ddif");
        probe_hex("r", (DWORD) answer);
        probe_u32("isdd", (DWORD) (dd == q106s_dd));
        probe_u32("isdd2", (DWORD) (dd == q106s_dd2));
        probe_hex("before", (DWORD) before);
        probe_hex("after", (DWORD) after);
        probe_end();
        if (answer == 0 && after > before && dd != NULL) {
            Q106_RELEASE(dd);
        }
        q106s_answer("refs", "rels2", Q106_RELEASE(second));
    }
    q106s_answer("refs", "free", Q106_RELEASE(surface));
}

static void q106s_kids_phase(void)
{
    DWORD n;

    q106s_phase("kids");
    for (n = 0; n < Q106S_KIDS; n++) {
        char arguments[16];
        PROCESS_INFORMATION process;
        DWORD code = Q106S_MARKER;

        arguments[0] = '/';
        arguments[1] = 'k';
        arguments[2] = 'i';
        arguments[3] = 'd';
        arguments[4] = ' ';
        probe_format_hex(arguments, 5, n);
        if (probe_spawn_self(arguments, &process)) {
            if (WaitForSingleObject(process.hProcess, Q106S_KID_WAIT_MS) == WAIT_TIMEOUT) {
                TerminateProcess(process.hProcess, 0x51060001UL);
                WaitForSingleObject(process.hProcess, 2000);
            }
            GetExitCodeProcess(process.hProcess, &code);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
        probe_start("kidx");
        probe_u32("n", n);
        probe_str("c", q106s_kid_names[n]);
        probe_hex("x", code);
        probe_end();
    }
}

static void q106s_kid(DWORD n)
{
    void *surface = NULL;
    void *out = NULL;
    long answer = -1;

    probe_begin(Q106S_ID);
    probe_no_fault_box();
    if (q106s_create == NULL || n >= Q106S_KIDS ||
        q106s_create(NULL, &q106s_dd, NULL) != 0 || q106s_dd == NULL) {
        ExitProcess(2);
    }
    Q106_CALL2(q106s_dd, Q106_DD_SETCOOPERATIVELEVEL, NULL, Q106_DDSCL_NORMAL);
    surface = q106s_make(16, 16, Q106S_X565, Q106S_SM);
    if (surface == NULL) {
        ExitProcess(3);
    }
    probe_start("kid");
    probe_u32("n", n);
    probe_str("c", q106s_kid_names[n]);
    probe_end();
    switch (n) {
    case 0:
        probe_start("kidfree");
        probe_hex("n", (DWORD) Q106_RELEASE(q106s_dd));
        probe_end();
        probe_zero(q106s_desc, sizeof(q106s_desc));
        q106s_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
        q106s_answer("kidstep", "desc", Q106_CALL1(surface, Q106_SF_GETSURFACEDESC, q106s_desc));
        q106s_answer("kidstep", "fill", q106s_fill(surface, NULL, 1, Q106_FX_BYTES,
                                                   Q106_DDBLT_COLORFILL | Q106_DDBLT_WAIT));
        probe_zero(q106s_lockdesc, sizeof(q106s_lockdesc));
        q106s_lockdesc[Q106_SD_SIZE] = Q106_SD_BYTES;
        answer = Q106_CALL4(surface, Q106_SF_LOCK, NULL, q106s_lockdesc, Q106_DDLOCK_WAIT, NULL);
        if (answer == 0) {
            Q106_CALL1(surface, Q106_SF_UNLOCK, q106s_lockdesc[Q106_SD_SURFACE]);
        }
        q106s_answer("kidstep", "lock", answer);
        answer = Q106_RELEASE(surface);
        break;
    case 1:
        answer = Q106_CALL4(surface, Q106_SF_LOCK, NULL, NULL, Q106_DDLOCK_WAIT, NULL);
        break;
    case 2:
        answer = Q106_CALL5(surface, Q106_SF_BLT, NULL, NULL, NULL,
                            Q106_DDBLT_COLORFILL | Q106_DDBLT_WAIT, NULL);
        break;
    case 3:
        probe_zero(q106s_desc, sizeof(q106s_desc));
        q106s_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
        q106s_desc[Q106_SD_FLAGS] = Q106S_WH;
        q106s_desc[Q106_SD_WIDTH] = 16;
        q106s_desc[Q106_SD_HEIGHT] = 16;
        q106s_desc[Q106_SD_CAPS] = Q106S_SM;
        answer = Q106_CALL3(q106s_dd, Q106_DD_CREATESURFACE, q106s_desc, &out, &q106s_fx);
        break;
    case 4:
        q106s_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
        answer = Q106_CALL3(q106s_dd, Q106_DD_CREATESURFACE, q106s_desc, NULL, NULL);
        break;
    case 5:
        answer = Q106_CALL3(q106s_dd, Q106_DD_CREATESURFACE, NULL, &out, NULL);
        break;
    case 6:
        answer = Q106_CALL5(surface, Q106_SF_BLT, NULL, NULL, NULL, Q106_DDBLT_WAIT, NULL);
        break;
    default:
        probe_start("kidfree");
        probe_hex("n", (DWORD) Q106_RELEASE(surface));
        probe_end();
        probe_zero(q106s_desc, sizeof(q106s_desc));
        q106s_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
        answer = Q106_CALL1(surface, Q106_SF_GETSURFACEDESC, q106s_desc);
        break;
    }
    probe_start("kidr");
    probe_u32("n", n);
    probe_hex("r", (DWORD) answer);
    probe_set("o", out);
    probe_end();
    ExitProcess(0);
}

void w95t_entry(void)
{
    static const Q106Guid iid_dd2 = Q106_IID_DD2;
    void *early = NULL;
    long answer;

    probe_no_fault_box();
    q106s_dll = LoadLibraryA("DDRAW.DLL");
    if (q106s_dll != NULL) {
        q106s_create = (Q106DDCreate) GetProcAddress(q106s_dll, "DirectDrawCreate");
    }
    if (probe_has_argument("/kid")) {
        q106s_kid(probe_argument_hex("/kid"));
    }
    probe_begin(Q106S_ID);
    probe_in_init(Q106S_ID);
    probe_env("start");
    answer = q106s_create != NULL ? q106s_create(NULL, &q106s_dd, NULL) : -1;
    if (answer != 0 || q106s_dd == NULL) {
        probe_start("none");
        probe_str("dll", "DDRAW.DLL");
        probe_set("h", q106s_dll);
        probe_hex("r", (DWORD) answer);
        probe_end();
        probe_env("end");
        probe_finish();
    }
    if (Q106_QI(q106s_dd, &iid_dd2, &q106s_dd2) != 0) {
        q106s_dd2 = NULL;
    }
    probe_zero(q106s_desc, sizeof(q106s_desc));
    q106s_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    q106s_desc[Q106_SD_FLAGS] = Q106S_WH;
    q106s_desc[Q106_SD_WIDTH] = 16;
    q106s_desc[Q106_SD_HEIGHT] = 16;
    q106s_desc[Q106_SD_CAPS] = Q106S_SM;
    answer = Q106_CALL3(q106s_dd, Q106_DD_CREATESURFACE, q106s_desc, &early, NULL);
    q106s_answer("early", "nolevel", answer);
    if (answer == 0 && early != NULL) {
        Q106_RELEASE(early);
    }
    q106s_answer("level", "normal",
                 Q106_CALL2(q106s_dd, Q106_DD_SETCOOPERATIVELEVEL, NULL, Q106_DDSCL_NORMAL));
    probe_zero(q106s_desc, sizeof(q106s_desc));
    q106s_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    answer = Q106_CALL1(q106s_dd, Q106_DD_GETDISPLAYMODE, q106s_desc);
    q106s_answer("screen", "mode", answer);
    q106s_desc_lines("screen", q106s_desc);
    q106s_create_phase();
    q106s_pitch_phase();
    q106s_lock_phase();
    q106s_fill_phase();
    q106s_copy_phase();
    q106s_key_phase();
    q106s_refs_phase();
    q106s_kids_phase();
    q106s_phase("end");
    if (q106s_dd2 != NULL) {
        q106s_answer("endrel", "dd2", Q106_RELEASE(q106s_dd2));
    }
    q106s_answer("endrel", "dd", Q106_RELEASE(q106s_dd));
    probe_env("end");
    probe_finish();
}
