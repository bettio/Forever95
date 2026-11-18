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
 * INI files II and the registry's own files: what Q71INI left open.
 *
 * A console program with no window. It works inside C:\W95T\TMP\Q78, which it
 * empties and makes first and removes last, and it puts the current directory
 * back as it found it. Beyond it, it makes WIN.INI's section [Q78PROF] and the
 * keys HKEY_CURRENT_USER\Software\W95T\Q78 and HKEY_LOCAL_MACHINE\Software\
 * W95T\Q78, and deletes them again (Software\W95T too, when it made it); a
 * leftover of an earlier run goes first. Every call is made with the last
 * error set to a sentinel, and a line says "err=keep" when the call left it
 * alone.
 *
 *   - cache: when a change the profile cache holds reaches the disk: when
 *     another file is read, when another file is written, when the program
 *     that wrote it ends (a child, this program with /q78kid, writes and
 *     exits), and as time passes (the file read raw every 500 ms for 20 s);
 *   - reload: a cached file changed behind the calls' back with its write
 *     time set by SetFileTime, then with its size changed and the time put
 *     back: which change makes the calls read it again;
 *   - secbuf: GetPrivateProfileSectionA with buffers from 1 to 65535 bytes on
 *     a section of 15, key lists and section names past 32 KB;
 *   - cut: where the calls stop reading a file past 64 KB, bisected between
 *     Q71INI's 65,000 (read whole) and 65,534 bytes (cut), and writes into a
 *     file past the cut, to a key before it and to one after it;
 *   - secwrite: WritePrivateProfileSectionA replacing, adding, emptying and
 *     deleting sections of a private file, then GetProfileSectionA and
 *     WriteProfileSectionA on WIN.INI's [Q78PROF];
 *   - blank: a value written with leading blanks, read before and after a
 *     flush and a reload, and seventy of them read back before a flush;
 *   - over: values written over existing keys, with leading blanks and
 *     without, read before a flush;
 *   - semi: a section holding a ";key=value" line deleted whole;
 *   - split: files with keys before their first section, with "[]" last
 *     and with "[]" first, and the sections each lists (Q71INI's R1 had both
 *     and listed none);
 *   - regtimes: SYSTEM.DAT's and USER.DAT's write times and sizes, from their
 *     directory entries, before and after RegSetValueExA on keys of its own,
 *     after RegFlushKey of each (how long the call takes), after 5 s, and
 *     after the keys are gone.
 *
 * Small files are shown by their "k" line, read raw; larger ones line by
 * line, or by size, CRC-32 and last bytes. Machine-dependent values (the
 * registry files' times and sizes, how long things took) are printed on lines
 * of their own.
 */

#include "PROBE.H"

#define Q78_ID "Q78PROF"
#define Q78_KID "/q78kid"
#define Q78_DEPTH "Q78DEPTH"
#define Q78_TMP "C:\\W95T\\TMP"
#define Q78_WORK "C:\\W95T\\TMP\\Q78"
#define Q78_SENTINEL 0xDEADUL
#define Q78_RW (GENERIC_READ | GENERIC_WRITE)
#define Q78_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q78_RAW_CAP 72000
#define Q78_OUT_CAP 70000
#define Q78_DUMP_LINES 24
#define Q78_KID_CODE 0x78000000UL
#define Q78_WAIT_MS 10000UL
#define Q78_POLL_MS 500
#define Q78_POLL_END_MS 20000UL
#define Q78_REG_WAIT_MS 5000
#define Q78_SECTION "Q78PROF"
#define Q78_PARENT "Software\\W95T"
#define Q78_KEY "Software\\W95T\\Q78"
/* Q71INI L2 read "last" whole at 65,000 bytes, L3 cut it at 65,534. */
#define Q78_CUT_WHOLE 65000UL
#define Q78_CUT_LOST 65534UL
#define Q78_PAST_CUT 66000UL

/* VC2's headers and KERNEL32.LIB predate the call: taken by name. */
typedef DWORD(WINAPI *Q78Names)(LPSTR buffer, DWORD size, LPCSTR file);

/* A registry file's directory entry. */
typedef struct Q78Dat
{
    BOOL found;
    DWORD size;
    FILETIME written;
} Q78Dat;

/*
 * The write times set behind the calls' back, in UTC: 1996-07-15
 * 13:45:27.1234567 and 1995-08-24 09:30:01.005 (Q55FILE's).
 */
static const FILETIME q78_fixed[2] = {
    {0xE156CC07UL, 0x01BB7253UL},
    {0x2F9835D0UL, 0x01BA7204UL},
};

static char q78_paths[2][MAX_PATH];
static char q78_file[MAX_PATH];
static char q78_windows[MAX_PATH];
static char q78_original[MAX_PATH];
static char q78_raw[Q78_RAW_CAP];
static DWORD q78_raw_len;
static char q78_out[Q78_OUT_CAP];
static char q78_field[32];
static Q78Dat q78_system;
static Q78Dat q78_user;
static Q78Names q78_names;

/* ---- helpers --------------------------------------------------------------- */

static const char *q78_at(DWORD slot, const char *name)
{
    lstrcpyA(q78_paths[slot], Q78_WORK "\\");
    lstrcatA(q78_paths[slot], name);
    return q78_paths[slot];
}

/* The file later calls work on; a line names it, and the lines after it are
 * about it until the next such line. */
static void q78_use(const char *label, const char *name)
{
    lstrcpyA(q78_file, Q78_WORK "\\");
    lstrcatA(q78_file, name);
    probe_start("file");
    probe_str("f", label);
    probe_str("n", name);
    probe_end();
}

static void q78_arm(void)
{
    SetLastError(Q78_SENTINEL);
}

static void q78_err_as(const char *key, DWORD error)
{
    if (error == Q78_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* The answer of the call passed as the argument and the last error it left;
 * the caller arms the sentinel before. */
static void q78_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q78_err_as("err", error);
    probe_end();
}

static DWORD q78_crc(const char *bytes, DWORD count)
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
static int q78_plain(const char *text, DWORD length)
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

/* Up to @p length characters (24 at most) in q78_field, a NUL in them as '/'. */
static const char *q78_copy(const char *text, DWORD length)
{
    DWORD index;

    for (index = 0; index < length && index < 24; index++) {
        q78_field[index] = text[index] != '\0' ? text[index] : '/';
    }
    q78_field[index] = '\0';
    return q78_field;
}

static const char *q78_hex(const char *text, DWORD length)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;
    DWORD used = 0;

    for (index = 0; index < length && index < 12; index++) {
        BYTE value = (BYTE) text[index];

        q78_field[used++] = table[value >> 4];
        q78_field[used++] = table[value & 0xF];
    }
    q78_field[used] = '\0';
    return q78_field;
}

/* Text of @p length bytes: plain, or hex when short, or its first 24
 * characters with what is not printable as '?'. Leading blanks show as hex. */
static void q78_value(const char *key, const char *hex_key, const char *text, DWORD length)
{
    if (q78_plain(text, length) && (length == 0 || text[0] != ' ')) {
        probe_str(key, q78_copy(text, length));
    } else if (length <= 12) {
        probe_str(hex_key, q78_hex(text, length));
    } else {
        probe_str(key, q78_copy(text, 24));
    }
}

/* Removes everything under @p directory, then the directory itself. */
static void q78_wipe(const char *directory, DWORD depth)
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
                q78_wipe(child, depth + 1);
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

static void q78_raw_reset(void)
{
    q78_raw_len = 0;
}

static void q78_raw_byte(char value)
{
    if (q78_raw_len < Q78_RAW_CAP) {
        q78_raw[q78_raw_len++] = value;
    }
}

static void q78_raw_text(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        q78_raw_byte(text[index]);
    }
}

static void q78_raw_line(const char *text)
{
    q78_raw_text(text);
    q78_raw_byte('\r');
    q78_raw_byte('\n');
}

static void q78_raw_repeat(char value, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        q78_raw_byte(value);
    }
}

/* q78_raw written as the whole of @p path. */
static BOOL q78_raw_save_as(const char *path)
{
    HANDLE file;
    DWORD written = 0;
    BOOL done;

    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(path, Q78_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    done = WriteFile(file, q78_raw, q78_raw_len, &written, NULL);
    CloseHandle(file);
    return done && written == q78_raw_len;
}

/* "[s]" and one line, as the whole of a file in the work directory. */
static BOOL q78_small(const char *name, const char *line)
{
    q78_raw_reset();
    q78_raw_line("[s]");
    q78_raw_line(line);
    return q78_raw_save_as(q78_at(0, name));
}

/* The current file's bytes in q78_raw; FALSE when it cannot be opened. */
static BOOL q78_raw_load(void)
{
    HANDLE file;
    DWORD got = 0;

    q78_raw_len = 0;
    file = CreateFileA(q78_file, GENERIC_READ, Q78_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    ReadFile(file, q78_raw, Q78_RAW_CAP, &got, NULL);
    CloseHandle(file);
    q78_raw_len = got;
    return TRUE;
}

/* The value of the current file's first "k=" line, read raw, into q78_out. */
static BOOL q78_raw_k(DWORD *size_out)
{
    DWORD start = 0;
    DWORD end;
    DWORD used = 0;

    q78_out[0] = '\0';
    *size_out = 0;
    if (!q78_raw_load()) {
        return FALSE;
    }
    *size_out = q78_raw_len;
    while (start < q78_raw_len) {
        end = start;
        while (end < q78_raw_len && q78_raw[end] != '\r' && q78_raw[end] != '\n') {
            end++;
        }
        if (end - start >= 2 && q78_raw[start] == 'k' && q78_raw[start + 1] == '=') {
            for (start += 2; start < end && used < 24; start++) {
                q78_out[used++] = q78_raw[start];
            }
            q78_out[used] = '\0';
            return TRUE;
        }
        start = end + 1;
    }
    lstrcpyA(q78_out, "none");
    return TRUE;
}

static void q78_rawk(const char *step)
{
    DWORD size;
    BOOL loaded = q78_raw_k(&size);

    probe_start("rawk");
    probe_str("s", step);
    probe_u32("ok", loaded != 0);
    probe_u32("size", size);
    q78_value("k", "kx", q78_out, (DWORD) lstrlenA(q78_out));
    probe_end();
}

static const char *const q78_terms[4] = {"none", "crlf", "cr", "lf"};

/* The current file, read raw: its size and CRC, then one record per line. */
static void q78_dump(const char *step)
{
    DWORD start = 0;
    DWORD end;
    DWORD next;
    DWORD line = 0;
    BOOL loaded;
    DWORD term;

    loaded = q78_raw_load();
    probe_start("raw");
    probe_str("s", step);
    probe_u32("ok", loaded != 0);
    probe_u32("size", q78_raw_len);
    probe_hex("crc", q78_crc(q78_raw, q78_raw_len));
    probe_end();
    while (start < q78_raw_len && line < Q78_DUMP_LINES) {
        end = start;
        while (end < q78_raw_len && q78_raw[end] != '\r' && q78_raw[end] != '\n') {
            end++;
        }
        if (end >= q78_raw_len) {
            term = 0;
            next = end;
        } else if (q78_raw[end] == '\r' && end + 1 < q78_raw_len && q78_raw[end + 1] == '\n') {
            term = 1;
            next = end + 2;
        } else if (q78_raw[end] == '\r') {
            term = 2;
            next = end + 1;
        } else {
            term = 3;
            next = end + 1;
        }
        probe_start("ln");
        probe_str("s", step);
        probe_u32("i", line);
        probe_str("t", q78_copy(q78_raw + start, end - start < 20 ? end - start : 20));
        probe_u32("n", end - start);
        probe_str("e", q78_terms[term]);
        probe_end();
        line++;
        start = next;
    }
    if (start < q78_raw_len) {
        probe_start("lnmore");
        probe_str("s", step);
        probe_u32("left", q78_raw_len - start);
        probe_end();
    }
}

/* A file too big to dump: its size, CRC and last 20 bytes (CR and LF as '?'). */
static void q78_dump_big(const char *step)
{
    BOOL loaded = q78_raw_load();
    DWORD tail = q78_raw_len < 20 ? 0 : q78_raw_len - 20;

    probe_start("rawbig");
    probe_str("s", step);
    probe_u32("ok", loaded != 0);
    probe_u32("size", q78_raw_len);
    probe_hex("crc", q78_crc(q78_raw, q78_raw_len));
    probe_str("tail", q78_copy(q78_raw + tail, q78_raw_len - tail));
    probe_end();
}

/* ---- the calls ------------------------------------------------------------- */

static void q78_get_sized(const char *section, const char *key, DWORD size)
{
    DWORD answer;
    DWORD error;

    q78_out[0] = '\0';
    q78_arm();
    answer = GetPrivateProfileStringA(section, key, "dflt", q78_out, size, q78_file);
    error = GetLastError();
    probe_start("get");
    probe_str("s", section == NULL ? "null" : (section[0] == '\0' ? "-" : section));
    probe_str("k", key == NULL ? "null" : (key[0] == '\0' ? "-" : key));
    q78_value("v", "vx", q78_out, answer < size ? answer : 0);
    probe_u32("r", answer);
    q78_err_as("err", error);
    probe_end();
}

static void q78_get(const char *section, const char *key)
{
    q78_get_sized(section, key, 256);
}

static void q78_set(const char *label, const char *section, const char *key, const char *value)
{
    q78_arm();
    q78_answer(label, (long) WritePrivateProfileStringA(section, key, value, q78_file));
}

static void q78_flush(void)
{
    q78_arm();
    q78_answer("flush", (long) WritePrivateProfileStringA(NULL, NULL, NULL, q78_file));
}

/* A list of @p answer bytes in q78_out: its first bytes, NUL as '/', 24 at most. */
static void q78_list(const char *label, DWORD size, DWORD answer, DWORD error)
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
    q78_err_as("err", error);
    probe_str("v", q78_copy(q78_out, shown));
    probe_end();
}

static void q78_fill_out(void)
{
    DWORD index;

    for (index = 0; index < 32; index++) {
        q78_out[index] = 'x';
    }
}

/* GetPrivateProfileSectionA of the current file with a buffer of @p size. */
static void q78_section(const char *label, const char *section, DWORD size)
{
    DWORD answer;
    DWORD error;

    q78_fill_out();
    q78_arm();
    answer = GetPrivateProfileSectionA(section, q78_out, size, q78_file);
    error = GetLastError();
    q78_list(label, size, answer, error);
}

/* WritePrivateProfileSectionA of the current file; its answer. */
static BOOL q78_set_section(const char *label, const char *section, const char *lines)
{
    BOOL done;

    q78_arm();
    done = WritePrivateProfileSectionA(section, lines, q78_file);
    q78_answer(label, (long) done);
    return done;
}

/* GetProfileSectionA of WIN.INI's [Q78PROF]. */
static void q78_win_section(const char *label, DWORD size)
{
    DWORD answer;
    DWORD error;

    q78_fill_out();
    q78_arm();
    answer = GetProfileSectionA(Q78_SECTION, q78_out, size);
    error = GetLastError();
    q78_list(label, size, answer, error);
}

static void q78_win_get(const char *label, const char *key, const char *fallback)
{
    DWORD answer;
    DWORD error;

    q78_fill_out();
    q78_arm();
    answer = GetProfileStringA(Q78_SECTION, key, fallback, q78_out, 64);
    error = GetLastError();
    q78_list(label, 64, answer, error);
}

/* The write time of @p path from its directory entry. */
static BOOL q78_write_time(const char *path, FILETIME *time)
{
    WIN32_FIND_DATAA found;
    HANDLE find;

    time->dwLowDateTime = 0;
    time->dwHighDateTime = 0;
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(path, &found);
    if (find == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    FindClose(find);
    time->dwLowDateTime = found.ftLastWriteTime.dwLowDateTime;
    time->dwHighDateTime = found.ftLastWriteTime.dwHighDateTime;
    return TRUE;
}

static int q78_same_time(const FILETIME *one, const FILETIME *two)
{
    return one->dwLowDateTime == two->dwLowDateTime && one->dwHighDateTime == two->dwHighDateTime;
}

/* ---- cache ----------------------------------------------------------------- */

/* The child: writes K.INI's "k" and ends without a flush, saying how the write went. */
static void q78_kid(void)
{
    BOOL done;
    DWORD error;

    SetLastError(Q78_SENTINEL);
    done = WritePrivateProfileStringA("s", "k", "kid", Q78_WORK "\\K.INI");
    error = GetLastError();
    ExitProcess(Q78_KID_CODE | ((error & 0xFFFFUL) << 8) | (done ? 1UL : 0UL));
}

static void q78_writer_ends(void)
{
    PROCESS_INFORMATION process;
    DWORD waited;
    DWORD code = 0xFFFFFFFFUL;
    BOOL started;

    q78_small("K.INI", "k=1");
    /* The cache holds a file with nothing to write back when the child starts. */
    q78_use("B", "B.INI");
    q78_flush();
    q78_get("s", "k");
    started = probe_spawn_self(Q78_KID, &process);
    probe_start("spawn");
    probe_u32("ok", started != 0);
    probe_end();
    if (!started) {
        return;
    }
    waited = WaitForSingleObject(process.hProcess, Q78_WAIT_MS);
    if (waited != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, Q78_WAIT_MS);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("kid");
    probe_u32("late", waited != WAIT_OBJECT_0);
    probe_u32("ok", (code & 0xFF000000UL) == Q78_KID_CODE);
    probe_u32("r", code & 0xFFUL);
    q78_err_as("err", (code >> 8) & 0xFFFFUL);
    probe_end();
    q78_use("K", "K.INI");
    q78_rawk("k_after_exit");
    Sleep(1000);
    q78_rawk("k_after_1s");
    q78_get("s", "k");
    q78_use("B", "B.INI");
    q78_get("s", "k");
    q78_use("K", "K.INI");
    q78_rawk("k_after_read_b");
    q78_flush();
    q78_rawk("k_after_flush");
}

/* A change held by the cache, the file read raw every 500 ms for 20 s. */
static void q78_as_time_passes(void)
{
    DWORD start;
    DWORD elapsed = 0;
    DWORD polls = 0;
    DWORD size;
    BOOL seen = FALSE;
    const char *band = "never";

    q78_small("T.INI", "k=1");
    q78_use("T", "T.INI");
    q78_set("w_t", "s", "k", "5");
    q78_rawk("t_after_write");
    start = GetTickCount();
    while (!seen && elapsed < Q78_POLL_END_MS) {
        Sleep(Q78_POLL_MS);
        elapsed = GetTickCount() - start;
        polls++;
        if (q78_raw_k(&size) && lstrcmpA(q78_out, "5") == 0) {
            seen = TRUE;
        }
    }
    if (seen) {
        band = elapsed <= 5000 ? "5" : (elapsed <= 10000 ? "10" : "20");
    }
    probe_start("tpoll");
    probe_u32("seen", seen);
    probe_str("by", band);
    probe_end();
    probe_start("tpollm");
    probe_u32("polls", polls);
    probe_u32("ms", elapsed);
    probe_end();
    q78_rawk("t_after_poll");
    q78_flush();
    q78_rawk("t_after_flush");
}

static void q78_cache(void)
{
    DWORD since = GetTickCount();

    probe_phase("cache");
    q78_small("A.INI", "k=1");
    q78_small("B.INI", "k=9");
    q78_small("C.INI", "k=1");
    /* Another file read. */
    q78_use("A", "A.INI");
    q78_set("w_a", "s", "k", "2");
    q78_rawk("a_after_write");
    q78_use("B", "B.INI");
    q78_get("s", "k");
    q78_use("A", "A.INI");
    q78_rawk("a_after_read_b");
    q78_get("s", "k");
    q78_flush();
    q78_rawk("a_after_flush");
    /* Another file written. */
    q78_use("C", "C.INI");
    q78_set("w_c", "s", "k", "2");
    q78_use("B", "B.INI");
    q78_set("w_b", "s", "k", "8");
    q78_use("C", "C.INI");
    q78_rawk("c_after_write_b");
    q78_get("s", "k");
    q78_flush();
    q78_rawk("c_after_flush");
    q78_use("B", "B.INI");
    q78_rawk("b_before_flush");
    q78_flush();
    q78_rawk("b_after_flush");
    q78_writer_ends();
    q78_as_time_passes();
    since = GetTickCount() - since;
    probe_start("tm");
    probe_str("p", "cache");
    probe_u32("ms", since);
    probe_end();
}

/* ---- reload ---------------------------------------------------------------- */

/*
 * The current file's bytes replaced behind the calls' back, then its write
 * time, through a second handle that writes nothing: put back as it was
 * (@p mode 0) or set to one of the fixed times (1, 2).
 */
static void q78_behind(const char *label, const char *line, DWORD mode)
{
    FILETIME before;
    FILETIME after;
    HANDLE file;
    BOOL timed = FALSE;
    DWORD written = 0;

    q78_write_time(q78_file, &before);
    q78_raw_reset();
    q78_raw_line("[s]");
    q78_raw_line(line);
    file = CreateFileA(q78_file, Q78_RW, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, q78_raw, q78_raw_len, &written, NULL);
        SetEndOfFile(file);
        CloseHandle(file);
    }
    file = CreateFileA(q78_file, Q78_RW, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        timed = SetFileTime(file, NULL, NULL, mode == 0 ? &before : &q78_fixed[mode - 1]);
        CloseHandle(file);
    }
    q78_write_time(q78_file, &after);
    probe_start("behind");
    probe_str("f", label);
    probe_u32("n", written);
    probe_u32("timed", timed != 0);
    probe_str("w", q78_same_time(&before, &after) ? "same" : "moved");
    probe_end();
}

static void q78_reload(void)
{
    probe_phase("reload");
    q78_small("R.INI", "k=1");
    q78_use("R", "R.INI");
    q78_get("s", "k");
    q78_behind("same_size_new_time", "k=2", 1);
    q78_get("s", "k");
    q78_behind("new_size_new_time", "k=33", 2);
    q78_get("s", "k");
    q78_behind("new_size_time_back", "k=4", 0);
    q78_get("s", "k");
    q78_behind("same_size_time_back", "k=5", 0);
    q78_get("s", "k");
    q78_flush();
}

/* ---- secbuf ---------------------------------------------------------------- */

/*
 * Buffer sizes. None is 0 or 65536: what those do is not worth losing the
 * run's cleanup to.
 */
static const DWORD q78_sizes[11] = {
    1, 2, 8, 15, 16, 17, 64, 32766, 32767, 32768, 65535,
};

static void q78_secbuf(void)
{
    DWORD index;
    DWORD answer;
    DWORD error;

    probe_phase("secbuf");
    q78_use("SB", "SB.INI");
    q78_raw_reset();
    q78_raw_line("[sec]");
    q78_raw_line("a=1");
    q78_raw_line("b=22");
    q78_raw_line("c=333");
    q78_raw_line("[z]");
    q78_raw_line("q=1");
    q78_arm();
    q78_answer("save_sb", (long) q78_raw_save_as(q78_file));
    for (index = 0; index < 11; index++) {
        q78_section("sec", "sec", q78_sizes[index]);
    }
    /* Past 32 KB, where Q71INI's lists still answered. */
    for (index = 9; index < 11; index++) {
        q78_fill_out();
        q78_arm();
        answer = GetPrivateProfileStringA("sec", NULL, "dflt", q78_out, q78_sizes[index], q78_file);
        error = GetLastError();
        q78_list("keys", q78_sizes[index], answer, error);
        if (q78_names != NULL) {
            q78_fill_out();
            q78_arm();
            answer = q78_names(q78_out, q78_sizes[index], q78_file);
            error = GetLastError();
            q78_list("names", q78_sizes[index], answer, error);
        }
    }
}

/* ---- cut ------------------------------------------------------------------- */

/* Q71INI's file whose key "last" in section t ends exactly at byte @p end:
 * 14 bytes of section s, comment lines up to @p end less 13, "[t]", "last=1". */
static BOOL q78_ending_at(const char *name, DWORD end)
{
    DWORD target = end - 13;
    DWORD rest;

    q78_raw_reset();
    q78_raw_line("[s]");
    q78_raw_line("first=1");
    while (target - q78_raw_len >= 67) {
        q78_raw_byte(';');
        q78_raw_repeat('x', 61);
        q78_raw_text("\r\n");
    }
    rest = target - q78_raw_len;
    q78_raw_byte(';');
    q78_raw_repeat('y', rest - 3);
    q78_raw_text("\r\n");
    q78_raw_line("[t]");
    q78_raw_line("last=1");
    return q78_raw_save_as(q78_at(0, name)) && q78_raw_len == end;
}

/* Whether "last" reads whole from a file of @p end bytes. */
static BOOL q78_cut_try(DWORD number, DWORD end)
{
    char name[16];
    DWORD answer;
    DWORD error;
    BOOL saved;
    BOOL whole;

    lstrcpyA(name, "CUT");
    name[3] = (char) ('0' + number / 10 % 10);
    name[4] = (char) ('0' + number % 10);
    name[5] = '\0';
    lstrcatA(name, ".INI");
    saved = q78_ending_at(name, end);
    lstrcpyA(q78_file, q78_at(1, name));
    q78_out[0] = '\0';
    q78_arm();
    answer = GetPrivateProfileStringA("t", "last", "dflt", q78_out, 64, q78_file);
    error = GetLastError();
    whole = answer == 1 && q78_out[0] == '1';
    probe_start("cut");
    probe_u32("end", end);
    probe_u32("saved", saved != 0);
    probe_u32("r", answer);
    q78_err_as("err", error);
    q78_value("v", "vx", q78_out, answer < 64 ? answer : 0);
    probe_end();
    DeleteFileA(q78_file);
    return whole;
}

static void q78_cut(void)
{
    DWORD whole = Q78_CUT_WHOLE;
    DWORD lost = Q78_CUT_LOST;
    DWORD middle;
    DWORD number = 0;
    BOOL ends_hold;

    probe_phase("cut");
    /* Both ends again on this run, then halves until they meet. */
    ends_hold = q78_cut_try(number++, whole);
    ends_hold = !q78_cut_try(number++, lost) && ends_hold;
    while (ends_hold && lost - whole > 1 && number < 16) {
        middle = whole + (lost - whole) / 2;
        if (q78_cut_try(number++, middle)) {
            whole = middle;
        } else {
            lost = middle;
        }
    }
    probe_start("cutis");
    probe_u32("ends", ends_hold != 0);
    probe_u32("whole", whole);
    probe_u32("lost", lost);
    probe_end();

    /* Writes into a file past the cut: to a key before it, and to one after it. */
    q78_ending_at("CUTW.INI", Q78_PAST_CUT);
    q78_use("CUTW", "CUTW.INI");
    q78_set("w_first", "s", "first", "2");
    q78_flush();
    q78_dump_big("w_first");
    q78_get("s", "first");
    q78_ending_at("CUTX.INI", Q78_PAST_CUT);
    q78_use("CUTX", "CUTX.INI");
    q78_set("w_last", "t", "last", "2");
    q78_flush();
    q78_dump_big("w_last");
    q78_get("t", "last");
    q78_flush();
}

/* ---- secwrite -------------------------------------------------------------- */

static void q78_secwrite(void)
{
    BOOL null_deletes;

    probe_phase("secwrite");
    q78_use("W", "W.INI");
    q78_raw_reset();
    q78_raw_line("[a]");
    q78_raw_line("k1=v1");
    q78_raw_line("; comment in a");
    q78_raw_line("k2=v2");
    q78_raw_line("");
    q78_raw_line("[b]");
    q78_raw_line("x=1");
    q78_arm();
    q78_answer("save_w", (long) q78_raw_save_as(q78_file));
    q78_set_section("ws_replace", "a", "n1=1\0n2=2\0");
    q78_section("sec_a", "a", 256);
    q78_flush();
    q78_dump("ws_replace");
    q78_set_section("ws_new", "c", "z=26\0");
    q78_flush();
    q78_dump("ws_new");
    q78_set_section("ws_odd", "b", "plain\0  y = 2 \0;c=3\0");
    q78_section("sec_b", "b", 256);
    q78_flush();
    q78_dump("ws_odd");
    q78_set_section("ws_empty", "a", "\0");
    q78_flush();
    q78_dump("ws_empty");
    null_deletes = q78_set_section("ws_null", "b", NULL);
    q78_flush();
    q78_dump("ws_null");

    /* WIN.INI's own section. A NULL list is given only once a private file
     * took it, so that WIN.INI is never left with the section. */
    q78_arm();
    q78_answer("wp_make", (long) WriteProfileSectionA(Q78_SECTION, "a=1\0b=2\0"));
    q78_win_section("gp_made", 256);
    q78_win_section("gp_short", 6);
    q78_win_section("gp_32767", 32767);
    q78_win_section("gp_32768", 32768);
    q78_arm();
    q78_answer("wp_replace", (long) WriteProfileSectionA(Q78_SECTION, "c=3\0"));
    q78_win_section("gp_replaced", 256);
    q78_win_get("gs_c", "c", "dflt");
    if (null_deletes) {
        q78_arm();
        q78_answer("wp_null", (long) WriteProfileSectionA(Q78_SECTION, NULL));
        q78_win_section("gp_null", 256);
    }
    q78_arm();
    q78_answer("ws_d", (long) WriteProfileStringA(Q78_SECTION, "d", "4"));
    q78_arm();
    q78_answer("ws_delete", (long) WriteProfileStringA(Q78_SECTION, NULL, NULL));
    q78_win_section("gp_deleted", 256);
    q78_win_get("gs_keys", NULL, "gone");
    q78_arm();
    q78_answer("ws_flush", (long) WriteProfileStringA(NULL, NULL, NULL));
}

/* ---- blank, over, semi ----------------------------------------------------- */

static void q78_key_name(char *name, DWORD number)
{
    name[0] = 'k';
    name[1] = (char) ('0' + number / 10 % 10);
    name[2] = (char) ('0' + number % 10);
    name[3] = '\0';
}

static void q78_blank(void)
{
    char name[8];
    DWORD index;
    DWORD made = 0;

    probe_phase("blank");
    q78_small("BL.INI", "k=1");
    q78_small("O.INI", "k=o");
    q78_use("BL", "BL.INI");
    q78_set("w_lead", "s", "k", "  lead");
    q78_get("s", "k");
    q78_flush();
    q78_dump("flushed");
    q78_get("s", "k");
    q78_use("O", "O.INI");
    q78_get("s", "k");
    q78_use("BL", "BL.INI");
    q78_get("s", "k");
    q78_flush();

    /* Seventy keys written with leading blanks, read back before a flush. */
    q78_raw_reset();
    q78_raw_line("[s]");
    q78_raw_save_as(q78_at(0, "BM.INI"));
    q78_use("BM", "BM.INI");
    for (index = 0; index < 70; index++) {
        q78_key_name(name, index);
        if (WritePrivateProfileStringA("s", name, "  v", q78_file)) {
            made++;
        }
    }
    probe_start("marks");
    probe_u32("n", 70);
    probe_u32("ok", made);
    probe_end();
    q78_get("s", "k00");
    q78_get("s", "k05");
    q78_get("s", "k06");
    q78_get("s", "k69");
    q78_flush();
    q78_get("s", "k00");
    q78_get("s", "k69");
    q78_flush();
}

static void q78_over(void)
{
    probe_phase("over");
    q78_use("OV", "OV.INI");
    q78_raw_reset();
    q78_raw_line("[s]");
    q78_raw_line("k=  raw");
    q78_raw_line("j=1");
    q78_raw_line("m=  old");
    q78_arm();
    q78_answer("save_ov", (long) q78_raw_save_as(q78_file));
    q78_get("s", "k");
    q78_set("w_k", "s", "k", "  new");
    q78_get("s", "k");
    q78_set("w_j", "s", "j", "  two");
    q78_get("s", "j");
    q78_set("w_m", "s", "m", "plain");
    q78_get("s", "m");
    q78_flush();
    q78_dump("flushed");
    q78_get("s", "k");
}

static void q78_semi(void)
{
    probe_phase("semi");
    q78_use("SE", "SE.INI");
    q78_raw_reset();
    q78_raw_line("[a]");
    q78_raw_line("k=1");
    q78_raw_line(";c=2");
    q78_raw_line("; plain");
    q78_raw_line("  ;d=4");
    q78_raw_line("[b]");
    q78_raw_line("x=1");
    q78_arm();
    q78_answer("save_se", (long) q78_raw_save_as(q78_file));
    q78_get("a", ";c");
    q78_set("del_a", "a", NULL, NULL);
    q78_flush();
    q78_dump("deleted");
}

/* ---- split ----------------------------------------------------------------- */

/* The current file's sections, through both calls that list them. */
static void q78_sections_of(void)
{
    DWORD answer;
    DWORD error;

    q78_fill_out();
    q78_arm();
    answer = GetPrivateProfileStringA(NULL, NULL, "dflt", q78_out, 256, q78_file);
    error = GetLastError();
    q78_list("sections", 256, answer, error);
    if (q78_names != NULL) {
        q78_fill_out();
        q78_arm();
        answer = q78_names(q78_out, 256, q78_file);
        error = GetLastError();
        q78_list("names", 256, answer, error);
    }
}

/* Three or four lines as the whole of a file in the work directory, now the current one. */
static void q78_three(const char *label, const char *name, const char *one, const char *two,
                      const char *three, const char *four)
{
    q78_use(label, name);
    q78_raw_reset();
    q78_raw_line(one);
    q78_raw_line(two);
    q78_raw_line(three);
    if (four != NULL) {
        q78_raw_line(four);
    }
    q78_arm();
    q78_answer(label, (long) q78_raw_save_as(q78_file));
}

/* Q71INI's R1 listed no section at all: for its keys before the first section, or for its "[]"? */
static void q78_split(void)
{
    probe_phase("split");
    q78_three("S1", "S1.INI", "pre=0", "[s]", "a=1", NULL);
    q78_sections_of();
    q78_get("", "pre");
    q78_three("S2", "S2.INI", "[s]", "a=1", "[]", "t=11");
    q78_sections_of();
    q78_get("", "t");
    q78_three("S3", "S3.INI", "[]", "t=11", "[s]", "a=1");
    q78_sections_of();
    q78_get("", "t");
    q78_flush();
}

/* ---- regtimes -------------------------------------------------------------- */

static void q78_dat(const char *name, Q78Dat *dat)
{
    char path[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE find;

    probe_zero(dat, sizeof(*dat));
    lstrcpyA(path, q78_windows);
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
    dat->written.dwLowDateTime = found.ftLastWriteTime.dwLowDateTime;
    dat->written.dwHighDateTime = found.ftLastWriteTime.dwHighDateTime;
}

static void q78_dat_copy(Q78Dat *to, const Q78Dat *from)
{
    to->found = from->found;
    to->size = from->size;
    to->written.dwLowDateTime = from->written.dwLowDateTime;
    to->written.dwHighDateTime = from->written.dwHighDateTime;
}

static const char *q78_dat_moved(const Q78Dat *before, const Q78Dat *now)
{
    if (!now->found) {
        return before->found ? "gone" : "none";
    }
    if (!before->found) {
        return "new";
    }
    return q78_same_time(&before->written, &now->written) ? "same" : "moved";
}

/* SYSTEM.DAT's and USER.DAT's entries, each against the last sample. */
static void q78_sample(const char *step)
{
    Q78Dat system;
    Q78Dat user;
    SYSTEMTIME now;
    FILETIME now_file;

    q78_dat("SYSTEM.DAT", &system);
    q78_dat("USER.DAT", &user);
    GetSystemTime(&now);
    now_file.dwLowDateTime = 0;
    now_file.dwHighDateTime = 0;
    SystemTimeToFileTime(&now, &now_file);
    probe_start("rtime");
    probe_str("s", step);
    probe_str("sys", q78_dat_moved(&q78_system, &system));
    probe_str("usr", q78_dat_moved(&q78_user, &user));
    probe_str("ssz", system.size == q78_system.size ? "same" : "diff");
    probe_str("usz", user.size == q78_user.size ? "same" : "diff");
    probe_end();
    probe_start("rtimem");
    probe_str("s", step);
    probe_hex("sh", system.written.dwHighDateTime);
    probe_hex("sl", system.written.dwLowDateTime);
    probe_hex("uh", user.written.dwHighDateTime);
    probe_hex("ul", user.written.dwLowDateTime);
    probe_hex("nh", now_file.dwHighDateTime);
    probe_hex("nl", now_file.dwLowDateTime);
    probe_end();
    probe_start("rsizem");
    probe_str("s", step);
    probe_u32("sys", system.size);
    probe_u32("usr", user.size);
    probe_end();
    q78_dat_copy(&q78_system, &system);
    q78_dat_copy(&q78_user, &user);
}

static int q78_key_there(HKEY root, const char *name)
{
    HKEY key;

    if (RegOpenKeyA(root, name, &key) != ERROR_SUCCESS) {
        return 0;
    }
    RegCloseKey(key);
    return 1;
}

static HKEY q78_make_key(const char *label, HKEY root)
{
    HKEY key = NULL;
    DWORD disposition = 0;
    LONG answer;

    q78_arm();
    answer = RegCreateKeyExA(root, Q78_KEY, 0, "", REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL,
                             &key, &disposition);
    probe_start("rkey");
    probe_str("f", label);
    probe_s32("r", answer);
    probe_u32("disp", disposition);
    probe_end();
    if (answer != ERROR_SUCCESS) {
        return NULL;
    }
    q78_arm();
    answer = RegSetValueExA(key, "v", 0, REG_SZ, (const BYTE *) "q78", 4);
    probe_start("rset");
    probe_str("f", label);
    probe_s32("r", answer);
    probe_end();
    return key;
}

static void q78_flush_key(const char *label, HKEY key)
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
static void q78_unmake_key(HKEY root, int parent_there)
{
    RegDeleteKeyA(root, Q78_KEY);
    if (!parent_there) {
        RegDeleteKeyA(root, Q78_PARENT);
    }
}

static void q78_regtimes(void)
{
    DWORD since = GetTickCount();
    int cu_parent = q78_key_there(HKEY_CURRENT_USER, Q78_PARENT);
    int lm_parent = q78_key_there(HKEY_LOCAL_MACHINE, Q78_PARENT);
    int cu_left;
    int lm_left;
    DWORD system_attributes;
    DWORD user_attributes;
    HKEY cu;
    HKEY lm;

    probe_phase("regtimes");
    cu_left = q78_key_there(HKEY_CURRENT_USER, Q78_KEY);
    lm_left = q78_key_there(HKEY_LOCAL_MACHINE, Q78_KEY);
    probe_start("rpre");
    probe_u32("cu", cu_parent);
    probe_u32("lm", lm_parent);
    probe_u32("cu_q78", cu_left);
    probe_u32("lm_q78", lm_left);
    probe_end();
    RegDeleteKeyA(HKEY_CURRENT_USER, Q78_KEY);
    RegDeleteKeyA(HKEY_LOCAL_MACHINE, Q78_KEY);
    q78_dat("SYSTEM.DAT", &q78_system);
    q78_dat("USER.DAT", &q78_user);
    lstrcpyA(q78_out, q78_windows);
    lstrcatA(q78_out, "\\SYSTEM.DAT");
    system_attributes = GetFileAttributesA(q78_out);
    lstrcpyA(q78_out, q78_windows);
    lstrcatA(q78_out, "\\USER.DAT");
    user_attributes = GetFileAttributesA(q78_out);
    /* Hidden, system and read-only: FindFirstFileA still lists them. */
    probe_start("rattr");
    probe_hex("sys", system_attributes);
    probe_hex("usr", user_attributes);
    probe_u32("sysf", q78_system.found);
    probe_u32("usrf", q78_user.found);
    probe_end();
    q78_sample("before");
    cu = q78_make_key("cu", HKEY_CURRENT_USER);
    lm = q78_make_key("lm", HKEY_LOCAL_MACHINE);
    q78_sample("set");
    if (cu != NULL) {
        q78_flush_key("cu", cu);
    }
    q78_sample("fl_cu");
    if (lm != NULL) {
        q78_flush_key("lm", lm);
    }
    q78_sample("fl_lm");
    Sleep(Q78_REG_WAIT_MS);
    q78_sample("wait5");
    if (cu != NULL) {
        RegCloseKey(cu);
    }
    if (lm != NULL) {
        RegCloseKey(lm);
    }
    q78_unmake_key(HKEY_CURRENT_USER, cu_parent);
    q78_unmake_key(HKEY_LOCAL_MACHINE, lm_parent);
    q78_flush_key("cu_root", HKEY_CURRENT_USER);
    q78_flush_key("lm_root", HKEY_LOCAL_MACHINE);
    q78_sample("gone");
    cu_left = q78_key_there(HKEY_CURRENT_USER, Q78_KEY);
    lm_left = q78_key_there(HKEY_LOCAL_MACHINE, Q78_KEY);
    cu_parent = q78_key_there(HKEY_CURRENT_USER, Q78_PARENT) == cu_parent;
    lm_parent = q78_key_there(HKEY_LOCAL_MACHINE, Q78_PARENT) == lm_parent;
    probe_start("rgone");
    probe_u32("cu", cu_left);
    probe_u32("lm", lm_left);
    probe_u32("cu_parent", cu_parent);
    probe_u32("lm_parent", lm_parent);
    probe_end();
    since = GetTickCount() - since;
    probe_start("tm");
    probe_str("p", "regtimes");
    probe_u32("ms", since);
    probe_end();
}

/* ---- the entry -------------------------------------------------------------- */

/* WIN.INI's [Q78PROF], if it is there. */
static int q78_win_there(void)
{
    q78_out[0] = '\0';
    return GetProfileStringA(Q78_SECTION, NULL, "", q78_out, 256) != 0;
}

void w95t_entry(void)
{
    DWORD start;
    DWORD length;
    BOOL made;
    DWORD error;
    char depth[8];
    int leftover;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(Q78_KID)) {
        q78_kid();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q78_DEPTH, depth, sizeof(depth)) != 0) {
        /* Started again without its word: never run the probe twice. */
        ExitProcess(Q78_KID_CODE | 0xEF);
    }
    SetEnvironmentVariableA(Q78_DEPTH, "1");
    probe_begin(Q78_ID);
    start = GetTickCount();
    q78_names = (Q78Names) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"),
                                          "GetPrivateProfileSectionNamesA");
    if (q78_names == NULL) {
        probe_start("miss");
        probe_str("f", "ProfileSectionNamesA");
        probe_end();
    }
    lstrcpyA(q78_windows, "C:\\WINDOWS");
    length = GetWindowsDirectoryA(q78_windows, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        lstrcpyA(q78_windows, "C:\\WINDOWS");
    }
    q78_original[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q78_original);
    leftover = q78_win_there();
    if (leftover) {
        WriteProfileStringA(Q78_SECTION, NULL, NULL);
    }
    probe_start("pre");
    probe_u32("winini", leftover);
    probe_end();
    CreateDirectoryA(Q78_TMP, NULL);
    q78_wipe(Q78_WORK, 0);
    q78_arm();
    made = CreateDirectoryA(Q78_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q78_err_as("err", error);
    probe_end();
    probe_check(made, "work directory");
    if (made) {
        q78_cache();
        q78_reload();
        q78_secbuf();
        q78_cut();
        q78_secwrite();
        q78_blank();
        q78_over();
        q78_semi();
        q78_split();
        q78_regtimes();
    }
    probe_phase("cleanup");
    /* Nothing of this run left in the cache to be written back later. */
    if (q78_file[0] != '\0') {
        q78_flush();
    }
    if (q78_win_there()) {
        WriteProfileStringA(Q78_SECTION, NULL, NULL);
        WriteProfileStringA(NULL, NULL, NULL);
    }
    if (q78_original[0] != '\0') {
        SetCurrentDirectoryA(q78_original);
    }
    q78_wipe(Q78_WORK, 0);
    RemoveDirectoryA(Q78_TMP);
    made = GetFileAttributesA(Q78_WORK) == 0xFFFFFFFFUL;
    leftover = q78_win_there();
    start = GetTickCount() - start;
    probe_start("cleanup");
    probe_u32("gone", made);
    probe_u32("winini", leftover);
    probe_end();
    probe_start("timem");
    probe_u32("ms", start);
    probe_end();
    probe_finish();
}
