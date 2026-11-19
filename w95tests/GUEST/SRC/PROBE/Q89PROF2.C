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
 * INI files III and the registry's own files: what Q78PROF left open. Three
 * entries share this program, each with its own trace:
 *
 *   Q89PROF2 (no mode word), in C:\W95T\TMP\Q89:
 *     - delay: how soon a change the profile cache holds reaches the disk,
 *       the file read raw every 50 ms: after one write, three times; after
 *       a write every 100 ms for 1.4 s (from the first change or the last?);
 *       after a writer that ends at once (a child, this program with
 *       /q89kid), twice;
 *     - norm: a section's list and a value read from lines loaded as the
 *       file had them (blanks round names, comments, a line with no '='),
 *       the file after a flush with nothing changed, and after one with a
 *       change: are the lines changed at the load or at the write-back?
 *     - secw: WritePrivateProfileSectionA with no blank line before the next
 *       header, on the last section with and without a last line end, on an
 *       empty file, on a missing one, with an empty list, adding a section
 *       after a file with no blank lines, and writing a section as it is;
 *     - empty: sections with no lines and a missing one, listed with buffers
 *       of 1, 2, 3, 4 and 256 bytes, and their key lists;
 *     - crend: a value followed by CRs, at the very end of the file and
 *       before another line, LF alone and no line end at all: the value read,
 *       the section listed, and two of them written back;
 *     - odd: Q71INI's R1 listed no section at all: a file per odd header of
 *       R1's, and R1 itself, their sections listed with 256 bytes and 4;
 *     - flushtime: the three times and the attributes of a file the profile
 *       code writes back (its times and attributes set back first): a value
 *       of the same size, a longer one, a flush with nothing changed, a
 *       write-back by time, a long-named file and its alias; and a write and
 *       flush at an even and at an odd second's half, the write time against
 *       that second (rounded down as a later stamp, or up as a file made?);
 *   Q89CUT (/cut), in C:\W95T\TMP\Q89 too, kept apart because it hands the
 *     profile calls files past 64 KB, as Q71INI and Q78PROF do: a
 *     twelve-character value whose first byte stands either side of the
 *     65,501st, and its key cut; a write into such a file;
 *   Q89REG (/reg), about 30 s: SYSTEM.DAT's and USER.DAT's write times and
 *     sizes, from their directory entries: after RegFlushKey of each root
 *     with nothing changed, 2.5 s after both were flushed; after
 *     RegSetValueExA on keys of its own, read every 500 ms for 25 s with no
 *     flush; after a flush once more; and after the keys are gone.
 *
 * Q89PROF2 and Q89CUT work inside C:\W95T\TMP\Q89, which they empty and make
 * first and remove last, and put the current directory back. Q89REG makes the
 * keys HKEY_CURRENT_USER\Software\W95T\Q89 and HKEY_LOCAL_MACHINE\Software\
 * W95T\Q89 and deletes them again (Software\W95T too, when it made it); a
 * leftover of an earlier run goes first. Every call is made with the last error set to a
 * sentinel, and a line says "err=keep" when the call left it alone. Small
 * files are shown by their "k" line, read raw; others line by line, or by
 * size, CRC-32 and last bytes. Machine-dependent values (how long things
 * took, the registry files' times and sizes) are printed on lines of their
 * own.
 */

#include "PROBE.H"

#define Q89_ID "Q89PROF2"
#define Q89_REG_ID "Q89REG"
#define Q89_CUT_ID "Q89CUT"
#define Q89_CUT_WORD "/cut"
#define Q89_KID "/q89kid"
#define Q89_REG "/reg"
#define Q89_DEPTH "Q89DEPTH"
#define Q89_TMP "C:\\W95T\\TMP"
#define Q89_WORK "C:\\W95T\\TMP\\Q89"
#define Q89_SENTINEL 0xDEADUL
#define Q89_RW (GENERIC_READ | GENERIC_WRITE)
#define Q89_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q89_RAW_CAP 72000
#define Q89_OUT_CAP 70000
#define Q89_DUMP_LINES 24
#define Q89_KID_CODE 0x89000000UL
#define Q89_WAIT_MS 10000UL
#define Q89_POLL_MS 50
#define Q89_ONE_MS 2100UL
#define Q89_BURST_WRITES 14
#define Q89_BURST_STEP_MS 100UL
#define Q89_EXIT_MS 3000UL
#define Q89_TIME_MS 2500UL
/* The first 65,501 bytes of a file are read (Q78PROF cut). */
#define Q89_CUT 65501UL
#define Q89_PARENT "Software\\W95T"
#define Q89_KEY "Software\\W95T\\Q89"
#define Q89_REG_QUIET_MS 2500
#define Q89_REG_POLL_MS 500
#define Q89_REG_POLL_END_MS 25000UL
#define Q89_FAR 99999L
#define Q89_SYNC_MS 2600
#define Q89_WINDOW_MS 80

/* VC2's headers and KERNEL32.LIB predate the call: taken by name. */
typedef DWORD(WINAPI *Q89Names)(LPSTR buffer, DWORD size, LPCSTR file);

/* A registry file's directory entry. */
typedef struct Q89Dat
{
    BOOL found;
    DWORD size;
    FILETIME written;
} Q89Dat;

/* 1995-08-24 09:30:01.005 UTC, Q55FILE's second time: the times set back. */
static const FILETIME q89_old = {0x2F9835D0UL, 0x01BA7204UL};

static char q89_paths[2][MAX_PATH];
static char q89_file[MAX_PATH];
static char q89_windows[MAX_PATH];
static char q89_original[MAX_PATH];
static char q89_raw[Q89_RAW_CAP];
static DWORD q89_raw_len;
static char q89_out[Q89_OUT_CAP];
static char q89_field[40];
static Q89Dat q89_system;
static Q89Dat q89_user;
static Q89Names q89_names;
static DWORD q89_started;
/* The current file's times as read back after they were set back. */
static FILETIME q89_before[3];
static int q89_clock_ms;
static DWORD q89_second = 0xFFFF;
static DWORD q89_changed;
static DWORD q89_polled;
static int q89_synced;

/* ---- helpers --------------------------------------------------------------- */

static const char *q89_at(DWORD slot, const char *name)
{
    lstrcpyA(q89_paths[slot], Q89_WORK "\\");
    lstrcatA(q89_paths[slot], name);
    return q89_paths[slot];
}

/* The file later calls work on; a line names it, and the lines after it are
 * about it until the next such line. */
static void q89_use(const char *label, const char *name)
{
    lstrcpyA(q89_file, Q89_WORK "\\");
    lstrcatA(q89_file, name);
    probe_start("file");
    probe_str("f", label);
    probe_str("n", name);
    probe_end();
}

static void q89_arm(void)
{
    SetLastError(Q89_SENTINEL);
}

static void q89_err_as(const char *key, DWORD error)
{
    if (error == Q89_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* The answer of the call passed as the argument and the last error it left;
 * the caller arms the sentinel before. */
static void q89_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q89_err_as("err", error);
    probe_end();
}

static void q89_phase(const char *name)
{
    probe_phase(name);
    probe_start("ph");
    probe_str("p", name);
    probe_end();
}

/* How long a phase took, on a line of its own. */
static void q89_took(const char *phase, DWORD since)
{
    DWORD now = GetTickCount();

    probe_start("tm");
    probe_str("p", phase);
    probe_u32("ms", now - since);
    probe_end();
}

static DWORD q89_crc(const char *bytes, DWORD count)
{
    DWORD crc = 0xFFFFFFFFUL;
    DWORD index;
    int bit;

    for (index = 0; index < count; index++) {
        crc ^= (BYTE) bytes[index];
        for (bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320UL & (0 - (crc & 1)));
        }
    }
    return ~crc;
}

/* Printable ASCII with no '|' or ';', short enough for a field. */
static int q89_plain(const char *text, DWORD length)
{
    DWORD index;

    if (length > 24) {
        return 0;
    }
    for (index = 0; index < length; index++) {
        BYTE value = (BYTE) text[index];

        if (value < 0x20 || value > 0x7E || value == '|' || value == ';') {
            return 0;
        }
    }
    return 1;
}

/* Up to @p length characters (24 at most) in q89_field, a NUL in them as '/'. */
static const char *q89_copy(const char *text, DWORD length)
{
    DWORD index;

    for (index = 0; index < length && index < 24; index++) {
        q89_field[index] = text[index] != '\0' ? text[index] : '/';
    }
    q89_field[index] = '\0';
    return q89_field;
}

static const char *q89_hex(const char *text, DWORD length)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;
    DWORD used = 0;

    for (index = 0; index < length && index < 12; index++) {
        BYTE value = (BYTE) text[index];

        q89_field[used++] = table[value >> 4];
        q89_field[used++] = table[value & 0xF];
    }
    q89_field[used] = '\0';
    return q89_field;
}

/* Text of @p length bytes: plain, or hex when short, or its first 24
 * characters with what is not printable as '?'. Blanks at either end show as
 * hex. */
static void q89_value(const char *key, const char *hex_key, const char *text, DWORD length)
{
    if (q89_plain(text, length) && (length == 0 || (text[0] != ' ' && text[length - 1] != ' '))) {
        probe_str(key, q89_copy(text, length));
    } else if (length <= 12) {
        probe_str(hex_key, q89_hex(text, length));
    } else {
        probe_str(key, q89_copy(text, 24));
    }
}

/* Removes everything under @p directory, then the directory itself. */
static void q89_wipe(const char *directory, DWORD depth)
{
    char pattern[MAX_PATH];
    char child[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE find;

    if (depth > 3 || lstrlenA(directory) + 5 >= MAX_PATH) {
        return;
    }
    lstrcpyA(pattern, directory);
    lstrcatA(pattern, "\\*.*");
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (lstrcmpA(found.cFileName, ".") == 0 || lstrcmpA(found.cFileName, "..") == 0 ||
                lstrlenA(directory) + lstrlenA(found.cFileName) + 2 > MAX_PATH) {
                continue;
            }
            lstrcpyA(child, directory);
            lstrcatA(child, "\\");
            lstrcatA(child, found.cFileName);
            SetFileAttributesA(child, FILE_ATTRIBUTE_NORMAL);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                q89_wipe(child, depth + 1);
            } else {
                DeleteFileA(child);
            }
            probe_zero(&found, sizeof(found));
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
    SetFileAttributesA(directory, FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryA(directory);
}

static void q89_copy_time(FILETIME *to, const FILETIME *from)
{
    to->dwLowDateTime = from->dwLowDateTime;
    to->dwHighDateTime = from->dwHighDateTime;
}

static int q89_same_time(const FILETIME *one, const FILETIME *two)
{
    return one->dwLowDateTime == two->dwLowDateTime && one->dwHighDateTime == two->dwHighDateTime;
}

static const char *q89_relation(const FILETIME *one, const FILETIME *two)
{
    if (q89_same_time(one, two)) {
        return "same";
    }
    if (one->dwHighDateTime > two->dwHighDateTime ||
        (one->dwHighDateTime == two->dwHighDateTime && one->dwLowDateTime > two->dwLowDateTime)) {
        return "newer";
    }
    return "older";
}

/* (one - two) in whole seconds, within 429 s either way; Q89_FAR past that. */
static long q89_seconds(const FILETIME *one, const FILETIME *two)
{
    const FILETIME *big = one;
    const FILETIME *small = two;
    DWORD low;
    DWORD high;
    int negative = 0;

    if (one->dwHighDateTime < two->dwHighDateTime ||
        (one->dwHighDateTime == two->dwHighDateTime && one->dwLowDateTime < two->dwLowDateTime)) {
        big = two;
        small = one;
        negative = 1;
    }
    low = big->dwLowDateTime - small->dwLowDateTime;
    high = big->dwHighDateTime - small->dwHighDateTime;
    if (big->dwLowDateTime < small->dwLowDateTime) {
        high--;
    }
    if (high != 0) {
        return negative ? -Q89_FAR : Q89_FAR;
    }
    return negative ? -(long) (low / 10000000UL) : (long) (low / 10000000UL);
}

/* "<300", "<800", "<1500" or "<2100" ms, or "never". */
static const char *q89_band(int seen, DWORD ms)
{
    if (!seen) {
        return "never";
    }
    if (ms < 300) {
        return "<300";
    }
    if (ms < 800) {
        return "<800";
    }
    if (ms < 1500) {
        return "<1500";
    }
    return ms < 2100 ? "<2100" : "<3100";
}

/* ---- raw files ------------------------------------------------------------- */

static void q89_raw_reset(void)
{
    q89_raw_len = 0;
}

static void q89_raw_byte(char value)
{
    if (q89_raw_len < Q89_RAW_CAP) {
        q89_raw[q89_raw_len++] = value;
    }
}

static void q89_raw_text(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        q89_raw_byte(text[index]);
    }
}

static void q89_raw_line(const char *text)
{
    q89_raw_text(text);
    q89_raw_byte('\r');
    q89_raw_byte('\n');
}

static void q89_raw_repeat(char value, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        q89_raw_byte(value);
    }
}

/* q89_raw written as the whole of @p path. */
static BOOL q89_raw_save_as(const char *path)
{
    HANDLE file;
    DWORD written = 0;
    BOOL done = TRUE;

    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(path, Q89_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    if (q89_raw_len != 0) {
        done = WriteFile(file, q89_raw, q89_raw_len, &written, NULL);
    }
    CloseHandle(file);
    return done && written == q89_raw_len;
}

/* q89_raw as the whole of a file in the work directory, now the current one. */
static void q89_save(const char *label, const char *name)
{
    q89_use(label, name);
    q89_arm();
    q89_answer("save", (long) q89_raw_save_as(q89_file));
}

/* "[s]" and one line, as the whole of a file in the work directory. */
static BOOL q89_small(const char *name, const char *line)
{
    q89_raw_reset();
    q89_raw_line("[s]");
    q89_raw_line(line);
    return q89_raw_save_as(q89_at(0, name));
}

/* The current file's bytes in q89_raw; FALSE when it cannot be opened. */
static BOOL q89_raw_load(void)
{
    HANDLE file;
    DWORD got = 0;

    q89_raw_len = 0;
    file = CreateFileA(q89_file, GENERIC_READ, Q89_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    ReadFile(file, q89_raw, Q89_RAW_CAP, &got, NULL);
    CloseHandle(file);
    q89_raw_len = got;
    return TRUE;
}

/* The value of the current file's first "k=" line, read raw, into q89_out. */
static BOOL q89_raw_k(void)
{
    DWORD start = 0;
    DWORD end;
    DWORD used = 0;

    q89_out[0] = '\0';
    if (!q89_raw_load()) {
        return FALSE;
    }
    while (start < q89_raw_len) {
        end = start;
        while (end < q89_raw_len && q89_raw[end] != '\r' && q89_raw[end] != '\n') {
            end++;
        }
        if (end - start >= 2 && q89_raw[start] == 'k' && q89_raw[start + 1] == '=') {
            for (start += 2; start < end && used < 24; start++) {
                q89_out[used++] = q89_raw[start];
            }
            q89_out[used] = '\0';
            return TRUE;
        }
        start = end + 1;
    }
    lstrcpyA(q89_out, "none");
    return TRUE;
}

static void q89_rawk(const char *step)
{
    BOOL loaded = q89_raw_k();

    probe_start("rawk");
    probe_str("s", step);
    probe_u32("ok", loaded != 0);
    probe_u32("size", q89_raw_len);
    q89_value("k", "kx", q89_out, (DWORD) lstrlenA(q89_out));
    probe_end();
}

static const char *const q89_terms[4] = {"none", "crlf", "cr", "lf"};

/* The current file, read raw: its size and CRC, then one record per line. */
static void q89_dump(const char *step)
{
    DWORD start = 0;
    DWORD end;
    DWORD next;
    DWORD line = 0;
    BOOL loaded;
    DWORD term;

    loaded = q89_raw_load();
    probe_start("raw");
    probe_str("s", step);
    probe_u32("ok", loaded != 0);
    probe_u32("size", q89_raw_len);
    probe_hex("crc", q89_crc(q89_raw, q89_raw_len));
    probe_end();
    while (start < q89_raw_len && line < Q89_DUMP_LINES) {
        end = start;
        while (end < q89_raw_len && q89_raw[end] != '\r' && q89_raw[end] != '\n') {
            end++;
        }
        if (end >= q89_raw_len) {
            term = 0;
            next = end;
        } else if (q89_raw[end] == '\r' && end + 1 < q89_raw_len && q89_raw[end + 1] == '\n') {
            term = 1;
            next = end + 2;
        } else if (q89_raw[end] == '\r') {
            term = 2;
            next = end + 1;
        } else {
            term = 3;
            next = end + 1;
        }
        probe_start("ln");
        probe_str("s", step);
        probe_u32("i", line);
        q89_value("t", "tx", q89_raw + start, end - start < 20 ? end - start : 20);
        probe_u32("n", end - start);
        probe_str("e", q89_terms[term]);
        probe_end();
        line++;
        start = next;
    }
    if (start < q89_raw_len) {
        probe_start("lnmore");
        probe_str("s", step);
        probe_u32("left", q89_raw_len - start);
        probe_end();
    }
}

/* A file too big to dump: its size, CRC and last 20 bytes (CR and LF as '?'). */
static void q89_dump_big(const char *step)
{
    BOOL loaded = q89_raw_load();
    DWORD tail = q89_raw_len < 20 ? 0 : q89_raw_len - 20;
    DWORD index;

    for (index = tail; index < q89_raw_len; index++) {
        if (q89_raw[index] == '\r' || q89_raw[index] == '\n') {
            q89_raw[index] = '?';
        }
    }
    probe_start("rawbig");
    probe_str("s", step);
    probe_u32("ok", loaded != 0);
    probe_u32("size", q89_raw_len);
    probe_hex("crc", q89_crc(q89_raw, q89_raw_len));
    probe_str("tail", q89_copy(q89_raw + tail, q89_raw_len - tail));
    probe_end();
}

/* ---- the calls ------------------------------------------------------------- */

static void q89_get(const char *section, const char *key)
{
    DWORD answer;
    DWORD error;

    q89_out[0] = '\0';
    q89_arm();
    answer = GetPrivateProfileStringA(section, key, "dflt", q89_out, 256, q89_file);
    error = GetLastError();
    probe_start("get");
    probe_str("s", section == NULL ? "null" : (section[0] == '\0' ? "-" : section));
    if (key == NULL) {
        probe_str("k", "null");
    } else if (q89_plain(key, (DWORD) lstrlenA(key)) && key[0] != ' ' && key[0] != '\0') {
        probe_str("k", key);
    } else {
        probe_str("kx", key[0] != '\0' ? q89_hex(key, (DWORD) lstrlenA(key)) : "-");
    }
    q89_value("v", "vx", q89_out, answer < 256 ? answer : 0);
    probe_u32("r", answer);
    q89_err_as("err", error);
    probe_end();
}

static BOOL q89_set(const char *label, const char *section, const char *key, const char *value)
{
    BOOL done;

    q89_arm();
    done = WritePrivateProfileStringA(section, key, value, q89_file);
    q89_answer(label, (long) done);
    return done;
}

static void q89_flush(void)
{
    q89_arm();
    q89_answer("flush", (long) WritePrivateProfileStringA(NULL, NULL, NULL, q89_file));
}

static void q89_fill_out(void)
{
    DWORD index;

    for (index = 0; index < 32; index++) {
        q89_out[index] = 'x';
    }
}

/* A list of @p answer bytes in q89_out: its first bytes, NUL as '/', 24 at most. */
static void q89_list(const char *label, DWORD size, DWORD answer, DWORD error)
{
    DWORD shown = answer + 2;

    if (shown < 4) {
        shown = 4;
    }
    if (shown > 24) {
        shown = 24;
    }
    probe_start("lst");
    probe_str("f", label);
    probe_u32("n", size);
    probe_u32("r", answer);
    q89_err_as("err", error);
    probe_str("v", q89_copy(q89_out, shown));
    probe_end();
}

/* GetPrivateProfileSectionA of the current file with a buffer of @p size. */
static DWORD q89_section(const char *label, const char *section, DWORD size)
{
    DWORD answer;
    DWORD error;

    q89_fill_out();
    q89_arm();
    answer = GetPrivateProfileSectionA(section, q89_out, size, q89_file);
    error = GetLastError();
    q89_list(label, size, answer, error);
    return answer;
}

/* A section's list, one line an entry, blanks at either end shown as hex. */
static void q89_entries(const char *label, const char *section)
{
    DWORD answer;
    DWORD start = 0;
    DWORD length;
    DWORD index = 0;

    answer = q89_section(label, section, 256);
    while (start < answer && answer < 256 && index < 12) {
        length = (DWORD) lstrlenA(q89_out + start);
        probe_start("le");
        probe_str("f", label);
        probe_u32("i", index);
        q89_value("v", "vx", q89_out + start, length);
        probe_u32("n", length);
        probe_end();
        start += length + 1;
        index++;
    }
}

static BOOL q89_set_section(const char *label, const char *section, const char *lines)
{
    BOOL done;

    q89_arm();
    done = WritePrivateProfileSectionA(section, lines, q89_file);
    q89_answer(label, (long) done);
    return done;
}

/* The current file's sections, through both calls that list them. */
static void q89_sections_of(const char *label, DWORD size)
{
    DWORD answer;
    DWORD error;

    q89_fill_out();
    q89_arm();
    answer = GetPrivateProfileStringA(NULL, NULL, "dflt", q89_out, size, q89_file);
    error = GetLastError();
    q89_list(label, size, answer, error);
    if (q89_names != NULL) {
        q89_fill_out();
        q89_arm();
        answer = q89_names(q89_out, size, q89_file);
        error = GetLastError();
        q89_list("names", size, answer, error);
    }
}

/* ---- delay ----------------------------------------------------------------- */

/* Polls the current file every 50 ms until its "k" reads @p want, @p limit ms
 * at most; whether it did, and the ms and polls it took. */
static int q89_poll_k(const char *want, DWORD limit, DWORD *ms_out, DWORD *polls_out)
{
    DWORD start = GetTickCount();
    DWORD polls = 0;

    *ms_out = 0;
    for (;;) {
        if (q89_raw_k() && lstrcmpA(q89_out, want) == 0) {
            *ms_out = GetTickCount() - start;
            *polls_out = polls;
            return 1;
        }
        if (GetTickCount() - start >= limit) {
            *ms_out = GetTickCount() - start;
            *polls_out = polls;
            return 0;
        }
        Sleep(Q89_POLL_MS);
        polls++;
    }
}

static void q89_delay_lines(const char *label, int seen, DWORD ms, DWORD polls)
{
    probe_start("dly");
    probe_str("c", label);
    probe_u32("seen", seen);
    probe_str("by", q89_band(seen, ms));
    probe_end();
    probe_start("dlym");
    probe_str("c", label);
    probe_u32("ms", ms);
    probe_u32("polls", polls);
    probe_end();
}

/* One write to a file the cache holds, then the file polled. */
static void q89_delay_one(const char *label, const char *value)
{
    DWORD ms;
    DWORD polls = 0;
    int seen;

    q89_set(label, "s", "k", value);
    seen = q89_poll_k(value, Q89_ONE_MS, &ms, &polls);
    q89_delay_lines(label, seen, ms, polls);
}

/*
 * A write every 100 ms, the file polled 50 ms after each: when it first
 * changes and to which value, how often it changes while the writes go on,
 * and how soon after the last write it holds the last value.
 */
static void q89_delay_burst(void)
{
    static char values[Q89_BURST_WRITES][4];
    DWORD first_ms = 0;
    DWORD last_ms = 0;
    DWORD start;
    DWORD ended;
    DWORD changes = 0;
    DWORD index;
    DWORD polls = 0;
    int first_seen = 0;
    int last_seen;
    char seen_value[8];
    char now_value[8];
    char first_value[8];

    q89_small("D2.INI", "k=v00");
    q89_use("D2", "D2.INI");
    lstrcpyA(seen_value, "v00");
    lstrcpyA(first_value, "-");
    start = GetTickCount();
    for (index = 0; index < Q89_BURST_WRITES; index++) {
        values[index][0] = 'v';
        values[index][1] = (char) ('0' + (index + 1) / 10);
        values[index][2] = (char) ('0' + (index + 1) % 10);
        values[index][3] = '\0';
        while (GetTickCount() - start < index * Q89_BURST_STEP_MS) {
            Sleep(10);
        }
        WritePrivateProfileStringA("s", "k", values[index], q89_file);
        Sleep(Q89_POLL_MS);
        if (q89_raw_k()) {
            lstrcpyA(now_value, q89_out[0] != '\0' && lstrlenA(q89_out) < 8 ? q89_out : "?");
            if (lstrcmpA(now_value, seen_value) != 0) {
                changes++;
                lstrcpyA(seen_value, now_value);
                if (!first_seen) {
                    first_seen = 1;
                    first_ms = GetTickCount() - start;
                    lstrcpyA(first_value, now_value);
                }
            }
        }
    }
    ended = GetTickCount();
    last_seen = q89_poll_k(values[Q89_BURST_WRITES - 1], Q89_ONE_MS, &last_ms, &polls);
    if (last_seen && lstrcmpA(seen_value, values[Q89_BURST_WRITES - 1]) != 0) {
        changes++;
        if (!first_seen) {
            first_seen = 1;
            first_ms = GetTickCount() - start;
            lstrcpyA(first_value, values[Q89_BURST_WRITES - 1]);
        }
    }
    probe_start("burst");
    probe_u32("writes", Q89_BURST_WRITES);
    probe_str("first", first_value);
    probe_str("during", changes > 1 || (first_seen &&
                                        lstrcmpA(first_value, values[Q89_BURST_WRITES - 1]) != 0)
                            ? "yes"
                            : "no");
    probe_u32("last", last_seen);
    probe_str("by", q89_band(last_seen, last_ms));
    probe_end();
    probe_start("burstm");
    probe_u32("first_ms", first_ms);
    probe_u32("writes_ms", ended - start);
    probe_u32("last_ms", last_ms);
    probe_u32("changes", changes);
    probe_end();
}

/* The child: writes K.INI's "k" and ends without a flush, saying how the write went. */
static void q89_kid(void)
{
    char value[8];
    BOOL done;
    DWORD error;
    DWORD number = probe_argument_hex(Q89_KID);

    lstrcpyA(value, "kid0");
    value[3] = (char) ('0' + number % 10);
    SetLastError(Q89_SENTINEL);
    done = WritePrivateProfileStringA("s", "k", value, Q89_WORK "\\K.INI");
    error = GetLastError();
    ExitProcess(Q89_KID_CODE | ((error & 0xFFFFUL) << 8) | (done ? 1UL : 0UL));
}

/* A child writes and ends at once; the file polled from the moment its end is seen. */
static void q89_delay_exit(const char *label, DWORD number)
{
    PROCESS_INFORMATION process;
    DWORD waited;
    DWORD code = 0xFFFFFFFFUL;
    DWORD ms;
    DWORD polls = 0;
    BOOL started;
    int seen;
    char arguments[16];
    char want[8];

    q89_small("K.INI", "k=1");
    q89_use("K", "K.INI");
    lstrcpyA(arguments, Q89_KID " 0");
    arguments[lstrlenA(arguments) - 1] = (char) ('0' + number);
    lstrcpyA(want, "kid0");
    want[3] = (char) ('0' + number);
    started = probe_spawn_self(arguments, &process);
    probe_start("spawn");
    probe_str("c", label);
    probe_u32("ok", started != 0);
    probe_end();
    if (!started) {
        return;
    }
    waited = WaitForSingleObject(process.hProcess, Q89_WAIT_MS);
    if (waited != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, Q89_WAIT_MS);
    }
    seen = q89_poll_k(want, Q89_EXIT_MS, &ms, &polls);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("kid");
    probe_str("c", label);
    probe_u32("late", waited != WAIT_OBJECT_0);
    probe_u32("ok", (code & 0xFF000000UL) == Q89_KID_CODE);
    probe_u32("r", code & 0xFFUL);
    q89_err_as("err", (code >> 8) & 0xFFFFUL);
    probe_end();
    q89_delay_lines(label, seen, ms, polls);
    q89_get("s", "k");
    q89_flush();
}

static void q89_delay(void)
{
    DWORD since = GetTickCount();

    q89_phase("delay");
    q89_small("D1.INI", "k=1");
    q89_use("D1", "D1.INI");
    q89_rawk("before");
    q89_delay_one("one1", "2");
    q89_delay_one("one2", "3");
    q89_delay_one("one3", "4");
    q89_flush();
    q89_delay_burst();
    q89_flush();
    q89_delay_exit("exit1", 1);
    q89_delay_exit("exit2", 2);
    q89_took("delay", since);
}

/* ---- norm ------------------------------------------------------------------ */

static void q89_norm_file(void)
{
    q89_raw_reset();
    q89_raw_line("[s]");
    q89_raw_line("  y = 2 ");
    q89_raw_line("  ;d=4");
    q89_raw_line(";c=3");
    q89_raw_line("plain");
    q89_raw_line("  z  =  9");
    q89_raw_line("k=1");
    q89_raw_line("");
    q89_raw_line("[t]");
    q89_raw_line("x=1");
}

static void q89_norm(void)
{
    q89_phase("norm");
    q89_norm_file();
    q89_save("N", "N.INI");
    q89_entries("loaded", "s");
    q89_get("s", "y");
    q89_get("s", "  y");
    q89_get("s", "z");
    q89_flush();
    q89_dump("flush_none");
    q89_set("w_k", "s", "k", "2");
    q89_entries("dirty", "s");
    q89_flush();
    q89_dump("flush_k");
    q89_entries("reloaded", "s");
    /* The same lines, a change in another section only. */
    q89_norm_file();
    q89_save("N2", "N2.INI");
    q89_set("w_x", "t", "x", "2");
    q89_flush();
    q89_dump("flush_x");
}

/* ---- secw ------------------------------------------------------------------ */

static void q89_secw(void)
{
    q89_phase("secw");
    q89_raw_reset();
    q89_raw_line("[a]");
    q89_raw_line("k=1");
    q89_raw_line("[b]");
    q89_raw_line("x=1");
    q89_save("W1", "W1.INI");
    q89_set_section("ws_tight", "a", "n=2\0");
    q89_flush();
    q89_dump("tight");

    q89_raw_reset();
    q89_raw_line("[a]");
    q89_raw_line("k=1");
    q89_raw_line("");
    q89_raw_line("[b]");
    q89_raw_line("x=1");
    q89_save("W2", "W2.INI");
    q89_set_section("ws_last", "b", "y=3\0");
    q89_flush();
    q89_dump("last");

    q89_raw_reset();
    q89_raw_line("[a]");
    q89_raw_line("k=1");
    q89_raw_line("[b]");
    q89_raw_text("x=1");
    q89_save("W3", "W3.INI");
    q89_set_section("ws_last_open", "b", "y=3\0");
    q89_flush();
    q89_dump("last_open");

    q89_raw_reset();
    q89_save("W4", "W4.INI");
    q89_set_section("ws_empty_file", "a", "k=1\0");
    q89_flush();
    q89_dump("empty_file");

    q89_use("W5", "W5.INI");
    q89_set_section("ws_missing", "a", "k=1\0j=2\0");
    q89_flush();
    q89_dump("missing");

    q89_raw_reset();
    q89_save("W6", "W6.INI");
    q89_set_section("ws_empty_list", "a", "\0");
    q89_flush();
    q89_dump("empty_list");

    q89_raw_reset();
    q89_raw_line("[a]");
    q89_raw_line("k=1");
    q89_raw_line("[b]");
    q89_raw_line("x=1");
    q89_save("W7", "W7.INI");
    q89_set_section("ws_add", "c", "z=26\0");
    q89_flush();
    q89_dump("add");

    q89_raw_reset();
    q89_raw_line("[a]");
    q89_raw_line("k=1");
    q89_save("W8", "W8.INI");
    q89_set_section("ws_as_is", "a", "k=1\0");
    q89_flush();
    q89_dump("as_is");
}

/* ---- cutlong --------------------------------------------------------------- */

/*
 * A file whose key "last" in section t has the value "ABCDEFGHIJKL" starting
 * at byte @p at: 14 bytes of section s, comment lines up to @p at less 10,
 * "[t]", "last=" and the value.
 */
static BOOL q89_value_at(const char *name, DWORD at)
{
    DWORD target = at - 10;
    DWORD rest;

    q89_raw_reset();
    q89_raw_line("[s]");
    q89_raw_line("first=1");
    while (target - q89_raw_len >= 67) {
        q89_raw_byte(';');
        q89_raw_repeat('x', 61);
        q89_raw_text("\r\n");
    }
    rest = target - q89_raw_len;
    q89_raw_byte(';');
    q89_raw_repeat('y', rest - 3);
    q89_raw_text("\r\n");
    q89_raw_line("[t]");
    q89_raw_text("last=");
    if (q89_raw_len != at) {
        return FALSE;
    }
    q89_raw_line("ABCDEFGHIJKL");
    return q89_raw_save_as(q89_at(0, name));
}

static void q89_cut_try(const char *name, DWORD at)
{
    DWORD answer;
    DWORD error;
    BOOL saved;

    saved = q89_value_at(name, at);
    lstrcpyA(q89_file, q89_at(1, name));
    q89_out[0] = '\0';
    q89_arm();
    answer = GetPrivateProfileStringA("t", "last", "dflt", q89_out, 64, q89_file);
    error = GetLastError();
    probe_start("cut");
    probe_u32("at", at);
    probe_s32("in", (long) Q89_CUT - (long) at);
    probe_u32("saved", saved != 0);
    probe_u32("r", answer);
    q89_err_as("err", error);
    q89_value("v", "vx", q89_out, answer < 64 ? answer : 0);
    probe_end();
    DeleteFileA(q89_file);
}

static void q89_cutlong(void)
{
    q89_phase("cutlong");
    q89_cut_try("CUT1.INI", Q89_CUT - 12);
    q89_cut_try("CUT2.INI", Q89_CUT - 11);
    q89_cut_try("CUT3.INI", Q89_CUT - 6);
    q89_cut_try("CUT4.INI", Q89_CUT - 1);
    q89_cut_try("CUT5.INI", Q89_CUT);
    /* "last=" itself cut after "las". */
    q89_cut_try("CUT6.INI", Q89_CUT + 2);
    /* A write before the cut: what of the value cut is written back? */
    q89_value_at("CUTW.INI", Q89_CUT - 6);
    q89_use("CUTW", "CUTW.INI");
    q89_set("w_first", "s", "first", "2");
    q89_flush();
    q89_dump_big("w_first");
    q89_get("t", "last");
    q89_flush();
}

/* ---- empty ----------------------------------------------------------------- */

static void q89_keys(const char *label, const char *section, DWORD size)
{
    DWORD answer;
    DWORD error;

    q89_fill_out();
    q89_arm();
    answer = GetPrivateProfileStringA(section, NULL, "dflt", q89_out, size, q89_file);
    error = GetLastError();
    q89_list(label, size, answer, error);
}

static void q89_empty(void)
{
    static const DWORD sizes[5] = {1, 2, 3, 4, 256};
    DWORD index;

    q89_phase("empty");
    q89_raw_reset();
    q89_raw_line("[a]");
    q89_raw_line("[b]");
    q89_raw_line("x=1");
    q89_raw_line("[c]");
    q89_save("E", "E.INI");
    for (index = 0; index < 5; index++) {
        q89_section("sec_a", "a", sizes[index]);
    }
    for (index = 0; index < 5; index++) {
        q89_section("sec_c", "c", sizes[index]);
    }
    for (index = 0; index < 5; index++) {
        q89_section("sec_none", "z", sizes[index]);
    }
    for (index = 0; index < 5; index++) {
        q89_keys("keys_a", "a", sizes[index]);
    }
    for (index = 0; index < 5; index++) {
        q89_keys("keys_none", "z", sizes[index]);
    }
    q89_flush();
}

/* ---- crend ----------------------------------------------------------------- */

/* "[s]", then @p tail as it is: the whole file. */
static void q89_cr_file(const char *label, const char *name, const char *tail)
{
    q89_raw_reset();
    q89_raw_line("[s]");
    q89_raw_text(tail);
    q89_save(label, name);
    q89_get("s", "k");
    q89_get("s", "j");
    q89_entries(label, "s");
}

static void q89_crend(void)
{
    q89_phase("crend");
    q89_cr_file("C1", "C1.INI", "k=v\r");
    q89_cr_file("C2", "C2.INI", "k=v\r\r");
    q89_cr_file("C3", "C3.INI", "k=v\r\r\n");
    q89_cr_file("C4", "C4.INI", "k=v\r\r\nj=1\r\n");
    q89_cr_file("C5", "C5.INI", "k=v");
    q89_cr_file("C6", "C6.INI", "k=v\r\n\r");
    q89_cr_file("C7", "C7.INI", "k=v\r\rj=1\r\n");
    q89_cr_file("C8", "C8.INI", "k=v\nj=1\n");
    /* Two of them written back. */
    q89_cr_file("C1W", "C1W.INI", "k=v\r");
    q89_set("w_j", "s", "j", "2");
    q89_flush();
    q89_dump("c1_written");
    q89_cr_file("C4W", "C4W.INI", "k=v\r\r\nj=1\r\n");
    q89_set("w_j", "s", "j", "2");
    q89_flush();
    q89_dump("c4_written");
}

/* ---- odd ------------------------------------------------------------------- */

/* Q71INI's R1, line for line. */
static const char *const q89_r1[44] = {
    "pre=0",    "; comment=1", "[s1]",    "a=1",        "  b  =  2  ", "\tc\t=\t3\t", "d=4 ; note",
    "",         "    ",        "noequal", "=v",         "dup=first",   "dup=second",  "k=a=b",
    "my key=5", "q1=\"x\"",    "q2='x'",  "q3=\"x\" y", "q4=\" x \"",  "q5=\"x",      "e=",
    ";f=6",     "g = 7 ;c",    "  ;h=8",  "i=a;b",      "[s2]",        "x=1",         "[ spaced ]",
    "y=2",      "[s1]",        "h=9",     "dup=third",  "[s3] junk",   "z=3",         "[open",
    "w=4",      "  [s4]  ",    "v=5",     "[S1]",       "j=10",        "[]",          "t=11",
    "[s6]x=12", "u=13",
};

static const char *const q89_odd_headers[7] = {
    "[ spaced ]", "[s3] junk", "[open", "  [s4]  ", "[S]", "[]", "[s6]x=12",
};

static void q89_odd(void)
{
    char name[16];
    DWORD index;

    q89_phase("odd");
    for (index = 0; index < 7; index++) {
        lstrcpyA(name, "O0.INI");
        name[1] = (char) ('1' + index);
        q89_raw_reset();
        q89_raw_line("[s]");
        q89_raw_line("a=1");
        q89_raw_line(q89_odd_headers[index]);
        q89_raw_line("b=2");
        q89_save(name, name);
        probe_start("hdr");
        q89_value("v", "vx", q89_odd_headers[index], (DWORD) lstrlenA(q89_odd_headers[index]));
        probe_end();
        q89_sections_of("sec256", 256);
        q89_sections_of("sec4", 4);
    }
    q89_raw_reset();
    for (index = 0; index < 44; index++) {
        q89_raw_line(q89_r1[index]);
    }
    q89_save("R1", "R1.INI");
    q89_sections_of("sec256", 256);
    q89_sections_of("sec16", 16);
    q89_sections_of("sec4", 4);
    q89_flush();
}

/* ---- flushtime ------------------------------------------------------------- */

/* The current file's times and attributes set back, and its times read back
 * as the disk holds them. */
static void q89_back(void)
{
    WIN32_FIND_DATAA found;
    HANDLE file;
    HANDLE find;

    file = CreateFileA(q89_file, Q89_RW, Q89_SHARE_ALL, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    if (file != INVALID_HANDLE_VALUE) {
        SetFileTime(file, &q89_old, &q89_old, &q89_old);
        CloseHandle(file);
    }
    SetFileAttributesA(q89_file, FILE_ATTRIBUTE_NORMAL);
    probe_zero(q89_before, sizeof(q89_before));
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q89_file, &found);
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
        q89_copy_time(&q89_before[0], &found.ftCreationTime);
        q89_copy_time(&q89_before[1], &found.ftLastAccessTime);
        q89_copy_time(&q89_before[2], &found.ftLastWriteTime);
    }
}

/* The current file's times against the ones set back, its write time against
 * now ("now" within 3 s), its attributes and size. */
static void q89_times_line(const char *label)
{
    WIN32_FIND_DATAA found;
    SYSTEMTIME at;
    FILETIME now;
    HANDLE find;
    long from_now;

    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q89_file, &found);
    probe_start("ft");
    probe_str("f", label);
    if (find == INVALID_HANDLE_VALUE) {
        probe_str("found", "no");
        probe_end();
        return;
    }
    FindClose(find);
    GetSystemTime(&at);
    SystemTimeToFileTime(&at, &now);
    from_now = q89_seconds(&found.ftLastWriteTime, &now);
    probe_str("c", q89_relation(&found.ftCreationTime, &q89_before[0]));
    probe_str("a", q89_relation(&found.ftLastAccessTime, &q89_before[1]));
    probe_str("w", q89_relation(&found.ftLastWriteTime, &q89_before[2]));
    if (from_now == Q89_FAR || from_now == -Q89_FAR) {
        probe_str("wn", "far");
    } else if (from_now >= -3 && from_now <= 3) {
        probe_str("wn", "now");
    } else {
        probe_s32("wn", from_now);
    }
    probe_hex("attr", found.dwFileAttributes);
    probe_u32("size", found.nFileSizeLow);
    probe_end();
    probe_start("fta");
    probe_str("f", label);
    probe_str("n", found.cFileName);
    probe_str("alt", found.cAlternateFileName[0] != '\0' ? found.cAlternateFileName : "-");
    probe_end();
}

/*
 * Polls the clock until it is @p ms to @p ms + 80 past a second of the
 * parity asked for; FALSE when that does not come within 2.6 s. A clock that
 * never shows milliseconds is read as the tick count since its second
 * changed, once a change has been seen between two close polls (Q76STAMP's).
 */
static BOOL q89_wait_for(DWORD odd, DWORD ms, SYSTEMTIME *at)
{
    DWORD start = GetTickCount();
    DWORD tick;
    DWORD into;

    for (;;) {
        tick = GetTickCount();
        GetSystemTime(at);
        if (at->wMilliseconds != 0) {
            q89_clock_ms = 1;
        }
        if (at->wSecond != q89_second) {
            q89_synced = q89_second != 0xFFFF && tick - q89_polled <= 30;
            q89_second = at->wSecond;
            q89_changed = tick;
        }
        q89_polled = tick;
        into = q89_clock_ms ? at->wMilliseconds : tick - q89_changed;
        if ((q89_clock_ms || q89_synced) && (DWORD) (at->wSecond & 1) == odd && into >= ms &&
            into < ms + Q89_WINDOW_MS) {
            return TRUE;
        }
        if (tick - start > Q89_SYNC_MS) {
            return FALSE;
        }
        Sleep(0);
    }
}

/* A write and a flush at @p odd second's half, and the write time the file
 * then has, in whole seconds from that second. */
static void q89_flush_at(const char *label, const char *name, DWORD odd)
{
    WIN32_FIND_DATAA found;
    SYSTEMTIME at;
    SYSTEMTIME end;
    FILETIME base;
    HANDLE find;
    BOOL hit;
    long from_base = Q89_FAR;

    q89_small(name, "k=1");
    q89_use(label, name);
    q89_back();
    hit = q89_wait_for(odd, 500, &at);
    WritePrivateProfileStringA("s", "k", "2", q89_file);
    WritePrivateProfileStringA(NULL, NULL, NULL, q89_file);
    GetSystemTime(&end);
    at.wMilliseconds = 0;
    base.dwLowDateTime = 0;
    base.dwHighDateTime = 0;
    SystemTimeToFileTime(&at, &base);
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q89_file, &found);
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
        /* Both are whole seconds, FAT's write time an even one: the difference is exact. */
        from_base = q89_seconds(&found.ftLastWriteTime, &base);
    }
    probe_start("fts");
    probe_str("f", label);
    probe_str("par", odd ? "odd" : "even");
    probe_u32("hit", hit != 0);
    probe_u32("same", at.wSecond == end.wSecond);
    probe_u32("found", find != INVALID_HANDLE_VALUE);
    probe_s32("ws", from_base);
    probe_str("c", find != INVALID_HANDLE_VALUE
                       ? q89_relation(&found.ftCreationTime, &q89_before[0])
                       : "-");
    probe_end();
}

static void q89_flushtime(void)
{
    DWORD ms;
    DWORD polls = 0;
    int seen;

    q89_phase("flushtime");
    q89_small("F1.INI", "k=1");
    q89_use("F1", "F1.INI");
    q89_back();
    q89_times_line("set_back");
    q89_set("w_same", "s", "k", "2");
    q89_flush();
    q89_times_line("same_size");

    q89_small("F2.INI", "k=1");
    q89_use("F2", "F2.INI");
    q89_back();
    q89_set("w_longer", "s", "k", "22");
    q89_flush();
    q89_times_line("longer");

    q89_small("F3.INI", "k=1");
    q89_use("F3", "F3.INI");
    q89_back();
    q89_get("s", "k");
    q89_flush();
    q89_times_line("nothing");

    q89_small("F4.INI", "k=1");
    q89_use("F4", "F4.INI");
    q89_back();
    q89_set("w_time", "s", "k", "3");
    seen = q89_poll_k("3", Q89_TIME_MS, &ms, &polls);
    q89_delay_lines("by_time", seen, ms, polls);
    q89_times_line("by_time");
    q89_flush();

    q89_small("Q89 Flush Long.ini", "k=1");
    q89_use("F5", "Q89 Flush Long.ini");
    q89_back();
    q89_times_line("long_before");
    q89_set("w_long", "s", "k", "2");
    q89_flush();
    q89_times_line("long_after");

    q89_flush_at("F6", "F6.INI", 0);
    q89_flush_at("F7", "F7.INI", 1);
}

/* ---- Q89REG ------------------------------------------------------------------ */

static void q89_dat(const char *name, Q89Dat *dat)
{
    char path[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE find;

    probe_zero(dat, sizeof(*dat));
    lstrcpyA(path, q89_windows);
    lstrcatA(path, "\\");
    lstrcatA(path, name);
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(path, &found);
    if (find == INVALID_HANDLE_VALUE) {
        return;
    }
    FindClose(find);
    dat->found = TRUE;
    dat->size = found.nFileSizeLow;
    q89_copy_time(&dat->written, &found.ftLastWriteTime);
}

static void q89_dat_copy(Q89Dat *to, const Q89Dat *from)
{
    to->found = from->found;
    to->size = from->size;
    q89_copy_time(&to->written, &from->written);
}

static const char *q89_dat_moved(const Q89Dat *before, const Q89Dat *now)
{
    if (!now->found) {
        return before->found ? "gone" : "none";
    }
    if (!before->found) {
        return "new";
    }
    return q89_same_time(&before->written, &now->written) ? "same" : "moved";
}

/* SYSTEM.DAT's and USER.DAT's entries, each against the last sample. */
static void q89_sample(const char *step)
{
    Q89Dat system;
    Q89Dat user;

    q89_dat("SYSTEM.DAT", &system);
    q89_dat("USER.DAT", &user);
    probe_start("rtime");
    probe_str("s", step);
    probe_str("sys", q89_dat_moved(&q89_system, &system));
    probe_str("usr", q89_dat_moved(&q89_user, &user));
    probe_str("ssz", system.size == q89_system.size ? "same" : "diff");
    probe_str("usz", user.size == q89_user.size ? "same" : "diff");
    probe_end();
    probe_start("rtimem");
    probe_str("s", step);
    probe_hex("sh", system.written.dwHighDateTime);
    probe_hex("sl", system.written.dwLowDateTime);
    probe_hex("uh", user.written.dwHighDateTime);
    probe_hex("ul", user.written.dwLowDateTime);
    probe_u32("ssz", system.size);
    probe_u32("usz", user.size);
    probe_end();
    q89_dat_copy(&q89_system, &system);
    q89_dat_copy(&q89_user, &user);
}

static int q89_key_there(HKEY root, const char *name)
{
    HKEY key;

    if (RegOpenKeyA(root, name, &key) != ERROR_SUCCESS) {
        return 0;
    }
    RegCloseKey(key);
    return 1;
}

static HKEY q89_make_key(const char *label, HKEY root)
{
    HKEY key = NULL;
    DWORD disposition = 0;
    LONG answer;

    answer = RegCreateKeyExA(root, Q89_KEY, 0, "", REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL,
                             &key, &disposition);
    probe_start("rkey");
    probe_str("f", label);
    probe_s32("r", answer);
    probe_u32("disp", disposition);
    probe_end();
    if (answer != ERROR_SUCCESS) {
        return NULL;
    }
    answer = RegSetValueExA(key, "v", 0, REG_SZ, (const BYTE *) "q89", 4);
    probe_start("rset");
    probe_str("f", label);
    probe_s32("r", answer);
    probe_end();
    return key;
}

static void q89_flush_key(const char *label, HKEY key)
{
    DWORD start;
    DWORD took;
    LONG answer;

    start = GetTickCount();
    answer = RegFlushKey(key);
    took = GetTickCount() - start;
    probe_start("rflush");
    probe_str("f", label);
    probe_s32("r", answer);
    probe_end();
    probe_start("rflushm");
    probe_str("f", label);
    probe_u32("ms", took);
    probe_end();
}

/* The key, and Software\W95T when this run made it. */
static void q89_unmake_key(HKEY root, int parent_there)
{
    RegDeleteKeyA(root, Q89_KEY);
    if (!parent_there) {
        RegDeleteKeyA(root, Q89_PARENT);
    }
}

/* "<1000", "<2500", "<6000", "<12000", "<25500" ms, or "never". */
static const char *q89_reg_band(int moved, DWORD ms)
{
    if (!moved) {
        return "never";
    }
    if (ms < 1000) {
        return "<1000";
    }
    if (ms < 2500) {
        return "<2500";
    }
    if (ms < 6000) {
        return "<6000";
    }
    return ms < 12000 ? "<12000" : "<25500";
}

/* Both files read every 500 ms after a set alone, until both moved and 2 s
 * more passed, or 25 s. */
static void q89_reg_poll(void)
{
    Q89Dat system;
    Q89Dat user;
    DWORD start = GetTickCount();
    DWORD now;
    DWORD system_ms = 0;
    DWORD user_ms = 0;
    DWORD both_ms = 0;
    DWORD polls = 0;
    int system_moved = 0;
    int user_moved = 0;

    for (;;) {
        Sleep(Q89_REG_POLL_MS);
        polls++;
        now = GetTickCount() - start;
        q89_dat("SYSTEM.DAT", &system);
        q89_dat("USER.DAT", &user);
        if (!system_moved && system.found && !q89_same_time(&system.written, &q89_system.written)) {
            system_moved = 1;
            system_ms = now;
        }
        if (!user_moved && user.found && !q89_same_time(&user.written, &q89_user.written)) {
            user_moved = 1;
            user_ms = now;
        }
        if (system_moved && user_moved && both_ms == 0) {
            both_ms = now;
        }
        if (now >= Q89_REG_POLL_END_MS || (both_ms != 0 && now - both_ms >= 2000)) {
            break;
        }
    }
    probe_start("rpoll");
    probe_str("sys", q89_reg_band(system_moved, system_ms));
    probe_str("usr", q89_reg_band(user_moved, user_ms));
    probe_end();
    probe_start("rpollm");
    probe_u32("sys_ms", system_ms);
    probe_u32("usr_ms", user_ms);
    probe_u32("polls", polls);
    probe_end();
}

static void q89_regmode(void)
{
    DWORD since = GetTickCount();
    int cu_parent = q89_key_there(HKEY_CURRENT_USER, Q89_PARENT);
    int lm_parent = q89_key_there(HKEY_LOCAL_MACHINE, Q89_PARENT);
    int cu_left;
    int lm_left;
    HKEY cu;
    HKEY lm;

    q89_phase("regtimes");
    cu_left = q89_key_there(HKEY_CURRENT_USER, Q89_KEY);
    lm_left = q89_key_there(HKEY_LOCAL_MACHINE, Q89_KEY);
    probe_start("rpre");
    probe_u32("cu", cu_parent);
    probe_u32("lm", lm_parent);
    probe_u32("cu_q89", cu_left);
    probe_u32("lm_q89", lm_left);
    probe_end();
    RegDeleteKeyA(HKEY_CURRENT_USER, Q89_KEY);
    RegDeleteKeyA(HKEY_LOCAL_MACHINE, Q89_KEY);
    q89_dat("SYSTEM.DAT", &q89_system);
    q89_dat("USER.DAT", &q89_user);
    probe_start("rattr");
    probe_u32("sysf", q89_system.found);
    probe_u32("usrf", q89_user.found);
    probe_end();
    /* Whatever earlier programs left unwritten goes now. */
    q89_flush_key("cu_clean", HKEY_CURRENT_USER);
    q89_flush_key("lm_clean", HKEY_LOCAL_MACHINE);
    q89_sample("clean");
    Sleep(Q89_REG_QUIET_MS);
    q89_sample("quiet");
    /* Nothing changed since: does a flush write the files again? */
    q89_flush_key("cu_none", HKEY_CURRENT_USER);
    q89_sample("fl_cu_none");
    q89_flush_key("lm_none", HKEY_LOCAL_MACHINE);
    q89_sample("fl_lm_none");
    /* A set alone, and the files watched with no flush. */
    cu = q89_make_key("cu", HKEY_CURRENT_USER);
    lm = q89_make_key("lm", HKEY_LOCAL_MACHINE);
    q89_sample("set");
    q89_reg_poll();
    q89_sample("polled");
    if (cu != NULL) {
        q89_flush_key("cu_after", cu);
    }
    q89_sample("fl_cu_after");
    if (lm != NULL) {
        q89_flush_key("lm_after", lm);
    }
    q89_sample("fl_lm_after");
    if (cu != NULL) {
        RegCloseKey(cu);
    }
    if (lm != NULL) {
        RegCloseKey(lm);
    }
    q89_unmake_key(HKEY_CURRENT_USER, cu_parent);
    q89_unmake_key(HKEY_LOCAL_MACHINE, lm_parent);
    q89_flush_key("cu_root", HKEY_CURRENT_USER);
    q89_flush_key("lm_root", HKEY_LOCAL_MACHINE);
    q89_sample("gone");
    cu_left = q89_key_there(HKEY_CURRENT_USER, Q89_KEY);
    lm_left = q89_key_there(HKEY_LOCAL_MACHINE, Q89_KEY);
    cu_parent = q89_key_there(HKEY_CURRENT_USER, Q89_PARENT) == cu_parent;
    lm_parent = q89_key_there(HKEY_LOCAL_MACHINE, Q89_PARENT) == lm_parent;
    probe_start("rgone");
    probe_u32("cu", cu_left);
    probe_u32("lm", lm_left);
    probe_u32("cu_parent", cu_parent);
    probe_u32("lm_parent", lm_parent);
    probe_end();
    q89_took("regtimes", since);
}

/* ---- the entry -------------------------------------------------------------- */

static void q89_finish(void)
{
    probe_start("timem");
    probe_u32("ms", GetTickCount() - q89_started);
    probe_end();
    probe_finish();
}

void w95t_entry(void)
{
    char depth[8];
    DWORD length;
    BOOL made;
    DWORD error;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(Q89_KID)) {
        q89_kid();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q89_DEPTH, depth, sizeof(depth)) != 0) {
        /* Started again without its word: never run the probe twice. */
        ExitProcess(Q89_KID_CODE | 0xEF);
    }
    SetEnvironmentVariableA(Q89_DEPTH, "1");
    q89_started = GetTickCount();
    lstrcpyA(q89_windows, "C:\\WINDOWS");
    length = GetWindowsDirectoryA(q89_windows, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        lstrcpyA(q89_windows, "C:\\WINDOWS");
    }
    if (probe_has_argument(Q89_REG)) {
        probe_begin(Q89_REG_ID);
        q89_regmode();
        q89_finish();
    }
    probe_begin(probe_has_argument(Q89_CUT_WORD) ? Q89_CUT_ID : Q89_ID);
    q89_names = (Q89Names) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"),
                                          "GetPrivateProfileSectionNamesA");
    if (q89_names == NULL) {
        probe_start("miss");
        probe_str("f", "ProfileSectionNamesA");
        probe_end();
    }
    q89_original[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q89_original);
    CreateDirectoryA(Q89_TMP, NULL);
    q89_wipe(Q89_WORK, 0);
    q89_arm();
    made = CreateDirectoryA(Q89_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q89_err_as("err", error);
    probe_end();
    probe_check(made, "work directory");
    if (made && probe_has_argument(Q89_CUT_WORD)) {
        q89_cutlong();
    } else if (made) {
        q89_delay();
        q89_norm();
        q89_secw();
        q89_empty();
        q89_crend();
        q89_odd();
        q89_flushtime();
    }
    q89_phase("cleanup");
    /* Nothing of this run left in the cache to be written back later. */
    if (q89_file[0] != '\0') {
        q89_flush();
    }
    if (q89_original[0] != '\0') {
        SetCurrentDirectoryA(q89_original);
    }
    q89_wipe(Q89_WORK, 0);
    RemoveDirectoryA(Q89_TMP);
    made = GetFileAttributesA(Q89_WORK) == 0xFFFFFFFFUL;
    probe_start("cleanup");
    probe_u32("gone", made);
    probe_end();
    q89_finish();
}
