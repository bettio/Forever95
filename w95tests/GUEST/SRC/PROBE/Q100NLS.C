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
 * The national-language calls WordPad, RICHED32 and Windows 95's OLEDLG ask,
 * and GetVersionExA, as Windows 95 answers them. Two entries share this
 * program, each with its own trace:
 *
 *   Q100VER (/ver): GetVersionExA with the sizes 148, 147, 156 and 0 in a
 *     buffer filled with 0xA5 beforehand: the answer, the last error and every
 *     byte of the buffer after the call, so that what the call writes, and
 *     what it leaves, shows byte by byte;
 *   Q100NLS (/nls):
 *     - fmt: EnumDateFormatsA (short, long, both, none, LOCALE_USE_CP_ACP,
 *       LOCALE_NOUSEROVERRIDE) and EnumTimeFormatsA for 0x409, 0x400, 0x407
 *       and 0x1234, a callback answering 2 and 0, a NULL callback: every
 *       format handed over, in order, so that any format after the list's
 *       own (an alternate calendar's) shows;
 *     - loc: the user's number and currency settings, with and without
 *       LOCALE_NOUSEROVERRIDE, which the formats below rest on;
 *     - num: GetNumberFormatA's rounding (0.125, 0.135, 999.995), the sign
 *       of a value that rounds to nothing, values that are not numbers, the
 *       locales and flags it takes, the sizes it answers, an answer over its
 *       own value, NULL and unreadable values, values of 100 to 400 digits,
 *       200 leading zeros and 200 fraction digits, and a NUMBERFMTA of each
 *       negative order, digit count, grouping and separator width at and
 *       past its limit; then GetCurrencyFormatA's orders and symbols;
 *     - tci: TranslateCharsetInfo from each character set, code page and
 *       FONTSIGNATURE bit of Windows 95's table and some outside it, the
 *       kinds 0, 4 and 0x1000; the CHARSETINFO is filled with 0xA5 first and
 *       the line says which of its bytes the call wrote;
 *     - kid: what may fault inside a call goes to a child (/q100nk N), which
 *       writes its own lines while this process waits, a "try" line before
 *       each such call, and ends: an unwritable or NULL CHARSETINFO, then a
 *       NULL and an unreadable FONTSIGNATURE (1); GetNumberFormatA with an
 *       unreadable decimal separator (2) and an unwritable answer (3), which
 *       its parameter checks do not cover;
 *     - kbd: GetKeyboardLayoutList for 0, 1, 4 and -1 entries, and
 *       ActivateKeyboardLayout with HKL_NEXT, HKL_PREV, the layout in use,
 *       0x04070407 and a bad value, and with KLF_REORDER and an unknown flag
 *       only while a single layout is loaded, where reordering changes
 *       nothing; the layout in use is put back and checked at the end;
 *     - oem: OemToCharBuffA and CharToOemBuffA over all 256 bytes,
 *       OemToCharA over bytes 1 to 255 in one string, and both Buff calls
 *       with a count of 0.
 *
 * The last error is set to a sentinel before each call and read right after
 * it ("k" when the call left it alone). Every call this project's kernel may
 * lack is taken with GetProcAddress, so the program starts there and says
 * what it missed ("absent"). Only the first thread writes lines. Nothing is
 * left changed: the keyboard layout is activated back and checked.
 */

#include "PROBEPX.H"

#define Q100N_NLS_ID "Q100NLS"
#define Q100N_VER_ID "Q100VER"
#define Q100N_VER "/ver"
#define Q100N_KID "/q100nk"
#define Q100N_KID_CHARSET 1
#define Q100N_KID_SEPARATOR 2
#define Q100N_KID_ANSWER 3
#define Q100N_CODE 0x10000000UL
#define Q100N_SENTINEL 0x1001UL
#define Q100N_FILL 0xA5
#define Q100N_FORMATS 24
#define Q100N_FORMAT_CAP 80
#define Q100N_TEXT_CAP 640
#define Q100N_KID_MS 5000

/* The 1994 headers predate these; Windows 95's GDI32 and KERNEL32 have them. */
#ifndef LOCALE_SPOSITIVESIGN
#define LOCALE_SPOSITIVESIGN 0x00000050
#define LOCALE_SNEGATIVESIGN 0x00000051
#endif
#define Q100N_TCI_SRCCHARSET 1
#define Q100N_TCI_SRCCODEPAGE 2
#define Q100N_TCI_SRCFONTSIG 3
#define Q100N_TCI_SRCLOCALE 0x1000
#ifndef LOCALE_INEGNUMBER
#define LOCALE_INEGNUMBER 0x00001010
#endif

/* USER32.LIB has it; the 1994 headers do not declare it. */
__declspec(dllimport) HKL WINAPI GetKeyboardLayout(DWORD thread);

typedef BOOL(WINAPI *Q100NTranslate)(DWORD *source, void *info, DWORD flags);
typedef int(WINAPI *Q100NCurrency)(LCID locale, DWORD flags, LPCSTR value, const void *format,
                                   LPSTR text, int size);
typedef int(WINAPI *Q100NLayoutList)(int size, HKL *list);

/* CHARSETINFO, which the 1994 headers lack: ciCharset, ciACP and a FONTSIGNATURE. */
typedef struct Q100NCharset
{
    UINT charset;
    UINT code_page;
    DWORD usb[4];
    DWORD csb[2];
} Q100NCharset;

typedef struct Q100NEnumCase
{
    const char *label;
    int dates;
    LCID locale;
    DWORD flags;
    BOOL answer;
    int callback;
} Q100NEnumCase;

typedef struct Q100NNumberCase
{
    const char *label;
    LCID locale;
    DWORD flags;
    const char *value;
    int size;
} Q100NNumberCase;

typedef struct Q100NFormatCase
{
    const char *label;
    UINT digits;
    UINT leading;
    UINT grouping;
    const char *decimal;
    const char *thousand;
    UINT negative;
    DWORD flags;
    const char *value;
} Q100NFormatCase;

typedef struct Q100NCurrencyCase
{
    const char *label;
    LCID locale;
    int own;
    UINT negative;
    UINT positive;
    const char *symbol;
    const char *value;
} Q100NCurrencyCase;

typedef struct Q100NKey
{
    const char *label;
    DWORD key;
} Q100NKey;

typedef struct Q100NLocaleType
{
    const char *label;
    LCTYPE type;
} Q100NLocaleType;

/* Stands for an unreadable separator in the NUMBERFMTA tables. */
static const char q100n_bad[] = "<bad>";

static BYTE *q100n_unreadable;
static char q100n_formats[Q100N_FORMATS][Q100N_FORMAT_CAP];
static DWORD q100n_format_count;
static BOOL q100n_answer;
static char q100n_text[Q100N_TEXT_CAP];
static char q100n_value[Q100N_TEXT_CAP];
static char q100n_part[32];
static BYTE q100n_bytes[260];
static Q100NTranslate q100n_translate;

/* ---- helpers --------------------------------------------------------------------------- */

static FARPROC q100n_proc(const char *dll, const char *name)
{
    HMODULE module = GetModuleHandleA(dll);

    if (module == NULL) {
        module = LoadLibraryA(dll);
    }
    if (module == NULL) {
        return NULL;
    }
    return GetProcAddress(module, name);
}

static void q100n_arm(void)
{
    SetLastError(Q100N_SENTINEL);
}

static void q100n_err(const char *key, DWORD error)
{
    if (error == Q100N_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void q100n_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q100n_absent(const char *name)
{
    probe_start("absent");
    probe_str("f", name);
    probe_end();
}

static void q100n_fill(void *memory, BYTE value, DWORD size)
{
    BYTE *bytes = (BYTE *) memory;
    DWORD index;

    for (index = 0; index < size; index++) {
        bytes[index] = value;
    }
}

static void q100n_copy(char *target, const char *source, DWORD size)
{
    DWORD index;

    for (index = 0; index + 1 < size && source[index] != '\0'; index++) {
        target[index] = source[index];
    }
    target[index] = '\0';
}

/* @p text as values of 24 characters at most: the first under @p key, the next under @p more. */
static void q100n_long_text(const char *key, const char *more, const char *text)
{
    DWORD length = (DWORD) lstrlenA(text);
    DWORD index;

    for (index = 0; index < 24 && index < length; index++) {
        q100n_part[index] = text[index];
    }
    q100n_part[index] = '\0';
    probe_str(key, length != 0 ? q100n_part : "-");
    if (length > 24) {
        for (index = 0; index < 24 && 24 + index < length; index++) {
            q100n_part[index] = text[24 + index];
        }
        q100n_part[index] = '\0';
        probe_str(more, q100n_part);
    }
}

static char q100n_digit(DWORD value)
{
    return "0123456789ABCDEF"[value & 0xF];
}

/* @p count bytes (12 at most) as hex, two digits each, in q100n_part. */
static const char *q100n_hex_bytes(const BYTE *bytes, DWORD count)
{
    DWORD index;

    for (index = 0; index < count && index < 12; index++) {
        q100n_part[index * 2] = q100n_digit((DWORD) bytes[index] >> 4);
        q100n_part[index * 2 + 1] = q100n_digit(bytes[index]);
    }
    q100n_part[index * 2] = '\0';
    return q100n_part;
}

/* Rows of 16 bytes, as Q93OEM printed CharToOemA's: "a" the first eight, "b" the next. */
static void q100n_rows(const char *tag, const char *label, const BYTE *bytes, DWORD count)
{
    DWORD row;

    for (row = 0; row * 16 < count; row++) {
        DWORD left = count - row * 16;

        probe_start(tag);
        probe_str("c", label);
        probe_u32("at", row * 16);
        probe_str("a", q100n_hex_bytes(bytes + row * 16, left < 8 ? left : 8));
        if (left > 8) {
            probe_str("b", q100n_hex_bytes(bytes + row * 16 + 8, left - 8 < 8 ? left - 8 : 8));
        }
        probe_end();
    }
}

/* A page reserved and never committed: reading it faults, so a call handed it must not. */
static void q100n_make_unreadable(void)
{
    q100n_unreadable = (BYTE *) VirtualAlloc(NULL, 4096, MEM_RESERVE, PAGE_NOACCESS);
}

/* ---- Q100VER: GetVersionExA's sizes ----------------------------------------------------- */

static void q100n_version_case(const char *label, DWORD size)
{
    static BYTE buffer[160];
    BOOL answer;
    DWORD error;

    q100n_fill(buffer, Q100N_FILL, sizeof(buffer));
    *(DWORD *) buffer = size;
    q100n_arm();
    answer = GetVersionExA((OSVERSIONINFOA *) buffer);
    error = GetLastError();
    probe_start("ver");
    probe_str("c", label);
    probe_u32("s", size);
    probe_s32("r", (long) answer);
    q100n_err("e", error);
    probe_end();
    q100n_rows("vb", label, buffer, sizeof(buffer));
}

static void q100n_version(void)
{
    DWORD version;
    DWORD error;

    q100n_arm();
    version = GetVersion();
    error = GetLastError();
    probe_start("gv");
    probe_hex("r", version);
    q100n_err("e", error);
    probe_end();
    q100n_version_case("s148", 148);
    q100n_version_case("s147", 147);
    q100n_version_case("s156", 156);
    q100n_version_case("s0", 0);
}

/* ---- fmt: the enumerations ---------------------------------------------------------------- */

static BOOL CALLBACK q100n_on_format(LPSTR format)
{
    if (q100n_format_count < Q100N_FORMATS) {
        q100n_copy(q100n_formats[q100n_format_count], format != NULL ? format : "(null)",
                   Q100N_FORMAT_CAP);
    }
    q100n_format_count++;
    return q100n_answer;
}

static const Q100NEnumCase q100n_enums[] = {
    {"d_s409", 1, 0x0409, DATE_SHORTDATE, TRUE, 1},
    {"d_l409", 1, 0x0409, DATE_LONGDATE, TRUE, 1},
    {"d_b409", 1, 0x0409, DATE_SHORTDATE | DATE_LONGDATE, TRUE, 1},
    {"d_0409", 1, 0x0409, 0, TRUE, 1},
    {"d_c409", 1, 0x0409, DATE_SHORTDATE | LOCALE_USE_CP_ACP, TRUE, 1},
    {"d_cl409", 1, 0x0409, DATE_LONGDATE | LOCALE_USE_CP_ACP, TRUE, 1},
    {"d_o409", 1, 0x0409, DATE_SHORTDATE | LOCALE_NOUSEROVERRIDE, TRUE, 1},
    {"d_s400", 1, 0x0400, DATE_SHORTDATE, TRUE, 1},
    {"d_l400", 1, 0x0400, DATE_LONGDATE, TRUE, 1},
    {"d_s407", 1, 0x0407, DATE_SHORTDATE, TRUE, 1},
    {"d_l407", 1, 0x0407, DATE_LONGDATE, TRUE, 1},
    {"d_s1234", 1, 0x1234, DATE_SHORTDATE, TRUE, 1},
    {"d_x1234", 1, 0x1234, 0x10, TRUE, 1},
    {"d_a2", 1, 0x0409, DATE_SHORTDATE, 2, 1},
    {"d_a0", 1, 0x0409, DATE_SHORTDATE, FALSE, 1},
    {"d_null", 1, 0x0409, DATE_SHORTDATE, TRUE, 0},
    {"d_nullx", 1, 0x0409, 0x10, TRUE, 0},
    {"t_409", 0, 0x0409, 0, TRUE, 1},
    {"t_c409", 0, 0x0409, LOCALE_USE_CP_ACP, TRUE, 1},
    {"t_o409", 0, 0x0409, LOCALE_NOUSEROVERRIDE, TRUE, 1},
    {"t_1", 0, 0x0409, 1, TRUE, 1},
    {"t_400", 0, 0x0400, 0, TRUE, 1},
    {"t_407", 0, 0x0407, 0, TRUE, 1},
    {"t_1234", 0, 0x1234, 0, TRUE, 1},
    {"t_a2", 0, 0x0409, 0, 2, 1},
    {"t_null", 0, 0x0409, 0, TRUE, 0},
};

static void q100n_enum_case(const Q100NEnumCase *test)
{
    BOOL answer;
    DWORD error;
    DWORD index;

    q100n_format_count = 0;
    q100n_answer = test->answer;
    q100n_arm();
    if (test->dates) {
        answer = EnumDateFormatsA(test->callback ? (DATEFMT_ENUMPROCA) q100n_on_format : NULL,
                                  test->locale, test->flags);
    } else {
        answer = EnumTimeFormatsA(test->callback ? (TIMEFMT_ENUMPROCA) q100n_on_format : NULL,
                                  test->locale, test->flags);
    }
    error = GetLastError();
    probe_start("en");
    probe_str("c", test->label);
    probe_s32("r", (long) answer);
    q100n_err("e", error);
    probe_u32("n", q100n_format_count);
    probe_end();
    for (index = 0; index < q100n_format_count && index < Q100N_FORMATS; index++) {
        probe_start("ef");
        probe_str("c", test->label);
        probe_u32("i", index);
        q100n_long_text("f", "g", q100n_formats[index]);
        probe_end();
    }
}

static void q100n_enums_phase(void)
{
    DWORD index;

    q100n_phase("fmt");
    for (index = 0; index < sizeof(q100n_enums) / sizeof(q100n_enums[0]); index++) {
        q100n_enum_case(&q100n_enums[index]);
    }
}

/* ---- loc: the settings the number formats rest on ----------------------------------------- */

static const Q100NLocaleType q100n_types[] = {
    {"inegnumber", LOCALE_INEGNUMBER},
    {"idigits", LOCALE_IDIGITS},
    {"ilzero", LOCALE_ILZERO},
    {"sgrouping", LOCALE_SGROUPING},
    {"sdecimal", LOCALE_SDECIMAL},
    {"sthousand", LOCALE_STHOUSAND},
    {"scurrency", LOCALE_SCURRENCY},
    {"icurrdigits", LOCALE_ICURRDIGITS},
    {"icurrency", LOCALE_ICURRENCY},
    {"inegcurr", LOCALE_INEGCURR},
    {"smondecimal", LOCALE_SMONDECIMALSEP},
    {"smonthousand", LOCALE_SMONTHOUSANDSEP},
    {"smongrouping", LOCALE_SMONGROUPING},
    {"spositive", LOCALE_SPOSITIVESIGN},
    {"snegative", LOCALE_SNEGATIVESIGN},
};

static void q100n_locale_line(const char *label, LCID locale, LCTYPE type)
{
    int answer;
    DWORD error;

    q100n_text[0] = '\0';
    q100n_arm();
    answer = GetLocaleInfoA(locale, type, q100n_text, 64);
    error = GetLastError();
    probe_start("loc");
    probe_str("n", label);
    probe_hex("lcid", locale);
    probe_hex("t", type);
    probe_s32("r", answer);
    q100n_err("e", error);
    if (answer > 0) {
        q100n_long_text("v", "w", q100n_text);
    }
    probe_end();
}

static void q100n_locale_phase(void)
{
    DWORD index;

    q100n_phase("loc");
    probe_start("lcid");
    probe_hex("user", GetUserDefaultLCID());
    probe_hex("sys", GetSystemDefaultLCID());
    probe_u32("acp", GetACP());
    probe_u32("oemcp", GetOEMCP());
    probe_end();
    for (index = 0; index < sizeof(q100n_types) / sizeof(q100n_types[0]); index++) {
        q100n_locale_line(q100n_types[index].label, 0x0400, q100n_types[index].type);
        q100n_locale_line(q100n_types[index].label, 0x0400,
                          q100n_types[index].type | LOCALE_NOUSEROVERRIDE);
    }
    q100n_locale_line("inegnumber", 0x0409, LOCALE_INEGNUMBER);
    q100n_locale_line("inegnumber", 0x0407, LOCALE_INEGNUMBER);
}

/* ---- num: GetNumberFormatA ------------------------------------------------------------------ */

static const Q100NNumberCase q100n_numbers[] = {
    {"plain", 0x0409, 0, "1234.5", 64},
    {"neg", 0x0409, 0, "-1234.5", 64},
    {"r125", 0x0409, 0, "0.125", 64},
    {"r135", 0x0409, 0, "0.135", 64},
    {"r995", 0x0409, 0, "999.995", 64},
    {"r9995", 0x0409, 0, "-999999.995", 64},
    {"m001", 0x0409, 0, "-0.001", 64},
    {"m005", 0x0409, 0, "-0.005", 64},
    {"m0049", 0x0409, 0, "-0.0049", 64},
    {"m0", 0x0409, 0, "-0", 64},
    {"zero", 0x0409, 0, "0", 64},
    {"lead0", 0x0409, 0, "000123", 64},
    {"dot5", 0x0409, 0, ".5", 64},
    {"five_", 0x0409, 0, "5.", 64},
    {"empty", 0x0409, 0, "", 64},
    {"dot", 0x0409, 0, ".", 64},
    {"minus", 0x0409, 0, "-", 64},
    {"minusdot", 0x0409, 0, "-.", 64},
    {"exp", 0x0409, 0, "1e5", 64},
    {"plus", 0x0409, 0, "+12", 64},
    {"space", 0x0409, 0, " 12", 64},
    {"trail", 0x0409, 0, "12 ", 64},
    {"dots", 0x0409, 0, "1.2.3", 64},
    {"mm", 0x0409, 0, "--1", 64},
    {"comma", 0x0409, 0, "1,234", 64},
    {"u400", 0x0400, 0, "-1234.5", 64},
    {"u400o", 0x0400, LOCALE_NOUSEROVERRIDE, "-1234.5", 64},
    {"u800", 0x0800, 0, "-1234.5", 64},
    {"l0", 0, 0, "-1234.5", 64},
    {"l407", 0x0407, 0, "-1234.5", 64},
    {"l1234", 0x1234, 0, "1234.5", 64},
    {"l9", 0x0009, 0, "-1234.5", 64},
    {"lsort", 0x00010409UL, 0, "-1234.5", 64},
    {"lhigh", 0x00100409UL, 0, "-1234.5", 64},
    {"acp", 0x0409, LOCALE_USE_CP_ACP, "1234.5", 64},
    {"f1", 0x0409, 1, "1234.5", 64},
    {"fhigh", 0x0409, 0x20000000UL, "1234.5", 64},
    {"s0", 0x0409, 0, "1234.5", 0},
    {"s9", 0x0409, 0, "1234.5", 9},
    {"s8", 0x0409, 0, "1234.5", 8},
    {"s1", 0x0409, 0, "1234.5", 1},
    {"sneg", 0x0409, 0, "1234.5", -1},
};

/* The answer, the last error and the text, for any of the format calls. */
static void q100n_number_line(const char *tag, const char *label, int answer, DWORD error,
                              int size)
{
    DWORD length;

    probe_start(tag);
    probe_str("c", label);
    probe_s32("r", answer);
    q100n_err("e", error);
    if (answer > 0 && size > 0) {
        q100n_text[Q100N_TEXT_CAP - 1] = '\0';
        length = (DWORD) lstrlenA(q100n_text);
        probe_u32("len", length);
        if (length <= 48) {
            q100n_long_text("t", "u", q100n_text);
        } else {
            q100n_copy(q100n_value, q100n_text, 13);
            probe_str("t", q100n_value);
            probe_str("u", q100n_text + length - 12);
        }
    }
    probe_end();
}

static void q100n_number_case(const Q100NNumberCase *test)
{
    int answer;
    DWORD error;

    q100n_fill(q100n_text, 0, sizeof(q100n_text));
    q100n_arm();
    answer = GetNumberFormatA(test->locale, test->flags, test->value, NULL, q100n_text, test->size);
    error = GetLastError();
    q100n_number_line("nf", test->label, answer, error, test->size);
}

/*
 * A value of @p digits digits, formatted with the locale's own format: from
 * @p lead on they are significant (1 to 9), before it zeros; with @p point a
 * '.' after the first digit.
 */
static void q100n_long_value(const char *label, DWORD digits, DWORD lead, int point)
{
    int answer;
    DWORD error;
    DWORD index;
    DWORD at = 0;

    for (index = 0; index < digits && at + 2 < Q100N_TEXT_CAP; index++) {
        q100n_value[at++] = index < lead ? '0' : (char) ('1' + index % 9);
        if (point && index == 0) {
            q100n_value[at++] = '.';
        }
    }
    q100n_value[at] = '\0';
    q100n_fill(q100n_text, 0, sizeof(q100n_text));
    q100n_arm();
    answer = GetNumberFormatA(0x0409, 0, q100n_value, NULL, q100n_text, Q100N_TEXT_CAP - 1);
    error = GetLastError();
    q100n_number_line("nf", label, answer, error, Q100N_TEXT_CAP - 1);
}

static void q100n_long_values(void)
{
    q100n_long_value("d100", 100, 0, 0);
    q100n_long_value("d102", 102, 0, 0);
    q100n_long_value("d103", 103, 0, 0);
    q100n_long_value("d128", 128, 0, 0);
    q100n_long_value("d129", 129, 0, 0);
    q100n_long_value("d400", 400, 0, 0);
    q100n_long_value("lead200", 201, 200, 0);
    q100n_long_value("frac200", 201, 0, 1);
}

/* Pointers the parameter checks cover: NULL or unreadable values, NULL answers, the value's own. */
static void q100n_odd_values(void)
{
    int answer;
    DWORD error;

    q100n_arm();
    answer = GetNumberFormatA(0x0409, 0, NULL, NULL, q100n_text, 64);
    error = GetLastError();
    q100n_number_line("nf", "vnull", answer, error, 0);
    if (q100n_unreadable != NULL) {
        q100n_arm();
        answer = GetNumberFormatA(0x0409, 0, (LPCSTR) q100n_unreadable, NULL, q100n_text, 64);
        error = GetLastError();
        q100n_number_line("nf", "vbad", answer, error, 0);
    }
    q100n_arm();
    answer = GetNumberFormatA(0x0409, 0, "1234.5", NULL, NULL, 10);
    error = GetLastError();
    q100n_number_line("nf", "onull10", answer, error, 0);
    q100n_arm();
    answer = GetNumberFormatA(0x0409, 0, "1234.5", NULL, NULL, 0);
    error = GetLastError();
    q100n_number_line("nf", "onull0", answer, error, 0);
    lstrcpyA(q100n_text, "1234.5");
    q100n_arm();
    answer = GetNumberFormatA(0x0409, 0, q100n_text, NULL, q100n_text, 64);
    error = GetLastError();
    q100n_number_line("nf", "same", answer, error, 64);
}

static const Q100NFormatCase q100n_formats_given[] = {
    {"base", 2, 1, 3, ".", ",", 1, 0, "-1234567.891"},
    {"neg0", 2, 1, 3, ".", ",", 0, 0, "-1234567.891"},
    {"neg2", 2, 1, 3, ".", ",", 2, 0, "-1234567.891"},
    {"neg3", 2, 1, 3, ".", ",", 3, 0, "-1234567.891"},
    {"neg4", 2, 1, 3, ".", ",", 4, 0, "-1234567.891"},
    {"neg5", 2, 1, 3, ".", ",", 5, 0, "-1234567.891"},
    {"dig0", 0, 1, 3, ".", ",", 1, 0, "-1234567.891"},
    {"dig9", 9, 1, 3, ".", ",", 1, 0, "-1234567.891"},
    {"dig10", 10, 1, 3, ".", ",", 1, 0, "-1234567.891"},
    {"lz0", 2, 0, 3, ".", ",", 1, 0, "-0.5"},
    {"lz1", 2, 1, 3, ".", ",", 1, 0, "-0.5"},
    {"lz2", 2, 2, 3, ".", ",", 1, 0, "-0.5"},
    {"dig0r", 0, 1, 3, ".", ",", 1, 0, "-.5"},
    {"lz0z", 0, 0, 3, ".", ",", 1, 0, "0.4"},
    {"grp0", 2, 1, 0, ".", ",", 1, 0, "-1234567.891"},
    {"grp2", 2, 1, 2, ".", ",", 1, 0, "-1234567.891"},
    {"grp9", 2, 1, 9, ".", ",", 1, 0, "-1234567890123.891"},
    {"grp10", 2, 1, 10, ".", ",", 1, 0, "-1234567.891"},
    {"grp32", 2, 1, 32, ".", ",", 1, 0, "-1234567.891"},
    {"dec3", 2, 1, 3, "abc", ",", 1, 0, "-1234567.891"},
    {"dec4", 2, 1, 3, "abcd", ",", 1, 0, "-1234567.891"},
    {"dec5", 2, 1, 3, "abcde", ",", 1, 0, "-1234567.891"},
    {"th3", 2, 1, 3, ".", "xyz", 1, 0, "-1234567.891"},
    {"th4", 2, 1, 3, ".", "wxyz", 1, 0, "-1234567.891"},
    {"th5", 2, 1, 3, ".", "vwxyz", 1, 0, "-1234567.891"},
    {"decdig", 2, 1, 3, "1", ",", 1, 0, "-1234567.891"},
    {"thdig", 2, 1, 3, ".", "7", 1, 0, "-1234567.891"},
    {"decnone", 2, 1, 3, "", ",", 1, 0, "-1234567.891"},
    {"thnone", 2, 1, 3, ".", "", 1, 0, "-1234567.891"},
    {"decnull", 2, 1, 3, NULL, ",", 1, 0, "-1234567.891"},
    {"thnull", 2, 1, 3, ".", NULL, 1, 0, "-1234567.891"},
    {"fover", 2, 1, 3, ".", ",", 1, LOCALE_NOUSEROVERRIDE, "-1234567.891"},
    {"facp", 2, 1, 3, ".", ",", 1, LOCALE_USE_CP_ACP, "-1234567.891"},
    {"fzero", 2, 1, 3, ".", ",", 1, 0, "-0.001"},
};

/* The child's: a decimal separator GetNumberFormatA cannot read. */
static const Q100NFormatCase q100n_format_bad = {
    "decbad", 2, 1, 3, q100n_bad, ",", 1, 0, "-1234567.891"};

static void q100n_format_case(const Q100NFormatCase *test)
{
    NUMBERFMTA format;
    int answer;
    DWORD error;

    format.NumDigits = test->digits;
    format.LeadingZero = test->leading;
    format.Grouping = test->grouping;
    format.lpDecimalSep =
        (LPSTR) (test->decimal == q100n_bad ? (const char *) q100n_unreadable : test->decimal);
    format.lpThousandSep = (LPSTR) test->thousand;
    format.NegativeOrder = test->negative;
    q100n_fill(q100n_text, 0, sizeof(q100n_text));
    q100n_arm();
    answer = GetNumberFormatA(0x0409, test->flags, test->value, &format, q100n_text, 64);
    error = GetLastError();
    q100n_number_line("nff", test->label, answer, error, 64);
}

static const Q100NCurrencyCase q100n_currencies[] = {
    {"plain", 0x0409, 0, 0, 0, NULL, "1234.5"},
    {"neg", 0x0409, 0, 0, 0, NULL, "-1234.5"},
    {"u400", 0x0400, 0, 0, 0, NULL, "-1234.5"},
    {"pos3", 0x0409, 1, 0, 3, "$", "1234.5"},
    {"pos4", 0x0409, 1, 0, 4, "$", "1234.5"},
    {"neg15", 0x0409, 1, 15, 0, "$", "-1234.5"},
    {"neg16", 0x0409, 1, 16, 0, "$", "-1234.5"},
    {"sym6", 0x0409, 1, 0, 0, "abcdef", "1234.5"},
    {"sym7", 0x0409, 1, 0, 0, "abcdefg", "1234.5"},
    {"symdig", 0x0409, 1, 0, 0, "$1", "1234.5"},
    {"symnull", 0x0409, 1, 0, 0, NULL, "1234.5"},
    {"symnone", 0x0409, 1, 0, 0, "", "1234.5"},
    {"zero", 0x0409, 0, 0, 0, NULL, "-0.001"},
};

static void q100n_currency_phase(void)
{
    Q100NCurrency currency = (Q100NCurrency) q100n_proc("KERNEL32.DLL", "GetCurrencyFormatA");
    CURRENCYFMTA format;
    int answer;
    DWORD error;
    DWORD index;

    if (currency == NULL) {
        q100n_absent("GetCurrencyFormatA");
        return;
    }
    for (index = 0; index < sizeof(q100n_currencies) / sizeof(q100n_currencies[0]); index++) {
        const Q100NCurrencyCase *test = &q100n_currencies[index];

        format.NumDigits = 2;
        format.LeadingZero = 1;
        format.Grouping = 3;
        format.lpDecimalSep = ".";
        format.lpThousandSep = ",";
        format.NegativeOrder = test->negative;
        format.PositiveOrder = test->positive;
        format.lpCurrencySymbol = (LPSTR) test->symbol;
        q100n_fill(q100n_text, 0, sizeof(q100n_text));
        q100n_arm();
        answer = currency(test->locale, 0, test->value, test->own ? &format : NULL, q100n_text, 64);
        error = GetLastError();
        q100n_number_line("cf", test->label, answer, error, 64);
    }
}

static void q100n_numbers_phase(void)
{
    DWORD index;

    q100n_phase("num");
    for (index = 0; index < sizeof(q100n_numbers) / sizeof(q100n_numbers[0]); index++) {
        q100n_number_case(&q100n_numbers[index]);
    }
    q100n_odd_values();
    q100n_long_values();
    for (index = 0; index < sizeof(q100n_formats_given) / sizeof(q100n_formats_given[0]);
         index++) {
        q100n_format_case(&q100n_formats_given[index]);
    }
    q100n_currency_phase();
}

/* ---- tci: TranslateCharsetInfo -------------------------------------------------------------- */

static const Q100NKey q100n_charsets[] = {
    {"0", 0},     {"128", 128}, {"129", 129}, {"130", 130}, {"134", 134}, {"136", 136},
    {"177", 177}, {"178", 178}, {"161", 161}, {"162", 162}, {"186", 186}, {"238", 238},
    {"204", 204}, {"222", 222}, {"1", 1},     {"2", 2},     {"77", 77},   {"255", 255},
};

static const Q100NKey q100n_code_pages[] = {
    {"1252", 1252}, {"932", 932},   {"949", 949},   {"1361", 1361}, {"936", 936},
    {"950", 950},   {"1255", 1255}, {"1256", 1256}, {"1253", 1253}, {"1254", 1254},
    {"1257", 1257}, {"1250", 1250}, {"1251", 1251}, {"874", 874},   {"437", 437},
    {"850", 850},   {"0", 0},       {"1258", 1258}, {"x10000", 0x10000UL + 1252},
};

static const Q100NKey q100n_signatures[] = {
    {"b0", 0x00000001UL},  {"b1", 0x00000002UL},  {"b2", 0x00000004UL},  {"b3", 0x00000008UL},
    {"b4", 0x00000010UL},  {"b5", 0x00000020UL},  {"b6", 0x00000040UL},  {"b7", 0x00000080UL},
    {"b16", 0x00010000UL}, {"b17", 0x00020000UL}, {"b18", 0x00040000UL}, {"b19", 0x00080000UL},
    {"b20", 0x00100000UL}, {"b21", 0x00200000UL}, {"b31", 0x80000000UL}, {"none", 0},
    {"two", 0x00000003UL},
};

/*
 * One call into a CHARSETINFO filled with 0xA5, or into @p info when @p given:
 * the answer, the error, the fields and which of the 32 bytes changed.
 */
static void q100n_tci_line(const char *kind, const char *label, DWORD *source, DWORD flags,
                           int given, Q100NCharset *info)
{
    static Q100NCharset seen;
    const BYTE *bytes;
    DWORD written = 0;
    BOOL answer;
    DWORD error;
    DWORD index;

    q100n_fill(&seen, Q100N_FILL, sizeof(seen));
    q100n_arm();
    answer = q100n_translate(source, given ? (void *) info : (void *) &seen, flags);
    error = GetLastError();
    bytes = (const BYTE *) &seen;
    for (index = 0; index < sizeof(seen); index++) {
        if (bytes[index] != Q100N_FILL) {
            written |= 1UL << index;
        }
    }
    probe_start("tci");
    probe_str("k", kind);
    probe_str("c", label);
    probe_s32("r", (long) answer);
    q100n_err("e", error);
    if (!given) {
        probe_hex("w", written);
        if (written != 0) {
            probe_u32("cs", seen.charset);
            probe_u32("cp", seen.code_page);
            probe_hex("csb", seen.csb[0]);
        }
    }
    probe_end();
}

static void q100n_tci_phase(void)
{
    DWORD signature[6];
    DWORD index;

    q100n_phase("tci");
    q100n_translate = (Q100NTranslate) q100n_proc("GDI32.DLL", "TranslateCharsetInfo");
    if (q100n_translate == NULL) {
        q100n_absent("TranslateCharsetInfo");
        return;
    }
    for (index = 0; index < sizeof(q100n_charsets) / sizeof(q100n_charsets[0]); index++) {
        q100n_tci_line("cs", q100n_charsets[index].label, (DWORD *) q100n_charsets[index].key,
                       Q100N_TCI_SRCCHARSET, 0, NULL);
    }
    for (index = 0; index < sizeof(q100n_code_pages) / sizeof(q100n_code_pages[0]); index++) {
        q100n_tci_line("cp", q100n_code_pages[index].label, (DWORD *) q100n_code_pages[index].key,
                       Q100N_TCI_SRCCODEPAGE, 0, NULL);
    }
    for (index = 0; index < sizeof(q100n_signatures) / sizeof(q100n_signatures[0]); index++) {
        probe_zero(signature, sizeof(signature));
        signature[0] = q100n_signatures[index].key;
        q100n_tci_line("fs", q100n_signatures[index].label, signature, Q100N_TCI_SRCFONTSIG, 0,
                       NULL);
    }
    probe_zero(signature, sizeof(signature));
    signature[0] = 0x00000001UL;
    signature[1] = 0x00000001UL;
    q100n_tci_line("fs", "hi1", signature, Q100N_TCI_SRCFONTSIG, 0, NULL);
    signature[1] = 0x80000000UL;
    q100n_tci_line("fs", "hi31", signature, Q100N_TCI_SRCFONTSIG, 0, NULL);
    q100n_tci_line("k0", "cs0", (DWORD *) 0, 0, 0, NULL);
    q100n_tci_line("k0", "cs238", (DWORD *) 238, 0, 0, NULL);
    q100n_tci_line("k4", "cs238", (DWORD *) 238, 4, 0, NULL);
    q100n_tci_line("kloc", "l409", (DWORD *) 0x0409, Q100N_TCI_SRCLOCALE, 0, NULL);
    q100n_tci_line("kloc", "l405", (DWORD *) 0x0405, Q100N_TCI_SRCLOCALE, 0, NULL);
    q100n_tci_line("cs", "hiword", (DWORD *) 0x000100EEUL, Q100N_TCI_SRCCHARSET, 0, NULL);
}

/* ---- kid: the calls that may fault ------------------------------------------------------- */

/* The call a child is about to make, so that a child that dies inside it says where. */
static void q100n_try(const char *label)
{
    probe_start("try");
    probe_str("c", label);
    probe_end();
}

/* Pointers TranslateCharsetInfo may follow unguarded; the one most likely to fault last. */
static void q100n_kid_charset(void)
{
    q100n_translate = (Q100NTranslate) q100n_proc("GDI32.DLL", "TranslateCharsetInfo");
    if (q100n_translate == NULL || q100n_unreadable == NULL) {
        ExitProcess(Q100N_CODE | 0xEE);
    }
    q100n_try("infobad");
    q100n_tci_line("cs", "infobad", (DWORD *) 238, Q100N_TCI_SRCCHARSET, 1,
                   (Q100NCharset *) q100n_unreadable);
    q100n_try("infonull");
    q100n_tci_line("cs", "infonull", (DWORD *) 238, Q100N_TCI_SRCCHARSET, 1, NULL);
    q100n_try("srcnull");
    q100n_tci_line("fs", "srcnull", (DWORD *) NULL, Q100N_TCI_SRCFONTSIG, 0, NULL);
    q100n_try("srcbad");
    q100n_tci_line("fs", "srcbad", (DWORD *) q100n_unreadable, Q100N_TCI_SRCFONTSIG, 0, NULL);
}

/* A separator GetNumberFormatA's parameter checks do not read beforehand. */
static void q100n_kid_separator(void)
{
    if (q100n_unreadable == NULL) {
        ExitProcess(Q100N_CODE | 0xEE);
    }
    q100n_try("decbad");
    q100n_format_case(&q100n_format_bad);
}

/* An answer buffer the parameter checks do not probe. */
static void q100n_kid_answer(void)
{
    int answer;
    DWORD error;

    if (q100n_unreadable == NULL) {
        ExitProcess(Q100N_CODE | 0xEE);
    }
    q100n_try("obad");
    q100n_arm();
    answer = GetNumberFormatA(0x0409, 0, "1234.5", NULL, (LPSTR) q100n_unreadable, 64);
    error = GetLastError();
    q100n_number_line("nf", "obad", answer, error, 0);
}

/* A child writes its own lines while the parent waits, and ends; it never writes a verdict. */
static void q100n_kid(DWORD role)
{
    probe_begin(Q100N_NLS_ID);
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    q100n_make_unreadable();
    if (role == Q100N_KID_CHARSET) {
        q100n_kid_charset();
    } else if (role == Q100N_KID_SEPARATOR) {
        q100n_kid_separator();
    } else if (role == Q100N_KID_ANSWER) {
        q100n_kid_answer();
    } else {
        ExitProcess(Q100N_CODE | 0xEF);
    }
    ExitProcess(Q100N_CODE | role);
}

static void q100n_kid_case(const char *label, DWORD role)
{
    PROCESS_INFORMATION process;
    char arguments[32];
    DWORD code = 0;
    int killed = 0;
    BOOL spawned;

    lstrcpyA(arguments, Q100N_KID " ");
    probe_format_hex(arguments, (DWORD) lstrlenA(arguments), role);
    spawned = probe_spawn_self(arguments, &process);
    if (spawned) {
        if (WaitForSingleObject(process.hProcess, Q100N_KID_MS) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            killed = 1;
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kid");
    probe_str("c", label);
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
}

static void q100n_kids_phase(void)
{
    q100n_phase("kid");
    q100n_kid_case("charset", Q100N_KID_CHARSET);
    q100n_kid_case("separator", Q100N_KID_SEPARATOR);
    q100n_kid_case("answer", Q100N_KID_ANSWER);
}

/* ---- kbd: the keyboard layouts ------------------------------------------------------------- */

static int q100n_layout_list(Q100NLayoutList list, int size)
{
    HKL layouts[8];
    int answer;
    DWORD error;
    int index;

    for (index = 0; index < 8; index++) {
        layouts[index] = (HKL) 0xA5A5A5A5UL;
    }
    q100n_arm();
    answer = list(size, size == 0 ? NULL : layouts);
    error = GetLastError();
    probe_start("kl");
    probe_s32("n", size);
    probe_s32("r", answer);
    q100n_err("e", error);
    probe_end();
    for (index = 0; index < 4 && index < (size > 0 ? size + 1 : 0); index++) {
        probe_start("kle");
        probe_s32("n", size);
        probe_s32("i", index);
        probe_hex("v", (DWORD) layouts[index]);
        probe_end();
    }
    return answer;
}

static void q100n_activate(const char *label, HKL layout, UINT flags)
{
    char name[KL_NAMELENGTH + 4];
    DWORD answer;
    DWORD error;

    q100n_arm();
    answer = (DWORD) ActivateKeyboardLayout(layout, flags);
    error = GetLastError();
    name[0] = '\0';
    GetKeyboardLayoutNameA(name);
    probe_start("ka");
    probe_str("c", label);
    probe_hex("r", answer);
    q100n_err("e", error);
    probe_hex("now", (DWORD) GetKeyboardLayout(0));
    probe_str("name", name[0] != '\0' ? name : "-");
    probe_end();
}

static void q100n_keyboard_phase(void)
{
    Q100NLayoutList list = (Q100NLayoutList) q100n_proc("USER32.DLL", "GetKeyboardLayoutList");
    HKL original;
    char name[KL_NAMELENGTH + 4];
    int count = 0;
    int restored;

    q100n_phase("kbd");
    original = GetKeyboardLayout(0);
    name[0] = '\0';
    GetKeyboardLayoutNameA(name);
    probe_start("kb");
    probe_hex("hkl", (DWORD) original);
    probe_str("name", name[0] != '\0' ? name : "-");
    probe_end();
    if (list == NULL) {
        q100n_absent("GetKeyboardLayoutList");
    } else {
        count = q100n_layout_list(list, 0);
        q100n_layout_list(list, 1);
        q100n_layout_list(list, 4);
        q100n_layout_list(list, -1);
    }
    q100n_activate("next", (HKL) HKL_NEXT, 0);
    q100n_activate("prev", (HKL) HKL_PREV, 0);
    q100n_activate("same", original, 0);
    q100n_activate("de", (HKL) 0x04070407UL, 0);
    q100n_activate("bad", (HKL) 0x12345678UL, 0);
    /* Reordering a list of one changes nothing that needs putting back. */
    if (count == 1) {
        q100n_activate("reorder", original, KLF_REORDER);
        q100n_activate("next_ro", (HKL) HKL_NEXT, KLF_REORDER);
        q100n_activate("f100", original, 0x100);
    } else {
        probe_start("skip");
        probe_str("c", "reorder");
        probe_s32("count", count);
        probe_end();
    }
    q100n_activate("back", original, 0);
    restored = GetKeyboardLayout(0) == original;
    probe_start("kbr");
    probe_u32("restored", (DWORD) restored);
    probe_end();
    probe_check(restored, "layout back");
}

/* ---- oem: the OEM tables -------------------------------------------------------------------- */

static void q100n_oem_call(const char *label, BOOL answer, DWORD error, const char *key,
                           DWORD value)
{
    probe_start("call");
    probe_str("c", label);
    probe_s32("r", (long) answer);
    q100n_err("e", error);
    if (key != NULL) {
        probe_hex(key, value);
    }
    probe_end();
}

static void q100n_oem_phase(void)
{
    static BYTE source[260];
    BOOL answer;
    DWORD error;
    DWORD index;

    q100n_phase("oem");
    for (index = 0; index < 256; index++) {
        source[index] = (BYTE) index;
    }
    q100n_fill(q100n_bytes, Q100N_FILL, sizeof(q100n_bytes));
    q100n_arm();
    answer = OemToCharBuffA((LPCSTR) source, (LPSTR) q100n_bytes, 256);
    error = GetLastError();
    q100n_oem_call("o2a_buff", answer, error, "tail", *(const DWORD *) (q100n_bytes + 256));
    q100n_rows("o2a", "buff", q100n_bytes, 256);

    q100n_fill(q100n_bytes, Q100N_FILL, sizeof(q100n_bytes));
    q100n_arm();
    answer = CharToOemBuffA((LPCSTR) source, (LPSTR) q100n_bytes, 256);
    error = GetLastError();
    q100n_oem_call("a2o_buff", answer, error, "tail", *(const DWORD *) (q100n_bytes + 256));
    q100n_rows("a2o", "buff", q100n_bytes, 256);

    /* Bytes 1 to 255 and the terminator: the string's byte r*16+c is OEM byte r*16+c+1. */
    for (index = 0; index < 255; index++) {
        source[index] = (BYTE) (index + 1);
    }
    source[255] = 0;
    q100n_fill(q100n_bytes, Q100N_FILL, sizeof(q100n_bytes));
    q100n_bytes[0] = 0;
    q100n_arm();
    answer = OemToCharA((LPCSTR) source, (LPSTR) (q100n_bytes + 1));
    error = GetLastError();
    q100n_oem_call("o2a_str", answer, error, "tail", *(const DWORD *) (q100n_bytes + 256));
    q100n_rows("o2a", "str", q100n_bytes, 256);

    q100n_fill(q100n_bytes, Q100N_FILL, sizeof(q100n_bytes));
    q100n_arm();
    answer = OemToCharBuffA("\x80\x81", (LPSTR) q100n_bytes, 0);
    error = GetLastError();
    q100n_oem_call("o2a_0", answer, error, "dst", *(const DWORD *) q100n_bytes);
    q100n_arm();
    answer = CharToOemBuffA("\xC0\xC1", (LPSTR) q100n_bytes, 0);
    error = GetLastError();
    q100n_oem_call("a2o_0", answer, error, "dst", *(const DWORD *) q100n_bytes);
    q100n_arm();
    answer = OemToCharBuffA(NULL, NULL, 0);
    error = GetLastError();
    q100n_oem_call("o2a_0null", answer, error, NULL, 0);
    q100n_arm();
    answer = CharToOemBuffA(NULL, NULL, 0);
    error = GetLastError();
    q100n_oem_call("a2o_0null", answer, error, NULL, 0);
}

/* ---- the entry ------------------------------------------------------------------------------- */

void w95t_entry(void)
{
    int version;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(Q100N_KID)) {
        q100n_kid(probe_argument_hex(Q100N_KID));
    }
    version = probe_has_argument(Q100N_VER);
    probe_begin(version ? Q100N_VER_ID : Q100N_NLS_ID);
    probe_env("start");
    if (version) {
        q100n_version();
    } else {
        q100n_make_unreadable();
        probe_start("setup");
        probe_set("unreadable", q100n_unreadable);
        probe_end();
        q100n_enums_phase();
        q100n_locale_phase();
        q100n_numbers_phase();
        q100n_tci_phase();
        q100n_kids_phase();
        q100n_keyboard_phase();
        q100n_oem_phase();
        if (q100n_unreadable != NULL) {
            VirtualFree(q100n_unreadable, 0, MEM_RELEASE);
        }
    }
    probe_env("end");
    probe_finish();
}
