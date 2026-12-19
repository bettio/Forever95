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
 * DirectSound's answers that do not depend on time. A console program with a
 * hidden window for the cooperative level; one entry, Q106DSND:
 *
 *   - dll: DSOUND.DLL's exports by name and by ordinal and its image; without
 *     the DLL a line says so and the probe ends;
 *   - devices: DirectSoundEnumerateA's devices, a callback that stops after
 *     the first, DirectSoundEnumerateW's answer;
 *   - create: DirectSoundCreate with no GUID, each listed GUID, an unknown
 *     GUID, and two objects at once; with no device it ends here;
 *   - qi: QueryInterface for IUnknown, IDirectSound, IDirectSound8, a
 *     buffer, the 3D listener and an ID nothing has, and the counts;
 *   - caps: GetCaps with structures of 0x60, 0, 0x5C and 0x64 bytes filled
 *     with a pattern first, GetSpeakerConfig, Initialize and Compact;
 *   - early: before any cooperative level, the game-like probe buffer
 *     (DSBCAPS_STATIC | DSBCAPS_CTRL3D, 1024 bytes, 11025 Hz mono 16-bit,
 *     a stray cbSize), then the same with cbSize 0 and each of its two flags
 *     alone, to find which part DirectX 3 refuses;
 *   - level: SetCooperativeLevel with no window, the desktop's and its own,
 *     at levels 0 to 5;
 *   - buffers: at DSSCL_NORMAL and again at DSSCL_PRIORITY, the description's
 *     size, each flag alone, the game's combinations, buffer sizes, format
 *     tags, channels, bits, rates, a wrong block align and byte rate, no
 *     format and 3D in stereo; for each buffer made, its caps and format;
 *     the primary with a format, a size and control flags, and twice;
 *   - control: volume, pan and frequency, set and read back, on a buffer
 *     with the controls, one without and the primary; the primary's
 *     SetFormat at both levels and GetFormat after it; SetFormat on a
 *     secondary buffer;
 *   - lock: whole, wrapped, at the end and past it, empty, too long, from the
 *     write cursor, the entire buffer, twice, without a second pointer, and
 *     Unlock with wrong lengths and pointers;
 *   - play: Play's flags and arguments and GetStatus's bits, the primary's
 *     looping play, SetCurrentPosition stopped and playing, a static
 *     buffer's status after its end;
 *   - qi3d: the 3D buffer, the property set and the notify interfaces on
 *     buffers with and without their flags, the listener on the primary;
 *   - kids: calls that might fault, each in a child of its own.
 *
 * Every answer is printed in hex; the cursors' values while playing are
 * Q106DPOS's.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "Q106DX.H"

#define Q106N_ID "Q106DSND"
#define Q106N_MARKER 0x51065106UL
#define Q106N_PATTERN 0xEEEE0000UL
#define Q106N_DEVICES 4
#define Q106N_KIDS 7
#define Q106N_KID_WAIT_MS 3000UL
#define Q106N_NOFORMAT 0xFFFFUL
#define Q106N_DEFAULT (Q106_DSBCAPS_CTRLDEFAULT)

typedef struct Q106NCase {
    const char *name;
    DWORD size;
    DWORD flags;
    DWORD bytes;
    DWORD tag;
    DWORD channels;
    DWORD rate;
    DWORD bits;
    DWORD extra;
    DWORD align;
    DWORD average;
} Q106NCase;

static const Q106NCase q106n_early[] = {
    {"probe", 0x14, 0x12, 1024, 1, 1, 11025, 16, 0xCCCC, 0, 0},
    {"probe0", 0x14, 0x12, 1024, 1, 1, 11025, 16, 0, 0, 0},
    {"static", 0x14, 0x02, 1024, 1, 1, 11025, 16, 0, 0, 0},
    {"c3d", 0x14, 0x10, 1024, 1, 1, 11025, 16, 0, 0, 0},
    {"plain", 0x14, 0, 1024, 1, 1, 11025, 16, 0, 0, 0}};

static const Q106NCase q106n_cases[] = {
    {"probe", 0x14, 0x12, 1024, 1, 1, 11025, 16, 0xCCCC, 0, 0},
    {"size24", 0x24, Q106N_DEFAULT, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"size0", 0, Q106N_DEFAULT, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"size18", 0x18, Q106N_DEFAULT, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f0", 0x14, 0, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f2", 0x14, 0x2, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f4", 0x14, 0x4, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f8", 0x14, 0x8, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f10", 0x14, 0x10, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f20", 0x14, 0x20, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f40", 0x14, 0x40, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f80", 0x14, 0x80, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f100", 0x14, 0x100, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f4000", 0x14, 0x4000, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f8000", 0x14, 0x8000, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f10000", 0x14, 0x10000, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f20000", 0x14, 0x20000, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"f40000", 0x14, 0x40000, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"fbogus", 0x14, 0x80000000UL, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"g100e8", 0x14, 0x100E8, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"g100e0", 0x14, 0x100E0, 4096, 1, 1, 22050, 16, 0, 0, 0},
    {"g18000", 0x14, 0x18000, 45056, 1, 2, 22050, 16, 0, 0, 0},
    {"b0", 0x14, Q106N_DEFAULT, 0, 1, 1, 22050, 16, 0, 0, 0},
    {"b3", 0x14, Q106N_DEFAULT, 3, 1, 1, 22050, 16, 0, 0, 0},
    {"b4", 0x14, Q106N_DEFAULT, 4, 1, 1, 22050, 16, 0, 0, 0},
    {"b1023", 0x14, Q106N_DEFAULT, 1023, 1, 1, 22050, 16, 0, 0, 0},
    {"b1m", 0x14, Q106N_DEFAULT, 0x100000, 1, 1, 22050, 16, 0, 0, 0},
    {"tag0", 0x14, Q106N_DEFAULT, 4096, 0, 1, 22050, 16, 0, 0, 0},
    {"tag2", 0x14, Q106N_DEFAULT, 4096, 2, 1, 22050, 16, 0, 0, 0},
    {"ch0", 0x14, Q106N_DEFAULT, 4096, 1, 0, 22050, 16, 0, 0, 0},
    {"ch2", 0x14, Q106N_DEFAULT, 4096, 1, 2, 22050, 16, 0, 0, 0},
    {"ch3", 0x14, Q106N_DEFAULT, 4096, 1, 3, 22050, 16, 0, 0, 0},
    {"bits0", 0x14, Q106N_DEFAULT, 4096, 1, 1, 22050, 0, 0, 0, 0},
    {"bits8", 0x14, Q106N_DEFAULT, 4096, 1, 1, 22050, 8, 0, 0, 0},
    {"bits12", 0x14, Q106N_DEFAULT, 4096, 1, 1, 22050, 12, 0, 0, 0},
    {"r99", 0x14, Q106N_DEFAULT, 4096, 1, 1, 99, 16, 0, 0, 0},
    {"r100", 0x14, Q106N_DEFAULT, 4096, 1, 1, 100, 16, 0, 0, 0},
    {"r100k", 0x14, Q106N_DEFAULT, 4096, 1, 1, 100000, 16, 0, 0, 0},
    {"r100k1", 0x14, Q106N_DEFAULT, 4096, 1, 1, 100001, 16, 0, 0, 0},
    {"align3", 0x14, Q106N_DEFAULT, 4096, 1, 1, 22050, 16, 0, 3, 0},
    {"average", 0x14, Q106N_DEFAULT, 4096, 1, 1, 22050, 16, 0, 0, 12345},
    {"nofmt", 0x14, Q106N_DEFAULT, 4096, Q106N_NOFORMAT, 0, 0, 0, 0, 0, 0},
    {"c3dst", 0x14, 0x10, 4096, 1, 2, 22050, 16, 0, 0, 0},
    {"prim", 0x14, 0x1, 0, Q106N_NOFORMAT, 0, 0, 0, 0, 0, 0},
    {"primfmt", 0x14, 0x1, 0, 1, 2, 22050, 16, 0, 0, 0},
    {"primsz", 0x14, 0x1, 4096, Q106N_NOFORMAT, 0, 0, 0, 0, 0, 0},
    {"primfrq", 0x14, 0x21, 0, Q106N_NOFORMAT, 0, 0, 0, 0, 0, 0},
    {"prim3d", 0x14, 0x11, 0, Q106N_NOFORMAT, 0, 0, 0, 0, 0, 0},
    {"primvol", 0x14, 0xC1, 0, Q106N_NOFORMAT, 0, 0, 0, 0, 0, 0}};

static const char *const q106n_kid_names[Q106N_KIDS] = {
    "create-null", "enum-null", "caps-null", "buffer-null", "lock-null", "create-outer",
    "after-free"};

static HMODULE q106n_dll;
static Q106DSCreate q106n_create;
static Q106DSEnumerate q106n_enum_a;
static Q106DSEnumerate q106n_enum_w;
static Q106CanUnload q106n_can_unload;
static void *q106n_ds;
static HWND q106n_window;
static DWORD q106n_callbacks;
static DWORD q106n_stop_after;
static int q106n_recording;
static Q106Guid q106n_devices[Q106N_DEVICES];
static DWORD q106n_device_count;
static Q106Guid q106n_unknown_device = Q106_IID_MADE_UP;
static BYTE q106n_format[20];
static BYTE q106n_got[24];
static DWORD q106n_bd[12];
static DWORD q106n_caps[Q106_DSCAPS_DWORDS + 8];
static DWORD q106n_bcaps[Q106_DSBCAPS_DWORDS + 3];

static void q106n_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q106n_answer(const char *tag, const char *name, long answer)
{
    probe_start(tag);
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_end();
}

static void q106n_put16(BYTE *at, DWORD value)
{
    at[0] = (BYTE) (value & 0xFF);
    at[1] = (BYTE) ((value >> 8) & 0xFF);
}

static void q106n_put32(BYTE *at, DWORD value)
{
    q106n_put16(at, value & 0xFFFF);
    q106n_put16(at + 2, value >> 16);
}

static DWORD q106n_get16(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8);
}

static DWORD q106n_get32(const BYTE *at)
{
    return q106n_get16(at) | (q106n_get16(at + 2) << 16);
}

static DWORD q106n_bytes(const BYTE *bytes)
{
    return ((DWORD) bytes[0] << 24) | ((DWORD) bytes[1] << 16) | ((DWORD) bytes[2] << 8) |
           bytes[3];
}

static void q106n_guid(const Q106Guid *guid)
{
    probe_hex("g1", guid->data1);
    probe_hex("g2", ((DWORD) guid->data2 << 16) | guid->data3);
    probe_hex("g3", q106n_bytes(guid->data4));
    probe_hex("g4", q106n_bytes(guid->data4 + 4));
}

static void q106n_text(const char *tag, DWORD index, const char *text)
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

static void q106n_image(const char *name)
{
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *) q106n_dll;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *) ((const BYTE *) dos + dos->e_lfanew);
    static const char *const exports[] = {"DirectSoundCreate",        "DirectSoundEnumerateA",
                                          "DirectSoundEnumerateW",    "DllCanUnloadNow",
                                          "DllGetClassObject",        "DirectSoundCaptureCreate",
                                          "DirectSoundCaptureEnumerateA", "DirectSoundCreate8",
                                          "GetDeviceID"};
    DWORD masks = 0;
    DWORD index;

    probe_start("image");
    probe_str("dll", name);
    probe_hex("base", (DWORD) q106n_dll);
    probe_hex("size", nt->OptionalHeader.SizeOfImage);
    probe_hex("stamp", nt->FileHeader.TimeDateStamp);
    probe_end();
    for (index = 0; index < sizeof(exports) / sizeof(exports[0]); index++) {
        probe_start("exp");
        probe_str("n", exports[index]);
        probe_u32("at", (DWORD) (GetProcAddress(q106n_dll, exports[index]) != NULL));
        probe_end();
    }
    for (index = 1; index <= 32; index++) {
        if (GetProcAddress(q106n_dll, (LPCSTR) MAKEINTRESOURCE(index)) != NULL) {
            masks |= 1UL << (index - 1);
        }
    }
    probe_start("ords");
    probe_hex("o1", masks);
    probe_end();
}

static BOOL WINAPI q106n_device(Q106Guid *guid, LPSTR description, LPSTR module, void *context)
{
    DWORD index = q106n_callbacks;
    DWORD k;

    q106n_callbacks++;
    probe_start("dev");
    probe_u32("i", index);
    probe_u32("ctx", (DWORD) (context == (void *) &q106n_callbacks));
    probe_u32("hasg", (DWORD) (guid != NULL));
    if (guid != NULL) {
        q106n_guid(guid);
        if (q106n_recording && q106n_device_count < Q106N_DEVICES) {
            Q106Guid *to = &q106n_devices[q106n_device_count];

            to->data1 = guid->data1;
            to->data2 = guid->data2;
            to->data3 = guid->data3;
            for (k = 0; k < 8; k++) {
                to->data4[k] = guid->data4[k];
            }
            q106n_device_count++;
        }
    }
    probe_end();
    q106n_text("devd", index, description);
    q106n_text("devm", index, module);
    return q106n_callbacks < q106n_stop_after ? TRUE : FALSE;
}

static BOOL WINAPI q106n_device_w(Q106Guid *guid, LPSTR description, LPSTR module, void *context)
{
    (void) guid;
    (void) description;
    (void) module;
    (void) context;
    q106n_callbacks++;
    return TRUE;
}

static void q106n_devices_phase(void)
{
    long answer;

    q106n_phase("devices");
    q106n_callbacks = 0;
    q106n_stop_after = 100;
    q106n_recording = 1;
    answer = q106n_enum_a(q106n_device, &q106n_callbacks);
    q106n_recording = 0;
    probe_start("enum");
    probe_str("c", "all");
    probe_hex("r", (DWORD) answer);
    probe_u32("n", q106n_callbacks);
    probe_end();
    q106n_callbacks = 0;
    q106n_stop_after = 1;
    answer = q106n_enum_a(q106n_device, &q106n_callbacks);
    probe_start("enum");
    probe_str("c", "stop1");
    probe_hex("r", (DWORD) answer);
    probe_u32("n", q106n_callbacks);
    probe_end();
    q106n_callbacks = 0;
    answer = q106n_enum_w != NULL ? q106n_enum_w(q106n_device_w, NULL) : -1;
    probe_start("enum");
    probe_str("c", "wide");
    probe_hex("r", (DWORD) answer);
    probe_u32("n", q106n_callbacks);
    probe_end();
}

static void q106n_try_create(const char *name, Q106Guid *guid)
{
    void *object = (void *) Q106N_MARKER;
    long answer = q106n_create(guid, &object, NULL);

    probe_start("create");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_u32("kept", (DWORD) (object == (void *) Q106N_MARKER));
    probe_set("o", object);
    if (answer == 0 && object != NULL && object != (void *) Q106N_MARKER) {
        probe_hex("n", (DWORD) Q106_RELEASE(object));
    }
    probe_end();
}

static void q106n_create_phase(void)
{
    void *first = NULL;
    void *second = NULL;
    long one;
    long two;
    DWORD index;

    q106n_phase("create");
    q106n_try_create("null", NULL);
    for (index = 0; index < q106n_device_count; index++) {
        q106n_try_create("listed", &q106n_devices[index]);
    }
    q106n_try_create("unknown", &q106n_unknown_device);
    one = q106n_create(NULL, &first, NULL);
    two = q106n_create(NULL, &second, NULL);
    probe_start("two");
    probe_hex("r1", (DWORD) one);
    probe_hex("r2", (DWORD) two);
    probe_u32("same", (DWORD) (first != NULL && first == second));
    if (two == 0 && second != NULL) {
        probe_hex("n2", (DWORD) Q106_RELEASE(second));
    }
    if (one == 0 && first != NULL) {
        probe_hex("n1", (DWORD) Q106_RELEASE(first));
    }
    probe_end();
}

static void q106n_qi_phase(void)
{
    static const Q106Guid iids[6] = {Q106_IID_UNKNOWN, Q106_IID_DS,       Q106_IID_DS8,
                                     Q106_IID_BUFFER,  Q106_IID_LISTENER, Q106_IID_MADE_UP};
    static const char *const names[6] = {"unknown", "ds", "ds8", "buffer", "listener", "madeup"};
    DWORD index;

    q106n_phase("qi");
    for (index = 0; index < 6; index++) {
        void *out = (void *) Q106N_MARKER;
        long answer = Q106_QI(q106n_ds, &iids[index], &out);

        probe_start("qi");
        probe_str("c", names[index]);
        probe_hex("r", (DWORD) answer);
        probe_u32("kept", (DWORD) (out == (void *) Q106N_MARKER));
        probe_set("o", out);
        probe_u32("self", (DWORD) (out == q106n_ds));
        if (answer == 0 && out != NULL && out != (void *) Q106N_MARKER) {
            probe_hex("add", (DWORD) Q106_ADDREF(out));
            probe_hex("rel", (DWORD) Q106_RELEASE(out));
            probe_hex("n", (DWORD) Q106_RELEASE(out));
        }
        probe_end();
    }
    q106n_answer("cnt", "add", Q106_ADDREF(q106n_ds));
    q106n_answer("cnt", "rel", Q106_RELEASE(q106n_ds));
}

static void q106n_caps_phase(void)
{
    static const DWORD sizes[4] = {0x60, 0, 0x5C, 0x64};
    DWORD size_index;
    DWORD config = Q106N_MARKER;
    long answer;

    q106n_phase("caps");
    for (size_index = 0; size_index < 4; size_index++) {
        DWORD size = sizes[size_index];
        DWORD within = 0;
        DWORD past = 0;
        DWORD index;

        for (index = 0; index < Q106_DSCAPS_DWORDS + 8; index++) {
            q106n_caps[index] = Q106N_PATTERN | index;
        }
        q106n_caps[0] = size;
        answer = Q106_CALL1(q106n_ds, Q106_DS_GETCAPS, q106n_caps);
        for (index = 1; index < Q106_DSCAPS_DWORDS + 8; index++) {
            if (q106n_caps[index] != (Q106N_PATTERN | index)) {
                if (index < size / 4) {
                    within++;
                } else {
                    past++;
                }
            }
        }
        probe_start("caps");
        probe_hex("s", size);
        probe_hex("r", (DWORD) answer);
        probe_u32("w", within);
        probe_u32("p", past);
        probe_end();
        if (answer == 0) {
            for (index = 0; index < size / 4; index += 6) {
                probe_start("capd");
                probe_u32("o", index * 4);
                probe_hex("a", q106n_caps[index]);
                probe_hex("b", q106n_caps[index + 1]);
                probe_hex("c", q106n_caps[index + 2]);
                probe_hex("d", q106n_caps[index + 3]);
                probe_hex("e", q106n_caps[index + 4]);
                probe_hex("f", q106n_caps[index + 5]);
                probe_end();
            }
        }
    }
    answer = Q106_CALL1(q106n_ds, Q106_DS_GETSPEAKERCONFIG, &config);
    probe_start("speaker");
    probe_hex("r", (DWORD) answer);
    probe_hex("v", config);
    probe_end();
    q106n_answer("misc", "initialize", Q106_CALL1(q106n_ds, Q106_DS_INITIALIZE, NULL));
    q106n_answer("misc", "compact", Q106_CALL0(q106n_ds, Q106_DS_COMPACT));
}

/* The case's description and format, in q106n_bd and q106n_format. */
static void q106n_describe(const Q106NCase *it)
{
    DWORD block = it->channels * it->bits / 8;

    probe_zero(q106n_bd, sizeof(q106n_bd));
    probe_zero(q106n_format, sizeof(q106n_format));
    q106n_put16(q106n_format + Q106_WF_TAG, it->tag);
    q106n_put16(q106n_format + Q106_WF_CHANNELS, it->channels);
    q106n_put32(q106n_format + Q106_WF_RATE, it->rate);
    q106n_put32(q106n_format + Q106_WF_AVERAGE, it->average != 0 ? it->average : it->rate * block);
    q106n_put16(q106n_format + Q106_WF_ALIGN, it->align != 0 ? it->align : block);
    q106n_put16(q106n_format + Q106_WF_BITS, it->bits);
    q106n_put16(q106n_format + Q106_WF_EXTRA, it->extra);
    q106n_bd[Q106_BD_SIZE] = it->size;
    q106n_bd[Q106_BD_FLAGS] = it->flags;
    q106n_bd[Q106_BD_BYTES] = it->bytes;
    q106n_bd[Q106_BD_FORMAT] = it->tag == Q106N_NOFORMAT ? 0 : (DWORD) q106n_format;
}

static void *q106n_buffer(const Q106NCase *it, long *answer)
{
    void *buffer = (void *) Q106N_MARKER;

    q106n_describe(it);
    *answer = Q106_CALL3(q106n_ds, Q106_DS_CREATESOUNDBUFFER, q106n_bd, &buffer, NULL);
    if (*answer != 0 || buffer == (void *) Q106N_MARKER) {
        return NULL;
    }
    return buffer;
}

/* A made buffer's caps and format. */
static void q106n_report(const char *level, const char *name, void *buffer)
{
    DWORD needed = Q106N_MARKER;
    DWORD written = Q106N_MARKER;
    long caps;
    long query;
    long format;

    probe_zero(q106n_bcaps, sizeof(q106n_bcaps));
    q106n_bcaps[0] = Q106_DSBCAPS_DWORDS * 4;
    caps = Q106_CALL1(buffer, Q106_SB_GETCAPS, q106n_bcaps);
    query = Q106_CALL3(buffer, Q106_SB_GETFORMAT, NULL, 0, &needed);
    probe_zero(q106n_got, sizeof(q106n_got));
    format = Q106_CALL3(buffer, Q106_SB_GETFORMAT, q106n_got, 20, &written);
    probe_start("bcap");
    probe_str("l", level);
    probe_str("c", name);
    probe_hex("r", (DWORD) caps);
    probe_hex("fl", q106n_bcaps[1]);
    probe_u32("bytes", q106n_bcaps[2]);
    probe_hex("rq", (DWORD) query);
    probe_hex("need", needed);
    probe_end();
    probe_start("bfmt");
    probe_str("l", level);
    probe_str("c", name);
    probe_hex("r", (DWORD) format);
    probe_hex("n", written);
    probe_u32("tag", q106n_get16(q106n_got + Q106_WF_TAG));
    probe_u32("ch", q106n_get16(q106n_got + Q106_WF_CHANNELS));
    probe_u32("rate", q106n_get32(q106n_got + Q106_WF_RATE));
    probe_u32("bits", q106n_get16(q106n_got + Q106_WF_BITS));
    probe_hex("ex", q106n_get16(q106n_got + Q106_WF_EXTRA));
    probe_end();
}

static void q106n_cases_run(const char *level, const Q106NCase *cases, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        long answer;
        void *buffer = q106n_buffer(&cases[index], &answer);

        probe_start("buf");
        probe_str("l", level);
        probe_str("c", cases[index].name);
        probe_hex("r", (DWORD) answer);
        probe_set("o", buffer);
        probe_end();
        if (buffer != NULL) {
            q106n_report(level, cases[index].name, buffer);
            probe_start("brel");
            probe_str("c", cases[index].name);
            probe_hex("n", (DWORD) Q106_RELEASE(buffer));
            probe_end();
        }
    }
}

static void q106n_level_phase(void)
{
    DWORD level;

    q106n_phase("level");
    q106n_answer("level", "null", Q106_CALL2(q106n_ds, Q106_DS_SETCOOPERATIVELEVEL, NULL, 1));
    q106n_answer("level", "desktop",
                 Q106_CALL2(q106n_ds, Q106_DS_SETCOOPERATIVELEVEL, GetDesktopWindow(), 1));
    q106n_answer("level", "nowindow",
                 Q106_CALL2(q106n_ds, Q106_DS_SETCOOPERATIVELEVEL, (HWND) 0x1234, 1));
    for (level = 0; level <= 5; level++) {
        probe_start("level");
        probe_str("c", "own");
        probe_u32("lv", level);
        probe_hex("r", (DWORD) Q106_CALL2(q106n_ds, Q106_DS_SETCOOPERATIVELEVEL, q106n_window,
                                         level));
        probe_end();
    }
}

/* The primary, held for the twice case: a second one's answer and pointer. */
static void q106n_primary_twice(const char *level)
{
    static const Q106NCase primary = {"prim", 0x14, 0x1, 0, Q106N_NOFORMAT, 0, 0, 0, 0, 0, 0};
    long one;
    long two;
    void *first = q106n_buffer(&primary, &one);
    void *second = q106n_buffer(&primary, &two);

    probe_start("primtwo");
    probe_str("l", level);
    probe_hex("r1", (DWORD) one);
    probe_hex("r2", (DWORD) two);
    probe_u32("same", (DWORD) (first != NULL && first == second));
    if (second != NULL) {
        probe_hex("n2", (DWORD) Q106_RELEASE(second));
    }
    if (first != NULL) {
        probe_hex("n1", (DWORD) Q106_RELEASE(first));
    }
    probe_end();
}

static void q106n_control(const char *which, void *buffer)
{
    static const long volumes[6] = {0, -1, -5000, -10000, -10001, 1};
    static const long pans[6] = {0, 10000, -10000, 10001, -10001, -7};
    static const DWORD rates[7] = {0, 99, 100, 13800, 23300, 100000, 100001};
    long value = (long) Q106N_MARKER;
    DWORD rate = Q106N_MARKER;
    DWORD index;
    long answer;

    answer = Q106_CALL1(buffer, Q106_SB_GETVOLUME, &value);
    probe_start("vol0");
    probe_str("b", which);
    probe_hex("r", (DWORD) answer);
    probe_s32("v", value);
    answer = Q106_CALL1(buffer, Q106_SB_GETPAN, &value);
    probe_hex("rp", (DWORD) answer);
    probe_s32("p", value);
    answer = Q106_CALL1(buffer, Q106_SB_GETFREQUENCY, &rate);
    probe_hex("rf", (DWORD) answer);
    probe_u32("f", rate);
    probe_end();
    for (index = 0; index < 6; index++) {
        answer = Q106_CALL1(buffer, Q106_SB_SETVOLUME, volumes[index]);
        value = (long) Q106N_MARKER;
        Q106_CALL1(buffer, Q106_SB_GETVOLUME, &value);
        probe_start("vol");
        probe_str("b", which);
        probe_s32("set", volumes[index]);
        probe_hex("r", (DWORD) answer);
        probe_s32("got", value);
        probe_end();
    }
    for (index = 0; index < 6; index++) {
        answer = Q106_CALL1(buffer, Q106_SB_SETPAN, pans[index]);
        value = (long) Q106N_MARKER;
        Q106_CALL1(buffer, Q106_SB_GETPAN, &value);
        probe_start("pan");
        probe_str("b", which);
        probe_s32("set", pans[index]);
        probe_hex("r", (DWORD) answer);
        probe_s32("got", value);
        probe_end();
    }
    for (index = 0; index < 7; index++) {
        answer = Q106_CALL1(buffer, Q106_SB_SETFREQUENCY, rates[index]);
        rate = Q106N_MARKER;
        Q106_CALL1(buffer, Q106_SB_GETFREQUENCY, &rate);
        probe_start("freq");
        probe_str("b", which);
        probe_u32("set", rates[index]);
        probe_hex("r", (DWORD) answer);
        probe_u32("got", rate);
        probe_end();
    }
}

static void q106n_set_format(void *primary, const char *name, DWORD tag, DWORD channels,
                             DWORD rate, DWORD bits)
{
    Q106NCase it;
    long answer;
    long got;
    DWORD written = 0;

    it.name = name;
    it.size = 0x14;
    it.flags = 0;
    it.bytes = 0;
    it.tag = tag;
    it.channels = channels;
    it.rate = rate;
    it.bits = bits;
    it.extra = 0;
    it.align = 0;
    it.average = 0;
    q106n_describe(&it);
    answer = Q106_CALL1(primary, Q106_SB_SETFORMAT, q106n_format);
    probe_zero(q106n_got, sizeof(q106n_got));
    got = Q106_CALL3(primary, Q106_SB_GETFORMAT, q106n_got, 20, &written);
    probe_start("setfmt");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("rg", (DWORD) got);
    probe_u32("ch", q106n_get16(q106n_got + Q106_WF_CHANNELS));
    probe_u32("rate", q106n_get32(q106n_got + Q106_WF_RATE));
    probe_u32("bits", q106n_get16(q106n_got + Q106_WF_BITS));
    probe_u32("align", q106n_get16(q106n_got + Q106_WF_ALIGN));
    probe_end();
}

static void q106n_control_phase(void)
{
    static const Q106NCase controlled = {"ctl", 0x14, 0xE0, 4096, 1, 1, 22050, 16, 0, 0, 0};
    static const Q106NCase bare = {"bare", 0x14, 0, 4096, 1, 1, 22050, 16, 0, 0, 0};
    static const Q106NCase primary_case = {"prim", 0x14, 1, 0, Q106N_NOFORMAT, 0, 0, 0, 0, 0, 0};
    long answer;
    void *with = q106n_buffer(&controlled, &answer);
    void *without = q106n_buffer(&bare, &answer);
    void *primary;

    q106n_phase("control");
    q106n_answer("level", "normal",
                 Q106_CALL2(q106n_ds, Q106_DS_SETCOOPERATIVELEVEL, q106n_window, 1));
    primary = q106n_buffer(&primary_case, &answer);
    if (with != NULL) {
        q106n_control("ctl", with);
    }
    if (without != NULL) {
        q106n_control("bare", without);
    }
    if (primary != NULL) {
        q106n_control("prim", primary);
        q106n_set_format(primary, "normal", 1, 2, 22050, 16);
        q106n_answer("level", "priority",
                     Q106_CALL2(q106n_ds, Q106_DS_SETCOOPERATIVELEVEL, q106n_window, 2));
        q106n_set_format(primary, "game", 1, 2, 22050, 16);
        q106n_set_format(primary, "m11k8", 1, 1, 11025, 8);
        q106n_set_format(primary, "s44k16", 1, 2, 44100, 16);
        q106n_set_format(primary, "bad", 0, 2, 22050, 16);
        q106n_set_format(primary, "game2", 1, 2, 22050, 16);
        q106n_answer("prel", "prim", Q106_RELEASE(primary));
    }
    if (with != NULL) {
        q106n_set_format(with, "second", 1, 2, 22050, 16);
        Q106_RELEASE(with);
    }
    if (without != NULL) {
        Q106_RELEASE(without);
    }
}

static void q106n_lock_one(void *buffer, const char *name, DWORD offset, DWORD bytes, DWORD flags,
                           BYTE *base)
{
    BYTE *first = NULL;
    BYTE *second = (BYTE *) Q106N_MARKER;
    DWORD first_bytes = Q106N_MARKER;
    DWORD second_bytes = Q106N_MARKER;
    long answer = Q106_CALL7(buffer, Q106_SB_LOCK, offset, bytes, &first, &first_bytes, &second,
                             &second_bytes, flags);
    long unlocked = -1;

    if (answer == 0) {
        unlocked = Q106_CALL4(buffer, Q106_SB_UNLOCK, first, first_bytes, second, second_bytes);
    }
    probe_start("lock");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_s32("off", base != NULL && first != NULL ? (long) (first - base) : -1);
    probe_hex("n1", first_bytes);
    probe_set("p2", second);
    probe_u32("p2base", (DWORD) (second == base));
    probe_hex("n2", second_bytes);
    probe_hex("u", (DWORD) unlocked);
    probe_end();
}

static void q106n_lock_phase(void)
{
    static const Q106NCase plain = {"lk", 0x14, 0xE0, 4096, 1, 1, 22050, 16, 0, 0, 0};
    long answer;
    void *buffer = q106n_buffer(&plain, &answer);
    BYTE *base = NULL;
    BYTE *first = NULL;
    BYTE *second = NULL;
    BYTE *other = NULL;
    DWORD first_bytes = 0;
    DWORD second_bytes = 0;
    DWORD other_bytes = 0;
    long again;

    q106n_phase("lock");
    if (buffer == NULL) {
        q106n_answer("lock", "nobuffer", answer);
        return;
    }
    answer = Q106_CALL7(buffer, Q106_SB_LOCK, 0, 4096, &base, &first_bytes, &second,
                        &second_bytes, 0);
    if (answer == 0) {
        Q106_CALL4(buffer, Q106_SB_UNLOCK, base, first_bytes, second, second_bytes);
    }
    q106n_lock_one(buffer, "whole", 0, 4096, 0, base);
    q106n_lock_one(buffer, "wrap", 3000, 2000, 0, base);
    q106n_lock_one(buffer, "end", 4095, 1, 0, base);
    q106n_lock_one(buffer, "atsize", 4096, 1, 0, base);
    q106n_lock_one(buffer, "zero", 0, 0, 0, base);
    q106n_lock_one(buffer, "over", 0, 5000, 0, base);
    q106n_lock_one(buffer, "odd", 1, 3, 0, base);
    q106n_lock_one(buffer, "fromwc", 0, 1000, Q106_DSBLOCK_FROMWRITECURSOR, base);
    q106n_lock_one(buffer, "entire", 100, 0, Q106_DSBLOCK_ENTIREBUFFER, base);
    q106n_lock_one(buffer, "bogus", 0, 1000, 0x100, base);
    answer = Q106_CALL7(buffer, Q106_SB_LOCK, 0, 1000, &first, &first_bytes, NULL, NULL, 0);
    probe_start("lock2");
    probe_str("c", "nosecond");
    probe_hex("r", (DWORD) answer);
    if (answer == 0) {
        probe_hex("u", (DWORD) Q106_CALL4(buffer, Q106_SB_UNLOCK, first, first_bytes, NULL, 0));
    }
    probe_end();
    answer = Q106_CALL7(buffer, Q106_SB_LOCK, 0, 1000, &first, &first_bytes, &second,
                        &second_bytes, 0);
    again = Q106_CALL7(buffer, Q106_SB_LOCK, 500, 1000, &other, &other_bytes, &second,
                       &second_bytes, 0);
    probe_start("lock2");
    probe_str("c", "twice");
    probe_hex("r1", (DWORD) answer);
    probe_hex("r2", (DWORD) again);
    if (again == 0) {
        probe_hex("u2", (DWORD) Q106_CALL4(buffer, Q106_SB_UNLOCK, other, other_bytes, NULL, 0));
    }
    probe_end();
    probe_start("unlock");
    probe_hex("r", (DWORD) answer);
    if (answer == 0) {
        probe_hex("long", (DWORD) Q106_CALL4(buffer, Q106_SB_UNLOCK, first, first_bytes + 1, NULL,
                                            0));
        probe_hex("ptr", (DWORD) Q106_CALL4(buffer, Q106_SB_UNLOCK, first + 4, first_bytes, NULL,
                                           0));
        probe_hex("u1", (DWORD) Q106_CALL4(buffer, Q106_SB_UNLOCK, first, first_bytes, NULL, 0));
        probe_hex("again", (DWORD) Q106_CALL4(buffer, Q106_SB_UNLOCK, first, first_bytes, NULL,
                                             0));
    }
    probe_end();
    Q106_RELEASE(buffer);
}

static void q106n_status(void *buffer, const char *name)
{
    DWORD status = Q106N_MARKER;
    long answer = Q106_CALL1(buffer, Q106_SB_GETSTATUS, &status);

    probe_start("status");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("st", status);
    probe_end();
}

/* Silence: 0 for 16-bit samples, 80h for 8-bit ones. */
static void q106n_silence(void *buffer, DWORD bytes, BYTE value)
{
    BYTE *first = NULL;
    BYTE *second = NULL;
    DWORD first_bytes = 0;
    DWORD second_bytes = 0;
    DWORD index;

    if (Q106_CALL7(buffer, Q106_SB_LOCK, 0, bytes, &first, &first_bytes, &second, &second_bytes,
                   0) != 0) {
        return;
    }
    for (index = 0; index < first_bytes; index++) {
        first[index] = value;
    }
    Q106_CALL4(buffer, Q106_SB_UNLOCK, first, first_bytes, second, second_bytes);
}

static void q106n_position(void *buffer, const char *name)
{
    DWORD play = Q106N_MARKER;
    DWORD write = Q106N_MARKER;
    long answer = Q106_CALL2(buffer, Q106_SB_GETCURRENTPOSITION, &play, &write);

    probe_start("pos");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("play", play);
    probe_hex("write", write);
    probe_end();
}

static void q106n_play_phase(void)
{
    static const Q106NCase plain = {"pl", 0x14, 0xE0, 4096, 1, 1, 22050, 16, 0, 0, 0};
    static const Q106NCase once = {"st", 0x14, 0xE2, 1024, 1, 1, 22050, 16, 0, 0, 0};
    static const Q106NCase primary_case = {"prim", 0x14, 1, 0, Q106N_NOFORMAT, 0, 0, 0, 0, 0, 0};
    long answer;
    void *buffer = q106n_buffer(&plain, &answer);
    void *primary;
    void *static_buffer;

    q106n_phase("play");
    q106n_answer("level", "priority",
                 Q106_CALL2(q106n_ds, Q106_DS_SETCOOPERATIVELEVEL, q106n_window, 2));
    if (buffer == NULL) {
        q106n_answer("play", "nobuffer", answer);
        return;
    }
    q106n_silence(buffer, 4096, 0);
    q106n_status(buffer, "made");
    q106n_answer("play", "once", Q106_CALL3(buffer, Q106_SB_PLAY, 0, 0, 0));
    q106n_status(buffer, "once");
    q106n_answer("play", "stop", Q106_CALL0(buffer, Q106_SB_STOP));
    q106n_status(buffer, "stopped");
    q106n_answer("play", "loop", Q106_CALL3(buffer, Q106_SB_PLAY, 0, 0, Q106_DSBPLAY_LOOPING));
    q106n_status(buffer, "loop");
    q106n_answer("play", "loopagain", Q106_CALL3(buffer, Q106_SB_PLAY, 0, 0, 0));
    q106n_status(buffer, "loopagain");
    q106n_answer("play", "stop2", Q106_CALL0(buffer, Q106_SB_STOP));
    q106n_answer("play", "stopstop", Q106_CALL0(buffer, Q106_SB_STOP));
    q106n_answer("play", "prio1", Q106_CALL3(buffer, Q106_SB_PLAY, 0, 1, 0));
    Q106_CALL0(buffer, Q106_SB_STOP);
    q106n_answer("play", "reserved1", Q106_CALL3(buffer, Q106_SB_PLAY, 1, 0, 0));
    Q106_CALL0(buffer, Q106_SB_STOP);
    q106n_answer("play", "flag2", Q106_CALL3(buffer, Q106_SB_PLAY, 0, 0, 2));
    Q106_CALL0(buffer, Q106_SB_STOP);
    q106n_answer("setpos", "s100", Q106_CALL1(buffer, Q106_SB_SETCURRENTPOSITION, 100));
    q106n_position(buffer, "s100");
    q106n_answer("setpos", "s101", Q106_CALL1(buffer, Q106_SB_SETCURRENTPOSITION, 101));
    q106n_position(buffer, "s101");
    q106n_answer("setpos", "s4096", Q106_CALL1(buffer, Q106_SB_SETCURRENTPOSITION, 4096));
    q106n_position(buffer, "s4096");
    q106n_answer("setpos", "s5000", Q106_CALL1(buffer, Q106_SB_SETCURRENTPOSITION, 5000));
    q106n_position(buffer, "s5000");
    Q106_CALL1(buffer, Q106_SB_SETCURRENTPOSITION, 0);
    Q106_CALL3(buffer, Q106_SB_PLAY, 0, 0, Q106_DSBPLAY_LOOPING);
    q106n_answer("setpos", "playing", Q106_CALL1(buffer, Q106_SB_SETCURRENTPOSITION, 2048));
    Q106_CALL0(buffer, Q106_SB_STOP);
    Q106_RELEASE(buffer);

    primary = q106n_buffer(&primary_case, &answer);
    if (primary != NULL) {
        q106n_status(primary, "prim");
        q106n_answer("play", "primonce", Q106_CALL3(primary, Q106_SB_PLAY, 0, 0, 0));
        q106n_answer("play", "primloop",
                     Q106_CALL3(primary, Q106_SB_PLAY, 0, 0, Q106_DSBPLAY_LOOPING));
        q106n_status(primary, "primloop");
        q106n_answer("play", "primstop", Q106_CALL0(primary, Q106_SB_STOP));
        q106n_status(primary, "primstop");
        q106n_answer("prel", "prim", Q106_RELEASE(primary));
    }
    static_buffer = q106n_buffer(&once, &answer);
    if (static_buffer != NULL) {
        q106n_silence(static_buffer, 1024, 0);
        q106n_answer("play", "static", Q106_CALL3(static_buffer, Q106_SB_PLAY, 0, 0, 0));
        Sleep(300);
        q106n_status(static_buffer, "staticend");
        q106n_position(static_buffer, "staticend");
        Q106_RELEASE(static_buffer);
    }
}

static void q106n_qi_on(void *object, const char *name)
{
    static const Q106Guid iids[5] = {Q106_IID_BUFFER3D, Q106_IID_KSPROPERTY, Q106_IID_NOTIFY,
                                     Q106_IID_LISTENER, Q106_IID_UNKNOWN};
    static const char *const names[5] = {"b3d", "ks", "notify", "listener", "unknown"};
    DWORD index;

    for (index = 0; index < 5; index++) {
        void *out = (void *) Q106N_MARKER;
        long answer = Q106_QI(object, &iids[index], &out);

        probe_start("qi3d");
        probe_str("on", name);
        probe_str("c", names[index]);
        probe_hex("r", (DWORD) answer);
        probe_set("o", out);
        probe_u32("self", (DWORD) (out == object));
        if (answer == 0 && out != NULL && out != (void *) Q106N_MARKER) {
            probe_hex("n", (DWORD) Q106_RELEASE(out));
        }
        probe_end();
    }
}

static void q106n_qi3d_phase(void)
{
    static const Q106NCase three = {"b3d", 0x14, 0xB0, 4096, 1, 1, 22050, 16, 0, 0, 0};
    static const Q106NCase plain = {"plain", 0x14, 0xE0, 4096, 1, 1, 22050, 16, 0, 0, 0};
    static const Q106NCase notify = {"notify", 0x14, 0x1E0, 4096, 1, 1, 22050, 16, 0, 0, 0};
    static const Q106NCase primary3d = {"prim3d", 0x14, 0x11, 0, Q106N_NOFORMAT, 0, 0, 0, 0, 0,
                                        0};
    static const Q106NCase primary = {"prim", 0x14, 0x1, 0, Q106N_NOFORMAT, 0, 0, 0, 0, 0, 0};
    const Q106NCase *cases[5];
    DWORD index;

    q106n_phase("qi3d");
    cases[0] = &three;
    cases[1] = &plain;
    cases[2] = &notify;
    cases[3] = &primary3d;
    cases[4] = &primary;
    for (index = 0; index < 5; index++) {
        long answer;
        void *buffer = q106n_buffer(cases[index], &answer);

        q106n_answer("qi3dmade", cases[index]->name, answer);
        if (buffer != NULL) {
            q106n_qi_on(buffer, cases[index]->name);
            Q106_RELEASE(buffer);
        }
    }
}

static void q106n_kids_phase(void)
{
    DWORD n;

    q106n_phase("kids");
    for (n = 0; n < Q106N_KIDS; n++) {
        char arguments[16];
        PROCESS_INFORMATION process;
        DWORD code = Q106N_MARKER;

        arguments[0] = '/';
        arguments[1] = 'k';
        arguments[2] = 'i';
        arguments[3] = 'd';
        arguments[4] = ' ';
        probe_format_hex(arguments, 5, n);
        if (probe_spawn_self(arguments, &process)) {
            if (WaitForSingleObject(process.hProcess, Q106N_KID_WAIT_MS) == WAIT_TIMEOUT) {
                TerminateProcess(process.hProcess, 0x51060001UL);
                WaitForSingleObject(process.hProcess, 2000);
            }
            GetExitCodeProcess(process.hProcess, &code);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
        probe_start("kidx");
        probe_u32("n", n);
        probe_str("c", q106n_kid_names[n]);
        probe_hex("x", code);
        probe_end();
    }
}

static void q106n_kid(DWORD n)
{
    static const Q106NCase plain = {"kid", 0x14, 0xE0, 4096, 1, 1, 22050, 16, 0, 0, 0};
    void *out = NULL;
    void *buffer = NULL;
    DWORD bytes = 0;
    long answer = -1;

    probe_begin(Q106N_ID);
    probe_no_fault_box();
    if (q106n_create == NULL || n >= Q106N_KIDS) {
        ExitProcess(2);
    }
    if (n != 0 && n != 1 && n != 5) {
        if (q106n_create(NULL, &q106n_ds, NULL) != 0 || q106n_ds == NULL) {
            ExitProcess(3);
        }
    }
    probe_start("kid");
    probe_u32("n", n);
    probe_str("c", q106n_kid_names[n]);
    probe_end();
    switch (n) {
    case 0:
        answer = q106n_create(NULL, NULL, NULL);
        break;
    case 1:
        answer = q106n_enum_a(NULL, NULL);
        break;
    case 2:
        answer = Q106_CALL1(q106n_ds, Q106_DS_GETCAPS, NULL);
        break;
    case 3:
        answer = Q106_CALL3(q106n_ds, Q106_DS_CREATESOUNDBUFFER, NULL, &out, NULL);
        break;
    case 4:
        buffer = q106n_buffer(&plain, &answer);
        if (buffer != NULL) {
            answer = Q106_CALL7(buffer, Q106_SB_LOCK, 0, 100, NULL, &bytes, NULL, NULL, 0);
        }
        break;
    case 5:
        answer = q106n_create(NULL, &out, (void *) &q106n_bd);
        break;
    default:
        probe_start("kidfree");
        probe_hex("n", (DWORD) Q106_RELEASE(q106n_ds));
        probe_end();
        q106n_caps[0] = Q106_DSCAPS_DWORDS * 4;
        answer = Q106_CALL1(q106n_ds, Q106_DS_GETCAPS, q106n_caps);
        break;
    }
    probe_start("kidr");
    probe_u32("n", n);
    probe_hex("r", (DWORD) answer);
    probe_set("o", out);
    probe_end();
    ExitProcess(0);
}

static LRESULT CALLBACK q106n_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    long answer;

    probe_no_fault_box();
    q106n_dll = LoadLibraryA("DSOUND.DLL");
    if (q106n_dll != NULL) {
        q106n_create = (Q106DSCreate) GetProcAddress(q106n_dll, "DirectSoundCreate");
        q106n_enum_a = (Q106DSEnumerate) GetProcAddress(q106n_dll, "DirectSoundEnumerateA");
        q106n_enum_w = (Q106DSEnumerate) GetProcAddress(q106n_dll, "DirectSoundEnumerateW");
        q106n_can_unload = (Q106CanUnload) GetProcAddress(q106n_dll, "DllCanUnloadNow");
    }
    if (probe_has_argument("/kid")) {
        q106n_kid(probe_argument_hex("/kid"));
    }
    probe_begin(Q106N_ID);
    probe_in_init(Q106N_ID);
    probe_env("start");
    if (q106n_dll == NULL || q106n_create == NULL || q106n_enum_a == NULL) {
        probe_start("none");
        probe_str("dll", "DSOUND.DLL");
        probe_set("h", q106n_dll);
        probe_hex("e", GetLastError());
        probe_end();
        probe_env("end");
        probe_finish();
    }
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q106n_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "Q106N";
    RegisterClassA(&wc);
    q106n_window = CreateWindowExA(0, "Q106N", "Q106N", WS_OVERLAPPEDWINDOW, 10, 10, 200, 100,
                                   NULL, NULL, wc.hInstance, NULL);
    q106n_phase("dll");
    q106n_image("DSOUND.DLL");
    q106n_devices_phase();
    q106n_create_phase();
    answer = q106n_create(NULL, &q106n_ds, NULL);
    if (answer != 0 || q106n_ds == NULL) {
        q106n_answer("none", "create", answer);
        q106n_answer("misc", "unload", q106n_can_unload != NULL ? q106n_can_unload() : -1);
        DestroyWindow(q106n_window);
        probe_env("end");
        probe_finish();
    }
    q106n_qi_phase();
    q106n_caps_phase();
    q106n_phase("early");
    q106n_cases_run("early", q106n_early, sizeof(q106n_early) / sizeof(q106n_early[0]));
    q106n_level_phase();
    q106n_phase("normal");
    q106n_answer("level", "normal",
                 Q106_CALL2(q106n_ds, Q106_DS_SETCOOPERATIVELEVEL, q106n_window, 1));
    q106n_cases_run("normal", q106n_cases, sizeof(q106n_cases) / sizeof(q106n_cases[0]));
    q106n_primary_twice("normal");
    q106n_phase("priority");
    q106n_answer("level", "priority",
                 Q106_CALL2(q106n_ds, Q106_DS_SETCOOPERATIVELEVEL, q106n_window, 2));
    q106n_answer("misc", "compact2", Q106_CALL0(q106n_ds, Q106_DS_COMPACT));
    q106n_cases_run("prio", q106n_cases, sizeof(q106n_cases) / sizeof(q106n_cases[0]));
    q106n_primary_twice("prio");
    q106n_control_phase();
    q106n_lock_phase();
    q106n_play_phase();
    q106n_qi3d_phase();
    q106n_kids_phase();
    q106n_phase("end");
    q106n_answer("misc", "unloadnow", q106n_can_unload != NULL ? q106n_can_unload() : -1);
    q106n_answer("endrel", "ds", Q106_RELEASE(q106n_ds));
    q106n_answer("misc", "unloadafter", q106n_can_unload != NULL ? q106n_can_unload() : -1);
    DestroyWindow(q106n_window);
    probe_env("end");
    probe_finish();
}
