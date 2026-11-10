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
 * INI files: how the private profile calls read bytes a program wrote, and
 * which bytes their writes leave on the disk, and when.
 *
 * A console program with no window. It works inside C:\W95T\TMP\Q71, which
 * it empties and makes first and removes last, and it puts the current
 * directory back as it found it. Only the "names" phase writes elsewhere:
 * Q71BARE.INI (and whatever ".\Q71DOT.INI" and "C:Q71DRV.INI" turn into)
 * in the Windows directory, each flushed and deleted at once. Every call is
 * made with the last error set to a sentinel, and a line says "err=keep"
 * when the call left it alone.
 *
 *   - raw: files written byte for byte (comments, blanks, tabs, keys before
 *     any section, lines without '=', empty keys, duplicate keys and
 *     sections, spaced and unclosed section names, quotes, a 2000-byte line,
 *     Ctrl-Z and NUL, CR-only and LF-only line ends, no final line end),
 *     then read through GetPrivateProfileStringA (values, key and section
 *     lists), GetPrivateProfileIntA, GetPrivateProfileSectionA and
 *     GetPrivateProfileSectionNamesA;
 *   - write: WritePrivateProfileStringA changing, adding and deleting keys
 *     and sections in known bytes, then the file read back raw, one record
 *     per line: its first 20 characters, length, terminator (crlf, lf, cr
 *     or none) and, past 20 characters, a CRC-32;
 *   - cache: the file read raw right after a write and after a flush, then
 *     changed behind the calls' back one property at a time (the bytes with
 *     size and time kept, a new time, a new size with the time kept, the
 *     bytes after another file was read), then deleted, each time read
 *     through the calls again;
 *   - names: a bare name, "Q71SUB\x.ini", ".\Q71DOT.INI" and "C:Q71DRV.INI"
 *     with the current directory elsewhere, a missing directory, and reads
 *     that must not make a file;
 *   - limits: a section over 32 KB, keys around the 64 KB mark of a file, and
 *     a 1100-byte value read and written.
 *
 * GetPrivateProfileSectionA, GetPrivateProfileSectionNamesA and
 * GetWindowsDirectoryA are taken by name, so the probe runs where they do not
 * exist and says so. Values and names that are not plain
 * printable ASCII, and twelve bytes or fewer, are printed as hex in fields
 * ending in "x"; longer ones as text with '?' for what is not printable.
 */

#include "PROBE.H"

#define Q71_ID "Q71INI"
#define Q71_TMP "C:\\W95T\\TMP"
#define Q71_WORK "C:\\W95T\\TMP\\Q71"
#define Q71_SENTINEL 0xDEADUL
#define Q71_RW (GENERIC_READ | GENERIC_WRITE)
#define Q71_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q71_RAW_CAP 72000
#define Q71_OUT_CAP 66000
/* What the calls are offered: sizes under 64 KB. */
#define Q71_ASK 65000
#define Q71_TEXT_CAP 600
#define Q71_DUMP_LINES 48

typedef DWORD(WINAPI *Q71Section)(LPCSTR section, LPSTR buffer, DWORD size, LPCSTR file);
typedef DWORD(WINAPI *Q71Names)(LPSTR buffer, DWORD size, LPCSTR file);
typedef UINT(WINAPI *Q71Directory)(LPSTR buffer, UINT size);

static Q71Section q71_get_section;
static Q71Names q71_get_names;
static Q71Directory q71_windows_dir;

static char q71_paths[3][MAX_PATH];
static char q71_file[MAX_PATH];
static char q71_windows[MAX_PATH];
static char q71_original[MAX_PATH];
static char q71_raw[Q71_RAW_CAP];
static DWORD q71_raw_len;
static char q71_out[Q71_OUT_CAP];
static char q71_text[Q71_TEXT_CAP];
static char q71_field[32];

/* ---- helpers --------------------------------------------------------------- */

static const char *q71_at(DWORD slot, const char *name)
{
    lstrcpyA(q71_paths[slot], Q71_WORK "\\");
    lstrcatA(q71_paths[slot], name);
    return q71_paths[slot];
}

/* The file later calls work on; a line names it, and the lines after it are
 * about it until the next such line. */
static void q71_use(const char *label, const char *name)
{
    lstrcpyA(q71_file, Q71_WORK "\\");
    lstrcatA(q71_file, name);
    probe_start("file");
    probe_str("f", label);
    probe_str("n", name);
    probe_end();
}

static void q71_arm(void)
{
    SetLastError(Q71_SENTINEL);
}

static void q71_err_as(const char *key, DWORD error)
{
    if (error == Q71_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* The answer of the call passed as the argument and the last error it left;
 * the caller arms the sentinel before. */
static void q71_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q71_err_as("err", error);
    probe_end();
}

/* "shown" is the name cut to fit a trace value, which holds 24 characters. */
static FARPROC q71_k32(const char *name, const char *shown)
{
    HMODULE module = GetModuleHandleA("KERNEL32.DLL");
    FARPROC proc = module != NULL ? GetProcAddress(module, name) : NULL;

    if (proc == NULL) {
        probe_start("miss");
        probe_str("f", shown);
        probe_end();
    }
    return proc;
}

static DWORD q71_crc(const char *bytes, DWORD count)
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
static int q71_plain(const char *text, DWORD length)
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

/* Up to @p length characters (24 at most) in q71_field, a NUL in them as '?'. */
static const char *q71_copy(const char *text, DWORD length)
{
    DWORD index;

    for (index = 0; index < length && index < 24; index++) {
        q71_field[index] = text[index] != '\0' ? text[index] : '?';
    }
    q71_field[index] = '\0';
    return q71_field;
}

static const char *q71_hex(const char *text, DWORD length)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;
    DWORD used = 0;

    for (index = 0; index < length && index < 12; index++) {
        BYTE value = (BYTE) text[index];

        q71_field[used++] = table[value >> 4];
        q71_field[used++] = table[value & 0xF];
    }
    q71_field[used] = '\0';
    return q71_field;
}

/* Text of @p length bytes: plain, or hex when short, or its first 24
 * characters with what is not printable as '?'. */
static void q71_value(const char *key, const char *hex_key, const char *text, DWORD length)
{
    if (q71_plain(text, length)) {
        probe_str(key, q71_copy(text, length));
    } else if (length <= 12) {
        probe_str(hex_key, q71_hex(text, length));
    } else {
        probe_str(key, q71_copy(text, 24));
    }
}

/* Removes everything under @p directory, then the directory itself. */
static void q71_wipe(const char *directory, DWORD depth)
{
    char pattern[MAX_PATH];
    char child[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE find;

    if (depth > 4 || lstrlenA(directory) + 5 >= MAX_PATH) {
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
                q71_wipe(child, depth + 1);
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

/* ---- raw files ------------------------------------------------------------- */

static void q71_raw_reset(void)
{
    q71_raw_len = 0;
}

static void q71_raw_byte(char value)
{
    if (q71_raw_len < Q71_RAW_CAP) {
        q71_raw[q71_raw_len++] = value;
    }
}

static void q71_raw_text(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        q71_raw_byte(text[index]);
    }
}

static void q71_raw_line(const char *text)
{
    q71_raw_text(text);
    q71_raw_byte('\r');
    q71_raw_byte('\n');
}

static void q71_raw_repeat(char value, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        q71_raw_byte(value);
    }
}

/* q71_raw written as the whole of the current file. */
static BOOL q71_raw_save(void)
{
    HANDLE file;
    DWORD written = 0;
    BOOL done;

    SetFileAttributesA(q71_file, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(q71_file, Q71_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    done = WriteFile(file, q71_raw, q71_raw_len, &written, NULL);
    CloseHandle(file);
    return done && written == q71_raw_len;
}

/* The current file's bytes in q71_raw; FALSE when it cannot be opened. */
static BOOL q71_raw_load(void)
{
    HANDLE file;
    DWORD got = 0;

    q71_raw_len = 0;
    file = CreateFileA(q71_file, GENERIC_READ, Q71_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    ReadFile(file, q71_raw, Q71_RAW_CAP, &got, NULL);
    CloseHandle(file);
    q71_raw_len = got;
    return TRUE;
}

static const char *const q71_terms[4] = {"none", "crlf", "cr", "lf"};

/* The current file, read raw: its size and CRC, then one record per line. */
static void q71_dump(const char *step)
{
    DWORD start = 0;
    DWORD end;
    DWORD next;
    DWORD line = 0;
    BOOL loaded;
    DWORD term;

    loaded = q71_raw_load();
    probe_start("raw");
    probe_str("s", step);
    probe_u32("ok", loaded != 0);
    probe_u32("size", q71_raw_len);
    probe_hex("crc", q71_crc(q71_raw, q71_raw_len));
    probe_end();
    while (start < q71_raw_len && line < Q71_DUMP_LINES) {
        end = start;
        while (end < q71_raw_len && q71_raw[end] != '\r' && q71_raw[end] != '\n') {
            end++;
        }
        if (end >= q71_raw_len) {
            term = 0;
            next = end;
        } else if (q71_raw[end] == '\r' && end + 1 < q71_raw_len && q71_raw[end + 1] == '\n') {
            term = 1;
            next = end + 2;
        } else if (q71_raw[end] == '\r') {
            term = 2;
            next = end + 1;
        } else {
            term = 3;
            next = end + 1;
        }
        probe_start("ln");
        probe_str("s", step);
        probe_u32("i", line);
        probe_str("t", q71_copy(q71_raw + start, end - start < 20 ? end - start : 20));
        probe_u32("n", end - start);
        probe_str("e", q71_terms[term]);
        if (end - start > 20) {
            probe_hex("c", q71_crc(q71_raw + start, end - start));
        }
        probe_end();
        line++;
        start = next;
    }
    if (start < q71_raw_len) {
        probe_start("lnmore");
        probe_str("s", step);
        probe_u32("left", q71_raw_len - start);
        probe_end();
    }
}

/* ---- reading through the calls --------------------------------------------- */

static void q71_get_sized(const char *section, const char *key, DWORD size)
{
    DWORD answer;
    DWORD error;

    q71_out[0] = '\0';
    q71_arm();
    answer = GetPrivateProfileStringA(section, key, "dflt", q71_out, size, q71_file);
    error = GetLastError();
    probe_start("get");
    probe_str("s", section == NULL ? "null" : (section[0] == '\0' ? "-" : section));
    probe_str("k", key == NULL ? "null" : (key[0] == '\0' ? "-" : key));
    q71_value("v", "vx", q71_out, answer < size ? answer : 0);
    probe_u32("r", answer);
    q71_err_as("err", error);
    probe_end();
    if (answer > 24 && answer < size) {
        probe_start("getlong");
        probe_str("k", key == NULL ? "null" : (key[0] == '\0' ? "-" : key));
        probe_hex("crc", q71_crc(q71_out, answer));
        probe_u32("last", (BYTE) q71_out[answer - 1]);
        probe_end();
    }
}

static void q71_get(const char *section, const char *key)
{
    q71_get_sized(section, key, 256);
}

static void q71_int(const char *section, const char *key)
{
    UINT answer;
    DWORD error;

    q71_arm();
    answer = GetPrivateProfileIntA(section, key, 77, q71_file);
    error = GetLastError();
    probe_start("int");
    probe_str("s", section == NULL ? "null" : (section[0] == '\0' ? "-" : section));
    probe_str("k", key == NULL ? "null" : (key[0] == '\0' ? "-" : key));
    probe_hex("r", answer);
    q71_err_as("err", error);
    probe_end();
}

/*
 * A list in q71_out (NUL-separated, ending in two NULs) of @p answer bytes:
 * how many names, and the names joined by '/' in lines of two 24-character
 * fields, @p show of them at most.
 */
static void q71_list_lines(const char *what, DWORD answer, DWORD error, DWORD show)
{
    DWORD count = 0;
    DWORD used = 0;
    DWORD index;
    DWORD chunk;
    DWORD start = 0;
    DWORD last = 0;
    DWORD last_end = 0;

    for (index = 0; index < answer && index < Q71_OUT_CAP; index++) {
        if (q71_out[index] == '\0') {
            count++;
            last = start;
            last_end = index;
            start = index + 1;
        }
        if (used + 1 < Q71_TEXT_CAP) {
            q71_text[used++] = q71_out[index] != '\0' ? q71_out[index] : '/';
        }
    }
    if (answer != 0 && answer < Q71_OUT_CAP && q71_out[answer - 1] != '\0') {
        count++;
    }
    q71_text[used] = '\0';
    probe_start("lst");
    probe_str("w", what);
    probe_u32("r", answer);
    q71_err_as("err", error);
    probe_u32("n", count);
    probe_end();
    for (chunk = 0; chunk < show && chunk * 48 < used; chunk++) {
        probe_start("lc");
        probe_str("w", what);
        probe_str("v", q71_text + chunk * 48);
        probe_str("v2", chunk * 48 + 24 < used ? q71_text + chunk * 48 + 24 : "-");
        probe_u32("i", chunk);
        probe_end();
    }
    if (show == 0 && last_end > last) {
        probe_start("lstlast");
        probe_str("v", q71_copy(q71_out + last, last_end - last));
        probe_str("w", what);
        probe_end();
    }
}

static void q71_keys(const char *what, const char *section, DWORD show)
{
    DWORD answer;
    DWORD error;

    probe_zero(q71_out, 64);
    q71_arm();
    answer = GetPrivateProfileStringA(section, NULL, "dflt", q71_out, Q71_ASK, q71_file);
    error = GetLastError();
    q71_list_lines(what, answer, error, show);
}

static void q71_sections(const char *what, DWORD show)
{
    DWORD answer;
    DWORD error;

    probe_zero(q71_out, 64);
    q71_arm();
    answer = GetPrivateProfileStringA(NULL, NULL, "dflt", q71_out, Q71_ASK, q71_file);
    error = GetLastError();
    q71_list_lines(what, answer, error, show);
    if (q71_get_names != NULL) {
        probe_zero(q71_out, 64);
        q71_arm();
        answer = q71_get_names(q71_out, Q71_ASK, q71_file);
        error = GetLastError();
        q71_list_lines("names", answer, error, show);
    }
}

/* GetPrivateProfileSectionA: each entry it returns, one per line. */
static void q71_section(const char *section, DWORD show)
{
    DWORD answer;
    DWORD error;
    DWORD start = 0;
    DWORD end;
    DWORD entry = 0;

    if (q71_get_section == NULL) {
        return;
    }
    probe_zero(q71_out, 64);
    q71_arm();
    answer = q71_get_section(section, q71_out, Q71_ASK, q71_file);
    error = GetLastError();
    probe_start("sec");
    probe_str("s", section == NULL ? "null" : (section[0] == '\0' ? "-" : section));
    probe_u32("r", answer);
    q71_err_as("err", error);
    probe_end();
    while (start < answer && start < Q71_OUT_CAP && q71_out[start] != '\0') {
        end = start;
        while (end < Q71_OUT_CAP && q71_out[end] != '\0') {
            end++;
        }
        if (entry < show) {
            probe_start("se");
            probe_u32("i", entry);
            q71_value("v", "vx", q71_out + start, end - start);
            probe_u32("n", end - start);
            probe_end();
        }
        entry++;
        start = end + 1;
    }
    probe_start("secend");
    if (entry != 0 && show == 0) {
        probe_str("first", q71_copy(q71_out, 24));
    }
    probe_u32("entries", entry);
    probe_end();
}

/* ---- raw ------------------------------------------------------------------- */

static const char *const q71_r1[44] = {
    "pre=0",
    "; comment=1",
    "[s1]",
    "a=1",
    "  b  =  2  ",
    "\tc\t=\t3\t",
    "d=4 ; note",
    "",
    "    ",
    "noequal",
    "=v",
    "dup=first",
    "dup=second",
    "k=a=b",
    "my key=5",
    "q1=\"x\"",
    "q2='x'",
    "q3=\"x\" y",
    "q4=\" x \"",
    "q5=\"x",
    "e=",
    ";f=6",
    "g = 7 ;c",
    "  ;h=8",
    "i=a;b",
    "[s2]",
    "x=1",
    "[ spaced ]",
    "y=2",
    "[s1]",
    "h=9",
    "dup=third",
    "[s3] junk",
    "z=3",
    "[open",
    "w=4",
    "  [s4]  ",
    "v=5",
    "[S1]",
    "j=10",
    "[]",
    "t=11",
    "[s6]x=12",
    "u=13",
};

static void q71_raw_r1(void)
{
    DWORD index;

    q71_use("R1", "R1.INI");
    q71_raw_reset();
    for (index = 0; index < 44; index++) {
        q71_raw_line(q71_r1[index]);
    }
    q71_arm();
    q71_answer("save_r1", (long) q71_raw_save());
    q71_get("", "pre");
    q71_get("", "; comment");
    q71_get("", "t");
    q71_get("s1", "a");
    q71_get("s1", "b");
    q71_get("s1", "  b");
    q71_get("s1", "b  ");
    q71_get("s1", "B");
    q71_get("s1", "c");
    q71_get("s1", "\tc\t");
    q71_get("s1", "d");
    q71_get("s1", "noequal");
    q71_get("s1", "");
    q71_get("s1", "dup");
    q71_get("s1", "k");
    q71_get("s1", "my key");
    q71_get("s1", "my");
    q71_get("s1", "q1");
    q71_get("s1", "q2");
    q71_get("s1", "q3");
    q71_get("s1", "q4");
    q71_get("s1", "q5");
    q71_get("s1", "e");
    q71_get("s1", "f");
    q71_get("s1", ";f");
    q71_get("s1", "g");
    q71_get("s1", "h");
    q71_get("s1", "i");
    q71_get("s1", "j");
    q71_get("S1", "a");
    q71_get(" s1 ", "a");
    q71_get("s2", "x");
    q71_get("spaced", "y");
    q71_get(" spaced ", "y");
    q71_get("s3", "z");
    q71_get("s3] junk", "z");
    q71_get("open", "w");
    q71_get("[open", "w");
    q71_get("s4", "v");
    q71_get("  [s4]  ", "v");
    q71_get("s6", "x");
    q71_get("s6", "u");
    q71_get("s6]x=12", "u");
    q71_get("none", "a");
    /* Short buffers: the value cut, then a key list cut. */
    q71_get_sized("s1", "my key", 1);
    q71_get_sized("s1", "q4", 3);
    q71_int("s1", "a");
    q71_int("s1", "b");
    q71_int("s1", "c");
    q71_int("s1", "d");
    q71_int("s1", "k");
    q71_int("s1", "q1");
    q71_int("s1", "g");
    q71_int("s1", "i");
    q71_int("s1", "dup");
    q71_int("s1", "e");
    q71_int("s1", "noequal");
    q71_int("s1", "missing");
    q71_keys("keys_s1", "s1", 4);
    q71_keys("keys_s2", "s2", 2);
    q71_keys("keys_none", "", 2);
    q71_keys("keys_spaced", "spaced", 2);
    q71_keys("keys_s3", "s3", 2);
    q71_keys("keys_open", "open", 2);
    q71_keys("keys_s4", "s4", 2);
    q71_keys("keys_s6", "s6", 2);
    q71_sections("sections", 4);
    q71_section("s1", 32);
    q71_section("", 8);
    q71_section("s3", 8);
    q71_section("s6", 8);
}

/* A file of three keys a, b and c in section s, with something odd between. */
static void q71_raw_special(const char *label, const char *name, DWORD which)
{
    q71_use(label, name);
    q71_raw_reset();
    q71_raw_line("[s]");
    q71_raw_line("a=1");
    if (which == 0) {
        q71_raw_text("b=x");
        q71_raw_byte('\032');
        q71_raw_line("y");
    } else if (which == 1) {
        q71_raw_text("b=x");
        q71_raw_byte('\0');
        q71_raw_line("y");
    } else if (which == 2) {
        q71_raw_byte(';');
        q71_raw_repeat('C', 1999);
        q71_raw_text("\r\n");
        q71_raw_text("b=");
        q71_raw_repeat('L', 1995);
        q71_raw_line("");
    } else {
        q71_raw_text("b=");
        q71_raw_repeat('L', 1995);
        q71_raw_text("\r\n");
        q71_raw_byte(';');
        q71_raw_repeat('C', 1999);
        q71_raw_line("");
    }
    q71_raw_line("c=3");
    q71_arm();
    q71_answer(label, (long) q71_raw_save());
    q71_get("s", "a");
    q71_get_sized("s", "b", 4096);
    q71_get("s", "c");
    q71_keys("keys_s", "s", 2);
    q71_section("s", 4);
}

/* Line ends of one kind only, or a last line without one. */
static void q71_raw_ends(const char *label, const char *name, const char *end, int last)
{
    q71_use(label, name);
    q71_raw_reset();
    q71_raw_text("[s]");
    q71_raw_text(end);
    q71_raw_text("a=1");
    q71_raw_text(end);
    q71_raw_text("b=2");
    q71_raw_text(end);
    q71_raw_text("[t]");
    q71_raw_text(end);
    q71_raw_text("c=3");
    if (last) {
        q71_raw_text(end);
    }
    q71_arm();
    q71_answer(label, (long) q71_raw_save());
    q71_get("s", "a");
    q71_get("s", "b");
    q71_get("t", "c");
    q71_keys("keys_s", "s", 2);
    q71_sections("sections", 2);
}

static void q71_raw_phase(void)
{
    probe_phase("raw");
    q71_raw_r1();
    q71_raw_special("R2", "R2.INI", 0);
    q71_raw_special("R3", "R3.INI", 1);
    q71_raw_special("R4", "R4.INI", 2);
    q71_raw_special("R5", "R5.INI", 3);
    q71_raw_ends("R6", "R6.INI", "\r", 1);
    q71_raw_ends("R7", "R7.INI", "\n", 1);
    q71_raw_ends("R8", "R8.INI", "\r\n", 0);
    q71_raw_ends("R9", "R9.INI", "\n\r", 1);
    /* Ctrl-Z as the last byte, as DOS editors leave it. */
    q71_use("RA", "RA.INI");
    q71_raw_reset();
    q71_raw_line("[s]");
    q71_raw_line("a=1");
    q71_raw_byte('\032');
    q71_arm();
    q71_answer("RA", (long) q71_raw_save());
    q71_get("s", "a");
    q71_sections("sections", 2);
}

/* ---- write ----------------------------------------------------------------- */

static void q71_set(const char *label, const char *section, const char *key, const char *value)
{
    q71_arm();
    q71_answer(label, (long) WritePrivateProfileStringA(section, key, value, q71_file));
}

static void q71_flush(void)
{
    q71_arm();
    q71_answer("flush", (long) WritePrivateProfileStringA(NULL, NULL, NULL, q71_file));
}

static void q71_known(const char *label, const char *name, const char *const *lines, DWORD count,
                      const char *end, int last)
{
    DWORD index;

    q71_use(label, name);
    q71_raw_reset();
    for (index = 0; index < count; index++) {
        q71_raw_text(lines[index]);
        if (index + 1 < count || last) {
            q71_raw_text(end);
        }
    }
    q71_arm();
    q71_answer(label, (long) q71_raw_save());
}

static const char *const q71_w1[8] = {
    "[a]", "k1=v1", "; comment in a", "k2=v2", "", "[b]", "k3=v3", ";tail comment",
};

static const char *const q71_two[2] = {"[a]", "k1=v1"};

static const char *const q71_w7[3] = {"k0=v0", "[a]", "k1=v1"};

static const char *const q71_w8[6] = {"[a]", "k1=v1", "[b]", "x=1", "[a]", "k2=v2"};

static const char *const q71_w9[2] = {"[a]", "k1=v1 ; note"};

static const char *const q71_w10[4] = {"[a]", "k1=v1", "[b]", "k2=v2"};

static void q71_write_phase(void)
{
    probe_phase("write");
    q71_known("W1", "W1.INI", q71_w1, 8, "\r\n", 1);
    q71_dump("start");
    q71_set("change", "a", "k1", "new1");
    q71_flush();
    q71_dump("change");
    q71_set("add_key", "a", "k9", "v9");
    q71_flush();
    q71_dump("add_key");
    q71_set("add_section", "c", "k5", "v5");
    q71_flush();
    q71_dump("add_section");
    q71_set("del_key", "b", "k3", NULL);
    q71_flush();
    q71_dump("del_key");
    q71_set("del_section", "a", NULL, NULL);
    q71_flush();
    q71_dump("del_section");
    q71_set("spaced_value", "b", "sp", "  sp  ");
    q71_set("spaced_key", "b", " key ", "x");
    q71_set("tab_value", "b", "tab", "\tv\t");
    q71_set("empty_value", "b", "empty", "");
    q71_set("upper_section", "B", "k4", "v4");
    q71_set("upper_key", "b", "SP", "up");
    q71_set("quoted", "b", "q", "\"in\"");
    q71_flush();
    q71_dump("odd");
    q71_get("b", "sp");
    q71_get("b", "key");
    q71_get("b", " key ");
    q71_get("b", "tab");
    q71_get("b", "q");

    q71_known("W2", "W2.INI", q71_two, 2, "\r\n", 0);
    q71_set("add_after_none", "a", "k2", "v2");
    q71_flush();
    q71_dump("added");
    q71_known("W3", "W3.INI", q71_two, 2, "\r", 1);
    q71_get("a", "k1");
    q71_set("add_cr", "a", "k2", "v2");
    q71_flush();
    q71_dump("added");
    q71_known("W4", "W4.INI", q71_two, 2, "\n", 1);
    q71_get("a", "k1");
    q71_set("add_lf", "a", "k2", "v2");
    q71_flush();
    q71_dump("added");
    q71_use("W5", "W5.INI");
    DeleteFileA(q71_file);
    q71_set("new_file", "a", "k", "v");
    q71_flush();
    q71_dump("new");
    q71_set("new_file2", "b", "k", "v");
    q71_flush();
    q71_dump("second");
    q71_known("W6", "W6.INI", q71_two, 0, "\r\n", 1);
    q71_set("empty_file", "a", "k", "v");
    q71_flush();
    q71_dump("added");
    q71_known("W7", "W7.INI", q71_w7, 3, "\r\n", 1);
    q71_set("before_section", "a", "k2", "v2");
    q71_set("no_section", "", "k0", "new");
    q71_flush();
    q71_dump("added");
    q71_known("W8", "W8.INI", q71_w8, 6, "\r\n", 1);
    q71_set("dup_change", "a", "k2", "new");
    q71_set("dup_add", "a", "k3", "v3");
    q71_flush();
    q71_dump("dup");
    q71_known("W9", "W9.INI", q71_w9, 2, "\r\n", 1);
    q71_set("commented", "a", "k1", "new");
    q71_flush();
    q71_dump("changed");
    q71_known("WA", "WA.INI", q71_w10, 4, "\r\n", 1);
    q71_set("last_key", "a", "k1", NULL);
    q71_flush();
    q71_dump("emptied");
    q71_set("unknown_key", "b", "zz", NULL);
    q71_set("unknown_section", "zz", NULL, NULL);
    q71_flush();
    q71_dump("unknown");
}

/* ---- cache ----------------------------------------------------------------- */

/* The current file's last write time, from its directory entry. */
static void q71_write_time(FILETIME *time)
{
    WIN32_FIND_DATAA found;
    HANDLE find;

    time->dwLowDateTime = 0;
    time->dwHighDateTime = 0;
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q71_file, &found);
    if (find != INVALID_HANDLE_VALUE) {
        time->dwLowDateTime = found.ftLastWriteTime.dwLowDateTime;
        time->dwHighDateTime = found.ftLastWriteTime.dwHighDateTime;
        FindClose(find);
    }
}

/*
 * The current file's bytes replaced behind the profile calls' back. With
 * @p keep_time its last write time is put back afterwards, through a second
 * handle that writes nothing, so that no close can move it again.
 */
static void q71_behind(const char *label, const char *line, int keep_time)
{
    FILETIME before;
    FILETIME after;
    HANDLE file;
    BOOL timed = FALSE;
    DWORD written = 0;

    q71_write_time(&before);
    q71_raw_reset();
    q71_raw_line("[s]");
    q71_raw_line(line);
    file = CreateFileA(q71_file, Q71_RW, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, q71_raw, q71_raw_len, &written, NULL);
        SetEndOfFile(file);
        CloseHandle(file);
    }
    if (keep_time) {
        file = CreateFileA(q71_file, Q71_RW, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            timed = SetFileTime(file, NULL, NULL, &before);
            CloseHandle(file);
        }
    }
    q71_write_time(&after);
    probe_start("behind");
    probe_str("f", label);
    probe_u32("n", written);
    probe_u32("timed", timed != 0);
    probe_str("w", after.dwLowDateTime == before.dwLowDateTime &&
                           after.dwHighDateTime == before.dwHighDateTime
                       ? "same"
                       : "moved");
    probe_end();
}

static void q71_cache_phase(void)
{
    probe_phase("cache");
    q71_use("C2", "C2.INI");
    q71_raw_reset();
    q71_raw_line("[s]");
    q71_raw_line("k=9");
    q71_raw_save();
    q71_use("C1", "C1.INI");
    q71_raw_reset();
    q71_raw_line("[s]");
    q71_raw_line("k=1");
    q71_arm();
    q71_answer("C1", (long) q71_raw_save());
    q71_get("s", "k");
    q71_set("write2", "s", "k", "2");
    q71_dump("after_write");
    q71_flush();
    q71_dump("after_flush");
    /* One change at a time: the bytes alone, then the time (2.1 s later), then
     * the size with the time put back. */
    q71_behind("same_size_time", "k=3", 1);
    q71_get("s", "k");
    Sleep(2100);
    q71_behind("same_size_new_time", "k=4", 0);
    q71_get("s", "k");
    q71_behind("new_size", "k=55", 1);
    q71_get("s", "k");
    /* Another file read in between. */
    q71_use("C2", "C2.INI");
    q71_get("s", "k");
    q71_use("C1", "C1.INI");
    q71_behind("other_read", "k=66", 1);
    q71_get("s", "k");
    /* A write, then the file deleted behind the calls, read, and written. */
    q71_set("write7", "s", "k", "77");
    q71_arm();
    q71_answer("delete", (long) DeleteFileA(q71_file));
    q71_get("s", "k");
    probe_start("exists");
    probe_str("f", "after_read");
    probe_u32("e", GetFileAttributesA(q71_file) != 0xFFFFFFFF);
    probe_end();
    q71_set("write8", "s", "j", "8");
    q71_flush();
    q71_dump("rewritten");
    q71_use("C2", "C2.INI");
    q71_flush();
}

/* ---- names ----------------------------------------------------------------- */

/* Whether @p name is in the Windows directory, here, and in C:\. */
static void q71_where(const char *label, const char *name)
{
    char path[MAX_PATH];
    DWORD windows;
    DWORD here;
    DWORD root;

    lstrcpyA(path, q71_windows);
    lstrcatA(path, "\\");
    lstrcatA(path, name);
    windows = GetFileAttributesA(path) != 0xFFFFFFFF;
    here = GetFileAttributesA(name) != 0xFFFFFFFF;
    lstrcpyA(path, "C:\\");
    lstrcatA(path, name);
    root = GetFileAttributesA(path) != 0xFFFFFFFF;
    probe_start("where");
    probe_str("f", label);
    probe_u32("windows", windows);
    probe_u32("cwd", here);
    probe_u32("root", root);
    probe_end();
}

/* Removes @p name from the Windows directory if it is there. */
static void q71_unwindows(const char *name)
{
    char path[MAX_PATH];

    lstrcpyA(path, q71_windows);
    lstrcatA(path, "\\");
    lstrcatA(path, name);
    if (GetFileAttributesA(path) != 0xFFFFFFFF) {
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        q71_arm();
        q71_answer("unwindows", (long) DeleteFileA(path));
    }
}

static void q71_named(const char *label, const char *name, const char *probe_name)
{
    q71_arm();
    q71_answer(label, (long) WritePrivateProfileStringA("s", "k", "v", name));
    q71_arm();
    q71_answer("flush", (long) WritePrivateProfileStringA(NULL, NULL, NULL, name));
    q71_out[0] = '\0';
    q71_arm();
    q71_answer("read", (long) GetPrivateProfileStringA("s", "k", "dflt", q71_out, 64, name));
    q71_where(label, probe_name);
}

static void q71_names_phase(void)
{
    static const char *const left[5] = {
        "Q71BARE.INI", "Q71DOT.INI", "Q71DRV.INI", "Q71READ.INI", "Q71SUB\\x.ini",
    };
    DWORD index;

    probe_phase("names");
    for (index = 0; index < 5; index++) {
        probe_start("before");
        probe_str("f", left[index]);
        probe_end();
        q71_where("before", left[index]);
        q71_unwindows(left[index]);
    }
    CreateDirectoryA(q71_at(0, "cd"), NULL);
    CreateDirectoryA(q71_at(0, "cd\\Q71SUB"), NULL);
    SetCurrentDirectoryA(q71_at(0, "cd"));
    q71_named("bare", "Q71BARE.INI", "Q71BARE.INI");
    q71_unwindows("Q71BARE.INI");
    q71_named("sub", "Q71SUB\\x.ini", "Q71SUB\\x.ini");
    q71_unwindows("Q71SUB\\x.ini");
    q71_named("dot", ".\\Q71DOT.INI", "Q71DOT.INI");
    q71_unwindows("Q71DOT.INI");
    q71_named("drive", "C:Q71DRV.INI", "Q71DRV.INI");
    q71_unwindows("Q71DRV.INI");
    q71_named("nodir", Q71_WORK "\\nodir\\x.ini", "nodir\\x.ini");
    /* Reads must make nothing. */
    q71_out[0] = '\0';
    q71_arm();
    q71_answer("read_new", (long) GetPrivateProfileStringA("s", "k", "dflt", q71_out, 64,
                                                           q71_at(0, "read.ini")));
    q71_arm();
    q71_answer("int_new", (long) GetPrivateProfileIntA("s", "k", 5, q71_at(0, "read.ini")));
    probe_start("exists");
    probe_str("f", "read_new");
    probe_u32("e", GetFileAttributesA(q71_at(0, "read.ini")) != 0xFFFFFFFF);
    probe_end();
    q71_arm();
    q71_answer("read_bare",
               (long) GetPrivateProfileStringA("s", "k", "dflt", q71_out, 64, "Q71READ.INI"));
    q71_where("read_bare", "Q71READ.INI");
    q71_unwindows("Q71READ.INI");
    q71_arm();
    q71_answer("delete_new",
               (long) WritePrivateProfileStringA("s", NULL, NULL, q71_at(0, "none.ini")));
    q71_arm();
    q71_answer("delete_key_new",
               (long) WritePrivateProfileStringA("s", "k", NULL, q71_at(0, "none.ini")));
    q71_arm();
    q71_answer("flush_new", (long) WritePrivateProfileStringA(NULL, NULL, NULL,
                                                              q71_at(0, "none.ini")));
    probe_start("exists");
    probe_str("f", "delete_new");
    probe_u32("e", GetFileAttributesA(q71_at(0, "none.ini")) != 0xFFFFFFFF);
    probe_end();
    SetCurrentDirectoryA(q71_original[0] != '\0' ? q71_original : "C:\\");
}

/* ---- limits ---------------------------------------------------------------- */

static void q71_number(DWORD value)
{
    q71_raw_byte((char) ('0' + value / 100 % 10));
    q71_raw_byte((char) ('0' + value / 10 % 10));
    q71_raw_byte((char) ('0' + value % 10));
}

/* A file whose key "last" in section t ends exactly at byte @p end: 14 bytes
 * of section s, comment lines up to @p end less 13, then "[t]" and "last=1". */
static void q71_at_end(const char *label, const char *name, DWORD end)
{
    DWORD target = end - 13;
    DWORD rest;

    q71_use(label, name);
    q71_raw_reset();
    q71_raw_line("[s]");
    q71_raw_line("first=1");
    while (target - q71_raw_len >= 67) {
        q71_raw_byte(';');
        q71_raw_repeat('x', 61);
        q71_raw_text("\r\n");
    }
    rest = target - q71_raw_len;
    q71_raw_byte(';');
    q71_raw_repeat('y', rest - 3);
    q71_raw_text("\r\n");
    q71_raw_line("[t]");
    q71_raw_line("last=1");
    q71_arm();
    q71_answer(label, (long) q71_raw_save());
    probe_start("size");
    probe_str("f", label);
    probe_u32("n", q71_raw_len);
    probe_end();
    q71_get("s", "first");
    q71_get("t", "last");
    q71_sections("sections", 1);
    q71_flush();
}

static void q71_limits_phase(void)
{
    DWORD index;

    probe_phase("limits");
    /* A section of 700 keys: 36 400 bytes in the file, 35 700 as the section's list. */
    q71_use("L1", "L1.INI");
    q71_raw_reset();
    q71_raw_line("[big]");
    for (index = 0; index < 700; index++) {
        q71_raw_byte('k');
        q71_number(index);
        q71_raw_byte('=');
        q71_raw_repeat('v', 45);
        q71_raw_byte('\r');
        q71_raw_byte('\n');
    }
    q71_raw_line("[after]");
    q71_raw_line("last=1");
    q71_arm();
    q71_answer("L1", (long) q71_raw_save());
    q71_section("big", 0);
    q71_keys("keys_big", "big", 0);
    q71_get("big", "k000");
    q71_get("big", "k699");
    q71_get("after", "last");
    q71_flush();

    /* "last" ending before, at and after 64 KB. */
    q71_at_end("L2", "L2.INI", 65000);
    q71_at_end("L3", "L3.INI", 65534);
    q71_at_end("L4", "L4.INI", 65536);
    q71_at_end("L5", "L5.INI", 65540);
    q71_at_end("L6", "L6.INI", 70000);

    /* A value of 1100 bytes, ending in Z, read and written. */
    q71_use("L7", "L7.INI");
    q71_raw_reset();
    q71_raw_line("[v]");
    q71_raw_text("big=");
    q71_raw_repeat('V', 1099);
    q71_raw_line("Z");
    q71_raw_line("next=1");
    q71_arm();
    q71_answer("L7", (long) q71_raw_save());
    q71_get_sized("v", "big", 4096);
    q71_get_sized("v", "big", 1024);
    q71_get("v", "next");
    for (index = 0; index < 1099; index++) {
        q71_out[index] = 'W';
    }
    q71_out[1099] = 'Z';
    q71_out[1100] = '\0';
    q71_arm();
    q71_answer("write_1100", (long) WritePrivateProfileStringA("v", "w", q71_out, q71_file));
    q71_flush();
    q71_dump("written");
    q71_get_sized("v", "w", 4096);
}

void w95t_entry(void)
{
    BOOL made;
    DWORD error;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q71_ID);
    q71_get_section = (Q71Section) q71_k32("GetPrivateProfileSectionA", "ProfileSectionA");
    q71_get_names = (Q71Names) q71_k32("GetPrivateProfileSectionNamesA", "ProfileSectionNamesA");
    q71_windows_dir = (Q71Directory) q71_k32("GetWindowsDirectoryA", "GetWindowsDirectoryA");
    lstrcpyA(q71_windows, "C:\\WINDOWS");
    if (q71_windows_dir != NULL) {
        q71_windows_dir(q71_windows, MAX_PATH);
    }
    q71_original[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q71_original);
    CreateDirectoryA(Q71_TMP, NULL);
    q71_wipe(Q71_WORK, 0);
    q71_arm();
    made = CreateDirectoryA(Q71_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q71_err_as("err", error);
    probe_end();
    probe_check(made, "work directory");
    if (made) {
        q71_raw_phase();
        q71_write_phase();
        q71_cache_phase();
        q71_names_phase();
        q71_limits_phase();
        probe_phase("cleanup");
        if (q71_original[0] != '\0') {
            SetCurrentDirectoryA(q71_original);
        }
        q71_wipe(Q71_WORK, 0);
        probe_start("cleanup");
        probe_u32("gone", GetFileAttributesA(Q71_WORK) == 0xFFFFFFFF);
        probe_end();
        RemoveDirectoryA(Q71_TMP);
    }
    probe_finish();
}
