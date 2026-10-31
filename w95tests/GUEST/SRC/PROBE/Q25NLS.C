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
 * What the calls behind Notepad's Time/Date command, its title, its search
 * and its startup answer, as fixed values:
 *   - locale: GetLocaleInfoA for the user's default locale, every LCTYPE
 *     the date and time calls and Notepad read, with the length answered,
 *     and its edges: a short buffer, a size of 0, an unknown type, the
 *     system locale, LOCALE_NOUSEROVERRIDE and another language;
 *   - date and time: GetDateFormatA and GetTimeFormatA for one fixed time
 *     (Thursday 24 August 1995, 13:05:09) and for midnight and noon, with
 *     each flag and with pictures, and their errors;
 *   - compare: lstrcmpiA and lstrcmpA over pairs that tell a word sort from
 *     a byte compare;
 *   - copy: lstrcpynA with counts 0, 1, 3 and 10, CharNextA and CharPrevA at
 *     the ends of a string;
 *   - format: wsprintfA with each conversion, width, precision and flag;
 *   - names: RegisterWindowMessageA twice, in another case, empty, and
 *     against a class atom; GetFileTitleA for paths, names and bad input;
 *   - clock: whether GetLocalTime gives a plausible time.
 * Characters outside printable ASCII are written as '~' and two hex digits.
 * The locale answers are the reference machine's settings, which were
 * Windows 95's defaults for the United States.
 */

#include "PROBE.H"

#define Q25_BUFFER 128

/* COMMDLG.H declares it without dllimport, so it is spelled here. */
__declspec(dllimport) short WINAPI GetFileTitleA(LPCSTR file, LPSTR title, WORD size);

static char q25_buffer[1100];
static char q25_escaped[Q25_BUFFER * 3 + 1];

static const char *q25_escape(const char *text, DWORD limit)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD used = 0;
    DWORD index;

    for (index = 0; index < limit && text[index] != '\0' && used + 4 < sizeof(q25_escaped);
         index++) {
        unsigned char value = (unsigned char) text[index];

        if (value < ' ' || value > '~' || value == '|' || value == ';' || value == '~') {
            q25_escaped[used++] = '~';
            q25_escaped[used++] = digits[value >> 4];
            q25_escaped[used++] = digits[value & 0xF];
        } else {
            q25_escaped[used++] = (char) value;
        }
    }
    q25_escaped[used] = '\0';
    return q25_escaped;
}

/* A value longer than the trace writer keeps of one is split over v0..v2. */
static void q25_value(const char *text)
{
    static const char *const keys[] = {"v0", "v1", "v2"};
    char field[25];
    DWORD start = 0;
    DWORD part;
    DWORD index;

    for (part = 0; part < 3; part++) {
        for (index = 0; index < 24 && text[start] != '\0'; index++) {
            field[index] = text[start];
            start++;
        }
        field[index] = '\0';
        if (part == 0 || index != 0) {
            probe_str(keys[part], field);
        }
        if (text[start] == '\0') {
            break;
        }
    }
}

static void q25_fill(char *text, DWORD size)
{
    DWORD index;

    for (index = 0; index + 1 < size; index++) {
        text[index] = 'X';
    }
    text[size - 1] = '\0';
}

/* ---- locale ------------------------------------------------------------------ */

static void q25_locale(const char *name, LCID locale, LCTYPE type, int size)
{
    int result;

    q25_fill(q25_buffer, Q25_BUFFER);
    SetLastError(0);
    result = GetLocaleInfoA(locale, type, size != 0 ? q25_buffer : NULL, size);
    probe_start("loc");
    probe_str("n", name);
    probe_hex("lcid", locale);
    probe_hex("t", type);
    probe_s32("size", (long) size);
    probe_s32("r", (long) result);
    probe_u32("err", GetLastError());
    if (result > 0 && size != 0) {
        q25_value(q25_escape(q25_buffer, Q25_BUFFER));
    }
    probe_end();
}

typedef struct Q25Type
{
    const char *name;
    LCTYPE type;
} Q25Type;

static void q25_locales(void)
{
    static const Q25Type types[] = {
        {"ilanguage", 0x0001},     {"slanguage", 0x0002},     {"sabbrevlang", 0x0003},
        {"icountry", 0x0005},      {"scountry", 0x0006},      {"idefcodepage", 0x000B},
        {"slist", 0x000C},         {"imeasure", 0x000D},      {"sdecimal", 0x000E},
        {"sthousand", 0x000F},     {"sdate", 0x001D},         {"stime", 0x001E},
        {"sshortdate", 0x001F},    {"slongdate", 0x0020},     {"idate", 0x0021},
        {"ildate", 0x0022},        {"itime", 0x0023},         {"icentury", 0x0024},
        {"itlzero", 0x0025},       {"idaylzero", 0x0026},     {"imonlzero", 0x0027},
        {"s1159", 0x0028},         {"s2359", 0x0029},         {"sdayname1", 0x002A},
        {"sdayname7", 0x0030},     {"sabbrevday1", 0x0031},   {"smonthname1", 0x0038},
        {"smonthname12", 0x0043},  {"sabbrevmonth1", 0x0044}, {"senglanguage", 0x1001},
        {"sengcountry", 0x1002},   {"stimeformat", 0x1003},   {"idefansicp", 0x1004},
        {"itimemarkposn", 0x1005}, {"syearmonth", 0x1006},    {"icalendartype", 0x1009},
        {"ifirstday", 0x100C},
    };
    DWORD index;

    probe_phase("locale");
    for (index = 0; index < sizeof(types) / sizeof(types[0]); index++) {
        q25_locale(types[index].name, LOCALE_USER_DEFAULT, types[index].type, Q25_BUFFER);
    }
    q25_locale("short_buffer", LOCALE_USER_DEFAULT, 0x001F, 2);
    q25_locale("size_zero", LOCALE_USER_DEFAULT, 0x001F, 0);
    q25_locale("unknown", LOCALE_USER_DEFAULT, 0x9999, Q25_BUFFER);
    q25_locale("system", LOCALE_SYSTEM_DEFAULT, 0x000D, Q25_BUFFER);
    q25_locale("nooverride", LOCALE_USER_DEFAULT, 0x8000001FUL, Q25_BUFFER);
    q25_locale("en_us", 0x0409, 0x001F, Q25_BUFFER);
    q25_locale("de_de", 0x0407, 0x001F, Q25_BUFFER);
    q25_locale("de_day", 0x0407, 0x002A, Q25_BUFFER);
}

/* ---- date and time ------------------------------------------------------------- */

static void q25_time_of(SYSTEMTIME *time, WORD hour, WORD minute, WORD second)
{
    probe_zero(time, sizeof(*time));
    time->wYear = 1995;
    time->wMonth = 8;
    time->wDayOfWeek = 4;
    time->wDay = 24;
    time->wHour = hour;
    time->wMinute = minute;
    time->wSecond = second;
    time->wMilliseconds = 7;
}

static void q25_date(const char *name, DWORD flags, const SYSTEMTIME *time, const char *picture,
                     int size)
{
    int result;

    q25_fill(q25_buffer, Q25_BUFFER);
    SetLastError(0);
    result = GetDateFormatA(LOCALE_USER_DEFAULT, flags, time, picture,
                            size != 0 ? q25_buffer : NULL, size);
    probe_start("date");
    probe_str("n", name);
    probe_hex("f", flags);
    probe_s32("r", (long) result);
    probe_u32("err", GetLastError());
    if (result > 0 && size != 0) {
        q25_value(q25_escape(q25_buffer, Q25_BUFFER));
    }
    probe_end();
}

static void q25_time(const char *name, DWORD flags, const SYSTEMTIME *time, const char *picture,
                     int size)
{
    int result;

    q25_fill(q25_buffer, Q25_BUFFER);
    SetLastError(0);
    result = GetTimeFormatA(LOCALE_USER_DEFAULT, flags, time, picture,
                            size != 0 ? q25_buffer : NULL, size);
    probe_start("time");
    probe_str("n", name);
    probe_hex("f", flags);
    probe_s32("r", (long) result);
    probe_u32("err", GetLastError());
    if (result > 0 && size != 0) {
        q25_value(q25_escape(q25_buffer, Q25_BUFFER));
    }
    probe_end();
}

static void q25_dates(void)
{
    SYSTEMTIME time;
    SYSTEMTIME wrong;
    SYSTEMTIME midnight;
    SYSTEMTIME noon;

    q25_time_of(&time, 13, 5, 9);
    q25_time_of(&midnight, 0, 0, 0);
    q25_time_of(&noon, 12, 0, 0);

    probe_phase("date");
    q25_date("short", DATE_SHORTDATE, &time, NULL, Q25_BUFFER);
    q25_date("long", DATE_LONGDATE, &time, NULL, Q25_BUFFER);
    q25_date("none", 0, &time, NULL, Q25_BUFFER);
    q25_date("pic_long", 0, &time, "dddd, MMMM dd, yyyy", Q25_BUFFER);
    q25_date("pic_short", 0, &time, "ddd MMM d yy", Q25_BUFFER);
    q25_date("pic_bare", 0, &time, "d/M/y", Q25_BUFFER);
    q25_date("pic_yyy", 0, &time, "yyy MMMMM", Q25_BUFFER);
    q25_date("pic_quote", 0, &time, "'Day' d, dd'th' ''", Q25_BUFFER);
    q25_date("pic_era", 0, &time, "gg yyyy", Q25_BUFFER);
    q25_date("flags_and_pic", DATE_SHORTDATE, &time, "d", Q25_BUFFER);
    q25_date("size_zero", DATE_SHORTDATE, &time, NULL, 0);
    q25_date("size_short", DATE_SHORTDATE, &time, NULL, 3);
    wrong = time;
    wrong.wMonth = 13;
    q25_date("month13", DATE_SHORTDATE, &wrong, NULL, Q25_BUFFER);
    wrong = time;
    wrong.wDay = 31;
    wrong.wMonth = 2;
    q25_date("feb31", DATE_SHORTDATE, &wrong, NULL, Q25_BUFFER);
    wrong = time;
    wrong.wDayOfWeek = 0;
    q25_date("weekday_wrong", DATE_LONGDATE, &wrong, NULL, Q25_BUFFER);
    q25_date("midnight", DATE_SHORTDATE, &midnight, NULL, Q25_BUFFER);

    probe_phase("time");
    q25_time("none", 0, &time, NULL, Q25_BUFFER);
    q25_time("noseconds", TIME_NOSECONDS, &time, NULL, Q25_BUFFER);
    q25_time("nominutes", TIME_NOMINUTESORSECONDS, &time, NULL, Q25_BUFFER);
    q25_time("nomarker", TIME_NOTIMEMARKER, &time, NULL, Q25_BUFFER);
    q25_time("force24", TIME_FORCE24HOURFORMAT, &time, NULL, Q25_BUFFER);
    q25_time("noseconds24", TIME_NOSECONDS | TIME_FORCE24HOURFORMAT, &time, NULL, Q25_BUFFER);
    q25_time("midnight", 0, &midnight, NULL, Q25_BUFFER);
    q25_time("midnight_ns", TIME_NOSECONDS, &midnight, NULL, Q25_BUFFER);
    q25_time("noon", 0, &noon, NULL, Q25_BUFFER);
    q25_time("pic_full", 0, &time, "hh':'mm':'ss tt", Q25_BUFFER);
    q25_time("pic_bare", 0, &time, "H:m:s t", Q25_BUFFER);
    q25_time("pic_word", 0, &time, "hh 'o''clock' tt", Q25_BUFFER);
    q25_time("flags_and_pic", TIME_NOSECONDS, &time, "H", Q25_BUFFER);
    q25_time("size_zero", TIME_NOSECONDS, &time, NULL, 0);
    q25_time("size_short", TIME_NOSECONDS, &time, NULL, 3);
    wrong = time;
    wrong.wHour = 24;
    q25_time("hour24", 0, &wrong, NULL, Q25_BUFFER);
}

/* ---- strings ------------------------------------------------------------------ */

typedef struct Q25Pair
{
    const char *left;
    const char *right;
} Q25Pair;

static long q25_sign(int value)
{
    return value < 0 ? -1 : (value > 0 ? 1 : 0);
}

static void q25_compare(void)
{
    static const Q25Pair pairs[] = {
        {"a", "B"},     {"B", "a"},     {"abc", "ABC"}, {"abc", "abd"}, {"abc", "ab"},
        {"", "a"},      {"", ""},       {"a", "A"},     {"A", "a"},     {"a-b", "ab"},
        {"ab", "a-b"},  {"co-op", "coop"}, {"a'b", "ab"}, {"_a", "a"},  {"a", "_a"},
        {"1", "a"},     {"a", "1"},     {"Z", "a"},     {"[", "a"},     {"~", "a"},
        {" a", "a"},    {"\xE9", "f"},  {"\xE9", "e"},  {"E", "\xE9"},  {"\xC9", "\xE9"},
        {"a\xE9", "aF"}, {"10", "9"},   {"a2", "a10"},
    };
    DWORD index;

    probe_phase("compare");
    for (index = 0; index < sizeof(pairs) / sizeof(pairs[0]); index++) {
        probe_start("cmp");
        probe_u32("n", index);
        probe_str("a", q25_escape(pairs[index].left, 16));
        probe_str("b", q25_escape(pairs[index].right, 16));
        probe_s32("i", (long) lstrcmpiA(pairs[index].left, pairs[index].right));
        probe_s32("c", (long) lstrcmpA(pairs[index].left, pairs[index].right));
        probe_s32("is", q25_sign(lstrcmpiA(pairs[index].left, pairs[index].right)));
        probe_end();
    }
}

static void q25_copy(void)
{
    static const int counts[] = {0, 1, 3, 10};
    static const char text[] = "ab";
    char target[16];
    DWORD index;
    LPSTR result;

    probe_phase("copy");
    for (index = 0; index < sizeof(counts) / sizeof(counts[0]); index++) {
        q25_fill(target, sizeof(target));
        result = lstrcpynA(target, "abcdef", counts[index]);
        probe_start("cpyn");
        probe_s32("count", (long) counts[index]);
        probe_str("same", result == target ? "yes" : (result == NULL ? "null" : "other"));
        probe_str("t", q25_escape(target, sizeof(target)));
        probe_end();
    }
    probe_start("charnext");
    probe_s32("from0", (long) (CharNextA(text) - text));
    probe_s32("from1", (long) (CharNextA(text + 1) - text));
    probe_s32("at_nul", (long) (CharNextA(text + 2) - text));
    probe_end();
    probe_start("charprev");
    probe_s32("at_start", (long) (CharPrevA(text, text) - text));
    probe_s32("from1", (long) (CharPrevA(text, text + 1) - text));
    probe_s32("from2", (long) (CharPrevA(text, text + 2) - text));
    probe_end();
}

/* ---- wsprintfA ------------------------------------------------------------------ */

static void q25_formatted(const char *name, int result)
{
    probe_start("fmt");
    probe_str("n", name);
    probe_s32("r", (long) result);
    q25_value(q25_escape(q25_buffer, 72));
    probe_end();
}

static void q25_format(void)
{
    static const WCHAR wide[] = {'w', 'i', 'd', 'e', 0};

    probe_phase("format");
    q25_formatted("dIU", wsprintfA(q25_buffer, "%d|%i|%u", -5, -5, -5));
    q25_formatted("hex", wsprintfA(q25_buffer, "%x|%X|%lx|%lX", 255, 255, 0xDEADBEEFUL,
                                   0xDEADBEEFUL));
    q25_formatted("char", wsprintfA(q25_buffer, "%c|%c|%c", 'A', 0x141, 0));
    q25_formatted("str", wsprintfA(q25_buffer, "%s|%.2s|%5s|%-5s|%5.1s", "abc", "abc", "abc",
                                   "abc", "abc"));
    q25_formatted("width", wsprintfA(q25_buffer, "%5d|%-5d|%05d|%-05d|%5u", 42, 42, 42, 42, 42));
    q25_formatted("zero_neg", wsprintfA(q25_buffer, "%05d|%5d|%.3d|%.0d|", -42, -42, 7, 0));
    q25_formatted("alt", wsprintfA(q25_buffer, "%#x|%#X|%#d", 255, 255, 3));
    q25_formatted("long", wsprintfA(q25_buffer, "%ld|%lu|%li|%hd|%hu", -1L, 4294967295UL, -2L,
                                    70000, 70000));
    q25_formatted("percent", wsprintfA(q25_buffer, "100%%|%|"));
    q25_formatted("unknown", wsprintfA(q25_buffer, "%e|%p|%o|%q", 1, 2, 3, 4));
    q25_formatted("flags", wsprintfA(q25_buffer, "%+d|% d|%*d", 5, 5, 3, 7));
    q25_formatted("wide", wsprintfA(q25_buffer, "%S|%ls|%hs", wide, wide, "narrow"));
    q25_formatted("big", wsprintfA(q25_buffer, "%1100d", 1));
}

/* ---- names ------------------------------------------------------------------------ */

static LRESULT CALLBACK q25_class_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static const char *q25_relation(UINT left, UINT right)
{
    if (left == right) {
        return "same";
    }
    return left < right ? "lower" : "higher";
}

static void q25_names(void)
{
    WNDCLASSA window_class;
    UINT first;
    UINT again;
    UINT upper;
    UINT other;
    UINT empty;
    UINT atom;
    UINT class_message;

    probe_phase("names");
    first = RegisterWindowMessageA("Q25_message");
    again = RegisterWindowMessageA("Q25_message");
    upper = RegisterWindowMessageA("q25_MESSAGE");
    other = RegisterWindowMessageA("Q25_other");
    SetLastError(0);
    empty = RegisterWindowMessageA("");
    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q25_class_proc;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.lpszClassName = "Q25_class";
    atom = RegisterClassA(&window_class);
    class_message = RegisterWindowMessageA("Q25_class");
    probe_start("raw");
    probe_hex("first", first);
    probe_hex("other", other);
    probe_hex("atom", atom);
    probe_end();
    probe_start("rwm");
    probe_str("range", first >= 0xC000 && first <= 0xFFFF ? "C000-FFFF" : "other");
    probe_str("again", q25_relation(again, first));
    probe_str("case", q25_relation(upper, first));
    probe_str("other", q25_relation(other, first));
    probe_u32("empty", empty);
    probe_u32("empty_err", GetLastError());
    probe_str("class", q25_relation(class_message, atom));
    probe_end();
}

typedef struct Q25Title
{
    const char *name;
    const char *path;
    WORD size;
} Q25Title;

static void q25_titles(void)
{
    static const Q25Title titles[] = {
        {"path", "C:\\DIR\\FILE.TXT", 64},
        {"bare", "FILE.TXT", 64},
        {"noext", "C:\\DIR\\README", 64},
        {"long", "C:\\Long Dir\\Long Name.Text", 64},
        {"drive", "A:FILE.TXT", 64},
        {"slash", "C:/DIR/FILE.TXT", 64},
        {"dir", "C:\\DIR\\", 64},
        {"empty", "", 64},
        {"wild", "C:\\DIR\\*.TXT", 64},
        {"small", "C:\\DIR\\FILE.TXT", 4},
        {"untitled", "Untitled", 64},
    };
    char title[64];
    DWORD index;

    probe_phase("titles");
    for (index = 0; index < sizeof(titles) / sizeof(titles[0]); index++) {
        short result;

        q25_fill(title, sizeof(title));
        result = GetFileTitleA(titles[index].path, title, titles[index].size);
        probe_start("title");
        probe_str("n", titles[index].name);
        probe_s32("r", (long) result);
        probe_str("t", q25_escape(title, 24));
        probe_end();
    }
    probe_start("title_size");
    probe_s32("r", (long) GetFileTitleA("C:\\DIR\\FILE.TXT", NULL, 0));
    probe_end();
}

static void q25_clock(void)
{
    SYSTEMTIME now;

    probe_phase("clock");
    probe_zero(&now, sizeof(now));
    GetLocalTime(&now);
    probe_start("clock");
    probe_u32("sane", now.wYear >= 1995 && now.wMonth >= 1 && now.wMonth <= 12 &&
                              now.wDay >= 1 && now.wDay <= 31 && now.wHour < 24 &&
                              now.wMinute < 60 && now.wSecond < 60 &&
                              now.wDayOfWeek < 7
                          ? 1
                          : 0);
    probe_end();
}

void w95t_entry(void)
{
    probe_begin("Q25NLS");
    q25_locales();
    q25_dates();
    q25_compare();
    q25_copy();
    q25_format();
    q25_names();
    q25_titles();
    q25_clock();
    probe_finish();
}
