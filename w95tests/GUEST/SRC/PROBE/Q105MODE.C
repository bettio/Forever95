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
 * The screen's modes and settings as Windows 95 answers them, changing
 * nothing. A console program; one entry, Q105MODE:
 *
 *   - enum: EnumDisplaySettingsA for every index from 0 until it answers
 *     FALSE (64 at most), into a DEVMODE filled with A5h whose dmSize says
 *     148 (Windows 95's DEVMODEA): each answer's size, driver extra, fields,
 *     depth, width, height, display flags and frequency, and the highest byte
 *     it wrote; then index 0 again with dmSize 124 (the 1994 headers' DEVMODE)
 *     and 0, with the device "DISPLAY", and the indexes FFFFFFFFh and
 *     FFFFFFFEh (later Windows' current and registry settings) and 1000;
 *   - caps: the screen's GetDeviceCaps for its size, depth and colours, and
 *     for 116 to 119 (later Windows' refresh rate, desktop size and
 *     alignment);
 *   - metrics: GetSystemMetrics for the screen's indexes, 78 to 80 among them
 *     (later Windows' virtual screen and monitor count), and SPI_GETWORKAREA;
 *   - reg: the values of the keys that hold the display's settings and the
 *     desktop's (HKEY_CURRENT_CONFIG and Config\0001's Display\Settings, the
 *     display class's driver key and its DEFAULT, the MODES tree's names two
 *     deep, Control Panel\Desktop and Appearance), and Control Panel\Patterns'
 *     names, each pattern's text only as a CRC;
 *   - ini: SYSTEM.INI's display lines, WIN.INI's [Desktop], CONTROL.INI's
 *     [Patterns] (names and CRCs) and [Current].
 *
 * The display calls are taken with GetProcAddress: the 1994 headers and
 * import libraries predate them. A DEVMODE is a byte buffer read at Windows
 * 95's offsets, so that the headers' older layout plays no part.
 */

#include "PROBEPX.H"

#define Q105M_ID "Q105MODE"
#define Q105M_FILL 0xA5
#define Q105M_DEVMODE 256
#define Q105M_MAX_MODES 64
#define Q105M_NAME 64
#define Q105M_DATA 256
#define Q105M_SECTION 4096
#define Q105M_WIN95_DEVMODE 148
#define Q105M_OLD_DEVMODE 124

/* DEVMODEA's offsets, Windows 95's layout. */
#define Q105M_AT_SIZE 36
#define Q105M_AT_EXTRA 38
#define Q105M_AT_FIELDS 40
#define Q105M_AT_LOGPIXELS 102
#define Q105M_AT_BITS 104
#define Q105M_AT_WIDTH 108
#define Q105M_AT_HEIGHT 112
#define Q105M_AT_FLAGS 116
#define Q105M_AT_FREQUENCY 120

/* HKEY_CURRENT_CONFIG and SPI_GETWORKAREA, which the 1994 headers lack. */
#define Q105M_HKEY_CURRENT_CONFIG ((HKEY) 0x80000005UL)
#ifndef SPI_GETWORKAREA
#define SPI_GETWORKAREA 48
#endif

typedef BOOL(WINAPI *Q105MEnum)(LPCSTR device, DWORD mode, void *devmode);

static BYTE q105m_devmode[Q105M_DEVMODE];
static char q105m_section[Q105M_SECTION];
static Q105MEnum q105m_enum;

/* "|<key>=" and a text cut to 24 characters, '|', ';' and control characters made '_'. */
static void q105m_text(const char *key, const char *text)
{
    char cut[25];
    DWORD at;

    for (at = 0; at < 24 && text[at] != '\0'; at++) {
        char c = text[at];

        cut[at] = (c == '|' || c == ';' || (unsigned char) c < 0x20) ? '_' : c;
    }
    cut[at] = '\0';
    probe_str(key, cut);
}

static void q105m_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static WORD q105m_le16(const BYTE *at)
{
    return (WORD) (at[0] | (at[1] << 8));
}

static DWORD q105m_le32(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

static void q105m_fill(WORD size)
{
    DWORD index;

    for (index = 0; index < Q105M_DEVMODE; index++) {
        q105m_devmode[index] = Q105M_FILL;
    }
    q105m_devmode[Q105M_AT_SIZE] = (BYTE) (size & 0xFF);
    q105m_devmode[Q105M_AT_SIZE + 1] = (BYTE) (size >> 8);
    q105m_devmode[Q105M_AT_EXTRA] = 0;
    q105m_devmode[Q105M_AT_EXTRA + 1] = 0;
}

/* The highest byte that no longer holds the fill, or -1. */
static long q105m_highest_written(void)
{
    long index;

    for (index = Q105M_DEVMODE - 1; index >= 0; index--) {
        if (q105m_devmode[index] != Q105M_FILL) {
            return index;
        }
    }
    return -1;
}

/* One answer of EnumDisplaySettingsA: what it said and what it wrote. */
static BOOL q105m_enum_line(const char *tag, const char *device, DWORD mode, WORD size)
{
    BOOL answered;
    DWORD error;

    q105m_fill(size);
    SetLastError(0xE0E0E0E0UL);
    answered = q105m_enum != NULL ? q105m_enum(device, mode, q105m_devmode) : FALSE;
    error = GetLastError();
    probe_start(tag);
    probe_hex("i", mode);
    probe_u32("ok", (DWORD) answered);
    probe_hex("e", error);
    probe_u32("sz", q105m_le16(q105m_devmode + Q105M_AT_SIZE));
    probe_u32("ex", q105m_le16(q105m_devmode + Q105M_AT_EXTRA));
    probe_hex("f", q105m_le32(q105m_devmode + Q105M_AT_FIELDS));
    probe_s32("hi", q105m_highest_written());
    probe_end();
    probe_start("modev");
    probe_str("t", tag);
    probe_u32("bpp", q105m_le32(q105m_devmode + Q105M_AT_BITS));
    probe_u32("w", q105m_le32(q105m_devmode + Q105M_AT_WIDTH));
    probe_u32("h", q105m_le32(q105m_devmode + Q105M_AT_HEIGHT));
    probe_u32("fl", q105m_le32(q105m_devmode + Q105M_AT_FLAGS));
    probe_u32("hz", q105m_le32(q105m_devmode + Q105M_AT_FREQUENCY));
    probe_end();
    return answered;
}

/* The bytes of the answer that are not the fill, past the display fields: logpixels and name. */
static void q105m_enum_rest(void)
{
    char name[33];
    DWORD index;

    for (index = 0; index < 32; index++) {
        BYTE byte = q105m_devmode[index];

        name[index] = byte == Q105M_FILL ? '~' : (byte == 0 ? '\0' : (char) byte);
    }
    name[32] = '\0';
    probe_start("moder");
    q105m_text("dev", name);
    probe_u32("spec", q105m_le16(q105m_devmode + 32));
    probe_u32("drv", q105m_le16(q105m_devmode + 34));
    probe_u32("lp", q105m_le16(q105m_devmode + Q105M_AT_LOGPIXELS));
    probe_hex("w44", q105m_le32(q105m_devmode + 44));
    probe_end();
}

static void q105m_enum_phase(void)
{
    DWORD mode;
    DWORD count = 0;

    q105m_phase("enum");
    q105m_enum = (Q105MEnum) GetProcAddress(GetModuleHandleA("USER32.DLL"),
                                            "EnumDisplaySettingsA");
    probe_start("have");
    probe_set("enum", (const void *) q105m_enum);
    probe_end();
    for (mode = 0; mode < Q105M_MAX_MODES; mode++) {
        if (!q105m_enum_line("mode", NULL, mode, Q105M_WIN95_DEVMODE)) {
            break;
        }
        if (mode == 0) {
            q105m_enum_rest();
        }
        count++;
    }
    probe_start("modes");
    probe_u32("n", count);
    probe_end();
    q105m_enum_line("old", NULL, 0, Q105M_OLD_DEVMODE);
    q105m_enum_line("zero", NULL, 0, 0);
    q105m_enum_line("disp", "DISPLAY", 0, Q105M_WIN95_DEVMODE);
    q105m_enum_line("disp2", "\\\\.\\DISPLAY1", 0, Q105M_WIN95_DEVMODE);
    q105m_enum_line("cur", NULL, 0xFFFFFFFFUL, Q105M_WIN95_DEVMODE);
    q105m_enum_line("regs", NULL, 0xFFFFFFFEUL, Q105M_WIN95_DEVMODE);
    q105m_enum_line("far", NULL, 1000, Q105M_WIN95_DEVMODE);
    q105m_enum_line("last", NULL, count, Q105M_WIN95_DEVMODE);
}

static void q105m_caps_phase(void)
{
    static const int indexes[] = {4, 6, 8, 10, 12, 14, 24, 38, 88, 90, 104, 106, 108,
                                  116, 117, 118, 119};
    HDC screen = GetDC(NULL);
    HDC desktop = GetDC(GetDesktopWindow());
    DWORD index;

    q105m_phase("caps");
    for (index = 0; index < sizeof(indexes) / sizeof(indexes[0]); index++) {
        probe_start("cap");
        probe_u32("i", (DWORD) indexes[index]);
        probe_s32("v", GetDeviceCaps(screen, indexes[index]));
        probe_s32("dw", desktop != NULL ? GetDeviceCaps(desktop, indexes[index]) : -99);
        probe_end();
    }
    probe_start("deskdc");
    probe_set("dc", desktop);
    probe_end();
    if (desktop != NULL) {
        ReleaseDC(GetDesktopWindow(), desktop);
    }
    ReleaseDC(NULL, screen);
}

static void q105m_metrics_phase(void)
{
    static const int indexes[] = {0, 1, 16, 17, 28, 29, 34, 35, 59, 60, 61, 62, 76, 77, 78, 79,
                                  80};
    RECT area;
    BOOL got;
    DWORD index;

    q105m_phase("metrics");
    for (index = 0; index < sizeof(indexes) / sizeof(indexes[0]); index++) {
        probe_start("sm");
        probe_u32("i", (DWORD) indexes[index]);
        probe_s32("v", GetSystemMetrics(indexes[index]));
        probe_end();
    }
    probe_zero(&area, sizeof(area));
    got = SystemParametersInfoA(SPI_GETWORKAREA, 0, &area, 0);
    probe_start("work");
    probe_u32("ok", (DWORD) got);
    probe_rect("r", &area);
    probe_end();
}

/* A value's data as a line: a short text for a string, else its first DWORD; a CRC if asked. */
static void q105m_value_line(const char *tag, const char *name, LONG got, DWORD type,
                             const BYTE *data, DWORD size, int crc_only)
{
    probe_start("val");
    probe_str("k", tag);
    q105m_text("v", got == ERROR_SUCCESS ? name : "?");
    probe_s32("got", got);
    probe_u32("t", type);
    probe_u32("n", size);
    if (crc_only) {
        probe_hex("crc", probe_crc32(0, data, size));
    } else if (type == REG_SZ || type == REG_EXPAND_SZ) {
        q105m_text("s", (const char *) data);
    } else {
        probe_hex("d", q105m_le32(data));
    }
    probe_end();
}

/* Every value of a key, then its subkeys' names; @p depth more levels of subkeys' names. */
static void q105m_key(const char *tag, HKEY root, const char *path, int crc_only, int depth)
{
    HKEY key;
    LONG opened = RegOpenKeyExA(root, path, 0, KEY_READ, &key);
    DWORD values = 0;
    DWORD subkeys = 0;
    DWORD index;

    if (opened == ERROR_SUCCESS) {
        for (index = 0; index < 48; index++) {
            char name[Q105M_NAME];
            BYTE data[Q105M_DATA];
            DWORD name_size = sizeof(name);
            DWORD data_size = sizeof(data);
            DWORD type = 0;
            LONG got;

            probe_zero(data, sizeof(data));
            got = RegEnumValueA(key, index, name, &name_size, NULL, &type, data, &data_size);
            if (got == ERROR_NO_MORE_ITEMS) {
                break;
            }
            q105m_value_line(tag, name, got, type, data, data_size, crc_only);
            values++;
        }
        for (index = 0; index < 48; index++) {
            char name[Q105M_NAME];
            char inner[160];
            LONG got = RegEnumKeyA(key, index, name, sizeof(name));

            if (got != ERROR_SUCCESS) {
                break;
            }
            probe_start("sub");
            probe_str("k", tag);
            probe_u32("d", (DWORD) depth);
            q105m_text("s", name);
            probe_end();
            subkeys++;
            if (depth > 0 && lstrlenA(path) + lstrlenA(name) + 2 < (int) sizeof(inner)) {
                lstrcpyA(inner, path);
                lstrcatA(inner, "\\");
                lstrcatA(inner, name);
                q105m_key(tag, root, inner, crc_only, depth - 1);
            }
        }
        RegCloseKey(key);
    }
    probe_start("key");
    probe_str("k", tag);
    q105m_text("p", path);
    probe_s32("open", opened);
    probe_u32("vals", values);
    probe_u32("subs", subkeys);
    probe_end();
}

static void q105m_reg_phase(void)
{
    q105m_phase("reg");
    q105m_key("hkcc", Q105M_HKEY_CURRENT_CONFIG, "Display\\Settings", 0, 0);
    q105m_key("cfg", HKEY_LOCAL_MACHINE, "Config\\0001\\Display\\Settings", 0, 0);
    q105m_key("cfgd", HKEY_LOCAL_MACHINE, "Config\\0001\\Display", 0, 0);
    q105m_key("cls", HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\Class\\Display\\0000",
              0, 0);
    q105m_key("def", HKEY_LOCAL_MACHINE,
              "System\\CurrentControlSet\\Services\\Class\\Display\\0000\\DEFAULT", 0, 0);
    q105m_key("modes", HKEY_LOCAL_MACHINE,
              "System\\CurrentControlSet\\Services\\Class\\Display\\0000\\MODES", 0, 1);
    q105m_key("desk", HKEY_CURRENT_USER, "Control Panel\\Desktop", 0, 0);
    q105m_key("appr", HKEY_CURRENT_USER, "Control Panel\\Appearance", 0, 0);
    q105m_key("pat", HKEY_CURRENT_USER, "Control Panel\\Patterns", 1, 0);
    q105m_key("cols", HKEY_CURRENT_USER, "Control Panel\\Colors", 1, 0);
}

/* A profile section's lines: each name, and its value as a text or only as a CRC. */
static void q105m_section_lines(const char *tag, const char *section, const char *file,
                                int crc_only)
{
    DWORD length;
    const char *line;
    DWORD count = 0;

    probe_zero(q105m_section, sizeof(q105m_section));
    if (file == NULL) {
        length = GetProfileSectionA(section, q105m_section, sizeof(q105m_section));
    } else {
        length = GetPrivateProfileSectionA(section, q105m_section, sizeof(q105m_section), file);
    }
    for (line = q105m_section; *line != '\0' && count < 48; line += lstrlenA(line) + 1) {
        char name[Q105M_NAME];
        const char *equals = line;
        DWORD at = 0;

        while (*equals != '\0' && *equals != '=') {
            if (at + 1 < sizeof(name)) {
                name[at++] = *equals;
            }
            equals++;
        }
        name[at] = '\0';
        probe_start("ini");
        probe_str("k", tag);
        q105m_text("v", name);
        if (*equals == '=') {
            equals++;
        }
        if (crc_only) {
            probe_hex("crc", probe_crc32(0, equals, (DWORD) lstrlenA(equals)));
        } else {
            q105m_text("s", equals);
        }
        probe_end();
        count++;
    }
    probe_start("sec");
    probe_str("k", tag);
    probe_u32("len", length);
    probe_u32("n", count);
    probe_end();
}

static void q105m_ini_phase(void)
{
    q105m_phase("ini");
    q105m_section_lines("boot", "boot", "SYSTEM.INI", 0);
    q105m_section_lines("bootd", "boot.description", "SYSTEM.INI", 0);
    q105m_section_lines("disp", "display", "SYSTEM.INI", 0);
    q105m_section_lines("desk", "Desktop", NULL, 0);
    q105m_section_lines("pat", "Patterns", "CONTROL.INI", 1);
    q105m_section_lines("cur", "Current", "CONTROL.INI", 0);
}

void w95t_entry(void)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q105M_ID);
    probe_env("start");
    q105m_enum_phase();
    q105m_caps_phase();
    q105m_metrics_phase();
    q105m_reg_phase();
    q105m_ini_phase();
    probe_env("end");
    probe_finish();
}
