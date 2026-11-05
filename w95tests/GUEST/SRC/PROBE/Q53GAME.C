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
 * What Windows NT 4.0's FreeCell, Minesweeper and Solitaire, their CARDS.DLL
 * and the C runtime they share (MSVCRT40) ask of Windows 95, less what Q42SYS
 * already measured. It needs no input; the phases run one after another once
 * window m (a WS_OVERLAPPEDWINDOW at 40,40 300x200) is up, and no message is
 * traced.
 *
 *   - profile: a private profile file of its own, written, read with
 *     defaults, short buffers, section and key lists, numbers, deletions;
 *   - resource: numbered and named resources of custom types, FindResourceExA,
 *     how the handles relate to each other and to the module, missing ones;
 *   - corebmp: bitmaps with the 12-byte OS/2 header, loaded by LoadBitmapA and
 *     drawn from their raw data the way Minesweeper draws its own;
 *   - time: the time zone, the system time against the local time,
 *     SetHandleCount, SetUnhandledExceptionFilter, SetErrorMode,
 *     GetCommandLineW;
 *   - wstub: what the wide calls Windows 95 does not implement answer;
 *   - nls: the character types, case mapping, sort key lengths and the
 *     code page and locale questions the C runtime asks;
 *   - handles: the pseudo-handles, DuplicateHandle, heap checks and the
 *     pointer checks on code;
 *   - dc: an information context of the display, and the origins
 *     GetDCOrgEx gives for each kind of DC;
 *   - flash: FlashWindow's answers and the caption's colour;
 *   - linedda: LineDDA's points against the pixels LineTo lights;
 *   - muldiv: the extreme values Q42SYS left out.
 * Every call this system may lack is taken by name, so the probe runs where
 * it does not exist and says so (a "missing" field).
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define Q53_ID "Q53GAME"
#define Q53_INI "Q53GAME.INI"
#define Q53_SENTINEL 0x5353
#define Q53_CORE_COUNT 4
#define Q53_LINES 12
#define Q53_POINTS 16

typedef DWORD(WINAPI *Q53GetProfileString)(LPCSTR section, LPCSTR key, LPCSTR fallback,
                                           LPSTR buffer, DWORD size, LPCSTR file);
typedef UINT(WINAPI *Q53GetProfileInt)(LPCSTR section, LPCSTR key, INT fallback, LPCSTR file);
typedef BOOL(WINAPI *Q53WriteProfileString)(LPCSTR section, LPCSTR key, LPCSTR value,
                                            LPCSTR file);
typedef DWORD(WINAPI *Q53GetProfileSection)(LPCSTR section, LPSTR buffer, DWORD size,
                                            LPCSTR file);
typedef HRSRC(WINAPI *Q53FindResource)(HMODULE module, LPCSTR name, LPCSTR type);
typedef HRSRC(WINAPI *Q53FindResourceEx)(HMODULE module, LPCSTR type, LPCSTR name,
                                         WORD language);
typedef HGLOBAL(WINAPI *Q53LoadResource)(HMODULE module, HRSRC resource);
typedef LPVOID(WINAPI *Q53LockResource)(HGLOBAL data);
typedef DWORD(WINAPI *Q53SizeofResource)(HMODULE module, HRSRC resource);
typedef BOOL(WINAPI *Q53FreeResource)(HGLOBAL data);
typedef DWORD(WINAPI *Q53GetTimeZone)(LPTIME_ZONE_INFORMATION zone);
typedef VOID(WINAPI *Q53GetSystemTime)(LPSYSTEMTIME time);
typedef UINT(WINAPI *Q53SetHandleCount)(UINT count);
typedef void *(WINAPI *Q53SetFilter)(void *filter);
typedef UINT(WINAPI *Q53SetErrorMode)(UINT mode);
typedef LPWSTR(WINAPI *Q53GetCommandLineW)(void);
typedef HANDLE(WINAPI *Q53CreateFileW)(LPCWSTR name, DWORD access, DWORD share, void *security,
                                       DWORD disposition, DWORD flags, HANDLE model);
typedef DWORD(WINAPI *Q53GetModuleFileNameW)(HMODULE module, LPWSTR name, DWORD size);
typedef int(WINAPI *Q53LCMapStringW)(LCID locale, DWORD flags, LPCWSTR source, int count,
                                     LPWSTR target, int size);
typedef int(WINAPI *Q53CompareStringW)(LCID locale, DWORD flags, LPCWSTR one, int count_one,
                                       LPCWSTR two, int count_two);
typedef LPWSTR(WINAPI *Q53GetEnvironmentStringsW)(void);
typedef BOOL(WINAPI *Q53GetStringTypeA)(LCID locale, DWORD kind, LPCSTR source, int count,
                                        LPWORD types);
typedef int(WINAPI *Q53LCMapStringA)(LCID locale, DWORD flags, LPCSTR source, int count,
                                     LPSTR target, int size);
typedef BOOL(WINAPI *Q53IsValidCodePage)(UINT page);
typedef BOOL(WINAPI *Q53IsValidLocale)(LCID locale, DWORD flags);
typedef LCID(WINAPI *Q53GetUserDefaultLCID)(void);
typedef HANDLE(WINAPI *Q53GetCurrent)(void);
typedef BOOL(WINAPI *Q53DuplicateHandle)(HANDLE source_process, HANDLE source,
                                         HANDLE target_process, LPHANDLE target, DWORD access,
                                         BOOL inherit, DWORD options);
typedef BOOL(WINAPI *Q53HeapValidate)(HANDLE heap, DWORD flags, LPCVOID block);
typedef UINT(WINAPI *Q53HeapCompact)(HANDLE heap, DWORD flags);
typedef VOID(WINAPI *Q53OutputDebugString)(LPCSTR text);
typedef BOOL(WINAPI *Q53IsBadCodePtr)(FARPROC code);
typedef int(WINAPI *Q53MulDiv)(int number, int numerator, int denominator);
typedef HDC(WINAPI *Q53CreateIC)(LPCSTR driver, LPCSTR device, LPCSTR output,
                                 const void *mode);
typedef BOOL(WINAPI *Q53GetDCOrgEx)(HDC dc, LPPOINT origin);
typedef HBITMAP(WINAPI *Q53CreateDIBitmap)(HDC dc, const BITMAPINFOHEADER *header, DWORD init,
                                           const void *bits, const BITMAPINFO *info, UINT usage);
typedef BOOL(WINAPI *Q53FlashWindow)(HWND window, BOOL invert);
typedef VOID(CALLBACK *Q53LineProc)(int x, int y, LPARAM data);
typedef BOOL(WINAPI *Q53LineDDA)(int x1, int y1, int x2, int y2, Q53LineProc proc, LPARAM data);

typedef struct Q53Line
{
    const char *name;
    int x1;
    int y1;
    int x2;
    int y2;
} Q53Line;

typedef struct Q53Points
{
    DWORD count;
    DWORD overflow;
    BYTE x[Q53_POINTS];
    BYTE y[Q53_POINTS];
} Q53Points;

/* Lines in a 16x16 cell starting at 2,2: every octant, both axes, the
 * diagonals and a zero-length line, none longer than 12 pixels. */
static const Q53Line q53_lines[Q53_LINES] = {
    {"h_r", 2, 6, 12, 6},   {"h_l", 12, 6, 2, 6},   {"v_d", 6, 2, 6, 12},
    {"v_u", 6, 12, 6, 2},   {"d_dr", 2, 2, 10, 10}, {"d_ul", 10, 10, 2, 2},
    {"s_r", 2, 4, 13, 8},   {"s_l", 13, 8, 2, 4},   {"t_d", 4, 2, 8, 13},
    {"t_u", 8, 13, 4, 2},   {"m_ur", 2, 11, 12, 5}, {"zero", 7, 7, 7, 7},
};

static const char *const q53_core_names[Q53_CORE_COUNT] = {"c1", "c4", "c8", "c24"};

static HINSTANCE q53_instance;
static HWND q53_m;
static HDC q53_screen;
static HDC q53_mem;
static HBITMAP q53_mem_default;
static char q53_text[256];
static char q53_field[32];
static WCHAR q53_wide[128];
static WORD q53_types[256];
static Q53Points q53_points;

static VOID CALLBACK q53_dda_point(int x, int y, LPARAM data);

/* ---- helpers --------------------------------------------------------------- */

static FARPROC q53_proc_of(const char *module, const char *name)
{
    HMODULE handle = GetModuleHandleA(module);

    return handle != NULL ? GetProcAddress(handle, name) : NULL;
}

static FARPROC q53_k32(const char *name)
{
    return q53_proc_of("KERNEL32.DLL", name);
}

/* One line saying a call does not exist here; the caller skips its cases. */
static void q53_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

static void q53_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q53_arm(void)
{
    SetLastError(Q53_SENTINEL);
}

/* The last error, or "kept" when the call left the sentinel alone. */
static void q53_error(void)
{
    DWORD error = GetLastError();

    if (error == Q53_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

/* Up to eleven bytes of a string as hex, the rest cut. */
static void q53_hex_text(const char *key, const char *text, DWORD length)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD i;
    DWORD out = 0;

    for (i = 0; i < length && out + 2 < 23; i++) {
        BYTE value = (BYTE) text[i];

        q53_field[out++] = digits[value >> 4];
        q53_field[out++] = digits[value & 15];
    }
    q53_field[out] = '\0';
    probe_str(key, q53_field);
}

/* A profile list (NUL-separated, ending in two NULs) with '/' between the
 * names, cut to what a field holds. */
static void q53_list(const char *key, const char *text, DWORD length)
{
    DWORD i;
    DWORD out = 0;

    for (i = 0; i < length && out < 23; i++) {
        q53_field[out++] = text[i] == '\0' ? '/' : text[i];
    }
    q53_field[out] = '\0';
    probe_str(key, q53_field);
}

/* A field name: a letter and a number in decimal (p1252, l1033). */
static const char *q53_key(char letter, DWORD value)
{
    char digits[12];
    DWORD count = 0;
    DWORD out = 1;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    q53_field[0] = letter;
    while (count != 0) {
        q53_field[out++] = digits[--count];
    }
    q53_field[out] = '\0';
    return q53_field;
}

static void q53_wide_from(const char *text)
{
    DWORD i;

    for (i = 0; text[i] != '\0' && i + 1 < sizeof(q53_wide) / sizeof(q53_wide[0]); i++) {
        q53_wide[i] = (WCHAR) (BYTE) text[i];
    }
    q53_wide[i] = 0;
}

static void q53_fill(HDC dc, long left, long top, long right, long bottom, COLORREF colour)
{
    HBRUSH brush = CreateSolidBrush(colour);
    RECT rect;

    rect.left = left;
    rect.top = top;
    rect.right = right;
    rect.bottom = bottom;
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

/* ---- profile ----------------------------------------------------------------------- */

static void q53_get_string(Q53GetProfileString get, const char *tag, LPCSTR section,
                           LPCSTR key, LPCSTR fallback, DWORD size)
{
    DWORD answer;

    probe_zero(q53_text, sizeof(q53_text));
    q53_arm();
    answer = get(section, key, fallback, q53_text, size, Q53_INI);
    probe_start("pstr");
    probe_str("case", tag);
    probe_u32("size", size);
    probe_u32("r", answer);
    q53_list("v", q53_text, answer + 2 < size ? answer + 2 : size);
    q53_error();
    probe_end();
}

static void q53_get_int(Q53GetProfileInt get, const char *tag, LPCSTR key, INT fallback)
{
    UINT answer;

    q53_arm();
    answer = get("game", key, fallback, Q53_INI);
    probe_start("pint");
    probe_str("case", tag);
    probe_hex("r", answer);
    q53_error();
    probe_end();
}

static void q53_write(Q53WriteProfileString write, const char *tag, LPCSTR section, LPCSTR key,
                      LPCSTR value)
{
    BOOL answer;

    q53_arm();
    answer = write(section, key, value, Q53_INI);
    probe_start("pset");
    probe_str("case", tag);
    probe_u32("r", (DWORD) answer);
    q53_error();
    probe_end();
}

static void q53_profile(void)
{
    Q53GetProfileString get = (Q53GetProfileString) q53_k32("GetPrivateProfileStringA");
    Q53GetProfileInt get_int = (Q53GetProfileInt) q53_k32("GetPrivateProfileIntA");
    Q53WriteProfileString write = (Q53WriteProfileString) q53_k32("WritePrivateProfileStringA");
    Q53GetProfileSection section = (Q53GetProfileSection) q53_k32("GetPrivateProfileSectionA");

    q53_phase("profile");
    if (get == NULL || get_int == NULL || write == NULL) {
        q53_missing("pstr", "GetPrivateProfile*");
        return;
    }
    /* A leftover of an earlier run goes first: the whole file's sections. */
    write("game", NULL, NULL, Q53_INI);
    write("other", NULL, NULL, Q53_INI);
    write("empty", NULL, NULL, Q53_INI);

    q53_get_string(get, "none", "game", "name", "dflt", 64);
    q53_get_string(get, "none_sp", "game", "name", "dflt  ", 64);
    q53_get_string(get, "none_null", "game", "name", NULL, 64);
    q53_write(write, "name", "game", "name", "Cards");
    q53_write(write, "spaced", "game", "spaced", "  two words  ");
    q53_write(write, "quoted", "game", "quoted", "\"in quotes\"");
    q53_write(write, "single", "game", "single", "'single'");
    q53_write(write, "num", "game", "num", "123");
    q53_write(write, "neg", "game", "neg", "-7");
    q53_write(write, "hex", "game", "hex", "0x10");
    q53_write(write, "tail", "game", "tail", "42abc");
    q53_write(write, "big", "game", "big", "4294967295");
    q53_write(write, "blank", "game", "blank", "");
    q53_write(write, "other", "other", "k", "v");
    q53_write(write, "nofile", "game", "x", NULL);

    q53_get_string(get, "name", "game", "name", "dflt", 64);
    q53_get_string(get, "name_case", "GAME", "NAME", "dflt", 64);
    q53_get_string(get, "spaced", "game", "spaced", "dflt", 64);
    q53_get_string(get, "quoted", "game", "quoted", "dflt", 64);
    q53_get_string(get, "single", "game", "single", "dflt", 64);
    q53_get_string(get, "blank", "game", "blank", "dflt", 64);
    q53_get_string(get, "short4", "game", "name", "dflt", 4);
    q53_get_string(get, "short5", "game", "name", "dflt", 5);
    q53_get_string(get, "short6", "game", "name", "dflt", 6);
    q53_get_string(get, "short1", "game", "name", "dflt", 1);
    q53_get_string(get, "dflt_short", "game", "nope", "default", 4);
    q53_get_string(get, "keys", "game", NULL, "dflt", 128);
    q53_get_string(get, "keys_short", "game", NULL, "dflt", 12);
    q53_get_string(get, "sections", NULL, NULL, "dflt", 128);
    q53_get_string(get, "sects_short", NULL, NULL, "dflt", 8);
    q53_get_string(get, "nosection", "nosuch", "name", "dflt", 64);
    q53_get_string(get, "nosect_keys", "nosuch", NULL, "dflt", 64);

    q53_get_int(get_int, "num", "num", 5);
    q53_get_int(get_int, "neg", "neg", 5);
    q53_get_int(get_int, "hex", "hex", 5);
    q53_get_int(get_int, "tail", "tail", 5);
    q53_get_int(get_int, "big", "big", 5);
    q53_get_int(get_int, "blank", "blank", 5);
    q53_get_int(get_int, "text", "name", 5);
    q53_get_int(get_int, "missing", "nope", 5);
    q53_get_int(get_int, "missing_neg", "nope", -3);

    if (section != NULL) {
        DWORD answer;

        probe_zero(q53_text, sizeof(q53_text));
        q53_arm();
        answer = section("other", q53_text, 64, Q53_INI);
        probe_start("psec");
        probe_str("case", "other");
        probe_u32("r", answer);
        q53_list("v", q53_text, answer + 2);
        q53_error();
        probe_end();
        probe_zero(q53_text, sizeof(q53_text));
        answer = section("game", q53_text, 16, Q53_INI);
        probe_start("psec");
        probe_str("case", "short");
        probe_u32("r", answer);
        q53_list("v", q53_text, 16);
        probe_end();
    } else {
        q53_missing("psec", "GetPrivateProfileSectionA");
    }

    q53_write(write, "del_key", "game", "name", NULL);
    q53_get_string(get, "deleted", "game", "name", "gone", 64);
    q53_write(write, "del_sect", "other", NULL, NULL);
    q53_get_string(get, "sections2", NULL, NULL, "dflt", 128);
    q53_write(write, "del_none", "nosuch", NULL, NULL);
    write("game", NULL, NULL, Q53_INI);
    q53_get_string(get, "sections3", NULL, NULL, "dflt", 128);
}

/* ---- resources ---------------------------------------------------------------------- */

static void q53_resource(void)
{
    Q53FindResource find = (Q53FindResource) q53_k32("FindResourceA");
    Q53FindResourceEx find_ex = (Q53FindResourceEx) q53_k32("FindResourceExA");
    Q53LoadResource load = (Q53LoadResource) q53_k32("LoadResource");
    Q53LockResource lock = (Q53LockResource) q53_k32("LockResource");
    Q53SizeofResource size_of = (Q53SizeofResource) q53_k32("SizeofResource");
    Q53FreeResource free_it = (Q53FreeResource) q53_k32("FreeResource");
    static const char *const names[] = {"#300", "Q53NAMED", "#7", "#301"};
    static const char *const types[] = {"#10", "#10", "GAMEDAT", "#400"};
    static const char *const tags[] = {"num_rc", "named_rc", "custom", "numtype"};
    DWORD i;

    q53_phase("resource");
    if (find == NULL || load == NULL || lock == NULL || size_of == NULL || free_it == NULL) {
        q53_missing("res", "FindResourceA");
        return;
    }
    for (i = 0; i < 4; i++) {
        HRSRC found;
        HGLOBAL loaded;
        HGLOBAL again;
        const char *data;

        q53_arm();
        found = find(q53_instance, names[i], types[i]);
        probe_start("res");
        probe_str("case", tags[i]);
        probe_set("find", found);
        q53_error();
        if (found != NULL) {
            loaded = load(q53_instance, found);
            again = load(q53_instance, found);
            data = (const char *) lock(loaded);
            probe_u32("size", size_of(q53_instance, found));
            probe_u32("same", (DWORD) (again == loaded));
            probe_end();
            probe_start("resd");
            probe_str("case", tags[i]);
            probe_u32("hlock", (DWORD) ((const void *) loaded == (const void *) data));
            probe_hex("off", (DWORD) (data - (const char *) q53_instance));
            probe_u32("in_img", (DWORD) (found > (HRSRC) q53_instance));
            q53_hex_text("d", data, 8);
            probe_u32("free", (DWORD) free_it(loaded));
            probe_u32("free2", (DWORD) free_it(loaded));
        }
        probe_end();
    }

    probe_start("res");
    probe_str("case", "missing");
    q53_arm();
    probe_set("name", find(q53_instance, "NOPE", RT_RCDATA));
    q53_error();
    q53_arm();
    probe_set("type", find(q53_instance, "Q53NAMED", "NOTYPE"));
    q53_error();
    q53_arm();
    probe_set("num", find(q53_instance, MAKEINTRESOURCE(999), RT_RCDATA));
    q53_error();
    probe_end();

    probe_start("res");
    probe_str("case", "null_mod");
    q53_arm();
    probe_set("find", find(NULL, "Q53NAMED", RT_RCDATA));
    q53_error();
    probe_end();

    probe_start("res");
    probe_str("case", "load_null");
    q53_arm();
    probe_set("load0", load(q53_instance, NULL));
    q53_error();
    q53_arm();
    probe_set("lock0", lock(NULL));
    q53_error();
    probe_end();

    if (find_ex != NULL) {
        probe_start("res");
        probe_str("case", "find_ex");
        probe_set("neutral", find_ex(q53_instance, RT_RCDATA, "Q53NAMED", 0));
        probe_set("en_us", find_ex(q53_instance, RT_RCDATA, "Q53NAMED", 0x409));
        probe_set("de", find_ex(q53_instance, RT_RCDATA, "Q53NAMED", 0x407));
        probe_end();
    } else {
        q53_missing("res", "FindResourceExA");
    }

    /* A bitmap's raw data, which Minesweeper hands to SetDIBitsToDevice. */
    for (i = 0; i < Q53_CORE_COUNT; i++) {
        HRSRC found = find(q53_instance, MAKEINTRESOURCE(101 + i), RT_BITMAP);
        const BYTE *data;

        probe_start("rawbmp");
        probe_str("b", q53_core_names[i]);
        probe_set("find", found);
        if (found != NULL) {
            data = (const BYTE *) lock(load(q53_instance, found));
            probe_u32("size", size_of(q53_instance, found));
            q53_hex_text("head", (const char *) data, 11);
        }
        probe_end();
    }
}

/* ---- bitmaps with the OS/2 header ------------------------------------------------------- */

static void q53_core_pixels(const char *name, HBITMAP picture)
{
    BITMAP description;
    HBITMAP old;

    probe_zero(&description, sizeof(description));
    probe_start("core");
    probe_str("b", name);
    probe_set("h", picture);
    if (picture != NULL) {
        probe_u32("obj", (DWORD) GetObjectA(picture, sizeof(description), &description));
        probe_s32("w", description.bmWidth);
        probe_s32("h2", description.bmHeight);
        probe_u32("bpp", description.bmBitsPixel);
        probe_u32("planes", description.bmPlanes);
    }
    probe_end();
    if (picture != NULL) {
        old = (HBITMAP) SelectObject(q53_mem, picture);
        probe_px_dc(name, q53_mem, 0, 0, 16, 8);
        SelectObject(q53_mem, old);
    }
}

static void q53_corebmp(void)
{
    Q53FindResource find = (Q53FindResource) q53_k32("FindResourceA");
    Q53LoadResource load = (Q53LoadResource) q53_k32("LoadResource");
    Q53LockResource lock = (Q53LockResource) q53_k32("LockResource");
    Q53CreateDIBitmap create_dib =
        (Q53CreateDIBitmap) q53_proc_of("GDI32.DLL", "CreateDIBitmap");
    HBITMAP canvas;
    DWORD i;

    q53_phase("corebmp");
    for (i = 0; i < Q53_CORE_COUNT; i++) {
        HBITMAP picture = LoadBitmapA(q53_instance, MAKEINTRESOURCE(101 + i));

        q53_core_pixels(q53_core_names[i], picture);
        if (picture != NULL) {
            DeleteObject(picture);
        }
    }
    {
        HBITMAP named = LoadBitmapA(q53_instance, "Q53CORE");

        q53_core_pixels("named", named);
        if (named != NULL) {
            DeleteObject(named);
        }
    }
    if (find == NULL || load == NULL || lock == NULL) {
        q53_missing("coredib", "FindResourceA");
        return;
    }
    canvas = CreateCompatibleBitmap(q53_screen, 16, 8);
    SelectObject(q53_mem, canvas);
    for (i = 0; i < Q53_CORE_COUNT; i++) {
        HRSRC found = find(q53_instance, MAKEINTRESOURCE(101 + i), RT_BITMAP);
        const BYTE *data = found != NULL ? (const BYTE *) lock(load(q53_instance, found)) : NULL;
        const BITMAPCOREHEADER *core = (const BITMAPCOREHEADER *) data;
        const BYTE *bits;
        DWORD colours;
        int lines;
        HBITMAP made;

        if (data == NULL) {
            continue;
        }
        colours = core->bcBitCount <= 8 ? (DWORD) 1 << core->bcBitCount : 0;
        bits = data + sizeof(BITMAPCOREHEADER) + colours * sizeof(RGBTRIPLE);
        q53_fill(q53_mem, 0, 0, 16, 8, RGB(255, 255, 255));
        q53_arm();
        lines = SetDIBitsToDevice(q53_mem, 0, 0, core->bcWidth, core->bcHeight, 0, 0, 0,
                                  core->bcHeight, bits, (const BITMAPINFO *) data,
                                  DIB_RGB_COLORS);
        probe_start("coredib");
        probe_str("b", q53_core_names[i]);
        probe_s32("lines", lines);
        q53_error();
        probe_end();
        probe_px_dc(q53_core_names[i], q53_mem, 0, 0, 16, 8);

        if (create_dib == NULL) {
            q53_missing("coremake", "CreateDIBitmap");
            continue;
        }
        q53_arm();
        made = create_dib(q53_screen, (const BITMAPINFOHEADER *) data, CBM_INIT, bits,
                              (const BITMAPINFO *) data, DIB_RGB_COLORS);
        probe_start("coremake");
        probe_str("b", q53_core_names[i]);
        probe_set("h", made);
        q53_error();
        probe_end();
        if (made != NULL) {
            SelectObject(q53_mem, made);
            probe_px_dc(q53_core_names[i], q53_mem, 0, 0, 16, 8);
            SelectObject(q53_mem, canvas);
            DeleteObject(made);
        }
    }
    SelectObject(q53_mem, q53_mem_default);
    DeleteObject(canvas);
}

/* ---- time and process settings ---------------------------------------------------------- */

static void q53_time(void)
{
    Q53GetTimeZone zone_of = (Q53GetTimeZone) q53_k32("GetTimeZoneInformation");
    Q53GetSystemTime system_time = (Q53GetSystemTime) q53_k32("GetSystemTime");
    Q53SetHandleCount handles = (Q53SetHandleCount) q53_k32("SetHandleCount");
    Q53SetFilter filter = (Q53SetFilter) q53_k32("SetUnhandledExceptionFilter");
    Q53SetErrorMode error_mode = (Q53SetErrorMode) q53_k32("SetErrorMode");
    Q53GetCommandLineW command_line = (Q53GetCommandLineW) q53_k32("GetCommandLineW");

    q53_phase("time");
    if (zone_of != NULL) {
        TIME_ZONE_INFORMATION zone;
        DWORD answer;
        DWORD i;

        probe_zero(&zone, sizeof(zone));
        q53_arm();
        answer = zone_of(&zone);
        probe_start("tz");
        probe_u32("r", answer);
        probe_s32("bias", zone.Bias);
        probe_s32("sbias", zone.StandardBias);
        probe_s32("dbias", zone.DaylightBias);
        q53_error();
        probe_end();
        for (i = 0; i < 31 && zone.StandardName[i] != 0; i++) {
            q53_text[i] = (char) zone.StandardName[i];
        }
        q53_text[i] = '\0';
        probe_start("tzname");
        probe_str("std", q53_text);
        probe_u32("smon", zone.StandardDate.wMonth);
        probe_u32("sday", zone.StandardDate.wDay);
        probe_u32("shour", zone.StandardDate.wHour);
        probe_u32("dmon", zone.DaylightDate.wMonth);
        probe_u32("dday", zone.DaylightDate.wDay);
        probe_end();
    } else {
        q53_missing("tz", "GetTimeZoneInformation");
    }
    if (system_time != NULL) {
        SYSTEMTIME utc;
        SYSTEMTIME local;
        long minutes;

        probe_zero(&utc, sizeof(utc));
        system_time(&utc);
        GetLocalTime(&local);
        minutes = ((long) local.wHour * 60 + local.wMinute) - ((long) utc.wHour * 60 + utc.wMinute);
        probe_start("systime");
        probe_s32("local_minus_utc", minutes);
        probe_u32("dow_ok", (DWORD) (utc.wDayOfWeek < 7));
        probe_u32("ms_ok", (DWORD) (utc.wMilliseconds < 1000));
        probe_end();
    } else {
        q53_missing("systime", "GetSystemTime");
    }
    if (handles != NULL) {
        probe_start("handlecount");
        probe_u32("c20", handles(20));
        probe_u32("c255", handles(255));
        probe_u32("c300", handles(300));
        probe_u32("c0", handles(0));
        probe_end();
    } else {
        q53_missing("handlecount", "SetHandleCount");
    }
    if (filter != NULL) {
        void *first = filter((void *) q53_resource);
        void *second = filter(first);

        probe_start("filter");
        probe_set("first", first);
        probe_u32("ours", (DWORD) (second == (void *) q53_resource));
        probe_end();
    } else {
        q53_missing("filter", "SetUnhandledExceptionFilter");
    }
    if (error_mode != NULL) {
        UINT first = error_mode(SEM_FAILCRITICALERRORS);
        UINT second = error_mode(first);

        probe_start("errmode");
        probe_hex("first", first);
        probe_hex("second", second);
        probe_hex("third", error_mode(first));
        probe_end();
    } else {
        q53_missing("errmode", "SetErrorMode");
    }
    if (command_line != NULL) {
        LPWSTR wide;
        DWORD i;

        q53_arm();
        wide = command_line();
        probe_start("cmdw");
        probe_set("p", wide);
        q53_error();
        if (wide != NULL) {
            for (i = 0; i < 20 && wide[i] != 0; i++) {
                q53_text[i] = wide[i] < 128 ? (char) wide[i] : '?';
            }
            q53_text[i] = '\0';
            probe_str("start", q53_text);
            probe_u32("same", (DWORD) (lstrcmpA(q53_text, "") != 0));
        }
        probe_end();
    } else {
        q53_missing("cmdw", "GetCommandLineW");
    }
}

/* ---- wide calls Windows 95 leaves unimplemented ------------------------------------------- */

static void q53_wstub(void)
{
    Q53CreateFileW create_file = (Q53CreateFileW) q53_k32("CreateFileW");
    Q53GetModuleFileNameW module_name = (Q53GetModuleFileNameW) q53_k32("GetModuleFileNameW");
    Q53LCMapStringW map = (Q53LCMapStringW) q53_k32("LCMapStringW");
    Q53CompareStringW compare = (Q53CompareStringW) q53_k32("CompareStringW");
    Q53GetEnvironmentStringsW environment =
        (Q53GetEnvironmentStringsW) q53_k32("GetEnvironmentStringsW");
    WCHAR other[8];

    q53_phase("wstub");
    q53_wide_from("C:\\W95T\\REV.TXT");
    if (create_file != NULL) {
        HANDLE file;

        q53_arm();
        file = create_file(q53_wide, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        probe_start("wcall");
        probe_str("f", "CreateFileW");
        probe_hex("r", (DWORD) file);
        q53_error();
        probe_end();
        if (file != INVALID_HANDLE_VALUE && file != NULL) {
            CloseHandle(file);
        }
    } else {
        q53_missing("wcall", "CreateFileW");
    }
    if (module_name != NULL) {
        DWORD answer;

        q53_arm();
        answer = module_name(NULL, q53_wide, 64);
        probe_start("wcall");
        probe_str("f", "GetModuleFileNameW");
        probe_u32("r", answer);
        q53_error();
        probe_end();
    } else {
        q53_missing("wcall", "GetModuleFileNameW");
    }
    q53_wide_from("Abc");
    other[0] = 'a';
    other[1] = 'b';
    other[2] = 'c';
    other[3] = 0;
    if (map != NULL) {
        int answer;

        q53_arm();
        answer = map(0x409, LCMAP_UPPERCASE, q53_wide, -1, other, 4);
        probe_start("wcall");
        probe_str("f", "LCMapStringW");
        probe_s32("r", answer);
        q53_error();
        probe_end();
    } else {
        q53_missing("wcall", "LCMapStringW");
    }
    if (compare != NULL) {
        int answer;

        q53_arm();
        answer = compare(0x409, 0, q53_wide, -1, other, -1);
        probe_start("wcall");
        probe_str("f", "CompareStringW");
        probe_s32("r", answer);
        q53_error();
        probe_end();
    } else {
        q53_missing("wcall", "CompareStringW");
    }
    if (environment != NULL) {
        LPWSTR answer;

        q53_arm();
        answer = environment();
        probe_start("wcall");
        probe_str("f", "GetEnvStringsW");
        probe_set("r", answer);
        q53_error();
        probe_end();
    } else {
        q53_missing("wcall", "GetEnvironmentStringsW");
    }
}

/* ---- character types and case mapping --------------------------------------------------- */

static void q53_nls(void)
{
    Q53GetStringTypeA string_type = (Q53GetStringTypeA) q53_k32("GetStringTypeA");
    Q53LCMapStringA map = (Q53LCMapStringA) q53_k32("LCMapStringA");
    Q53IsValidCodePage valid_page = (Q53IsValidCodePage) q53_k32("IsValidCodePage");
    Q53IsValidLocale valid_locale = (Q53IsValidLocale) q53_k32("IsValidLocale");
    Q53GetUserDefaultLCID user_lcid = (Q53GetUserDefaultLCID) q53_k32("GetUserDefaultLCID");
    static const DWORD kinds[3] = {CT_CTYPE1, CT_CTYPE2, CT_CTYPE3};
    static const char *const kind_names[3] = {"c1", "c2", "c3"};
    static const UINT pages[6] = {1252, 437, 850, 932, 65001, 0};
    static const LCID locales[4] = {0x409, 0x407, 0x411, 0x1234};
    DWORD i;
    DWORD k;

    q53_phase("nls");
    if (string_type != NULL) {
        for (k = 0; k < 3; k++) {
            BOOL answer;
            DWORD crc;

            for (i = 0; i < 255; i++) {
                q53_text[i] = (char) (i + 1);
            }
            probe_zero(q53_types, sizeof(q53_types));
            q53_arm();
            answer = string_type(0x409, kinds[k], q53_text, 255, q53_types);
            crc = probe_crc32(0, q53_types, sizeof(q53_types));
            probe_start("ctype");
            probe_str("k", kind_names[k]);
            probe_u32("r", (DWORD) answer);
            probe_hex("crc", crc);
            probe_hex("A", q53_types['A' - 1]);
            probe_hex("a", q53_types['a' - 1]);
            probe_hex("sp", q53_types[' ' - 1]);
            probe_hex("e9", q53_types[0xE9 - 1]);
            q53_error();
            probe_end();
            /* Every value once, by byte, six to a line (the values print as 8 digits). */
            for (i = 0; i < 255; i += 6) {
                DWORD j;

                probe_start("ctrow");
                probe_str("k", kind_names[k]);
                probe_u32("from", i + 1);
                for (j = 0; j < 6 && i + j < 255; j++) {
                    q53_field[0] = (char) ('0' + j);
                    q53_field[1] = '\0';
                    probe_hex(q53_field, q53_types[i + j]);
                }
                probe_end();
            }
        }
    } else {
        q53_missing("ctype", "GetStringTypeA");
    }
    if (map != NULL) {
        static const DWORD flags[4] = {LCMAP_UPPERCASE, LCMAP_LOWERCASE, LCMAP_SORTKEY,
                                       LCMAP_UPPERCASE | LCMAP_LOWERCASE};
        static const char *const flag_names[4] = {"upper", "lower", "sortkey", "both"};

        for (k = 0; k < 4; k++) {
            int need;
            int answer;
            char out[64];

            q53_arm();
            need = map(0x409, flags[k], "Ab\xE9z", -1, NULL, 0);
            probe_zero(out, sizeof(out));
            answer = map(0x409, flags[k], "Ab\xE9z", -1, out, sizeof(out));
            probe_start("lcmap");
            probe_str("f", flag_names[k]);
            probe_s32("need", need);
            probe_s32("r", answer);
            q53_hex_text("out", out, answer > 0 ? (DWORD) answer : 0);
            q53_error();
            probe_end();
        }
        probe_zero(q53_text, 8);
        q53_arm();
        probe_start("lcmap");
        probe_str("f", "short");
        probe_s32("r", map(0x409, LCMAP_UPPERCASE, "abcdef", -1, q53_text, 3));
        q53_error();
        probe_end();
    } else {
        q53_missing("lcmap", "LCMapStringA");
    }
    if (valid_page != NULL) {
        probe_start("cpvalid");
        for (i = 0; i < 6; i++) {
            probe_u32(q53_key('p', pages[i]), (DWORD) valid_page(pages[i]));
        }
        probe_end();
    } else {
        q53_missing("cpvalid", "IsValidCodePage");
    }
    if (valid_locale != NULL) {
        probe_start("lcvalid");
        for (i = 0; i < 4; i++) {
            probe_u32(q53_key('l', locales[i]), (DWORD) valid_locale(locales[i], LCID_INSTALLED));
        }
        probe_end();
        probe_start("lcsupp");
        for (i = 0; i < 4; i++) {
            probe_u32(q53_key('l', locales[i]), (DWORD) valid_locale(locales[i], LCID_SUPPORTED));
        }
        probe_end();
    } else {
        q53_missing("lcvalid", "IsValidLocale");
    }
    if (user_lcid != NULL) {
        probe_start("lcid");
        probe_hex("user", user_lcid());
        probe_end();
    } else {
        q53_missing("lcid", "GetUserDefaultLCID");
    }
}

/* ---- pseudo-handles, heap and pointer checks -------------------------------------------- */

static void q53_handles(void)
{
    Q53GetCurrent current_process = (Q53GetCurrent) q53_k32("GetCurrentProcess");
    Q53GetCurrent current_thread = (Q53GetCurrent) q53_k32("GetCurrentThread");
    Q53DuplicateHandle duplicate = (Q53DuplicateHandle) q53_k32("DuplicateHandle");
    Q53HeapValidate validate = (Q53HeapValidate) q53_k32("HeapValidate");
    Q53HeapCompact compact = (Q53HeapCompact) q53_k32("HeapCompact");
    Q53OutputDebugString debug_string = (Q53OutputDebugString) q53_k32("OutputDebugStringA");
    Q53IsBadCodePtr bad_code = (Q53IsBadCodePtr) q53_k32("IsBadCodePtr");

    q53_phase("handles");
    if (current_process != NULL && current_thread != NULL) {
        HANDLE process = current_process();
        HANDLE thread = current_thread();

        probe_start("pseudo");
        probe_hex("process", (DWORD) process);
        probe_hex("thread", (DWORD) thread);
        q53_arm();
        probe_u32("close_p", (DWORD) CloseHandle(process));
        q53_error();
        probe_end();
        if (duplicate != NULL) {
            HANDLE real_process = NULL;
            HANDLE real_thread = NULL;
            BOOL answer;
            DWORD code = 0;

            q53_arm();
            answer = duplicate(process, process, process, &real_process, 0, FALSE,
                               DUPLICATE_SAME_ACCESS);
            probe_start("dup");
            probe_str("of", "process");
            probe_u32("r", (DWORD) answer);
            probe_u32("pseudo", (DWORD) (real_process == process));
            probe_u32("null", (DWORD) (real_process == NULL));
            q53_error();
            probe_end();
            q53_arm();
            answer = duplicate(process, thread, process, &real_thread, 0, FALSE,
                               DUPLICATE_SAME_ACCESS);
            probe_start("dup");
            probe_str("of", "thread");
            probe_u32("r", (DWORD) answer);
            probe_u32("pseudo", (DWORD) (real_thread == thread));
            q53_error();
            if (real_thread != NULL && answer) {
                q53_arm();
                probe_u32("exitcode", (DWORD) GetExitCodeThread(real_thread, &code));
                probe_hex("code", code);
                probe_u32("close", (DWORD) CloseHandle(real_thread));
            }
            probe_end();
            if (real_process != NULL && answer) {
                CloseHandle(real_process);
            }
            q53_arm();
            answer = duplicate(process, (HANDLE) 0x7777, process, &real_thread, 0, FALSE,
                               DUPLICATE_SAME_ACCESS);
            probe_start("dup");
            probe_str("of", "bad");
            probe_u32("r", (DWORD) answer);
            q53_error();
            probe_end();
        } else {
            q53_missing("dup", "DuplicateHandle");
        }
    } else {
        q53_missing("pseudo", "GetCurrentProcess");
    }
    if (validate != NULL) {
        HANDLE heap = GetProcessHeap();
        void *block = HeapAlloc(heap, 0, 40);

        probe_start("heapv");
        q53_arm();
        probe_u32("whole", (DWORD) validate(heap, 0, NULL));
        probe_u32("block", (DWORD) validate(heap, 0, block));
        q53_error();
        probe_end();
        HeapFree(heap, 0, block);
    } else {
        q53_missing("heapv", "HeapValidate");
    }
    if (compact != NULL) {
        q53_arm();
        probe_start("heapc");
        probe_u32("r", compact(GetProcessHeap(), 0));
        q53_error();
        probe_end();
    } else {
        q53_missing("heapc", "HeapCompact");
    }
    if (debug_string != NULL) {
        q53_arm();
        debug_string("Q53GAME\r\n");
        probe_start("dbgstr");
        q53_error();
        probe_end();
    } else {
        q53_missing("dbgstr", "OutputDebugStringA");
    }
    if (bad_code != NULL) {
        probe_start("badcode");
        probe_u32("code", (DWORD) bad_code((FARPROC) (DWORD) q53_dda_point));
        probe_u32("data", (DWORD) bad_code((FARPROC) (void *) q53_text));
        probe_u32("null", (DWORD) bad_code(NULL));
        probe_u32("high", (DWORD) bad_code((FARPROC) 0xBFF70000));
        probe_u32("hole", (DWORD) bad_code((FARPROC) 0x7F000000));
        probe_end();
    } else {
        q53_missing("badcode", "IsBadCodePtr");
    }
}

/* ---- information contexts and DC origins ----------------------------------------------- */

static void q53_origin(Q53GetDCOrgEx origin_of, const char *kind, HDC dc)
{
    POINT origin;
    BOOL answer;

    origin.x = -999;
    origin.y = -999;
    q53_arm();
    answer = origin_of(dc, &origin);
    probe_start("dcorg");
    probe_str("dc", kind);
    probe_u32("r", (DWORD) answer);
    probe_point("at", origin.x, origin.y);
    q53_error();
    probe_end();
}

static void q53_dc(void)
{
    Q53CreateIC create_ic = (Q53CreateIC) q53_proc_of("GDI32.DLL", "CreateICA");
    Q53GetDCOrgEx origin_of = (Q53GetDCOrgEx) q53_proc_of("GDI32.DLL", "GetDCOrgEx");
    static const int caps[12] = {DRIVERVERSION, TECHNOLOGY, HORZSIZE, VERTSIZE,
                                 HORZRES,       VERTRES,    BITSPIXEL, PLANES,
                                 NUMCOLORS,     RASTERCAPS, LOGPIXELSX, SIZEPALETTE};
    HDC ic = NULL;
    DWORD i;

    q53_phase("dc");
    if (create_ic != NULL) {
        q53_arm();
        ic = create_ic("DISPLAY", NULL, NULL, NULL);
        probe_start("ic");
        probe_set("h", ic);
        q53_error();
        if (ic != NULL) {
            probe_u32("type", GetObjectType(ic));
            probe_u32("same_dc", (DWORD) (GetObjectType(q53_screen) == GetObjectType(ic)));
        }
        probe_end();
        if (ic != NULL) {
            for (i = 0; i < 12; i++) {
                probe_start("iccap");
                probe_u32("i", (DWORD) caps[i]);
                probe_s32("ic", GetDeviceCaps(ic, caps[i]));
                probe_u32("same", (DWORD) (GetDeviceCaps(ic, caps[i]) ==
                                           GetDeviceCaps(q53_screen, caps[i])));
                probe_end();
            }
            probe_start("icdraw");
            q53_arm();
            probe_u32("rect", (DWORD) Rectangle(ic, 0, 0, 10, 10));
            q53_error();
            probe_hex("pixel", GetPixel(ic, 1, 1));
            probe_set("font", SelectObject(ic, GetStockObject(ANSI_VAR_FONT)));
            probe_end();
        }
        {
            HDC other = create_ic("DISPLAY", "DISPLAY", NULL, NULL);

            probe_start("ic2");
            probe_set("named", other);
            probe_end();
            if (other != NULL) {
                DeleteDC(other);
            }
        }
    } else {
        q53_missing("ic", "CreateICA");
    }
    if (origin_of != NULL) {
        HDC window_dc = GetWindowDC(q53_m);
        HDC client_dc = GetDC(q53_m);

        q53_origin(origin_of, "screen", q53_screen);
        q53_origin(origin_of, "window", window_dc);
        q53_origin(origin_of, "client", client_dc);
        q53_origin(origin_of, "memory", q53_mem);
        if (ic != NULL) {
            q53_origin(origin_of, "ic", ic);
        }
        ReleaseDC(q53_m, client_dc);
        ReleaseDC(q53_m, window_dc);
        MoveWindow(q53_m, 60, 50, 300, 200, TRUE);
        client_dc = GetDC(q53_m);
        q53_origin(origin_of, "moved", client_dc);
        SetViewportOrgEx(client_dc, 5, 7, NULL);
        q53_origin(origin_of, "viewport", client_dc);
        ReleaseDC(q53_m, client_dc);
        MoveWindow(q53_m, 40, 40, 300, 200, TRUE);
        q53_origin(origin_of, "null", NULL);
    } else {
        q53_missing("dcorg", "GetDCOrgEx");
    }
    if (ic != NULL) {
        probe_start("icdel");
        probe_u32("r", (DWORD) DeleteDC(ic));
        probe_end();
    }
}

/* ---- FlashWindow ------------------------------------------------------------------------- */

static void q53_caption(const char *when)
{
    RECT rect;

    GetWindowRect(q53_m, &rect);
    probe_start("caption");
    probe_str("when", when);
    probe_hex("rgb", GetPixel(q53_screen, (int) (rect.right - 90), (int) (rect.top + 8)));
    probe_u32("fg", (DWORD) (GetForegroundWindow() == q53_m));
    probe_u32("active", (DWORD) (GetActiveWindow() == q53_m));
    probe_end();
}

static void q53_flash_once(Q53FlashWindow flash, const char *tag, BOOL invert)
{
    MSG message;
    BOOL answer;

    q53_arm();
    answer = flash(q53_m, invert);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    probe_start("flash");
    probe_str("case", tag);
    probe_u32("r", (DWORD) answer);
    q53_error();
    probe_end();
    q53_caption(tag);
}

static void q53_flash(void)
{
    Q53FlashWindow flash = (Q53FlashWindow) q53_proc_of("USER32.DLL", "FlashWindow");

    q53_phase("flash");
    if (flash == NULL) {
        q53_missing("flash", "FlashWindow");
        return;
    }
    probe_in_front();
    q53_caption("before");
    q53_flash_once(flash, "t1", TRUE);
    q53_flash_once(flash, "t2", TRUE);
    q53_flash_once(flash, "t3", TRUE);
    q53_flash_once(flash, "f1", FALSE);
    q53_flash_once(flash, "f2", FALSE);
    q53_flash_once(flash, "t4", TRUE);
    q53_flash_once(flash, "f3", FALSE);
}

/* ---- LineDDA against LineTo --------------------------------------------------------------- */

static VOID CALLBACK q53_dda_point(int x, int y, LPARAM data)
{
    Q53Points *points = (Q53Points *) data;

    if (points->count < Q53_POINTS) {
        points->x[points->count] = (BYTE) x;
        points->y[points->count] = (BYTE) y;
        points->count++;
    } else {
        points->overflow++;
    }
}

/* Points as two hex digits each, x then y, twelve to a field. */
static void q53_points_out(const char *key, const char *key2, const Q53Points *points)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD i;
    DWORD out = 0;

    for (i = 0; i < points->count && i < 12; i++) {
        q53_field[out++] = digits[points->x[i] & 15];
        q53_field[out++] = digits[points->y[i] & 15];
    }
    q53_field[out] = '\0';
    probe_str(key, out != 0 ? q53_field : "-");
    out = 0;
    for (i = 12; i < points->count; i++) {
        q53_field[out++] = digits[points->x[i] & 15];
        q53_field[out++] = digits[points->y[i] & 15];
    }
    q53_field[out] = '\0';
    if (out != 0) {
        probe_str(key2, q53_field);
    }
}

static void q53_linedda(void)
{
    Q53LineDDA line_dda = (Q53LineDDA) q53_proc_of("GDI32.DLL", "LineDDA");
    HBITMAP canvas = CreateCompatibleBitmap(q53_screen, 16, 16);
    DWORD i;

    q53_phase("linedda");
    SelectObject(q53_mem, canvas);
    SelectObject(q53_mem, GetStockObject(BLACK_PEN));
    for (i = 0; i < Q53_LINES; i++) {
        const Q53Line *line = &q53_lines[i];
        Q53Points lit;
        long x;
        long y;

        probe_zero(&lit, sizeof(lit));
        q53_fill(q53_mem, 0, 0, 16, 16, RGB(255, 255, 255));
        MoveToEx(q53_mem, line->x1, line->y1, NULL);
        LineTo(q53_mem, line->x2, line->y2);
        for (y = 0; y < 16; y++) {
            for (x = 0; x < 16; x++) {
                if (GetPixel(q53_mem, (int) x, (int) y) == RGB(0, 0, 0) &&
                    lit.count < Q53_POINTS) {
                    lit.x[lit.count] = (BYTE) x;
                    lit.y[lit.count] = (BYTE) y;
                    lit.count++;
                }
            }
        }
        probe_start("lineto");
        probe_str("l", line->name);
        probe_u32("n", lit.count);
        q53_points_out("px", "px2", &lit);
        probe_end();
        if (line_dda == NULL) {
            continue;
        }
        probe_zero(&q53_points, sizeof(q53_points));
        q53_arm();
        probe_start("dda");
        probe_str("l", line->name);
        probe_u32("r", (DWORD) line_dda(line->x1, line->y1, line->x2, line->y2, q53_dda_point,
                                        (LPARAM) &q53_points));
        probe_u32("n", q53_points.count);
        q53_points_out("pt", "pt2", &q53_points);
        q53_error();
        probe_end();
    }
    if (line_dda == NULL) {
        q53_missing("dda", "LineDDA");
    }
    SelectObject(q53_mem, q53_mem_default);
    DeleteObject(canvas);
}

/* ---- MulDiv's extremes -------------------------------------------------------------------- */

static void q53_muldiv(void)
{
    Q53MulDiv mul_div = (Q53MulDiv) q53_k32("MulDiv");
    static const long cases[8][3] = {
        {-2147483647L - 1, 1, 1},  {-2147483647L - 1, 1, -1}, {1, -1, -2},  {-1, -1, -2},
        {-3, 1, 2},                {3, -1, 2},                {-6, 1, 4},    {2147483647L, -1, 1},
    };
    DWORD i;

    q53_phase("muldiv");
    if (mul_div == NULL) {
        q53_missing("muldiv", "MulDiv");
        return;
    }
    for (i = 0; i < 8; i++) {
        probe_start("muldiv");
        probe_s32("a", cases[i][0]);
        probe_s32("b", cases[i][1]);
        probe_s32("c", cases[i][2]);
        probe_s32("r", mul_div((int) cases[i][0], (int) cases[i][1], (int) cases[i][2]));
        probe_end();
    }
}

/* ---- program ---------------------------------------------------------------------- */

static LRESULT CALLBACK q53_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    MSG message;

    probe_no_fault_box();
    probe_begin(Q53_ID);
    probe_in_init(Q53_ID);
    q53_instance = GetModuleHandleA(NULL);
    probe_env("start");

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q53_proc;
    wc.hInstance = q53_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "W95T_Q53";
    RegisterClassA(&wc);
    q53_m = CreateWindowExA(0, "W95T_Q53", "Q53", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, NULL,
                            NULL, q53_instance, NULL);
    probe_name_window(q53_m, "m");
    ShowWindow(q53_m, SW_SHOW);
    UpdateWindow(q53_m);
    probe_in_park();
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }

    q53_screen = GetDC(NULL);
    q53_mem = CreateCompatibleDC(q53_screen);
    q53_mem_default = (HBITMAP) GetCurrentObject(q53_mem, OBJ_BITMAP);

    q53_profile();
    q53_resource();
    q53_corebmp();
    q53_time();
    q53_wstub();
    q53_nls();
    q53_handles();
    q53_dc();
    q53_flash();
    q53_linedda();
    q53_muldiv();

    DeleteDC(q53_mem);
    ReleaseDC(NULL, q53_screen);
    probe_env("end");
    DestroyWindow(q53_m);
    while (GetMessageA(&message, NULL, 0, 0)) {
        DispatchMessageA(&message);
    }
    probe_check(!IsWindow(q53_m), "closed");
    probe_finish();
}
