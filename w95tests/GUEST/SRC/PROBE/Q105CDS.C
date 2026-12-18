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
 * ChangeDisplaySettingsA's answers with CDS_TEST, which asks without
 * changing anything, and the system palette's use. A console program; one
 * entry, Q105CDS:
 *
 *   - list: each mode EnumDisplaySettingsA lists, handed back as it came;
 *   - sizes: 640x480 at 4, 8, 15, 16, 24 and 32 bits; 800x600, 1024x768 and
 *     1280x1024 at the screen's depth; 700x500, 4000x3000 and 0x0;
 *   - fields: the screen's mode with only its size named, only its depth,
 *     nothing, and with a frequency of 0, 60 and 75;
 *   - sizes of the structure: dmSize 0, 64, 124, 148 and 156;
 *   - flags: CDS_TEST alone and with CDS_UPDATEREGISTRY (the screen's own
 *     mode, so a write would change nothing), CDS_FULLSCREEN, 80h,
 *     10000000h and 40000000h; no structure with CDS_TEST;
 *   - pal: GetSystemPaletteUse, SetSystemPaletteUse to SYSPAL_NOSTATIC and
 *     back, RASTERCAPS, and the screen DC of GetDesktopWindow;
 *   - reset: last, ChangeDisplaySettingsA(NULL, 0), as a program ending a
 *     full-screen mode calls it: the registry's mode, which is the screen's.
 *
 * Each case's answer and last error are printed, with the mode it asked for.
 * The calls are taken with GetProcAddress; a DEVMODE is a byte buffer at
 * Windows 95's offsets.
 */

#include "PROBEPX.H"

#define Q105C_ID "Q105CDS"
#define Q105C_DEVMODE 256
#define Q105C_MAX_MODES 64
#define Q105C_WIN95_DEVMODE 148

#define Q105C_AT_SIZE 36
#define Q105C_AT_FIELDS 40
#define Q105C_AT_BITS 104
#define Q105C_AT_WIDTH 108
#define Q105C_AT_HEIGHT 112
#define Q105C_AT_FREQUENCY 120

/* The flags and fields, which the 1994 headers lack. */
#define Q105C_CDS_UPDATEREGISTRY 0x00000001UL
#define Q105C_CDS_TEST 0x00000002UL
#define Q105C_CDS_FULLSCREEN 0x00000004UL
#define Q105C_CDS_NORESET 0x10000000UL
#define Q105C_CDS_RESET 0x40000000UL
#define Q105C_DM_BITSPERPEL 0x00040000UL
#define Q105C_DM_PELSWIDTH 0x00080000UL
#define Q105C_DM_PELSHEIGHT 0x00100000UL
#define Q105C_DM_DISPLAYFREQUENCY 0x00400000UL
#define Q105C_DM_MODE (Q105C_DM_BITSPERPEL | Q105C_DM_PELSWIDTH | Q105C_DM_PELSHEIGHT)
#define Q105C_SYSPAL_NOSTATIC 2

typedef BOOL(WINAPI *Q105CEnum)(LPCSTR device, DWORD mode, void *devmode);
typedef LONG(WINAPI *Q105CChange)(void *devmode, DWORD flags);
typedef UINT(WINAPI *Q105CPalUse)(HDC dc, UINT use);
typedef UINT(WINAPI *Q105CGetPalUse)(HDC dc);

static BYTE q105c_devmode[Q105C_DEVMODE];
static Q105CEnum q105c_enum;
static Q105CChange q105c_change;
static DWORD q105c_width;
static DWORD q105c_height;
static DWORD q105c_bits;

static void q105c_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static DWORD q105c_le32(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

static void q105c_put16(BYTE *at, DWORD value)
{
    at[0] = (BYTE) (value & 0xFF);
    at[1] = (BYTE) ((value >> 8) & 0xFF);
}

static void q105c_put32(BYTE *at, DWORD value)
{
    at[0] = (BYTE) (value & 0xFF);
    at[1] = (BYTE) ((value >> 8) & 0xFF);
    at[2] = (BYTE) ((value >> 16) & 0xFF);
    at[3] = (BYTE) ((value >> 24) & 0xFF);
}

/* A DEVMODE of @p size naming @p fields of a mode, every other byte zero. */
static void q105c_mode(DWORD size, DWORD fields, DWORD width, DWORD height, DWORD bits)
{
    probe_zero(q105c_devmode, sizeof(q105c_devmode));
    q105c_put16(q105c_devmode + Q105C_AT_SIZE, size);
    q105c_put32(q105c_devmode + Q105C_AT_FIELDS, fields);
    q105c_put32(q105c_devmode + Q105C_AT_BITS, bits);
    q105c_put32(q105c_devmode + Q105C_AT_WIDTH, width);
    q105c_put32(q105c_devmode + Q105C_AT_HEIGHT, height);
}

/* One call with the DEVMODE as it stands (or none), and its answer. */
static void q105c_ask(const char *tag, int with_mode, DWORD flags)
{
    LONG answer = -99;
    DWORD error;

    SetLastError(0xE0E0E0E0UL);
    if (q105c_change != NULL) {
        answer = q105c_change(with_mode ? q105c_devmode : NULL, flags);
    }
    error = GetLastError();
    probe_start("cds");
    probe_str("c", tag);
    probe_u32("w", q105c_le32(q105c_devmode + Q105C_AT_WIDTH));
    probe_u32("h", q105c_le32(q105c_devmode + Q105C_AT_HEIGHT));
    probe_u32("bpp", q105c_le32(q105c_devmode + Q105C_AT_BITS));
    probe_hex("fld", q105c_le32(q105c_devmode + Q105C_AT_FIELDS));
    probe_u32("sz", (DWORD) (q105c_devmode[Q105C_AT_SIZE] | (q105c_devmode[Q105C_AT_SIZE + 1] << 8)));
    probe_hex("fl", flags);
    probe_s32("r", answer);
    probe_hex("e", error);
    probe_end();
}

static void q105c_list_phase(void)
{
    DWORD mode;

    q105c_phase("list");
    for (mode = 0; mode < Q105C_MAX_MODES; mode++) {
        char tag[12];

        probe_zero(q105c_devmode, sizeof(q105c_devmode));
        q105c_put16(q105c_devmode + Q105C_AT_SIZE, Q105C_WIN95_DEVMODE);
        if (q105c_enum == NULL || !q105c_enum(NULL, mode, q105c_devmode)) {
            break;
        }
        wsprintfA(tag, "m%lu", mode);
        q105c_ask(tag, 1, Q105C_CDS_TEST);
    }
    probe_start("listed");
    probe_u32("n", mode);
    probe_end();
}

static void q105c_sizes_phase(void)
{
    static const DWORD depths[] = {4, 8, 15, 16, 24, 32};
    static const DWORD sizes[][2] = {{800, 600}, {1024, 768}, {1280, 1024}, {700, 500},
                                     {4000, 3000}, {0, 0}};
    DWORD index;

    q105c_phase("sizes");
    for (index = 0; index < sizeof(depths) / sizeof(depths[0]); index++) {
        q105c_mode(Q105C_WIN95_DEVMODE, Q105C_DM_MODE, 640, 480, depths[index]);
        q105c_ask("depth", 1, Q105C_CDS_TEST);
    }
    for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); index++) {
        q105c_mode(Q105C_WIN95_DEVMODE, Q105C_DM_MODE, sizes[index][0], sizes[index][1],
                   q105c_bits);
        q105c_ask("size", 1, Q105C_CDS_TEST);
    }
}

static void q105c_fields_phase(void)
{
    static const DWORD rates[] = {0, 60, 75};
    DWORD index;

    q105c_phase("fields");
    q105c_mode(Q105C_WIN95_DEVMODE, Q105C_DM_MODE, q105c_width, q105c_height, q105c_bits);
    q105c_ask("all", 1, Q105C_CDS_TEST);
    q105c_mode(Q105C_WIN95_DEVMODE, Q105C_DM_PELSWIDTH | Q105C_DM_PELSHEIGHT, q105c_width,
               q105c_height, q105c_bits);
    q105c_ask("size", 1, Q105C_CDS_TEST);
    q105c_mode(Q105C_WIN95_DEVMODE, Q105C_DM_BITSPERPEL, q105c_width, q105c_height, q105c_bits);
    q105c_ask("bits", 1, Q105C_CDS_TEST);
    q105c_mode(Q105C_WIN95_DEVMODE, 0, q105c_width, q105c_height, q105c_bits);
    q105c_ask("none", 1, Q105C_CDS_TEST);
    q105c_mode(Q105C_WIN95_DEVMODE, Q105C_DM_PELSWIDTH | Q105C_DM_PELSHEIGHT, 800, 600, 99);
    q105c_ask("sizeonly", 1, Q105C_CDS_TEST);
    for (index = 0; index < sizeof(rates) / sizeof(rates[0]); index++) {
        q105c_mode(Q105C_WIN95_DEVMODE, Q105C_DM_MODE | Q105C_DM_DISPLAYFREQUENCY, q105c_width,
                   q105c_height, q105c_bits);
        q105c_put32(q105c_devmode + Q105C_AT_FREQUENCY, rates[index]);
        q105c_ask(index == 0 ? "hz0" : (index == 1 ? "hz60" : "hz75"), 1, Q105C_CDS_TEST);
    }
}

static void q105c_struct_phase(void)
{
    static const DWORD sizes[] = {0, 64, 124, 148, 156};
    DWORD index;

    q105c_phase("struct");
    for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); index++) {
        q105c_mode(sizes[index], Q105C_DM_MODE, q105c_width, q105c_height, q105c_bits);
        q105c_ask("dmsize", 1, Q105C_CDS_TEST);
    }
}

static void q105c_flags_phase(void)
{
    static const DWORD flags[] = {Q105C_CDS_TEST,
                                  Q105C_CDS_TEST | Q105C_CDS_UPDATEREGISTRY,
                                  Q105C_CDS_TEST | Q105C_CDS_FULLSCREEN,
                                  Q105C_CDS_TEST | 0x80UL,
                                  Q105C_CDS_TEST | Q105C_CDS_NORESET,
                                  Q105C_CDS_TEST | Q105C_CDS_RESET};
    DWORD index;

    q105c_phase("flags");
    for (index = 0; index < sizeof(flags) / sizeof(flags[0]); index++) {
        q105c_mode(Q105C_WIN95_DEVMODE, Q105C_DM_MODE, q105c_width, q105c_height, q105c_bits);
        q105c_ask("flag", 1, flags[index]);
    }
    q105c_mode(Q105C_WIN95_DEVMODE, Q105C_DM_MODE, 800, 600, q105c_bits);
    q105c_ask("flag800", 1, Q105C_CDS_TEST | Q105C_CDS_FULLSCREEN);
    probe_zero(q105c_devmode, sizeof(q105c_devmode));
    q105c_ask("nulltest", 0, Q105C_CDS_TEST);
}

static void q105c_palette_phase(void)
{
    HMODULE gdi = GetModuleHandleA("GDI32.DLL");
    Q105CGetPalUse get_use = (Q105CGetPalUse) GetProcAddress(gdi, "GetSystemPaletteUse");
    Q105CPalUse set_use = (Q105CPalUse) GetProcAddress(gdi, "SetSystemPaletteUse");
    HDC screen = GetDC(NULL);
    HDC desktop = GetDC(GetDesktopWindow());
    UINT before = 0;
    UINT set = 0;
    UINT after = 0;
    UINT back = 0;

    q105c_phase("pal");
    if (get_use != NULL) {
        SetLastError(0xE0E0E0E0UL);
        before = get_use(screen);
    }
    probe_start("paluse");
    probe_set("get", (const void *) get_use);
    probe_set("set", (const void *) set_use);
    probe_u32("before", before);
    probe_hex("e", GetLastError());
    probe_end();
    if (set_use != NULL) {
        SetLastError(0xE0E0E0E0UL);
        set = set_use(screen, Q105C_SYSPAL_NOSTATIC);
        probe_start("palset");
        probe_u32("r", set);
        probe_hex("e", GetLastError());
        after = get_use != NULL ? get_use(screen) : 0;
        probe_u32("now", after);
        back = set_use(screen, before != 0 ? before : 1);
        probe_u32("back", back);
        probe_u32("then", get_use != NULL ? get_use(screen) : 0);
        probe_end();
    }
    probe_start("palcaps");
    probe_hex("rc", (DWORD) GetDeviceCaps(screen, RASTERCAPS));
    probe_s32("sp", GetDeviceCaps(screen, SIZEPALETTE));
    probe_s32("nr", GetDeviceCaps(screen, NUMRESERVED));
    probe_s32("cr", GetDeviceCaps(screen, COLORRES));
    probe_set("deskdc", desktop);
    probe_s32("dbpp", desktop != NULL ? GetDeviceCaps(desktop, BITSPIXEL) : -99);
    probe_end();
    if (desktop != NULL) {
        ReleaseDC(GetDesktopWindow(), desktop);
    }
    ReleaseDC(NULL, screen);
}

static void q105c_reset_phase(void)
{
    q105c_phase("reset");
    probe_zero(q105c_devmode, sizeof(q105c_devmode));
    q105c_ask("nullreset", 0, 0);
    probe_start("after");
    probe_s32("w", GetSystemMetrics(SM_CXSCREEN));
    probe_s32("h", GetSystemMetrics(SM_CYSCREEN));
    probe_end();
}

void w95t_entry(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    HDC screen;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q105C_ID);
    probe_env("start");
    q105c_enum = (Q105CEnum) GetProcAddress(user, "EnumDisplaySettingsA");
    q105c_change = (Q105CChange) GetProcAddress(user, "ChangeDisplaySettingsA");
    screen = GetDC(NULL);
    q105c_width = (DWORD) GetDeviceCaps(screen, HORZRES);
    q105c_height = (DWORD) GetDeviceCaps(screen, VERTRES);
    q105c_bits = (DWORD) GetDeviceCaps(screen, BITSPIXEL);
    ReleaseDC(NULL, screen);
    probe_start("have");
    probe_set("enum", (const void *) q105c_enum);
    probe_set("change", (const void *) q105c_change);
    probe_u32("w", q105c_width);
    probe_u32("h", q105c_height);
    probe_u32("bpp", q105c_bits);
    probe_end();
    q105c_list_phase();
    q105c_sizes_phase();
    q105c_fields_phase();
    q105c_struct_phase();
    q105c_flags_phase();
    q105c_palette_phase();
    q105c_reset_phase();
    probe_env("end");
    probe_finish();
}
