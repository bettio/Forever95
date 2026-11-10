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
 * The system services DLLs lean on, where no earlier probe measured them. It
 * needs no input and traces messages only in the notify and style phases;
 * every phase announces itself on a "phase" line.
 *
 *   - ver: the subsystem version this program was linked with, because
 *     Windows 95 treats programs older than 4.0 differently (dialog fonts);
 *   - atoms: InitAtomTable's answers (first, before any local atom exists),
 *     and whether RegisterWindowMessageA's names are global atoms;
 *   - keyname: GetKeyNameTextA over every scan code, plain, extended and
 *     each with the don't-care bit, then short buffers byte by byte;
 *   - mapvk: MapVirtualKeyA's four modes over every code they take;
 *   - registry: the largest value RegSetValueExA takes (bisected, with a
 *     short and a long value name), and how much one key holds in all;
 *   - named: an event's name given to a mapping and back, the Open calls
 *     across kinds;
 *   - ordinal: GetProcAddress by ordinal on four system DLLs, as offsets
 *     from each DLL's base, against the same calls by name;
 *   - language: one resource in two languages, six pairs, through
 *     FindResourceA, FindResourceExA, LoadStringA, LoadMenuA and DialogBoxA;
 *   - prop: whether a window property holds a global atom, step by step;
 *   - nf_*: WM_NOTIFYFORMAT through DefWindowProcA with NF_REQUERY, 0 and
 *     other commands, the windows it asks traced;
 *   - st_*, ex_*: a WM_STYLECHANGING handler that rewrites styleNew;
 *   - dlgfont: what "8, MS Shell Dlg" and "8, MS Sans Serif" dialogs hand
 *     their controls, against DEFAULT_GUI_FONT, and what that font is;
 *   - children: Q62DLL's global class after FreeLibrary (/dllcls), and
 *     SetObjectOwner on created and bad objects (/gdiown). Either may
 *     damage a process, so each runs in this program started again; the
 *     parent writes how each ended;
 *   - console: CreateFileA("CONOUT$") and "CONIN$", GetFileSize and
 *     GetFileType, with no console and then in one of its own.
 * Everything it writes to the registry is under HKCU\Software\W95T\Q62,
 * deleted first and last; its atoms, windows and objects are released.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"

#define Q62_ID "Q62SVC"
#define Q62_SENTINEL 0xF00D
#define Q62_WAIT_MS 10000
#define Q62_STOPPED 0xDEADDEADUL
#define Q62_KEY "Software\\W95T\\Q62"
#define Q62_PARENT "Software\\W95T"
#define Q62_ARG_DLL "/dllcls"
#define Q62_ARG_OWNER "/gdiown"
#define Q62_DLL_FILE "Q62DLL.DLL"
#define Q62_DLL_CLASS "W95T_Q62G"
#define Q62_TRACE_CLASS "W95T_Q62T"
#define Q62_PLAIN_CLASS "W95T_Q62W"
#define Q62_FONT_CLASS "W95T_Q62F"
#define Q62_PROP "W95T_Q62_PROP"
#define Q62_PROP_HELD "W95T_Q62_PH"
#define Q62_BIG 16400
#define Q62_EACH 16000
#define Q62_LONG_NAME 40
#define Q62_SHOWN 20
#define Q62_KNR_LINES 16
#define Q62_DIALOG_ANSWER 1234
/*
 * Windows 95's GDI handles are 16 bits wide, shared by every process, and
 * always even: an odd value can name no object, where 0x1234 might be another
 * program's, which SetObjectOwner would then give away.
 */
#define Q62_BAD_OBJECT ((HGDIOBJ) 0x0000BAD1)

/* Newer than the Visual C++ 2.0 headers. */
#define Q62_WM_NOTIFYFORMAT 0x0055
#define Q62_WM_STYLECHANGING 0x007C
#define Q62_DEFAULT_GUI_FONT 17

/* Q62DLL's state, by Q62DllState's argument. */
#define Q62_STATE_ATOM 0
#define Q62_STATE_ERROR 1
#define Q62_STATE_PROC 2
#define Q62_STATE_ATTACHES 3

typedef HRSRC(WINAPI *Q62FindResourceEx)(HMODULE module, LPCSTR type, LPCSTR name,
                                         WORD language);
typedef DWORD(WINAPI *Q62GetFileType)(HANDLE file);
typedef BOOL(WINAPI *Q62SetObjectOwner)(HGDIOBJ object, HANDLE owner);
typedef DWORD(WINAPI *Q62DllState)(DWORD which);
typedef HANDLE(WINAPI *Q62OpenEvent)(DWORD access, BOOL inherit, LPCSTR name);
typedef BOOL(WINAPI *Q62UnregisterClass)(LPCSTR name, HINSTANCE instance);

typedef struct Q62Style
{
    DWORD old_style;
    DWORD new_style;
} Q62Style;

typedef struct Q62Short
{
    DWORD scan;
    int size;
} Q62Short;

typedef struct Q62Dll
{
    const char *file;
    const char *tag;
    WORD ordinals[8];
    const char *names[2];
} Q62Dll;

typedef struct Q62Notify
{
    const char *name;
    int to_parent;
    int about;
    LPARAM command;
} Q62Notify;

typedef struct Q62StyleCase
{
    const char *name;
    int index;
    DWORD add;
    int mode;
    DWORD extra;
} Q62StyleCase;

/* Scan codes and buffer sizes: 0, 1 and 2 bytes for "A", then sizes round
 * the lengths of "Enter" and "Right Shift". */
static const Q62Short q62_shorts[] = {
    {0x1E, 0}, {0x1E, 1}, {0x1E, 2}, {0x1C, 0}, {0x1C, 1},
    {0x1C, 3}, {0x1C, 5}, {0x1C, 6}, {0x36, 11}, {0x36, 12},
};

/*
 * Ordinal 1, the ordinals of the two names below (KERNEL32's are the #50 and
 * #374 C2 asked about), the last, one past it and 0xFFFF, as Windows 95's own
 * DLLs number them; GDI32's table starts at 100, so its 1 lies below the
 * table and 100 is added. 0 ends a list.
 */
static const Q62Dll q62_dlls[4] = {
    {"KERNEL32.DLL", "k32", {1, 50, 374, 782, 783, 0xFFFF, 0, 0},
     {"AddAtomA", "GetProcAddress"}},
    {"USER32.DLL", "u32", {1, 289, 387, 580, 581, 0xFFFF, 0, 0},
     {"GetSystemMetrics", "MessageBoxA"}},
    {"GDI32.DLL", "g32", {1, 100, 271, 294, 434, 435, 0xFFFF, 0},
     {"GetMapMode", "GetStockObject"}},
    {"ADVAPI32.DLL", "a32", {1, 151, 173, 224, 225, 0xFFFF, 0, 0},
     {"RegCloseKey", "RegOpenKeyA"}},
};

/* Q62SVC.RC's pairs: RCDATA 201-206 hold their language as four hex digits. */
static const WORD q62_requests[10] = {0x0000, 0x0400, 0x0800, 0x0409, 0x0009,
                                      0x0401, 0x040C, 0x0809, 0x0407, 0x0001};

/* Whom WM_NOTIFYFORMAT goes to (c, or p when to_parent), and whom wParam
 * names: 0 p, 1 o, 2 nobody, 3 c. */
static const Q62Notify q62_notifies[] = {
    {"nf_req_p", 0, 0, 4}, {"nf_zero_p", 0, 0, 0},   {"nf_query_p", 0, 0, 3},
    {"nf_req_o", 0, 1, 4}, {"nf_req_0", 0, 2, 4}, {"nf_top_req", 1, 3, 4},
    {"nf_five_p", 0, 0, 5},
};

/* Mode 0 leaves styleNew alone, 1 adds extra to it, 2 puts styleOld back.
 * The bits are ones a child of this class ignores. */
static const Q62StyleCase q62_styles[] = {
    {"st_add", GWL_STYLE, 0x0001, 1, 0x0002},
    {"st_veto", GWL_STYLE, 0x0004, 2, 0},
    {"st_keep", GWL_STYLE, 0x0008, 0, 0},
    {"st_same", GWL_STYLE, 0, 0, 0},
    {"ex_add", GWL_EXSTYLE, 0x00000010, 1, 0x00000004},
    {"ex_veto", GWL_EXSTYLE, 0x00010000, 2, 0},
};

static HINSTANCE q62_instance;
static HKEY q62_key;
static BYTE q62_big[Q62_BIG];
static char q62_text[64];
static char q62_field[32];
static char q62_long_name[Q62_LONG_NAME + 1];
static char q62_caption[32];
static int q62_tracing;
static int q62_rewrite;
static DWORD q62_extra;
static HWND q62_p;
static HWND q62_c;
static HWND q62_o;
static HWND q62_s;

/* What a font dialog found, read back once DialogBoxParamA has returned. */
static HFONT q62_font_set;
static LPARAM q62_font_redraw;
static DWORD q62_font_sets;
static HFONT q62_font_dialog;
static HFONT q62_font_static;
static LOGFONTA q62_logfont;
static int q62_logfont_got;
static TEXTMETRICA q62_metrics;
static char q62_face[40];
static int q62_face_length;
static RECT q62_units;
static SIZE q62_x_size;
static int q62_described_control;

/* ---- helpers --------------------------------------------------------------- */

static FARPROC q62_proc_of(const char *module, const char *name)
{
    HMODULE handle = GetModuleHandleA(module);

    return handle != NULL ? GetProcAddress(handle, name) : NULL;
}

static void q62_phase(const char *name)
{
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q62_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

/* Two hex digits of @p value at @p length in @p text; answers the new length. */
static DWORD q62_hex2(char *text, DWORD length, DWORD value)
{
    static const char table[] = "0123456789ABCDEF";

    text[length] = table[(value >> 4) & 0xF];
    text[length + 1] = table[value & 0xF];
    text[length + 2] = '\0';
    return length + 2;
}

/* A language or a scan code as hex digits, without the "0x" of probe_hex. */
static const char *q62_hex4(DWORD value)
{
    q62_hex2(q62_text, q62_hex2(q62_text, 0, (value >> 8) & 0xFF), value & 0xFF);
    return q62_text;
}

static const char *q62_byte(DWORD value)
{
    q62_hex2(q62_text, 0, value & 0xFF);
    return q62_text;
}

static void q62_answer(const char *name, long result, DWORD error)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", result);
    probe_u32("err", error);
    probe_end();
}

/* Call, read the last error, then print: the error belongs to the call. */
#define Q62_CALL(name, expression)                                                                \
    do {                                                                                          \
        long q62_r;                                                                               \
        DWORD q62_e;                                                                              \
        SetLastError(Q62_SENTINEL);                                                               \
        q62_r = (long) (expression);                                                              \
        q62_e = GetLastError();                                                                   \
        q62_answer((name), q62_r, q62_e);                                                         \
    } while (0)

static const char *q62_handle_word(HANDLE handle)
{
    if (handle == NULL) {
        return "null";
    }
    return handle == INVALID_HANDLE_VALUE ? "inv" : "set";
}

static const char *q62_relation(DWORD value, DWORD reference)
{
    if (value == 0) {
        return "zero";
    }
    return value == reference ? "same" : "other";
}

static void q62_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

static const IMAGE_NT_HEADERS *q62_headers(HMODULE module)
{
    const BYTE *base = (const BYTE *) module;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *) base;

    return (const IMAGE_NT_HEADERS *) (base + dos->e_lfanew);
}

/* ---- ver --------------------------------------------------------------------- */

static void q62_version(void)
{
    const IMAGE_NT_HEADERS *headers = q62_headers((HMODULE) q62_instance);

    probe_start("ver");
    probe_u32("sub", headers->OptionalHeader.Subsystem);
    probe_u32("major", headers->OptionalHeader.MajorSubsystemVersion);
    probe_u32("minor", headers->OptionalHeader.MinorSubsystemVersion);
    probe_end();
}

/* ---- atoms ------------------------------------------------------------------- */

static void q62_init_atoms(const char *name, DWORD size)
{
    BOOL answer;
    DWORD error;

    SetLastError(Q62_SENTINEL);
    answer = InitAtomTable(size);
    error = GetLastError();
    probe_start("iat");
    probe_str("f", name);
    probe_u32("n", size);
    probe_s32("r", (long) answer);
    probe_u32("err", error);
    probe_end();
}

static const char *q62_message_range(UINT message)
{
    return message >= 0xC000 && message <= 0xFFFF ? "C000-FFFF" : "other";
}

/* Deletes a global atom until it is gone; answers how many deletions it took. */
static DWORD q62_atom_gone(const char *name)
{
    DWORD count = 0;
    ATOM atom = GlobalFindAtomA(name);

    while (atom != 0 && count < 8) {
        GlobalDeleteAtom(atom);
        count++;
        atom = GlobalFindAtomA(name);
    }
    return count;
}

static void q62_atoms(void)
{
    char name[32];
    ATOM local;
    ATOM found;
    UINT length;
    UINT first;
    UINT first_again;
    ATOM first_global;
    ATOM second_global;
    UINT second;
    UINT second_again;
    ATOM deleted;
    DWORD error;

    q62_phase("atoms");
    /* Before anything in this process has made a local atom. */
    q62_init_atoms("first", 0);
    q62_init_atoms("big", 1000);
    q62_init_atoms("q42", 37);
    local = AddAtomA("W95T_Q62L");
    found = FindAtomA("W95T_Q62L");
    name[0] = '\0';
    length = GetAtomNameA(local, name, sizeof(name));
    probe_start("latom");
    probe_str("range", local >= 0xC000 ? "string" : "low");
    probe_str("find", q62_relation(found, local));
    probe_u32("len", length);
    probe_str("name", name);
    probe_end();
    q62_init_atoms("after", 0);
    Q62_CALL("ldel", DeleteAtom(local));

    first = RegisterWindowMessageA("W95T_Q62_M1");
    first_global = GlobalFindAtomA("W95T_Q62_M1");
    name[0] = '\0';
    length = GlobalGetAtomNameA((ATOM) first, name, sizeof(name));
    probe_start("rwm");
    probe_str("f", "m1");
    probe_str("range", q62_message_range(first));
    probe_str("gfind", q62_relation(first_global, first));
    probe_u32("glen", length);
    probe_str("gname", name);
    probe_end();

    second_global = GlobalAddAtomA("W95T_Q62_M2");
    second = RegisterWindowMessageA("W95T_Q62_M2");
    probe_start("rwm");
    probe_str("f", "m2");
    probe_str("range", q62_message_range(second));
    probe_str("vs_add", q62_relation(second, second_global));
    probe_end();

    SetLastError(Q62_SENTINEL);
    deleted = GlobalDeleteAtom(second_global);
    error = GetLastError();
    found = GlobalFindAtomA("W95T_Q62_M2");
    second_again = RegisterWindowMessageA("W95T_Q62_M2");
    probe_start("rwmdel");
    probe_str("f", "m2");
    probe_u32("del", deleted);
    probe_u32("err", error);
    probe_str("gfind", q62_relation(found, second_global));
    probe_str("again", q62_relation(second_again, second));
    probe_end();

    /* Only when the global table holds this name under that number: else the
     * number may be another program's global atom. */
    if (first_global == first) {
        SetLastError(Q62_SENTINEL);
        deleted = GlobalDeleteAtom((ATOM) first);
        error = GetLastError();
        found = GlobalFindAtomA("W95T_Q62_M1");
        first_again = RegisterWindowMessageA("W95T_Q62_M1");
        probe_start("rwmdel");
        probe_str("f", "m1");
        probe_u32("del", deleted);
        probe_u32("err", error);
        probe_str("gfind", q62_relation(found, first));
        probe_str("again", q62_relation(first_again, first));
        probe_end();
    } else {
        probe_start("rwmdel");
        probe_str("f", "m1");
        probe_str("del", "skip");
        probe_end();
    }

    /* The values are the machine's, so they have a line to themselves. */
    probe_start("rwmraw");
    probe_hex("m1", first);
    probe_hex("g2", second_global);
    probe_hex("m2", second);
    probe_end();

    probe_start("rwmgc");
    probe_u32("m1", q62_atom_gone("W95T_Q62_M1"));
    probe_u32("m2", q62_atom_gone("W95T_Q62_M2"));
    probe_end();
}

/* ---- keyname ----------------------------------------------------------------- */

static void q62_key_names(void)
{
    static const char *const keys[4] = {"p", "e", "pd", "ed"};
    char names[4][24];
    DWORD scan;
    DWORD variant;
    DWORD bad = 0;

    q62_phase("keyname");
    for (scan = 0; scan < 0x80; scan++) {
        for (variant = 0; variant < 4; variant++) {
            LONG lparam = (LONG) ((scan << 16) | ((variant & 1) << 24) | ((variant >> 1) << 25));
            DWORD index;
            DWORD length = 0;
            int answer;

            for (index = 0; index < 24; index++) {
                names[variant][index] = '\0';
            }
            answer = GetKeyNameTextA(lparam, names[variant], 21);
            names[variant][23] = '\0';
            while (names[variant][length] != '\0') {
                length++;
            }
            if ((DWORD) answer != length) {
                if (bad < Q62_KNR_LINES) {
                    probe_start("knr");
                    probe_str("s", q62_byte(scan));
                    probe_u32("v", variant);
                    probe_s32("r", answer);
                    probe_u32("len", length);
                    probe_end();
                }
                bad++;
            }
            /* No name of a key is this long; the line stays under 120 if one is. */
            names[variant][Q62_SHOWN] = '\0';
        }
        probe_start("kn");
        probe_str("s", q62_byte(scan));
        for (variant = 0; variant < 4; variant++) {
            probe_str(keys[variant], names[variant]);
        }
        probe_end();
    }
    probe_start("knsum");
    probe_u32("bad", bad);
    probe_end();
}

/* What a short buffer holds afterwards: the first 12 bytes, and how many
 * bytes past them were written at all. */
static void q62_key_shorts(void)
{
    char buffer[32];
    DWORD index;

    for (index = 0; index < sizeof(q62_shorts) / sizeof(q62_shorts[0]); index++) {
        DWORD at;
        DWORD past = 0;
        DWORD length = 0;
        int answer;

        for (at = 0; at < sizeof(buffer); at++) {
            buffer[at] = '#';
        }
        answer = GetKeyNameTextA((LONG) (q62_shorts[index].scan << 16), buffer,
                                 q62_shorts[index].size);
        for (at = 12; at < sizeof(buffer); at++) {
            if (buffer[at] != '#') {
                past++;
            }
        }
        for (at = 0; at < 12; at++) {
            length = q62_hex2(q62_field, length, (BYTE) buffer[at]);
        }
        probe_start("knshort");
        probe_str("s", q62_byte(q62_shorts[index].scan));
        probe_s32("n", q62_shorts[index].size);
        probe_s32("r", answer);
        probe_str("b", q62_field);
        probe_u32("past", past);
        probe_end();
    }
}

/* ---- mapvk -------------------------------------------------------------------- */

/* Sixteen codes a line, two hex digits each; a value past 0xFF prints "??"
 * there and whole on an "mvkx" line after. */
static void q62_map_rows(UINT mode, UINT count)
{
    char first[17];
    char second[17];
    DWORD values[16];
    UINT at;
    UINT index;

    for (at = 0; at < count; at += 16) {
        for (index = 0; index < 16; index++) {
            values[index] = MapVirtualKeyA(at + index, mode);
        }
        for (index = 0; index < 16; index++) {
            char *target = index < 8 ? first : second;
            DWORD place = (index % 8) * 2;

            if (values[index] > 0xFF) {
                target[place] = '?';
                target[place + 1] = '?';
                target[place + 2] = '\0';
            } else {
                q62_hex2(target, place, values[index]);
            }
        }
        probe_start("mvk");
        probe_u32("m", mode);
        probe_str("at", q62_byte(at));
        probe_str("v0", first);
        probe_str("v1", second);
        probe_end();
        for (index = 0; index < 16; index++) {
            if (values[index] > 0xFF) {
                probe_start("mvkx");
                probe_u32("m", mode);
                probe_str("code", q62_byte(at + index));
                probe_hex("v", values[index]);
                probe_end();
            }
        }
    }
}

static void q62_map_vk(void)
{
    q62_phase("mapvk");
    q62_map_rows(0, 256);
    q62_map_rows(1, 128);
    q62_map_rows(2, 256);
    q62_map_rows(3, 128);
}

/* ---- registry ------------------------------------------------------------------ */

/* One value of @p size bytes in a new subkey "a", which goes again at once,
 * so no attempt sees what an earlier one left. */
static LONG q62_try_value(const char *name, DWORD size, DWORD *error, DWORD *queried)
{
    HKEY key = NULL;
    LONG answer;
    DWORD type = 0;
    DWORD got = 0;

    *error = 0;
    *queried = 0;
    if (RegCreateKeyA(q62_key, "a", &key) != ERROR_SUCCESS) {
        return -1;
    }
    SetLastError(Q62_SENTINEL);
    answer = RegSetValueExA(key, name, 0, REG_BINARY, q62_big, size);
    *error = GetLastError();
    if (answer == ERROR_SUCCESS &&
        RegQueryValueExA(key, (LPSTR) name, NULL, &type, NULL, &got) == ERROR_SUCCESS) {
        *queried = got;
    }
    RegCloseKey(key);
    RegDeleteKeyA(q62_key, "a");
    return answer;
}

static LONG q62_value_line(const char *tag, const char *name, DWORD size)
{
    DWORD error;
    DWORD queried;
    LONG answer = q62_try_value(name, size, &error, &queried);

    probe_start("vmax");
    probe_str("f", tag);
    probe_u32("n", size);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_u32("q", queried);
    probe_end();
    return answer;
}

/* Q58REG: 16301 bytes were taken and 16384 refused with 87. */
static void q62_value_bound(const char *tag, const char *name)
{
    DWORD low = 15000;
    DWORD high = 16384;

    if (q62_value_line(tag, name, low) != ERROR_SUCCESS ||
        q62_value_line(tag, name, high) == ERROR_SUCCESS) {
        probe_start("vmaxr");
        probe_str("f", tag);
        probe_str("bisect", "no");
        probe_end();
        return;
    }
    while (high - low > 1) {
        DWORD middle = low + (high - low) / 2;

        if (q62_value_line(tag, name, middle) == ERROR_SUCCESS) {
            low = middle;
        } else {
            high = middle;
        }
    }
    probe_start("vmaxr");
    probe_str("f", tag);
    probe_u32("max", low);
    probe_u32("refused", high);
    probe_end();
}

/* A new subkey "t" given three values of 16000 bytes (Q58REG: a fourth was
 * refused with 14), then a fourth of @p fourth bytes. With @p extras, two
 * more tries follow while the four are still there: a fifth value of no
 * bytes and of one byte. */
static LONG q62_try_total(DWORD fourth, DWORD *error, DWORD *kept, int extras)
{
    static const char *const names[3] = {"v0", "v1", "v2"};
    HKEY key = NULL;
    LONG answer;
    LONG empty;
    LONG one;
    DWORD empty_error;
    DWORD one_error;
    DWORD index;

    *error = 0;
    *kept = 0;
    if (RegCreateKeyA(q62_key, "t", &key) != ERROR_SUCCESS) {
        return -1;
    }
    for (index = 0; index < 3; index++) {
        if (RegSetValueExA(key, names[index], 0, REG_BINARY, q62_big, Q62_EACH) ==
            ERROR_SUCCESS) {
            (*kept)++;
        }
    }
    SetLastError(Q62_SENTINEL);
    answer = RegSetValueExA(key, "v3", 0, REG_BINARY, q62_big, fourth);
    *error = GetLastError();
    if (extras) {
        SetLastError(Q62_SENTINEL);
        empty = RegSetValueExA(key, "v4", 0, REG_BINARY, q62_big, 0);
        empty_error = GetLastError();
        RegDeleteValueA(key, "v4");
        SetLastError(Q62_SENTINEL);
        one = RegSetValueExA(key, "v4", 0, REG_BINARY, q62_big, 1);
        one_error = GetLastError();
        probe_start("ktotx");
        probe_u32("n", fourth);
        probe_s32("r", answer);
        probe_s32("v4z", empty);
        probe_u32("ez", empty_error);
        probe_s32("v4b", one);
        probe_u32("eb", one_error);
        probe_end();
    }
    RegCloseKey(key);
    RegDeleteKeyA(q62_key, "t");
    return answer;
}

static LONG q62_total_line(DWORD fourth)
{
    DWORD error;
    DWORD kept;
    LONG answer = q62_try_total(fourth, &error, &kept, 0);

    probe_start("ktot");
    probe_u32("n", fourth);
    probe_u32("kept", kept);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_end();
    return answer;
}

static void q62_total_bound(void)
{
    DWORD low = 1;
    DWORD high = Q62_EACH;
    DWORD error;
    DWORD kept;

    if (q62_total_line(low) != ERROR_SUCCESS || q62_total_line(high) == ERROR_SUCCESS) {
        probe_start("ktotr");
        probe_str("bisect", "no");
        probe_end();
        return;
    }
    while (high - low > 1) {
        DWORD middle = low + (high - low) / 2;

        if (q62_total_line(middle) == ERROR_SUCCESS) {
            low = middle;
        } else {
            high = middle;
        }
    }
    probe_start("ktotr");
    probe_u32("each", Q62_EACH);
    probe_u32("max", low);
    probe_u32("refused", high);
    probe_end();
    q62_try_total(low, &error, &kept, 1);
}

static void q62_registry_end(void)
{
    HKEY parent = NULL;
    DWORD subkeys = 0;
    DWORD values = 0;

    if (q62_key == NULL) {
        return;
    }
    RegCloseKey(q62_key);
    Q62_CALL("del_key", RegDeleteKeyA(HKEY_CURRENT_USER, Q62_KEY));
    /* W95T is every probe's; it goes only if nothing else is in it. */
    if (RegOpenKeyA(HKEY_CURRENT_USER, Q62_PARENT, &parent) == ERROR_SUCCESS) {
        LONG answer = RegQueryInfoKeyA(parent, NULL, NULL, NULL, &subkeys, NULL, NULL, &values,
                                       NULL, NULL, NULL, NULL);

        RegCloseKey(parent);
        if (answer == ERROR_SUCCESS && subkeys == 0 && values == 0) {
            RegDeleteKeyA(HKEY_CURRENT_USER, Q62_PARENT);
        }
    }
}

static void q62_registry(void)
{
    DWORD index;
    DWORD disposition = 0;
    LONG answer;

    q62_phase("registry");
    for (index = 0; index < Q62_BIG; index++) {
        q62_big[index] = (BYTE) (index * 7 + 1);
    }
    for (index = 0; index < Q62_LONG_NAME; index++) {
        q62_long_name[index] = 'v';
    }
    q62_long_name[Q62_LONG_NAME] = '\0';
    Q62_CALL("del_old", RegDeleteKeyA(HKEY_CURRENT_USER, Q62_KEY));
    answer = RegCreateKeyExA(HKEY_CURRENT_USER, Q62_KEY, 0, "", REG_OPTION_NON_VOLATILE,
                             KEY_ALL_ACCESS, NULL, &q62_key, &disposition);
    probe_start("create");
    probe_s32("r", answer);
    probe_u32("disp", disposition);
    probe_end();
    if (answer != ERROR_SUCCESS) {
        return;
    }
    q62_value_bound("nm1", "b");
    q62_value_bound("nm40", q62_long_name);
    q62_total_bound();
    q62_registry_end();
}

/* ---- named --------------------------------------------------------------------- */

static void q62_named_line(const char *name, HANDLE handle, DWORD error)
{
    probe_start("nobj");
    probe_str("f", name);
    probe_str("h", q62_handle_word(handle));
    probe_u32("err", error);
    probe_end();
}

/* Make, read the last error, print, and close what came back unless asked to keep it. */
static HANDLE q62_named_call(const char *name, HANDLE handle, int keep)
{
    DWORD error = GetLastError();

    q62_named_line(name, handle, error);
    if (!keep && handle != NULL && handle != INVALID_HANDLE_VALUE) {
        CloseHandle(handle);
        return NULL;
    }
    return handle;
}

/* OpenEventA is taken by name, so that the probe still starts where it is missing. */
static void q62_open_event(Q62OpenEvent open_event, const char *name, const char *object)
{
    if (open_event == NULL) {
        q62_missing("nobj", "OpenEventA");
        return;
    }
    SetLastError(Q62_SENTINEL);
    q62_named_call(name, open_event(EVENT_ALL_ACCESS, FALSE, object), 0);
}

static void q62_console_handle(const char *name, const char *device)
{
    Q62GetFileType get_type = (Q62GetFileType) q62_proc_of("KERNEL32.DLL", "GetFileType");
    HANDLE handle;
    DWORD error;
    DWORD size = 0;
    DWORD high = 0;
    DWORD size_error = 0;
    DWORD type = 0;
    int opened;

    SetLastError(Q62_SENTINEL);
    handle = CreateFileA(device, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                         NULL, OPEN_EXISTING, 0, NULL);
    error = GetLastError();
    opened = handle != NULL && handle != INVALID_HANDLE_VALUE;
    if (opened) {
        SetLastError(Q62_SENTINEL);
        size = GetFileSize(handle, &high);
        size_error = GetLastError();
        if (get_type != NULL) {
            type = get_type(handle);
        }
        CloseHandle(handle);
    }
    probe_start("con");
    probe_str("f", name);
    probe_str("h", q62_handle_word(handle));
    probe_u32("err", error);
    if (opened) {
        probe_hex("size", size);
        probe_u32("high", high);
        probe_u32("serr", size_error);
        if (get_type != NULL) {
            probe_u32("type", type);
        } else {
            probe_str("type", "missing");
        }
    }
    probe_end();
}

static void q62_named(void)
{
    Q62OpenEvent open_event = (Q62OpenEvent) q62_proc_of("KERNEL32.DLL", "OpenEventA");
    HANDLE event;
    HANDLE mapping;

    q62_phase("named");
    SetLastError(Q62_SENTINEL);
    event = q62_named_call("ev", CreateEventA(NULL, TRUE, FALSE, "W95T_Q62_E"), 1);
    SetLastError(Q62_SENTINEL);
    mapping = q62_named_call("map",
                             CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0,
                                                4096, "W95T_Q62_M"),
                             1);
    q62_open_event(open_event, "openev_ev", "W95T_Q62_E");
    SetLastError(Q62_SENTINEL);
    q62_named_call("openmap_map", OpenFileMappingA(FILE_MAP_READ, FALSE, "W95T_Q62_M"), 0);
    SetLastError(Q62_SENTINEL);
    q62_named_call("ev_again", CreateEventA(NULL, TRUE, FALSE, "W95T_Q62_E"), 0);
    SetLastError(Q62_SENTINEL);
    q62_named_call("map_on_ev",
                   CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096,
                                      "W95T_Q62_E"),
                   0);
    SetLastError(Q62_SENTINEL);
    q62_named_call("ev_on_map", CreateEventA(NULL, TRUE, FALSE, "W95T_Q62_M"), 0);
    SetLastError(Q62_SENTINEL);
    q62_named_call("openmap_ev", OpenFileMappingA(FILE_MAP_READ, FALSE, "W95T_Q62_E"), 0);
    q62_open_event(open_event, "openev_map", "W95T_Q62_M");
    if (event != NULL) {
        CloseHandle(event);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    q62_open_event(open_event, "openev_gone", "W95T_Q62_E");
    SetLastError(Q62_SENTINEL);
    q62_named_call("openmap_gone", OpenFileMappingA(FILE_MAP_READ, FALSE, "W95T_Q62_M"), 0);
}

/*
 * CONOUT$ and CONIN$ as this program finds them (a windowed program has no
 * console), then in a console of its own, made and freed as Q57CON does: the
 * standard handles are put back after AllocConsole, so that the trace keeps
 * going to TSTRUN's file. Last, so that a console window cannot touch any
 * other phase; a console made here is the only one freed.
 */
static void q62_console(void)
{
    HANDLE in_before = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE out_before = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE err_before = GetStdHandle(STD_ERROR_HANDLE);
    BOOL made;
    DWORD error;

    q62_phase("console");
    q62_console_handle("out", "CONOUT$");
    q62_console_handle("in", "CONIN$");
    SetLastError(Q62_SENTINEL);
    made = AllocConsole();
    error = GetLastError();
    SetStdHandle(STD_INPUT_HANDLE, in_before);
    SetStdHandle(STD_OUTPUT_HANDLE, out_before);
    SetStdHandle(STD_ERROR_HANDLE, err_before);
    probe_start("alloc");
    probe_u32("r", (DWORD) made);
    probe_u32("err", error);
    probe_end();
    if (made) {
        q62_console_handle("out_c", "CONOUT$");
        q62_console_handle("in_c", "CONIN$");
        Q62_CALL("free", FreeConsole());
    }
}

/* ---- ordinal -------------------------------------------------------------------- */

static void q62_address_field(const char *key, FARPROC address, HMODULE module)
{
    if (address == NULL) {
        probe_str(key, "null");
    } else {
        probe_hex(key, (DWORD) address - (DWORD) module);
    }
}

static void q62_ordinals(void)
{
    DWORD which;

    q62_phase("ordinal");
    for (which = 0; which < 4; which++) {
        const Q62Dll *dll = &q62_dlls[which];
        HMODULE module = GetModuleHandleA(dll->file);
        DWORD index;

        if (module == NULL) {
            q62_missing("ord", dll->file);
            continue;
        }
        for (index = 0; index < 8 && dll->ordinals[index] != 0; index++) {
            FARPROC address;
            DWORD error;

            SetLastError(Q62_SENTINEL);
            address = GetProcAddress(module, (LPCSTR) (DWORD) dll->ordinals[index]);
            error = GetLastError();
            probe_start("ord");
            probe_str("d", dll->tag);
            probe_u32("o", dll->ordinals[index]);
            q62_address_field("r", address, module);
            probe_u32("err", error);
            probe_end();
        }
        for (index = 0; index < 2; index++) {
            FARPROC by_name = GetProcAddress(module, dll->names[index]);

            probe_start("ordn");
            probe_str("d", dll->tag);
            probe_str("n", dll->names[index]);
            q62_address_field("r", by_name, module);
            probe_end();
        }
    }
}

/* ---- language ------------------------------------------------------------------- */

/* The language a resource says it is in, or "-" when none was found. */
static void q62_resource_tag(HRSRC found, char *tag)
{
    HGLOBAL loaded;
    const char *data;
    DWORD size;
    DWORD index;

    tag[0] = '-';
    tag[1] = '\0';
    if (found == NULL) {
        return;
    }
    loaded = LoadResource(q62_instance, found);
    data = loaded != NULL ? (const char *) LockResource(loaded) : NULL;
    size = SizeofResource(q62_instance, found);
    if (data == NULL) {
        tag[0] = '?';
        return;
    }
    for (index = 0; index < size && index < 8; index++) {
        tag[index] = data[index] >= ' ' && data[index] <= '~' ? data[index] : '?';
    }
    tag[index] = '\0';
}

static BOOL CALLBACK q62_language_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) wparam;
    (void) lparam;
    if (message == WM_INITDIALOG) {
        GetWindowTextA(dialog, q62_caption, sizeof(q62_caption));
        EndDialog(dialog, Q62_DIALOG_ANSWER);
        return TRUE;
    }
    return FALSE;
}

static void q62_languages(void)
{
    Q62FindResourceEx find_ex =
        (Q62FindResourceEx) q62_proc_of("KERNEL32.DLL", "FindResourceExA");
    char tag[12];
    WORD id;
    DWORD index;

    q62_phase("language");
    for (id = 201; id <= 206; id++) {
        q62_resource_tag(FindResourceA(q62_instance, MAKEINTRESOURCE(id), RT_RCDATA), tag);
        probe_start("rl");
        probe_u32("id", id);
        probe_str("r", tag);
        probe_end();
        if (find_ex == NULL) {
            continue;
        }
        for (index = 0; index < sizeof(q62_requests) / sizeof(q62_requests[0]); index++) {
            q62_resource_tag(find_ex(q62_instance, RT_RCDATA, MAKEINTRESOURCE(id),
                                     q62_requests[index]),
                             tag);
            probe_start("rlx");
            probe_u32("id", id);
            probe_str("q", q62_hex4(q62_requests[index]));
            probe_str("r", tag);
            probe_end();
        }
    }
    if (find_ex == NULL) {
        q62_missing("rlx", "FindResourceExA");
    }
    for (id = 16; id <= 48; id += 16) {
        int length;

        q62_caption[0] = '\0';
        length = LoadStringA(q62_instance, id, q62_caption, sizeof(q62_caption));
        probe_start("rlstr");
        probe_u32("id", id);
        probe_s32("r", length);
        probe_str("t", q62_caption);
        probe_end();
    }
    for (id = 301; id <= 304; id++) {
        HMENU menu = LoadMenuA(q62_instance, MAKEINTRESOURCE(id));
        int length = 0;

        q62_caption[0] = '\0';
        if (menu != NULL) {
            length = GetMenuStringA(menu, 0, q62_caption, sizeof(q62_caption), MF_BYPOSITION);
            DestroyMenu(menu);
        }
        probe_start("rlmenu");
        probe_u32("id", id);
        probe_set("h", menu);
        probe_s32("r", length);
        probe_str("t", q62_caption);
        probe_end();
    }
    for (id = 401; id <= 404; id++) {
        int answer;
        DWORD error;

        q62_caption[0] = '\0';
        SetLastError(Q62_SENTINEL);
        answer = DialogBoxParamA(q62_instance, MAKEINTRESOURCE(id), NULL,
                                 (DLGPROC) q62_language_proc, 0);
        error = GetLastError();
        probe_start("rldlg");
        probe_u32("id", id);
        probe_s32("r", answer);
        if (answer != Q62_DIALOG_ANSWER) {
            probe_u32("err", error);
        }
        probe_str("t", q62_caption);
        probe_end();
    }
}

/* ---- window classes ------------------------------------------------------------- */

static LRESULT CALLBACK q62_trace_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = q62_tracing && probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == Q62_WM_STYLECHANGING && window == q62_s && q62_rewrite != 0 && lparam != 0) {
        Q62Style *style = (Q62Style *) lparam;

        if (q62_rewrite == 1) {
            style->new_style |= q62_extra;
        } else {
            style->new_style = style->old_style;
        }
        probe_start("styw");
        probe_hex("new", style->new_style);
        probe_end();
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static LRESULT CALLBACK q62_plain_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static LRESULT CALLBACK q62_font_control(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_SETFONT) {
        q62_font_sets++;
        q62_font_set = (HFONT) wparam;
        q62_font_redraw = lparam;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q62_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q62_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

/* ---- prop ----------------------------------------------------------------------- */

static void q62_prop_line(const char *step, long answer, const char *name, ATOM reference)
{
    ATOM found = GlobalFindAtomA(name);

    probe_start("prop");
    probe_str("step", step);
    probe_s32("r", answer);
    probe_str("find", q62_relation(found, reference));
    probe_end();
}

static void q62_props(void)
{
    HWND window = CreateWindowExA(0, Q62_PLAIN_CLASS, "w", WS_OVERLAPPED, 0, 0, 60, 40, NULL,
                                  NULL, q62_instance, NULL);
    HWND other = CreateWindowExA(0, Q62_PLAIN_CLASS, "w2", WS_OVERLAPPED, 0, 0, 60, 40, NULL,
                                 NULL, q62_instance, NULL);
    ATOM first;
    ATOM held;
    long answer;

    q62_phase("prop");
    q62_prop_line("before", 0, Q62_PROP, 0);
    answer = (long) SetPropA(window, Q62_PROP, (HANDLE) 1);
    first = GlobalFindAtomA(Q62_PROP);
    q62_prop_line("set1", answer, Q62_PROP, first);
    answer = (long) SetPropA(window, Q62_PROP, (HANDLE) 2);
    q62_prop_line("set2", answer, Q62_PROP, first);
    answer = (long) GetPropA(window, Q62_PROP);
    q62_prop_line("get", answer, Q62_PROP, first);
    answer = (long) RemovePropA(window, Q62_PROP);
    q62_prop_line("remove1", answer, Q62_PROP, first);
    answer = (long) RemovePropA(window, Q62_PROP);
    q62_prop_line("remove2", answer, Q62_PROP, first);
    answer = (long) SetPropA(window, Q62_PROP, (HANDLE) 3);
    q62_prop_line("set3", answer, Q62_PROP, first);
    answer = (long) DestroyWindow(window);
    q62_prop_line("destroy", answer, Q62_PROP, first);
    probe_start("propgc");
    probe_str("f", "plain");
    probe_u32("n", q62_atom_gone(Q62_PROP));
    probe_end();

    /* The same with this program holding an atom of the name first. */
    held = GlobalAddAtomA(Q62_PROP_HELD);
    answer = (long) SetPropA(other, Q62_PROP_HELD, (HANDLE) 1);
    q62_prop_line("h_set", answer, Q62_PROP_HELD, held);
    answer = (long) RemovePropA(other, Q62_PROP_HELD);
    q62_prop_line("h_remove", answer, Q62_PROP_HELD, held);
    answer = (long) GlobalDeleteAtom(held);
    q62_prop_line("h_delete", answer, Q62_PROP_HELD, held);
    held = GlobalAddAtomA(Q62_PROP_HELD);
    answer = (long) SetPropA(other, Q62_PROP_HELD, (HANDLE) 2);
    q62_prop_line("h_set2", answer, Q62_PROP_HELD, held);
    answer = (long) DestroyWindow(other);
    q62_prop_line("h_destroy", answer, Q62_PROP_HELD, held);
    answer = (long) GlobalDeleteAtom(held);
    q62_prop_line("h_delete2", answer, Q62_PROP_HELD, held);
    probe_start("propgc");
    probe_str("f", "held");
    probe_u32("n", q62_atom_gone(Q62_PROP_HELD));
    probe_end();
}

/* ---- notify and style ---------------------------------------------------------------- */

static HWND q62_about(int about)
{
    switch (about) {
    case 0:
        return q62_p;
    case 1:
        return q62_o;
    case 3:
        return q62_c;
    default:
        return NULL;
    }
}

static void q62_notify(void)
{
    DWORD index;

    q62_phase("notify");
    for (index = 0; index < sizeof(q62_notifies) / sizeof(q62_notifies[0]); index++) {
        const Q62Notify *one = &q62_notifies[index];
        HWND target = one->to_parent ? q62_p : q62_c;
        LRESULT result;

        probe_phase(one->name);
        q62_tracing = 1;
        result = SendMessageA(target, Q62_WM_NOTIFYFORMAT, (WPARAM) q62_about(one->about),
                              one->command);
        q62_tracing = 0;
        probe_start("nfr");
        probe_str("case", one->name);
        probe_hex("r", (DWORD) result);
        probe_end();
    }
    probe_phase("nf_end");
}

static void q62_style(void)
{
    DWORD index;

    q62_phase("style");
    for (index = 0; index < sizeof(q62_styles) / sizeof(q62_styles[0]); index++) {
        const Q62StyleCase *one = &q62_styles[index];
        DWORD old = (DWORD) GetWindowLongA(q62_s, one->index);
        DWORD answer;
        DWORD error;
        DWORD now;

        probe_phase(one->name);
        q62_rewrite = one->mode;
        q62_extra = one->extra;
        q62_tracing = 1;
        SetLastError(Q62_SENTINEL);
        answer = (DWORD) SetWindowLongA(q62_s, one->index, (LONG) (old | one->add));
        error = GetLastError();
        q62_tracing = 0;
        q62_rewrite = 0;
        now = (DWORD) GetWindowLongA(q62_s, one->index);
        probe_start("styr");
        probe_str("case", one->name);
        probe_hex("old", old);
        probe_hex("set", answer);
        probe_hex("get", now);
        probe_u32("err", error);
        probe_end();
    }
    probe_phase("st_end");
}

static void q62_windows(void)
{
    q62_phase("windows");
    q62_p = CreateWindowExA(0, Q62_TRACE_CLASS, "p", WS_OVERLAPPED, 10, 10, 200, 120, NULL, NULL,
                            q62_instance, NULL);
    probe_name_window(q62_p, "p");
    q62_c = CreateWindowExA(0, Q62_TRACE_CLASS, "c", WS_CHILD | WS_VISIBLE, 4, 4, 60, 30, q62_p,
                            (HMENU) 5, q62_instance, NULL);
    probe_name_window(q62_c, "c");
    q62_s = CreateWindowExA(0, Q62_TRACE_CLASS, "s", WS_CHILD | WS_VISIBLE, 70, 4, 60, 30, q62_p,
                            (HMENU) 6, q62_instance, NULL);
    probe_name_window(q62_s, "s");
    q62_o = CreateWindowExA(0, Q62_TRACE_CLASS, "o", WS_OVERLAPPED, 220, 10, 100, 80, NULL, NULL,
                            q62_instance, NULL);
    probe_name_window(q62_o, "o");
    q62_pump();
    probe_start("made");
    probe_set("p", q62_p);
    probe_set("c", q62_c);
    probe_set("s", q62_s);
    probe_set("o", q62_o);
    probe_end();
}

static void q62_windows_end(void)
{
    DestroyWindow(q62_o);
    DestroyWindow(q62_p);
    q62_pump();
}

/* ---- dlgfont ---------------------------------------------------------------------- */

static BOOL CALLBACK q62_font_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) wparam;
    (void) lparam;
    if (message == WM_INITDIALOG) {
        HFONT described;
        HDC dc;
        HGDIOBJ old;

        q62_font_dialog = (HFONT) SendMessageA(dialog, WM_GETFONT, 0, 0);
        q62_font_static = (HFONT) SendMessageA(GetDlgItem(dialog, 102), WM_GETFONT, 0, 0);
        q62_units.left = 0;
        q62_units.top = 0;
        q62_units.right = 4;
        q62_units.bottom = 8;
        MapDialogRect(dialog, &q62_units);
        /* The font the control was handed; the dialog's only if it was handed none. */
        q62_described_control = q62_font_set != NULL;
        described = q62_described_control ? q62_font_set : q62_font_dialog;
        q62_logfont_got = 0;
        if (described != NULL) {
            q62_logfont_got = GetObjectA(described, sizeof(q62_logfont), &q62_logfont);
        }
        dc = GetDC(dialog);
        old = SelectObject(dc, described != NULL ? (HGDIOBJ) described
                                                 : GetStockObject(SYSTEM_FONT));
        q62_face_length = GetTextFaceA(dc, sizeof(q62_face), q62_face);
        GetTextMetricsA(dc, &q62_metrics);
        GetTextExtentPoint32A(dc, "x", 1, &q62_x_size);
        SelectObject(dc, old);
        ReleaseDC(dialog, dc);
        EndDialog(dialog, Q62_DIALOG_ANSWER);
        return TRUE;
    }
    return FALSE;
}

/* A LOGFONT on two lines: what CreateFontA was asked, as GetObjectA reads it back. */
static void q62_logfont_lines(const char *name, int got, const LOGFONTA *font)
{
    probe_start("dlf");
    probe_str("t", name);
    probe_s32("got", got);
    probe_s32("h", font->lfHeight);
    probe_s32("w", font->lfWidth);
    probe_s32("wt", font->lfWeight);
    probe_u32("it", font->lfItalic);
    probe_u32("cs", font->lfCharSet);
    probe_end();
    probe_start("dlf2");
    probe_str("t", name);
    probe_u32("op", font->lfOutPrecision);
    probe_u32("cp", font->lfClipPrecision);
    probe_u32("q", font->lfQuality);
    probe_u32("pf", font->lfPitchAndFamily);
    probe_str("face", font->lfFaceName);
    probe_end();
}

static void q62_dialog_font(const char *name, const char *template_name)
{
    HGDIOBJ gui = GetStockObject(Q62_DEFAULT_GUI_FONT);
    HGDIOBJ system = GetStockObject(SYSTEM_FONT);
    int answer;

    q62_font_set = NULL;
    q62_font_redraw = 0;
    q62_font_sets = 0;
    q62_font_dialog = NULL;
    q62_font_static = NULL;
    probe_zero(&q62_logfont, sizeof(q62_logfont));
    probe_zero(&q62_metrics, sizeof(q62_metrics));
    probe_zero(&q62_units, sizeof(q62_units));
    probe_zero(&q62_x_size, sizeof(q62_x_size));
    q62_face[0] = '\0';
    q62_face_length = 0;
    q62_described_control = 0;
    answer = DialogBoxParamA(q62_instance, template_name, NULL, (DLGPROC) q62_font_proc, 0);
    probe_start("dfont");
    probe_str("t", name);
    probe_s32("r", answer);
    probe_u32("sets", q62_font_sets);
    probe_str("ctl_dlg", q62_relation((DWORD) q62_font_set, (DWORD) q62_font_dialog));
    probe_str("ctl_gui", q62_relation((DWORD) q62_font_set, (DWORD) gui));
    probe_str("ctl_sys", q62_relation((DWORD) q62_font_set, (DWORD) system));
    probe_str("st_dlg", q62_relation((DWORD) q62_font_static, (DWORD) q62_font_dialog));
    probe_end();
    q62_logfont_lines(name, q62_logfont_got, &q62_logfont);
    probe_start("dtm");
    probe_str("t", name);
    probe_s32("fr", q62_face_length);
    probe_str("face", q62_face);
    probe_end();
    probe_start("dtm1");
    probe_str("t", name);
    probe_s32("h", q62_metrics.tmHeight);
    probe_s32("asc", q62_metrics.tmAscent);
    probe_s32("il", q62_metrics.tmInternalLeading);
    probe_s32("el", q62_metrics.tmExternalLeading);
    probe_end();
    probe_start("dtm2");
    probe_str("t", name);
    probe_s32("ave", q62_metrics.tmAveCharWidth);
    probe_s32("max", q62_metrics.tmMaxCharWidth);
    probe_s32("wt", q62_metrics.tmWeight);
    probe_u32("pf", q62_metrics.tmPitchAndFamily);
    probe_u32("cs", q62_metrics.tmCharSet);
    probe_end();
    probe_start("dunit");
    probe_str("t", name);
    probe_str("of", q62_described_control ? "ctl" : "dlg");
    probe_s32("redraw", (long) q62_font_redraw);
    probe_s32("x", q62_x_size.cx);
    probe_point("unit", q62_units.right, q62_units.bottom);
    probe_end();
}

static void q62_dialog_fonts(void)
{
    LOGFONTA font;
    int got;

    q62_phase("dlgfont");
    q62_dialog_font("shell", "Q62F1");
    q62_dialog_font("sans", "Q62F2");
    probe_zero(&font, sizeof(font));
    got = GetObjectA(GetStockObject(Q62_DEFAULT_GUI_FONT), sizeof(font), &font);
    q62_logfont_lines("gui", got, &font);
}

/* ---- children ------------------------------------------------------------------------ */

static void q62_class_line(const char *when, HMODULE module, DWORD proc, HINSTANCE *owner)
{
    WNDCLASSA by_module;
    WNDCLASSA by_exe;
    WNDCLASSA by_null;
    const WNDCLASSA *use = NULL;
    BOOL found_module;
    BOOL found_exe;
    BOOL found_null;

    probe_zero(&by_module, sizeof(by_module));
    probe_zero(&by_exe, sizeof(by_exe));
    probe_zero(&by_null, sizeof(by_null));
    found_module = GetClassInfoA((HINSTANCE) module, Q62_DLL_CLASS, &by_module);
    found_exe = GetClassInfoA(q62_instance, Q62_DLL_CLASS, &by_exe);
    found_null = GetClassInfoA(NULL, Q62_DLL_CLASS, &by_null);
    if (found_module) {
        use = &by_module;
    } else if (found_exe) {
        use = &by_exe;
    } else if (found_null) {
        use = &by_null;
    }
    if (owner != NULL) {
        *owner = use != NULL ? use->hInstance : NULL;
    }
    probe_start("gci");
    probe_str("when", when);
    probe_u32("dll", (DWORD) found_module);
    probe_u32("exe", (DWORD) found_exe);
    probe_u32("null", (DWORD) found_null);
    if (use != NULL) {
        probe_str("proc", q62_relation((DWORD) use->lpfnWndProc, proc));
        probe_str("inst", q62_relation((DWORD) use->hInstance, (DWORD) module));
        probe_hex("st", use->style);
    }
    probe_end();
}

/* The DLL's own view of its attach: its class atom (as set or not), the
 * error RegisterClassA left, how many attaches it saw, and its version. */
static DWORD q62_dll_state(const char *when, HMODULE module)
{
    Q62DllState state = (Q62DllState) GetProcAddress(module, "Q62DllState");
    const IMAGE_NT_HEADERS *headers = q62_headers(module);
    DWORD proc = 0;

    probe_start("dllst");
    probe_str("when", when);
    if (state == NULL) {
        probe_str("state", "missing");
    } else {
        proc = state(Q62_STATE_PROC);
        probe_set("atom", (const void *) state(Q62_STATE_ATOM));
        probe_u32("rerr", state(Q62_STATE_ERROR));
        probe_u32("att", state(Q62_STATE_ATTACHES));
    }
    probe_u32("major", headers->OptionalHeader.MajorSubsystemVersion);
    probe_u32("minor", headers->OptionalHeader.MinorSubsystemVersion);
    probe_end();
    return proc;
}

static void q62_dll_line(const char *when, HMODULE module, DWORD error, HMODULE earlier)
{
    probe_start("dll");
    probe_str("when", when);
    probe_set("h", module);
    probe_u32("err", error);
    if (earlier != NULL) {
        probe_str("same", module == earlier ? "yes" : "no");
    }
    probe_end();
}

/* Never makes a window of the class: after the first FreeLibrary its
 * procedure may be gone. */
static void q62_dll_child(void)
{
    static const char file[] = Q62_DLL_FILE;
    Q62UnregisterClass unregister_class =
        (Q62UnregisterClass) q62_proc_of("USER32.DLL", "UnregisterClassA");
    char path[MAX_PATH + 16];
    DWORD length;
    DWORD index;
    HMODULE first;
    HMODULE second;
    HINSTANCE owner = NULL;
    DWORD proc;
    DWORD error;

    q62_phase("dllcls");
    length = GetModuleFileNameA(NULL, path, MAX_PATH);
    while (length > 0 && path[length - 1] != '\\') {
        length--;
    }
    for (index = 0; file[index] != '\0'; index++) {
        path[length + index] = file[index];
    }
    path[length + index] = '\0';

    SetLastError(Q62_SENTINEL);
    first = LoadLibraryA(path);
    error = GetLastError();
    q62_dll_line("load1", first, error, NULL);
    if (first == NULL) {
        ExitProcess(0);
    }
    proc = q62_dll_state("load1", first);
    q62_class_line("load1", first, proc, NULL);
    Q62_CALL("free1", FreeLibrary(first));
    q62_class_line("free1", first, proc, &owner);

    SetLastError(Q62_SENTINEL);
    second = LoadLibraryA(path);
    error = GetLastError();
    q62_dll_line("load2", second, error, first);
    if (second == NULL) {
        ExitProcess(0);
    }
    proc = q62_dll_state("load2", second);
    q62_class_line("load2", second, proc, &owner);
    if (unregister_class != NULL) {
        Q62_CALL("unreg", unregister_class(Q62_DLL_CLASS, owner != NULL ? owner : second));
    } else {
        q62_missing("unreg", "UnregisterClassA");
    }
    q62_class_line("unreg", second, proc, NULL);
    Q62_CALL("free2", FreeLibrary(second));
    q62_class_line("free2", second, proc, NULL);
    ExitProcess(0);
}

static void q62_owner_line(const char *object, const char *owner, long answer, DWORD error,
                           DWORD type)
{
    probe_start("own");
    probe_str("o", object);
    probe_str("w", owner);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_u32("type", type);
    probe_end();
}

/* Owners: none, a bogus one, the process's pseudo-handle, then this
 * program's instance, so that each object ends up owned as it began. */
static void q62_owner_child(void)
{
    static const char *const object_names[4] = {"pen", "brush", "font", "bitmap"};
    static const char *const owner_names[4] = {"null", "bogus", "proc", "inst"};
    Q62SetObjectOwner set_owner =
        (Q62SetObjectOwner) q62_proc_of("GDI32.DLL", "SetObjectOwner");
    HGDIOBJ objects[4];
    HANDLE owners[4];
    DWORD object;
    DWORD owner;
    long answer;
    DWORD error;

    q62_phase("gdiown");
    if (set_owner == NULL) {
        q62_missing("own", "SetObjectOwner");
        ExitProcess(0);
    }
    owners[0] = NULL;
    owners[1] = (HANDLE) 0x12345678;
    owners[2] = GetCurrentProcess();
    owners[3] = (HANDLE) q62_instance;
    objects[0] = CreatePen(PS_SOLID, 1, RGB(1, 2, 3));
    objects[1] = CreateSolidBrush(RGB(4, 5, 6));
    objects[2] = CreateFontA(12, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, "Arial");
    objects[3] = CreateBitmap(8, 8, 1, 1, NULL);
    for (object = 0; object < 4; object++) {
        for (owner = 0; owner < 4; owner++) {
            SetLastError(Q62_SENTINEL);
            answer = (long) set_owner(objects[object], owners[owner]);
            error = GetLastError();
            q62_owner_line(object_names[object], owner_names[owner], answer, error,
                           GetObjectType(objects[object]));
        }
    }
    SetLastError(Q62_SENTINEL);
    answer = (long) set_owner(Q62_BAD_OBJECT, NULL);
    error = GetLastError();
    q62_owner_line("bogus", "null", answer, error, GetObjectType(Q62_BAD_OBJECT));
    SetLastError(Q62_SENTINEL);
    answer = (long) set_owner(Q62_BAD_OBJECT, owners[3]);
    error = GetLastError();
    q62_owner_line("bogus", "inst", answer, error, GetObjectType(Q62_BAD_OBJECT));
    SetLastError(Q62_SENTINEL);
    answer = (long) set_owner(NULL, owners[3]);
    error = GetLastError();
    q62_owner_line("nullobj", "inst", answer, error, GetObjectType(NULL));
    for (object = 0; object < 4; object++) {
        SetLastError(Q62_SENTINEL);
        answer = (long) DeleteObject(objects[object]);
        error = GetLastError();
        probe_start("owndel");
        probe_str("o", object_names[object]);
        probe_s32("r", answer);
        probe_u32("err", error);
        probe_end();
    }
    ExitProcess(0);
}

static void q62_child(const char *word, const char *tag)
{
    PROCESS_INFORMATION process;
    DWORD waited;
    DWORD code = 0;

    if (!probe_spawn_self(word, &process)) {
        probe_start("ended");
        probe_str("n", tag);
        probe_str("spawn", "failed");
        probe_end();
        return;
    }
    waited = WaitForSingleObject(process.hProcess, Q62_WAIT_MS);
    if (waited != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, Q62_STOPPED);
        WaitForSingleObject(process.hProcess, Q62_WAIT_MS);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("ended");
    probe_str("n", tag);
    probe_u32("stopped", waited != WAIT_OBJECT_0);
    probe_hex("code", code);
    probe_end();
}

/* ---- program ---------------------------------------------------------------------------- */

void w95t_entry(void)
{
    probe_no_fault_box();
    probe_begin(Q62_ID);
    q62_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q62_ARG_DLL)) {
        q62_dll_child();
    }
    if (probe_has_argument(Q62_ARG_OWNER)) {
        q62_owner_child();
    }
    probe_in_init(Q62_ID);
    probe_env("start");
    q62_version();
    q62_atoms();
    q62_key_names();
    q62_key_shorts();
    q62_map_vk();
    q62_registry();
    q62_named();
    q62_ordinals();
    q62_languages();
    q62_register(Q62_TRACE_CLASS, q62_trace_proc);
    q62_register(Q62_PLAIN_CLASS, q62_plain_proc);
    q62_register(Q62_FONT_CLASS, q62_font_control);
    q62_props();
    q62_windows();
    q62_notify();
    q62_style();
    q62_windows_end();
    q62_dialog_fonts();
    q62_phase("children");
    q62_child(Q62_ARG_DLL, "dllcls");
    q62_child(Q62_ARG_OWNER, "gdiown");
    q62_console();
    probe_env("end");
    probe_finish();
}
