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
 * The DirectDraw object, with nothing on the screen changed. A console
 * program; one entry, Q106DDRW:
 *
 *   - dll: DDRAW.DLL's exports by name and by ordinal, and its image's base,
 *     size and time stamp, which tell DirectX 3 from later ones; without the
 *     DLL, or when DirectDrawCreate fails, a line says so and the probe ends;
 *   - drivers: DirectDrawEnumerateA's drivers, a callback that stops after
 *     the first, and DirectDrawEnumerateW's answer;
 *   - create: DirectDrawCreate with no GUID, with 1 and 2 in its place, with
 *     the first listed driver's GUID and an unknown GUID, and two objects at
 *     once;
 *   - qi: QueryInterface for IUnknown, IDirectDraw, 2, 4 and 7, a surface,
 *     Direct3D, a palette, a clipper and an ID nothing has, which pointer each
 *     answers; then AddRef and Release in an order whose counts tell a count
 *     per interface from a count per object;
 *   - caps: GetCaps with structures of 0, 0xFC, 0x13C, 0x16C, 0x17C and 0x180
 *     bytes, both filled with a pattern first: how many DWORDs were written
 *     within the size and past it, and every DWORD of an accepted size; one
 *     structure of two only; IDirectDraw2::GetAvailableVidMem for eight kinds
 *     of memory;
 *   - modes: GetDisplayMode with three sizes, EnumDisplayModes' whole list,
 *     and the list filtered by size, depth and refresh rate, with three
 *     flags, a wrong size and a callback that stops at once;
 *   - level: SetCooperativeLevel at DDSCL_NORMAL with no window, the
 *     desktop's, a hidden window of its own, something that is no window and
 *     other flags beside it, and whether the window's procedure changed
 *     (exclusive mode is Q106FULL's);
 *   - misc: GetFourCCCodes, GetMonitorFrequency, Initialize, Compact,
 *     GetGDISurface, FlipToGDISurface and RestoreDisplayMode with no primary,
 *     WaitForVerticalBlank's refused flags, DllCanUnloadNow while objects
 *     live and after they are gone;
 *   - kids: the calls that might fault, a NULL where a pointer belongs, an
 *     object already released or an outer object, each in a child of its own:
 *     the child's lines and its exit code;
 *   - vblank: last, GetScanLine, GetVerticalBlankStatus sampled for 100 ms
 *     and WaitForVerticalBlank's time, on "tim" lines a hold masks.
 *
 * Every answer is printed in hex. The interfaces are called through Q106DX.H.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include <mmsystem.h>
#include "Q106DX.H"

#define Q106D_ID "Q106DDRW"
#define Q106D_DRIVERS 4
#define Q106D_PATTERN 0xEEEE0000UL
#define Q106D_MARKER 0x51065106UL
#define Q106D_KIDS 12
#define Q106D_KID_WAIT_MS 3000UL
#define Q106D_HELD 12

typedef struct Q106DIid {
    const char *name;
    Q106Guid iid;
} Q106DIid;

typedef struct Q106DFilter {
    const char *name;
    DWORD flags;
    DWORD fields;
    DWORD size;
    DWORD width;
    DWORD height;
    DWORD bits;
    DWORD refresh;
} Q106DFilter;

static const Q106DIid q106d_iids[] = {
    {"unknown", Q106_IID_UNKNOWN}, {"dd", Q106_IID_DD},           {"dd2", Q106_IID_DD2},
    {"dd4", Q106_IID_DD4},         {"dd7", Q106_IID_DD7},         {"surface", Q106_IID_SURFACE},
    {"d3d", Q106_IID_D3D},         {"palette", Q106_IID_PALETTE}, {"clipper", Q106_IID_CLIPPER},
    {"madeup", Q106_IID_MADE_UP}};
static const Q106Guid q106d_iid_unknown = Q106_IID_UNKNOWN;
static const Q106Guid q106d_iid_dd2 = Q106_IID_DD2;
static Q106Guid q106d_unknown_driver = Q106_IID_MADE_UP;

static const char *const q106d_exports[] = {
    "DirectDrawCreate",      "DirectDrawCreateClipper", "DirectDrawEnumerateA",
    "DirectDrawEnumerateW",  "DllCanUnloadNow",         "DllGetClassObject",
    "DirectDrawEnumerateExA", "DirectDrawEnumerateExW", "DirectDrawCreateEx",
    "DSoundHelp",            "AcquireDDThreadLock",     "ReleaseDDThreadLock",
    "D3DParseUnknownCommand", "GetSurfaceFromDC",       "DDInternalLock"};

static const DWORD q106d_cap_sizes[] = {0, 0xFC, 0x13C, 0x16C, 0x17C, 0x180};

static const DWORD q106d_memories[] = {
    0,
    Q106_DDSCAPS_VIDEOMEMORY,
    Q106_DDSCAPS_VIDEOMEMORY | Q106_DDSCAPS_LOCALVIDMEM,
    Q106_DDSCAPS_OFFSCREENPLAIN,
    Q106_DDSCAPS_TEXTURE,
    Q106_DDSCAPS_SYSTEMMEMORY,
    Q106_DDSCAPS_PRIMARYSURFACE,
    Q106_DDSCAPS_VIDEOMEMORY | Q106_DDSCAPS_3DDEVICE | Q106_DDSCAPS_OFFSCREENPLAIN};

static const Q106DFilter q106d_filters[] = {
    {"w640", 0, Q106_DDSD_WIDTH, Q106_SD_BYTES, 640, 0, 0, 0},
    {"h600", 0, Q106_DDSD_HEIGHT, Q106_SD_BYTES, 0, 600, 0, 0},
    {"wh800", 0, Q106_DDSD_WIDTH | Q106_DDSD_HEIGHT, Q106_SD_BYTES, 800, 600, 0, 0},
    {"b16", 0, Q106_DDSD_PIXELFORMAT, Q106_SD_BYTES, 0, 0, 16, 0},
    {"b8", 0, Q106_DDSD_PIXELFORMAT, Q106_SD_BYTES, 0, 0, 8, 0},
    {"b24", 0, Q106_DDSD_PIXELFORMAT, Q106_SD_BYTES, 0, 0, 24, 0},
    {"rr0", 0, Q106_DDSD_REFRESHRATE, Q106_SD_BYTES, 0, 0, 0, 0},
    {"rr60", 0, Q106_DDSD_REFRESHRATE, Q106_SD_BYTES, 0, 0, 0, 60},
    {"empty", 0, 0, Q106_SD_BYTES, 0, 0, 0, 0},
    {"size0", 0, Q106_DDSD_WIDTH, 0, 640, 0, 0, 0},
    {"size7c", 0, Q106_DDSD_WIDTH, 0x7C, 640, 0, 0, 0},
    {"fl1", 1, 0, 0, 0, 0, 0, 0},
    {"fl2", 2, 0, 0, 0, 0, 0, 0},
    {"fl80", 0x80, 0, 0, 0, 0, 0, 0}};

static const char *const q106d_kid_names[Q106D_KIDS] = {
    "create-null", "qi-null-iid", "qi-null-out", "enum-null", "drivers-null", "caps-null",
    "mode-null",   "fourcc-null", "after-free",  "free-twice", "vidmem-null", "create-outer"};

static HMODULE q106d_dll;
static Q106DDCreate q106d_create;
static Q106DDEnumerate q106d_enum_a;
static Q106DDEnumerate q106d_enum_w;
static Q106CanUnload q106d_can_unload;
static Q106Guid q106d_drivers[Q106D_DRIVERS];
static DWORD q106d_driver_count;
static DWORD q106d_callbacks;
static DWORD q106d_stop_after;
static int q106d_recording;
static DWORD q106d_modes;
static DWORD q106d_mode_stop;
static int q106d_mode_print;
static DWORD q106d_mode_crc;
static DWORD q106d_mode_first[3];
static DWORD q106d_drv[Q106_CAPS_DWORDS];
static DWORD q106d_hel[Q106_CAPS_DWORDS];
static DWORD q106d_desc[Q106_SD_DWORDS];
static DWORD q106d_filter[Q106_SD_DWORDS + 4];
static void *q106d_held[Q106D_HELD];
static HWND q106d_window;

static void q106d_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q106d_answer(const char *tag, const char *name, long answer)
{
    probe_start(tag);
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_end();
}

/* "|<key>=" and the hex digits of two DWORDs, joined by a dot. */
static void q106d_pair(const char *key, DWORD first, DWORD second)
{
    char text[20];
    DWORD length = probe_format_hex(text, 0, first);

    text[length] = '.';
    probe_format_hex(text, length + 1, second);
    probe_str(key, text);
}

static DWORD q106d_bytes(const BYTE *bytes)
{
    return ((DWORD) bytes[0] << 24) | ((DWORD) bytes[1] << 16) | ((DWORD) bytes[2] << 8) |
           bytes[3];
}

static void q106d_guid(const Q106Guid *guid)
{
    probe_hex("g1", guid->data1);
    probe_hex("g2", ((DWORD) guid->data2 << 16) | guid->data3);
    probe_hex("g3", q106d_bytes(guid->data4));
    probe_hex("g4", q106d_bytes(guid->data4 + 4));
}

static void q106d_copy_guid(Q106Guid *to, const Q106Guid *from)
{
    DWORD index;

    to->data1 = from->data1;
    to->data2 = from->data2;
    to->data3 = from->data3;
    for (index = 0; index < 8; index++) {
        to->data4[index] = from->data4[index];
    }
}

/* A text the system handed over: its length, its CRC and its first 24 characters. */
static void q106d_text(const char *tag, DWORD index, const char *text)
{
    probe_start(tag);
    probe_u32("i", index);
    if (text == NULL) {
        probe_str("s", "null");
    } else {
        DWORD length = (DWORD) lstrlenA(text);

        probe_u32("n", length);
        probe_hex("c", probe_crc32(0, text, length));
        probe_str("s", text);
    }
    probe_end();
}

/* DWORDs [0, size / 4) of a structure, eight a line. */
static void q106d_dump(const char *tag, const char *which, const DWORD *words, DWORD size)
{
    static const char *const keys[4] = {"a", "b", "c", "d"};
    DWORD count = size / 4;
    DWORD index;

    for (index = 0; index < count; index += 8) {
        DWORD k;

        probe_start(tag);
        probe_str("b", which);
        probe_u32("o", index * 4);
        for (k = 0; k < 8 && index + k < count; k += 2) {
            if (index + k + 1 < count) {
                q106d_pair(keys[k / 2], words[index + k], words[index + k + 1]);
            } else {
                probe_hex(keys[k / 2], words[index + k]);
            }
        }
        probe_end();
    }
}

static void q106d_hold(void *object)
{
    DWORD index;

    for (index = 0; index < Q106D_HELD; index++) {
        if (q106d_held[index] == NULL) {
            q106d_held[index] = object;
            return;
        }
    }
    probe_check(0, "held");
}

static void q106d_release_held(void)
{
    DWORD index;

    for (index = Q106D_HELD; index > 0; index--) {
        if (q106d_held[index - 1] != NULL) {
            probe_start("unheld");
            probe_u32("i", index - 1);
            probe_hex("n", (DWORD) Q106_RELEASE(q106d_held[index - 1]));
            probe_end();
            q106d_held[index - 1] = NULL;
        }
    }
}

static LRESULT CALLBACK q106d_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q106d_make_window(void)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q106d_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "Q106D";
    RegisterClassA(&wc);
    q106d_window = CreateWindowExA(0, "Q106D", "Q106D", WS_OVERLAPPEDWINDOW, 10, 10, 200, 100,
                                   NULL, NULL, wc.hInstance, NULL);
}

static BOOL WINAPI q106d_driver(Q106Guid *guid, LPSTR description, LPSTR name, void *context)
{
    DWORD index = q106d_callbacks;

    q106d_callbacks++;
    probe_start("drv");
    probe_u32("i", index);
    probe_u32("ctx", (DWORD) (context == (void *) &q106d_callbacks));
    probe_u32("hasg", (DWORD) (guid != NULL));
    if (guid != NULL) {
        q106d_guid(guid);
        if (q106d_recording && q106d_driver_count < Q106D_DRIVERS) {
            q106d_copy_guid(&q106d_drivers[q106d_driver_count], guid);
            q106d_driver_count++;
        }
    }
    probe_end();
    q106d_text("drvd", index, description);
    q106d_text("drvn", index, name);
    return q106d_callbacks < q106d_stop_after ? TRUE : FALSE;
}

/* DirectDrawEnumerateW's strings are wide: only the calls are counted. */
static BOOL WINAPI q106d_driver_w(Q106Guid *guid, LPSTR description, LPSTR name, void *context)
{
    (void) guid;
    (void) description;
    (void) name;
    (void) context;
    q106d_callbacks++;
    return TRUE;
}

static long WINAPI q106d_mode(DWORD *desc, void *context)
{
    DWORD index = q106d_modes;
    DWORD key[4];

    (void) context;
    q106d_modes++;
    key[0] = desc[Q106_SD_WIDTH];
    key[1] = desc[Q106_SD_HEIGHT];
    key[2] = desc[Q106_SD_PF + Q106_PF_BITS];
    key[3] = desc[Q106_SD_REFRESH];
    q106d_mode_crc = probe_crc32(q106d_mode_crc, key, sizeof(key));
    if (index == 0) {
        q106d_mode_first[0] = key[0];
        q106d_mode_first[1] = key[1];
        q106d_mode_first[2] = key[2];
    }
    if (q106d_mode_print) {
        probe_start("mode");
        probe_u32("i", index);
        probe_hex("sz", desc[Q106_SD_SIZE]);
        probe_hex("fl", desc[Q106_SD_FLAGS]);
        probe_u32("w", desc[Q106_SD_WIDTH]);
        probe_u32("h", desc[Q106_SD_HEIGHT]);
        probe_s32("pi", (long) desc[Q106_SD_PITCH]);
        probe_u32("rr", desc[Q106_SD_REFRESH]);
        probe_hex("caps", desc[Q106_SD_CAPS]);
        probe_end();
        probe_start("modepf");
        probe_u32("i", index);
        probe_hex("pfl", desc[Q106_SD_PF + Q106_PF_FLAGS]);
        probe_u32("bits", desc[Q106_SD_PF + Q106_PF_BITS]);
        probe_hex("r", desc[Q106_SD_PF + Q106_PF_R]);
        probe_hex("g", desc[Q106_SD_PF + Q106_PF_G]);
        probe_hex("b", desc[Q106_SD_PF + Q106_PF_B]);
        probe_hex("a", desc[Q106_SD_PF + Q106_PF_A]);
        probe_end();
    }
    return q106d_modes < q106d_mode_stop ? Q106_DDENUMRET_OK : Q106_DDENUMRET_CANCEL;
}

static void *q106d_new(void)
{
    void *object = NULL;
    long answer = q106d_create(NULL, &object, NULL);

    if (answer != 0) {
        q106d_answer("newfail", "create", answer);
        return NULL;
    }
    return object;
}

static void q106d_dll_phase(void)
{
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *) q106d_dll;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *) ((const BYTE *) dos + dos->e_lfanew);
    DWORD masks[2];
    DWORD index;

    q106d_phase("dll");
    probe_start("image");
    probe_hex("base", (DWORD) q106d_dll);
    probe_hex("size", nt->OptionalHeader.SizeOfImage);
    probe_hex("stamp", nt->FileHeader.TimeDateStamp);
    probe_hex("sum", nt->OptionalHeader.CheckSum);
    probe_end();
    for (index = 0; index < sizeof(q106d_exports) / sizeof(q106d_exports[0]); index++) {
        probe_start("exp");
        probe_str("n", q106d_exports[index]);
        probe_u32("at", (DWORD) (GetProcAddress(q106d_dll, q106d_exports[index]) != NULL));
        probe_end();
    }
    masks[0] = 0;
    masks[1] = 0;
    for (index = 1; index <= 64; index++) {
        if (GetProcAddress(q106d_dll, (LPCSTR) MAKEINTRESOURCE(index)) != NULL) {
            masks[(index - 1) / 32] |= 1UL << ((index - 1) % 32);
        }
    }
    probe_start("ords");
    probe_hex("o1", masks[0]);
    probe_hex("o33", masks[1]);
    probe_end();
}

static void q106d_drivers_phase(void)
{
    long answer;

    q106d_phase("drivers");
    q106d_callbacks = 0;
    q106d_stop_after = 100;
    q106d_recording = 1;
    answer = q106d_enum_a(q106d_driver, &q106d_callbacks);
    q106d_recording = 0;
    probe_start("enum");
    probe_str("c", "all");
    probe_hex("r", (DWORD) answer);
    probe_u32("n", q106d_callbacks);
    probe_end();
    q106d_callbacks = 0;
    q106d_stop_after = 1;
    answer = q106d_enum_a(q106d_driver, &q106d_callbacks);
    probe_start("enum");
    probe_str("c", "stop1");
    probe_hex("r", (DWORD) answer);
    probe_u32("n", q106d_callbacks);
    probe_end();
    q106d_callbacks = 0;
    answer = q106d_enum_w != NULL ? q106d_enum_w(q106d_driver_w, NULL) : -1;
    probe_start("enum");
    probe_str("c", "wide");
    probe_hex("r", (DWORD) answer);
    probe_u32("n", q106d_callbacks);
    probe_end();
}

static void q106d_try_create(const char *name, Q106Guid *guid, void *outer)
{
    void *object = (void *) Q106D_MARKER;
    long answer = q106d_create(guid, &object, outer);

    probe_start("create");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_u32("kept", (DWORD) (object == (void *) Q106D_MARKER));
    probe_set("o", object);
    probe_end();
    if (answer == 0 && object != NULL && object != (void *) Q106D_MARKER) {
        probe_start("createrel");
        probe_str("c", name);
        probe_hex("n", (DWORD) Q106_RELEASE(object));
        probe_end();
    }
}

static void q106d_create_phase(void)
{
    void *first = NULL;
    void *second = NULL;
    long one;
    long two;

    q106d_phase("create");
    q106d_try_create("null", NULL, NULL);
    q106d_try_create("one", (Q106Guid *) 1, NULL);
    q106d_try_create("two", (Q106Guid *) 2, NULL);
    if (q106d_driver_count > 0) {
        q106d_try_create("listed", &q106d_drivers[0], NULL);
    }
    q106d_try_create("unknown", &q106d_unknown_driver, NULL);
    one = q106d_create(NULL, &first, NULL);
    two = q106d_create(NULL, &second, NULL);
    probe_start("two");
    probe_hex("r1", (DWORD) one);
    probe_hex("r2", (DWORD) two);
    probe_u32("same", (DWORD) (first == second));
    if (second != NULL) {
        probe_hex("n2", (DWORD) Q106_RELEASE(second));
    }
    if (first != NULL) {
        probe_hex("n1", (DWORD) Q106_RELEASE(first));
    }
    probe_end();
}

static void q106d_qi_phase(void)
{
    void *dd = q106d_new();
    void *answers[sizeof(q106d_iids) / sizeof(q106d_iids[0])];
    DWORD index;

    q106d_phase("qi");
    if (dd == NULL) {
        return;
    }
    for (index = 0; index < sizeof(q106d_iids) / sizeof(q106d_iids[0]); index++) {
        void *out = (void *) Q106D_MARKER;
        long answer = Q106_QI(dd, &q106d_iids[index].iid, &out);
        long earlier = -1;
        DWORD k;

        answers[index] = NULL;
        for (k = 0; k < index; k++) {
            if (answers[k] != NULL && answers[k] == out) {
                earlier = (long) k;
                break;
            }
        }
        probe_start("qi");
        probe_str("c", q106d_iids[index].name);
        probe_hex("r", (DWORD) answer);
        probe_u32("kept", (DWORD) (out == (void *) Q106D_MARKER));
        probe_set("o", out);
        probe_u32("self", (DWORD) (out == dd));
        probe_s32("as", earlier);
        if (answer == 0 && out != NULL && out != (void *) Q106D_MARKER) {
            answers[index] = out;
            probe_hex("add", (DWORD) Q106_ADDREF(out));
            probe_hex("rel", (DWORD) Q106_RELEASE(out));
            q106d_hold(out);
        }
        probe_end();
    }
    q106d_release_held();
    probe_start("qiend");
    probe_hex("n", (DWORD) Q106_RELEASE(dd));
    probe_end();
}

static void q106d_count(const char *step, long value)
{
    probe_start("cnt");
    probe_str("s", step);
    probe_hex("r", (DWORD) value);
    probe_end();
}

/*
 * Counted per interface, IDirectDraw2's AddRef answers 2 and the object's own
 * AddRef 2 again; counted per object, 3 and 3. Releasing IDirectDraw2 last
 * answers 0 or 1 the same way.
 */
static void q106d_count_phase(void)
{
    void *dd = q106d_new();
    void *dd2 = NULL;
    void *unknown = NULL;

    q106d_phase("count");
    if (dd == NULL) {
        return;
    }
    q106d_count("add", Q106_ADDREF(dd));
    q106d_count("rel", Q106_RELEASE(dd));
    q106d_count("qi2", Q106_QI(dd, &q106d_iid_dd2, &dd2));
    if (dd2 != NULL) {
        q106d_count("add2", Q106_ADDREF(dd2));
        q106d_count("rel2", Q106_RELEASE(dd2));
    }
    q106d_count("add1", Q106_ADDREF(dd));
    q106d_count("rel1", Q106_RELEASE(dd));
    q106d_count("qiu", Q106_QI(dd, &q106d_iid_unknown, &unknown));
    if (unknown != NULL) {
        q106d_count("uself", unknown == dd);
        q106d_count("addu", Q106_ADDREF(unknown));
        q106d_count("relu", Q106_RELEASE(unknown));
        q106d_count("relqiu", Q106_RELEASE(unknown));
    }
    if (dd2 != NULL) {
        q106d_count("relqi2", Q106_RELEASE(dd2));
    }
    q106d_count("addlast", Q106_ADDREF(dd));
    q106d_count("rellast", Q106_RELEASE(dd));
    q106d_count("free", Q106_RELEASE(dd));
}

static void q106d_fill(DWORD *words, DWORD size)
{
    DWORD index;

    for (index = 0; index < Q106_CAPS_DWORDS; index++) {
        words[index] = Q106D_PATTERN | index;
    }
    words[0] = size;
}

/* How many DWORDs after the size field changed within @p size, and past it. */
static void q106d_changed(const DWORD *words, DWORD size, DWORD *within, DWORD *past)
{
    DWORD index;

    *within = 0;
    *past = 0;
    for (index = 1; index < Q106_CAPS_DWORDS; index++) {
        if (words[index] != (Q106D_PATTERN | index)) {
            if (index < size / 4) {
                (*within)++;
            } else {
                (*past)++;
            }
        }
    }
}

static void q106d_caps_line(const char *name, DWORD size, long answer)
{
    DWORD within;
    DWORD past;

    probe_start("caps");
    probe_str("c", name);
    probe_hex("s", size);
    probe_hex("r", (DWORD) answer);
    q106d_changed(q106d_drv, size, &within, &past);
    probe_u32("dw", within);
    probe_u32("dp", past);
    probe_hex("d0", q106d_drv[0]);
    q106d_changed(q106d_hel, size, &within, &past);
    probe_u32("hw", within);
    probe_u32("hp", past);
    probe_hex("h0", q106d_hel[0]);
    probe_end();
}

static void q106d_caps_phase(void *dd, void *dd2)
{
    DWORD index;
    long answer;

    q106d_phase("caps");
    for (index = 0; index < sizeof(q106d_cap_sizes) / sizeof(q106d_cap_sizes[0]); index++) {
        DWORD size = q106d_cap_sizes[index];

        q106d_fill(q106d_drv, size);
        q106d_fill(q106d_hel, size);
        answer = Q106_CALL2(dd, Q106_DD_GETCAPS, q106d_drv, q106d_hel);
        q106d_caps_line("both", size, answer);
        if (answer == 0) {
            q106d_dump("capd", "drv", q106d_drv, size);
            q106d_dump("capd", "hel", q106d_hel, size);
        }
    }
    q106d_fill(q106d_drv, 0x13C);
    q106d_fill(q106d_hel, 0x13C);
    answer = Q106_CALL2(dd, Q106_DD_GETCAPS, q106d_drv, NULL);
    q106d_caps_line("drvonly", 0x13C, answer);
    q106d_fill(q106d_drv, 0x13C);
    answer = Q106_CALL2(dd, Q106_DD_GETCAPS, NULL, q106d_hel);
    q106d_caps_line("helonly", 0x13C, answer);
    q106d_fill(q106d_drv, 0x13C);
    q106d_fill(q106d_hel, 0x16C);
    answer = Q106_CALL2(dd, Q106_DD_GETCAPS, q106d_drv, q106d_hel);
    q106d_caps_line("mixed", 0x13C, answer);
    if (dd2 == NULL) {
        return;
    }
    for (index = 0; index < sizeof(q106d_memories) / sizeof(q106d_memories[0]); index++) {
        DWORD caps = q106d_memories[index];
        DWORD total = Q106D_MARKER;
        DWORD free_bytes = Q106D_MARKER;

        answer = Q106_CALL3(dd2, Q106_DD2_GETAVAILABLEVIDMEM, &caps, &total, &free_bytes);
        probe_start("vidmem");
        probe_hex("caps", q106d_memories[index]);
        probe_hex("r", (DWORD) answer);
        probe_hex("total", total);
        probe_hex("free", free_bytes);
        probe_end();
    }
}

static void q106d_desc_lines(const char *tag, const DWORD *desc)
{
    probe_start(tag);
    probe_hex("fl", desc[Q106_SD_FLAGS]);
    probe_u32("w", desc[Q106_SD_WIDTH]);
    probe_u32("h", desc[Q106_SD_HEIGHT]);
    probe_s32("pi", (long) desc[Q106_SD_PITCH]);
    probe_u32("bb", desc[Q106_SD_BACKBUFFERS]);
    probe_u32("rr", desc[Q106_SD_REFRESH]);
    probe_hex("caps", desc[Q106_SD_CAPS]);
    probe_set("surf", (const void *) desc[Q106_SD_SURFACE]);
    probe_end();
    probe_start("descpf");
    probe_hex("pfs", desc[Q106_SD_PF + Q106_PF_SIZE]);
    probe_hex("pfl", desc[Q106_SD_PF + Q106_PF_FLAGS]);
    probe_u32("bits", desc[Q106_SD_PF + Q106_PF_BITS]);
    probe_hex("r", desc[Q106_SD_PF + Q106_PF_R]);
    probe_hex("g", desc[Q106_SD_PF + Q106_PF_G]);
    probe_hex("b", desc[Q106_SD_PF + Q106_PF_B]);
    probe_hex("a", desc[Q106_SD_PF + Q106_PF_A]);
    probe_end();
}

static void q106d_modes_run(void *dd, const Q106DFilter *filter)
{
    void *desc = NULL;
    long answer;

    if (filter->fields != 0 || filter->size != 0) {
        probe_zero(q106d_filter, sizeof(q106d_filter));
        q106d_filter[Q106_SD_SIZE] = filter->size;
        q106d_filter[Q106_SD_FLAGS] = filter->fields;
        q106d_filter[Q106_SD_WIDTH] = filter->width;
        q106d_filter[Q106_SD_HEIGHT] = filter->height;
        q106d_filter[Q106_SD_REFRESH] = filter->refresh;
        q106d_filter[Q106_SD_PF + Q106_PF_SIZE] = Q106_PF_BYTES;
        q106d_filter[Q106_SD_PF + Q106_PF_FLAGS] = Q106_DDPF_RGB;
        q106d_filter[Q106_SD_PF + Q106_PF_BITS] = filter->bits;
        desc = q106d_filter;
    }
    q106d_modes = 0;
    q106d_mode_crc = 0;
    q106d_mode_first[0] = 0;
    q106d_mode_first[1] = 0;
    q106d_mode_first[2] = 0;
    answer = Q106_CALL4(dd, Q106_DD_ENUMDISPLAYMODES, filter->flags, desc, NULL, q106d_mode);
    probe_start("modes");
    probe_str("c", filter->name);
    probe_hex("r", (DWORD) answer);
    probe_u32("n", q106d_modes);
    probe_hex("crc", q106d_mode_crc);
    probe_u32("w", q106d_mode_first[0]);
    probe_u32("h", q106d_mode_first[1]);
    probe_u32("b", q106d_mode_first[2]);
    probe_end();
}

static void q106d_modes_phase(void *dd)
{
    static const DWORD sizes[3] = {Q106_SD_BYTES, 0, 0x7C};
    static const Q106DFilter all = {"all", 0, 0, 0, 0, 0, 0, 0};
    static const Q106DFilter stop = {"stop1", 0, 0, 0, 0, 0, 0, 0};
    DWORD index;

    q106d_phase("modes");
    for (index = 0; index < 3; index++) {
        long answer;

        probe_zero(q106d_desc, sizeof(q106d_desc));
        q106d_desc[Q106_SD_SIZE] = sizes[index];
        answer = Q106_CALL1(dd, Q106_DD_GETDISPLAYMODE, q106d_desc);
        probe_start("gdm");
        probe_hex("s", sizes[index]);
        probe_hex("r", (DWORD) answer);
        probe_end();
        if (answer == 0) {
            q106d_desc_lines("gdmd", q106d_desc);
        }
    }
    q106d_mode_stop = 1000;
    q106d_mode_print = 1;
    q106d_modes_run(dd, &all);
    q106d_mode_print = 0;
    for (index = 0; index < sizeof(q106d_filters) / sizeof(q106d_filters[0]); index++) {
        q106d_modes_run(dd, &q106d_filters[index]);
    }
    q106d_mode_stop = 1;
    q106d_modes_run(dd, &stop);
    q106d_mode_stop = 1000;
}

static void q106d_level(const char *name, HWND window, DWORD flags)
{
    void *dd = q106d_new();
    LONG before;
    long answer;
    long again;

    if (dd == NULL) {
        return;
    }
    before = q106d_window != NULL ? GetWindowLongA(q106d_window, GWL_WNDPROC) : 0;
    answer = Q106_CALL2(dd, Q106_DD_SETCOOPERATIVELEVEL, window, flags);
    again = Q106_CALL2(dd, Q106_DD_SETCOOPERATIVELEVEL, window, Q106_DDSCL_NORMAL);
    probe_start("level");
    probe_str("c", name);
    probe_hex("fl", flags);
    probe_hex("r", (DWORD) answer);
    probe_hex("again", (DWORD) again);
    if (q106d_window != NULL) {
        probe_u32("sub", (DWORD) (GetWindowLongA(q106d_window, GWL_WNDPROC) != before));
    }
    probe_hex("n", (DWORD) Q106_RELEASE(dd));
    if (q106d_window != NULL) {
        probe_u32("subafter", (DWORD) (GetWindowLongA(q106d_window, GWL_WNDPROC) != before));
    }
    probe_end();
}

static void q106d_level_phase(void)
{
    q106d_phase("level");
    q106d_level("null", NULL, Q106_DDSCL_NORMAL);
    q106d_level("desktop", GetDesktopWindow(), Q106_DDSCL_NORMAL);
    q106d_level("own", q106d_window, Q106_DDSCL_NORMAL);
    q106d_level("none", q106d_window, 0);
    q106d_level("nochange", q106d_window, Q106_DDSCL_NORMAL | Q106_DDSCL_NOWINDOWCHANGES);
    q106d_level("reboot", q106d_window, Q106_DDSCL_NORMAL | Q106_DDSCL_ALLOWREBOOT);
    q106d_level("bogusbit", q106d_window, Q106_DDSCL_NORMAL | 0x00001000UL);
    q106d_level("nowindow", (HWND) 0x1234, Q106_DDSCL_NORMAL);
}

static void q106d_misc_phase(void *dd)
{
    static DWORD codes[16];
    DWORD count = Q106D_MARKER;
    DWORD frequency = Q106D_MARKER;
    void *gdi = (void *) Q106D_MARKER;
    long answer;
    DWORD index;

    q106d_phase("misc");
    answer = Q106_CALL2(dd, Q106_DD_SETCOOPERATIVELEVEL, q106d_window, Q106_DDSCL_NORMAL);
    q106d_answer("misc", "normal", answer);
    answer = Q106_CALL2(dd, Q106_DD_GETFOURCCCODES, &count, NULL);
    probe_start("fourcc");
    probe_str("c", "count");
    probe_hex("r", (DWORD) answer);
    probe_hex("n", count);
    probe_end();
    for (index = 0; index < 16; index++) {
        codes[index] = Q106D_PATTERN | index;
    }
    count = 16;
    answer = Q106_CALL2(dd, Q106_DD_GETFOURCCCODES, &count, codes);
    probe_start("fourcc");
    probe_str("c", "codes");
    probe_hex("r", (DWORD) answer);
    probe_hex("n", count);
    q106d_pair("a", codes[0], codes[1]);
    q106d_pair("b", codes[2], codes[3]);
    probe_end();
    answer = Q106_CALL1(dd, Q106_DD_GETMONITORFREQUENCY, &frequency);
    probe_start("monitor");
    probe_hex("r", (DWORD) answer);
    probe_hex("f", frequency);
    probe_end();
    q106d_answer("misc", "initialize", Q106_CALL1(dd, Q106_DD_INITIALIZE, NULL));
    q106d_answer("misc", "compact", Q106_CALL0(dd, Q106_DD_COMPACT));
    answer = Q106_CALL1(dd, Q106_DD_GETGDISURFACE, &gdi);
    probe_start("gdisurf");
    probe_hex("r", (DWORD) answer);
    probe_u32("kept", (DWORD) (gdi == (void *) Q106D_MARKER));
    probe_set("o", gdi);
    probe_end();
    if (answer == 0 && gdi != NULL && gdi != (void *) Q106D_MARKER) {
        q106d_answer("misc", "gdirel", Q106_RELEASE(gdi));
    }
    q106d_answer("misc", "togdi", Q106_CALL0(dd, Q106_DD_FLIPTOGDISURFACE));
    q106d_answer("misc", "restore", Q106_CALL0(dd, Q106_DD_RESTOREDISPLAYMODE));
    q106d_answer("misc", "vbbogus", Q106_CALL2(dd, Q106_DD_WAITFORVERTICALBLANK, 0x100, NULL));
    q106d_answer("misc", "vbevent", Q106_CALL2(dd, Q106_DD_WAITFORVERTICALBLANK, 2, NULL));
    q106d_answer("misc", "unloadnow", q106d_can_unload != NULL ? q106d_can_unload() : -1);
}

static void q106d_kids_phase(void)
{
    DWORD n;

    q106d_phase("kids");
    for (n = 0; n < Q106D_KIDS; n++) {
        char arguments[16];
        PROCESS_INFORMATION process;
        DWORD code = Q106D_MARKER;

        arguments[0] = '/';
        arguments[1] = 'k';
        arguments[2] = 'i';
        arguments[3] = 'd';
        arguments[4] = ' ';
        probe_format_hex(arguments, 5, n);
        if (probe_spawn_self(arguments, &process)) {
            if (WaitForSingleObject(process.hProcess, Q106D_KID_WAIT_MS) == WAIT_TIMEOUT) {
                TerminateProcess(process.hProcess, 0x51060001UL);
                WaitForSingleObject(process.hProcess, 2000);
            }
            GetExitCodeProcess(process.hProcess, &code);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
        probe_start("kidx");
        probe_u32("n", n);
        probe_str("c", q106d_kid_names[n]);
        probe_hex("x", code);
        probe_end();
    }
}

/* One call that might fault, in a child: its line first, then its answer. */
static void q106d_kid(DWORD n)
{
    void *dd = NULL;
    void *dd2 = NULL;
    void *out = NULL;
    DWORD caps = 0;
    DWORD total = 0;
    long answer = -1;

    probe_begin(Q106D_ID);
    probe_no_fault_box();
    if (q106d_create == NULL || n >= Q106D_KIDS) {
        ExitProcess(2);
    }
    if (n != 0 && n != 4 && n != 11) {
        dd = q106d_new();
        if (dd == NULL) {
            ExitProcess(3);
        }
    }
    probe_start("kid");
    probe_u32("n", n);
    probe_str("c", q106d_kid_names[n]);
    probe_end();
    switch (n) {
    case 0:
        answer = q106d_create(NULL, NULL, NULL);
        break;
    case 1:
        answer = Q106_QI(dd, NULL, &out);
        break;
    case 2:
        answer = Q106_QI(dd, &q106d_iid_dd2, NULL);
        break;
    case 3:
        answer = Q106_CALL4(dd, Q106_DD_ENUMDISPLAYMODES, 0, NULL, NULL, NULL);
        break;
    case 4:
        answer = q106d_enum_a(NULL, NULL);
        break;
    case 5:
        answer = Q106_CALL2(dd, Q106_DD_GETCAPS, NULL, NULL);
        break;
    case 6:
        answer = Q106_CALL1(dd, Q106_DD_GETDISPLAYMODE, NULL);
        break;
    case 7:
        answer = Q106_CALL2(dd, Q106_DD_GETFOURCCCODES, NULL, NULL);
        break;
    case 8:
        probe_start("kidfree");
        probe_hex("n", (DWORD) Q106_RELEASE(dd));
        probe_end();
        q106d_fill(q106d_drv, 0x13C);
        q106d_fill(q106d_hel, 0x13C);
        answer = Q106_CALL2(dd, Q106_DD_GETCAPS, q106d_drv, q106d_hel);
        break;
    case 9:
        probe_start("kidfree");
        probe_hex("n", (DWORD) Q106_RELEASE(dd));
        probe_end();
        answer = Q106_RELEASE(dd);
        break;
    case 10:
        if (Q106_QI(dd, &q106d_iid_dd2, &dd2) == 0 && dd2 != NULL) {
            answer = Q106_CALL3(dd2, Q106_DD2_GETAVAILABLEVIDMEM, &caps, &total, NULL);
        }
        break;
    default:
        /* An outer object, which DirectDraw is documented to refuse unread. */
        answer = q106d_create(NULL, &out, (void *) &q106d_window);
        break;
    }
    probe_start("kidr");
    probe_u32("n", n);
    probe_hex("r", (DWORD) answer);
    probe_set("o", out);
    probe_end();
    ExitProcess(0);
}

static void q106d_vblank_phase(void *dd)
{
    DWORD line = Q106D_MARKER;
    DWORD calls = 0;
    DWORD inside = 0;
    BOOL status = FALSE;
    long first;
    DWORD start;
    DWORD index;

    q106d_phase("vblank");
    first = Q106_CALL1(dd, Q106_DD_GETSCANLINE, &line);
    probe_start("scan");
    probe_hex("r", (DWORD) first);
    probe_end();
    probe_start("tim");
    probe_str("c", "scanline");
    probe_hex("v", line);
    probe_end();
    first = Q106_CALL1(dd, Q106_DD_GETVERTICALBLANKSTATUS, &status);
    start = timeGetTime();
    while (timeGetTime() - start < 100) {
        calls++;
        if (Q106_CALL1(dd, Q106_DD_GETVERTICALBLANKSTATUS, &status) == 0 && status) {
            inside++;
        }
    }
    probe_start("vbs");
    probe_hex("r", (DWORD) first);
    probe_end();
    probe_start("tim");
    probe_str("c", "vbstatus");
    probe_u32("calls", calls);
    probe_u32("in", inside);
    probe_end();
    for (index = 0; index < 3; index++) {
        long answer;

        start = timeGetTime();
        answer = Q106_CALL2(dd, Q106_DD_WAITFORVERTICALBLANK, Q106_DDWAITVB_BLOCKBEGIN, NULL);
        probe_start("tim");
        probe_str("c", "waitvb");
        probe_hex("r", (DWORD) answer);
        probe_u32("ms", timeGetTime() - start);
        probe_end();
    }
}

void w95t_entry(void)
{
    void *dd;
    void *dd2 = NULL;
    long answer;

    probe_no_fault_box();
    q106d_dll = LoadLibraryA("DDRAW.DLL");
    if (q106d_dll != NULL) {
        q106d_create = (Q106DDCreate) GetProcAddress(q106d_dll, "DirectDrawCreate");
        q106d_enum_a = (Q106DDEnumerate) GetProcAddress(q106d_dll, "DirectDrawEnumerateA");
        q106d_enum_w = (Q106DDEnumerate) GetProcAddress(q106d_dll, "DirectDrawEnumerateW");
        q106d_can_unload = (Q106CanUnload) GetProcAddress(q106d_dll, "DllCanUnloadNow");
    }
    if (probe_has_argument("/kid")) {
        q106d_kid(probe_argument_hex("/kid"));
    }
    probe_begin(Q106D_ID);
    probe_in_init(Q106D_ID);
    probe_env("start");
    timeBeginPeriod(1);
    if (q106d_dll == NULL || q106d_create == NULL || q106d_enum_a == NULL) {
        probe_start("none");
        probe_str("dll", "DDRAW.DLL");
        probe_set("h", q106d_dll);
        probe_set("create", (const void *) q106d_create);
        probe_set("enum", (const void *) q106d_enum_a);
        probe_hex("e", GetLastError());
        probe_end();
        probe_env("end");
        probe_finish();
    }
    q106d_make_window();
    q106d_dll_phase();
    q106d_drivers_phase();
    dd = NULL;
    answer = q106d_create(NULL, &dd, NULL);
    if (answer != 0 || dd == NULL) {
        q106d_answer("none", "create", answer);
        probe_env("end");
        probe_finish();
    }
    q106d_create_phase();
    q106d_qi_phase();
    q106d_count_phase();
    if (Q106_QI(dd, &q106d_iid_dd2, &dd2) != 0) {
        dd2 = NULL;
    }
    q106d_caps_phase(dd, dd2);
    q106d_modes_phase(dd);
    q106d_level_phase();
    q106d_misc_phase(dd);
    q106d_kids_phase();
    q106d_vblank_phase(dd);
    q106d_phase("end");
    if (dd2 != NULL) {
        q106d_answer("endrel", "dd2", Q106_RELEASE(dd2));
    }
    q106d_answer("endrel", "dd", Q106_RELEASE(dd));
    q106d_answer("misc", "unloadafter", q106d_can_unload != NULL ? q106d_can_unload() : -1);
    DestroyWindow(q106d_window);
    timeEndPeriod(1);
    probe_env("end");
    probe_finish();
}
