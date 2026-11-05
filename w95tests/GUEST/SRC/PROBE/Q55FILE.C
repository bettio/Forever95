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
 * Files I: what CreateFileA and the calls on an open file answer on a FAT
 * disk, with their last errors.
 *
 * A console program with no window. It works only inside C:\W95T\TMP\Q55,
 * which it empties and makes first and removes last. Every call is made with
 * the last error set to a sentinel, and a line says "err=keep" when the call
 * left it alone.
 *
 *   - create: the five dispositions on a missing and on an existing file,
 *     and the odd cases (bad dispositions, attributes given at creation,
 *     hidden and read-only targets, a directory, a missing directory, bad
 *     and too long names, NUL);
 *   - share: every first open (three accesses, four share modes) against
 *     every second open, as one code string per first open;
 *   - io: counts, end of file, the three move methods, a gap past the end,
 *     negative and 4 GB moves, SetEndOfFile both ways, a zero-byte write,
 *     reading through a write-only handle and the other way round;
 *   - lock: overlapping locks, a second handle reading and writing a locked
 *     range, unlocking what is not locked, a lock past the end, a lock held
 *     when its handle is closed;
 *   - attr: Get/SetFileAttributesA on a file, a directory and the root, and
 *     opening a read-only file;
 *   - times: fixed times set and read back (what FAT keeps of them), the
 *     time conversions on fixed values, the time zone's biases;
 *   - info: GetFileInformationByHandle and GetFileType;
 *   - delete: an open file, a read-only file, a missing one, a directory, a
 *     wildcard, and closing a handle twice.
 *
 * Machine-dependent values (the time zone, the volume serial, file indexes,
 * whatever a disk held before) are printed in fields of their own.
 */

#include "PROBE.H"

#define Q55_ID "Q55FILE"
#define Q55_TMP "C:\\W95T\\TMP"
#define Q55_WORK "C:\\W95T\\TMP\\Q55"
#define Q55_SENTINEL 0xDEADUL
#define Q55_BAD_HANDLE ((HANDLE) 0x00001234)
#define Q55_RW (GENERIC_READ | GENERIC_WRITE)
#define Q55_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)

static char q55_paths[2][MAX_PATH];
static char q55_text[40];
static DWORD q55_text_len;
static BYTE q55_data[64];

/* ---- helpers --------------------------------------------------------------- */

/* Two buffers, so that a call taking two paths can name both. */
static const char *q55_at(DWORD slot, const char *name)
{
    lstrcpyA(q55_paths[slot], Q55_WORK "\\");
    lstrcatA(q55_paths[slot], name);
    return q55_paths[slot];
}

static void q55_arm(void)
{
    SetLastError(Q55_SENTINEL);
}

static void q55_err(DWORD error)
{
    if (error == Q55_SENTINEL) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static void q55_answer(const char *name, long result, DWORD error)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", result);
    q55_err(error);
    probe_end();
}

/* Call, read the last error, then print: the error belongs to the call. */
#define Q55_CALL(name, expression)                                                                 \
    do {                                                                                           \
        long q55_r;                                                                                \
        DWORD q55_e;                                                                               \
        q55_arm();                                                                                 \
        q55_r = (long) (expression);                                                               \
        q55_e = GetLastError();                                                                    \
        q55_answer((name), q55_r, q55_e);                                                          \
    } while (0)

static void q55_text_reset(void)
{
    q55_text_len = 0;
    q55_text[0] = '\0';
}

static void q55_text_char(char value)
{
    if (q55_text_len + 1 < sizeof(q55_text)) {
        q55_text[q55_text_len] = value;
        q55_text_len++;
        q55_text[q55_text_len] = '\0';
    }
}

static void q55_text_number(DWORD value, DWORD width)
{
    char digits[10];
    DWORD count = 0;

    do {
        digits[count] = (char) ('0' + (value % 10));
        value /= 10;
        count++;
    } while (value != 0 && count < 10);
    while (count < width) {
        q55_text_char('0');
        width--;
    }
    while (count > 0) {
        count--;
        q55_text_char(digits[count]);
    }
}

/* Up to twelve bytes as hex digits, so the value fits one field. */
static void q55_bytes(const char *key, const BYTE *bytes, DWORD count)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;

    q55_text_reset();
    for (index = 0; index < count && index < 12; index++) {
        q55_text_char(table[bytes[index] >> 4]);
        q55_text_char(table[bytes[index] & 0xF]);
    }
    if (count == 0) {
        q55_text_char('-');
    }
    probe_str(key, q55_text);
}

static void q55_fill(BYTE value, DWORD count)
{
    DWORD index;

    for (index = 0; index < count && index < sizeof(q55_data); index++) {
        q55_data[index] = value;
    }
}

/* A file of @p count bytes "0123...", made whole and closed. */
static void q55_make(const char *name, DWORD count)
{
    HANDLE file;
    DWORD index;
    DWORD written = 0;

    SetFileAttributesA(q55_at(0, name), FILE_ATTRIBUTE_NORMAL);
    file =
        CreateFileA(q55_at(0, name), Q55_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    for (index = 0; index < count && index < sizeof(q55_data); index++) {
        q55_data[index] = (BYTE) ('0' + index % 10);
    }
    WriteFile(file, q55_data, count, &written, NULL);
    CloseHandle(file);
}

static void q55_remove(const char *name)
{
    SetFileAttributesA(q55_at(0, name), FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(q55_at(0, name));
}

static DWORD q55_attributes(const char *name)
{
    return GetFileAttributesA(q55_at(0, name));
}

/* Open and print whether it worked; the handle itself is never printed. */
static HANDLE q55_open(const char *label, const char *path, DWORD access, DWORD share,
                       DWORD disposition, DWORD attributes)
{
    HANDLE file;
    DWORD error;

    q55_arm();
    file = CreateFileA(path, access, share, NULL, disposition, attributes, NULL);
    error = GetLastError();
    probe_start("open");
    probe_str("f", label);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q55_err(error);
    probe_end();
    return file;
}

static void q55_close(HANDLE file)
{
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
}

/* Removes everything under @p directory, then the directory itself. */
static void q55_wipe(const char *directory, DWORD depth)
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
    find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (lstrcmpA(found.cFileName, ".") == 0 || lstrcmpA(found.cFileName, "..") == 0) {
                continue;
            }
            if (lstrlenA(directory) + lstrlenA(found.cFileName) + 2 > MAX_PATH) {
                continue;
            }
            lstrcpyA(child, directory);
            lstrcatA(child, "\\");
            lstrcatA(child, found.cFileName);
            SetFileAttributesA(child, FILE_ATTRIBUTE_NORMAL);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                q55_wipe(child, depth + 1);
            } else {
                DeleteFileA(child);
            }
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
    SetFileAttributesA(directory, FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryA(directory);
}

/* ---- create ---------------------------------------------------------------- */

static void q55_disposition(const char *name, DWORD disposition, int existing, DWORD access)
{
    HANDLE file;
    DWORD error;
    DWORD size = 0xFFFFFFFF;
    DWORD attributes;

    q55_remove("disp.dat");
    if (existing) {
        q55_make("disp.dat", 5);
    }
    q55_arm();
    file = CreateFileA(q55_at(0, "disp.dat"), access, 0, NULL, disposition, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, NULL);
        CloseHandle(file);
    }
    attributes = q55_attributes("disp.dat");
    probe_start("disp");
    probe_str("d", name);
    probe_str("pre", existing ? "exists" : "missing");
    probe_str("a", access == Q55_RW ? "rw" : (access == GENERIC_READ ? "r" : "w"));
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q55_err(error);
    probe_s32("size", (long) size);
    probe_u32("exists", attributes != 0xFFFFFFFF);
    probe_end();
}

static void q55_create(void)
{
    static const DWORD dispositions[5] = {CREATE_NEW, CREATE_ALWAYS, OPEN_EXISTING, OPEN_ALWAYS,
                                          TRUNCATE_EXISTING};
    static const char *names[5] = {"new", "always", "existing", "openalw", "truncate"};
    char long_name[300];
    HANDLE file;
    DWORD written;
    DWORD error;
    BOOL done;
    DWORD index;
    int existing;

    probe_phase("create");
    for (existing = 0; existing <= 1; existing++) {
        for (index = 0; index < 5; index++) {
            q55_disposition(names[index], dispositions[index], existing, Q55_RW);
        }
    }
    q55_disposition("truncate", TRUNCATE_EXISTING, 1, GENERIC_READ);
    q55_disposition("always", CREATE_ALWAYS, 1, GENERIC_READ);
    q55_disposition("bad0", 0, 1, Q55_RW);
    q55_disposition("bad6", 6, 1, Q55_RW);
    q55_disposition("bad6", 6, 0, Q55_RW);

    /* Attributes given at creation, and writing through the creating handle. */
    q55_remove("ro.dat");
    file = q55_open("new_ro", q55_at(0, "ro.dat"), Q55_RW, 0, CREATE_NEW,
                    FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN);
    written = 0;
    q55_arm();
    done = file != INVALID_HANDLE_VALUE ? WriteFile(file, "abc", 3, &written, NULL) : FALSE;
    error = GetLastError();
    q55_close(file);
    probe_start("new_ro");
    probe_u32("w", (DWORD) done);
    probe_u32("n", written);
    q55_err(error);
    probe_hex("attr", q55_attributes("ro.dat"));
    probe_end();
    file = q55_open("always_on_ro", q55_at(0, "ro.dat"), Q55_RW, 0, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("open_ro_w", q55_at(0, "ro.dat"), GENERIC_WRITE, 0, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    q55_remove("ro.dat");

    /* A hidden target replaced with plain attributes (NT refuses this). */
    q55_make("hid.dat", 5);
    SetFileAttributesA(q55_at(0, "hid.dat"), FILE_ATTRIBUTE_HIDDEN);
    file = q55_open("always_on_hidden", q55_at(0, "hid.dat"), Q55_RW, 0, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL);
    probe_start("hidden");
    probe_s32("size", file != INVALID_HANDLE_VALUE ? (long) GetFileSize(file, NULL) : -1);
    q55_close(file);
    probe_hex("attr", q55_attributes("hid.dat"));
    probe_end();
    file = q55_open("always_attr", q55_at(0, "hid.dat"), Q55_RW, 0, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_SYSTEM);
    q55_close(file);
    probe_start("always_attr");
    probe_hex("attr", q55_attributes("hid.dat"));
    probe_end();
    q55_remove("hid.dat");

    /* Things that are not plain files. */
    CreateDirectoryA(q55_at(0, "dir"), NULL);
    file = q55_open("dir", q55_at(0, "dir"), GENERIC_READ, Q55_SHARE_ALL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("dir_new", q55_at(0, "dir"), Q55_RW, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file =
        q55_open("dir_always", q55_at(0, "dir"), Q55_RW, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("dir_slash", q55_at(0, "dir\\"), GENERIC_READ, Q55_SHARE_ALL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    RemoveDirectoryA(q55_at(0, "dir"));
    file = q55_open("nodir", q55_at(0, "nodir\\x.dat"), Q55_RW, 0, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("nodir_open", q55_at(0, "nodir\\x.dat"), GENERIC_READ, 0, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("star", q55_at(0, "a*b"), Q55_RW, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("question", q55_at(0, "a?b"), Q55_RW, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("lt", q55_at(0, "a<b"), Q55_RW, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("empty", "", GENERIC_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    lstrcpyA(long_name, Q55_WORK "\\");
    index = (DWORD) lstrlenA(long_name);
    while (index < 280) {
        long_name[index] = 'L';
        index++;
    }
    long_name[index] = '\0';
    file = q55_open("path280", long_name, Q55_RW, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    DeleteFileA(long_name);
    /* A whole path of 260 characters has no room for MAX_PATH's NUL; 259 has. */
    long_name[260] = '\0';
    file = q55_open("path260", long_name, Q55_RW, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    DeleteFileA(long_name);
    long_name[259] = '\0';
    file = q55_open("path259", long_name, Q55_RW, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    DeleteFileA(long_name);

    /* NUL, opened for writing only: nothing waits on it. */
    file =
        q55_open("nul", "NUL", GENERIC_WRITE, Q55_SHARE_ALL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    if (file != INVALID_HANDLE_VALUE) {
        written = 0;
        q55_arm();
        done = WriteFile(file, "abcde", 5, &written, NULL);
        error = GetLastError();
        probe_start("nul");
        probe_u32("w", (DWORD) done);
        probe_u32("n", written);
        q55_err(error);
        probe_u32("type", GetFileType(file));
        probe_s32("size", (long) GetFileSize(file, NULL));
        probe_end();
        CloseHandle(file);
    }
}

/* ---- share ----------------------------------------------------------------- */

static const DWORD q55_accesses[3] = {GENERIC_READ, GENERIC_WRITE, Q55_RW};
static const char *q55_access_names[3] = {"r", "w", "rw"};
static const DWORD q55_shares[4] = {0, FILE_SHARE_READ, FILE_SHARE_WRITE, Q55_SHARE_ALL};
static const char *q55_share_names[4] = {"0", "r", "w", "rw"};

/* 'o' opened, 's' sharing violation, 'a' access denied, 'e' anything else. */
static char q55_outcome(HANDLE file, DWORD error, DWORD *other)
{
    if (file != INVALID_HANDLE_VALUE) {
        return 'o';
    }
    if (error == ERROR_SHARING_VIOLATION) {
        return 's';
    }
    if (error == ERROR_ACCESS_DENIED) {
        return 'a';
    }
    *other = error;
    return 'e';
}

/*
 * One line per first open. Its "got" string has a character for each second
 * open, the access outer (r, w, rw) and the share mode inner (0, r, w, rw),
 * then '/' and a second open asking for no access at all.
 */
static void q55_share(void)
{
    const char *path;
    HANDLE first;
    HANDLE second;
    DWORD first_error;
    DWORD error;
    DWORD other;
    DWORD a1;
    DWORD s1;
    DWORD a2;
    DWORD s2;

    probe_phase("share");
    q55_make("share.dat", 10);
    path = q55_at(1, "share.dat");
    for (a1 = 0; a1 < 3; a1++) {
        for (s1 = 0; s1 < 4; s1++) {
            q55_arm();
            first = CreateFileA(path, q55_accesses[a1], q55_shares[s1], NULL, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, NULL);
            first_error = GetLastError();
            other = Q55_SENTINEL;
            q55_text_reset();
            if (first != INVALID_HANDLE_VALUE) {
                for (a2 = 0; a2 < 3; a2++) {
                    for (s2 = 0; s2 < 4; s2++) {
                        q55_arm();
                        second = CreateFileA(path, q55_accesses[a2], q55_shares[s2], NULL,
                                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
                        error = GetLastError();
                        q55_text_char(q55_outcome(second, error, &other));
                        q55_close(second);
                    }
                }
                q55_text_char('/');
                q55_arm();
                second = CreateFileA(path, 0, Q55_SHARE_ALL, NULL, OPEN_EXISTING,
                                     FILE_ATTRIBUTE_NORMAL, NULL);
                error = GetLastError();
                q55_text_char(q55_outcome(second, error, &other));
                q55_close(second);
                CloseHandle(first);
            }
            probe_start("share");
            probe_str("a", q55_access_names[a1]);
            probe_str("s", q55_share_names[s1]);
            probe_u32("ok", first != INVALID_HANDLE_VALUE);
            q55_err(first_error);
            probe_str("got", q55_text_len != 0 ? q55_text : "-");
            probe_str("other", other == Q55_SENTINEL ? "none" : "set");
            if (other != Q55_SENTINEL) {
                probe_u32("oerr", other);
            }
            probe_end();
        }
    }
    /* Asking for no access at all, first. */
    first = q55_open("noaccess", path, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    second = q55_open("after_noaccess", path, GENERIC_READ, Q55_SHARE_ALL, OPEN_EXISTING,
                      FILE_ATTRIBUTE_NORMAL);
    q55_close(second);
    q55_close(first);
    /* A share mode refused against a handle of the same process and a fresh one. */
    first = q55_open("excl", path, GENERIC_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    second = q55_open("always_on_excl", path, Q55_RW, Q55_SHARE_ALL, CREATE_ALWAYS,
                      FILE_ATTRIBUTE_NORMAL);
    q55_close(second);
    q55_close(first);
    q55_remove("share.dat");
}

/* ---- io -------------------------------------------------------------------- */

static void q55_seek(const char *label, HANDLE file, long distance, DWORD method)
{
    DWORD answer;
    DWORD error;

    q55_arm();
    answer = SetFilePointer(file, distance, NULL, method);
    error = GetLastError();
    probe_start("seek");
    probe_str("f", label);
    probe_s32("r", (long) answer);
    q55_err(error);
    probe_end();
}

static void q55_seek_high(const char *label, HANDLE file, long distance, long high, DWORD method)
{
    DWORD answer;
    DWORD error;
    long high_after = high;

    q55_arm();
    answer = SetFilePointer(file, distance, &high_after, method);
    error = GetLastError();
    probe_start("seekhi");
    probe_str("f", label);
    probe_s32("r", (long) answer);
    probe_s32("hi", high_after);
    q55_err(error);
    probe_end();
}

static void q55_read(const char *label, HANDLE file, DWORD count)
{
    DWORD got = 0xFFFF;
    DWORD error;
    BOOL done;

    q55_fill(0xEE, sizeof(q55_data));
    q55_arm();
    done = ReadFile(file, q55_data, count, &got, NULL);
    error = GetLastError();
    probe_start("read");
    probe_str("f", label);
    probe_u32("ok", (DWORD) done);
    probe_u32("n", got);
    q55_err(error);
    q55_bytes("b", q55_data, got <= count ? got : 0);
    probe_end();
}

static void q55_write(const char *label, HANDLE file, const char *bytes, DWORD count)
{
    DWORD written = 0xFFFF;
    DWORD error;
    BOOL done;

    q55_arm();
    done = WriteFile(file, bytes, count, &written, NULL);
    error = GetLastError();
    probe_start("write");
    probe_str("f", label);
    probe_u32("ok", (DWORD) done);
    probe_u32("n", written);
    q55_err(error);
    probe_s32("size", (long) GetFileSize(file, NULL));
    probe_end();
}

static void q55_io(void)
{
    HANDLE file;
    HANDLE writer;
    HANDLE reader;
    DWORD high;
    DWORD low;

    probe_phase("io");
    file = q55_open("io", q55_at(1, "io.dat"), Q55_RW, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    q55_write("w10", file, "0123456789", 10);
    q55_seek("begin0", file, 0, FILE_BEGIN);
    q55_read("r4", file, 4);
    q55_seek("cur2", file, 2, FILE_CURRENT);
    q55_read("r10", file, 10);
    q55_read("at_eof", file, 4);
    q55_seek("end-3", file, -3, FILE_END);
    q55_read("r2", file, 2);
    q55_seek("cur-20", file, -20, FILE_CURRENT);
    q55_seek("cur0", file, 0, FILE_CURRENT);
    q55_seek("begin-5", file, -5, FILE_BEGIN);
    q55_seek("cur0", file, 0, FILE_CURRENT);
    q55_seek("method3", file, 1, 3);
    q55_seek("begin20", file, 20, FILE_BEGIN);
    q55_read("past_eof", file, 4);
    q55_write("w2_at20", file, "AB", 2);
    q55_seek("begin10", file, 10, FILE_BEGIN);
    q55_read("gap", file, 12);
    q55_seek_high("hi0", file, 4, 0, FILE_BEGIN);
    q55_seek_high("hi1", file, 0, 1, FILE_BEGIN);
    q55_seek_high("cur0", file, 0, 0, FILE_CURRENT);
    q55_seek_high("minus1", file, -1, -1, FILE_BEGIN);
    q55_seek_high("cur0", file, 0, 0, FILE_CURRENT);
    q55_seek("begin5", file, 5, FILE_BEGIN);
    Q55_CALL("eof_shrink", SetEndOfFile(file));
    q55_seek("cur0", file, 0, FILE_CURRENT);
    q55_seek("end0", file, 0, FILE_END);
    q55_seek("begin100", file, 100, FILE_BEGIN);
    Q55_CALL("eof_grow", SetEndOfFile(file));
    q55_seek("end0", file, 0, FILE_END);
    q55_seek("begin5", file, 5, FILE_BEGIN);
    q55_read("grown", file, 12);
    q55_seek("begin3", file, 3, FILE_BEGIN);
    q55_write("w0_at3", file, "x", 0);
    q55_seek("cur0", file, 0, FILE_CURRENT);
    Q55_CALL("flush", FlushFileBuffers(file));
    high = 0xFFFF;
    low = GetFileSize(file, &high);
    probe_start("size");
    probe_s32("lo", (long) low);
    probe_u32("hi", high);
    probe_end();
    q55_seek("end0", file, 0, FILE_END);
    q55_write("append", file, "XY", 2);
    CloseHandle(file);

    writer = q55_open("writeonly", q55_at(1, "io.dat"), GENERIC_WRITE, Q55_SHARE_ALL, OPEN_EXISTING,
                      FILE_ATTRIBUTE_NORMAL);
    reader = q55_open("readonly", q55_at(1, "io.dat"), GENERIC_READ, Q55_SHARE_ALL, OPEN_EXISTING,
                      FILE_ATTRIBUTE_NORMAL);
    if (writer != INVALID_HANDLE_VALUE) {
        q55_read("on_w", writer, 4);
        q55_write("w_on_w", writer, "ab", 2);
        Q55_CALL("flush_w", FlushFileBuffers(writer));
    }
    if (reader != INVALID_HANDLE_VALUE) {
        q55_read("r_on_r", reader, 4);
        q55_write("on_r", reader, "cd", 2);
        Q55_CALL("eof_on_r", SetEndOfFile(reader));
        Q55_CALL("flush_r", FlushFileBuffers(reader));
        q55_seek("end0_r", reader, 0, FILE_END);
    }
    q55_close(writer);
    q55_close(reader);
    Q55_CALL("read_bad", ReadFile(Q55_BAD_HANDLE, q55_data, 4, &low, NULL));
    Q55_CALL("write_bad", WriteFile(Q55_BAD_HANDLE, q55_data, 4, &low, NULL));
    Q55_CALL("seek_bad", SetFilePointer(Q55_BAD_HANDLE, 0, NULL, FILE_BEGIN));
    Q55_CALL("size_bad", GetFileSize(Q55_BAD_HANDLE, NULL));
    q55_remove("io.dat");
}

/* ---- lock ------------------------------------------------------------------ */

static void q55_lock(void)
{
    HANDLE first;
    HANDLE second;

    probe_phase("lock");
    q55_make("lock.dat", 64);
    first = q55_open("lock1", q55_at(1, "lock.dat"), Q55_RW, Q55_SHARE_ALL, OPEN_EXISTING,
                     FILE_ATTRIBUTE_NORMAL);
    second = q55_open("lock2", q55_at(1, "lock.dat"), Q55_RW, Q55_SHARE_ALL, OPEN_EXISTING,
                      FILE_ATTRIBUTE_NORMAL);
    if (first == INVALID_HANDLE_VALUE || second == INVALID_HANDLE_VALUE) {
        q55_close(first);
        q55_close(second);
        return;
    }
    Q55_CALL("lock_10_10", LockFile(first, 10, 0, 10, 0));
    Q55_CALL("lock_same", LockFile(first, 10, 0, 10, 0));
    Q55_CALL("lock_overlap", LockFile(first, 15, 0, 10, 0));
    Q55_CALL("lock2_inside", LockFile(second, 12, 0, 2, 0));
    Q55_CALL("lock2_next", LockFile(second, 20, 0, 5, 0));
    q55_seek("h2_12", second, 12, FILE_BEGIN);
    q55_read("h2_locked", second, 4);
    q55_seek("h2_12", second, 12, FILE_BEGIN);
    q55_write("h2_locked", second, "zz", 2);
    q55_seek("h2_0", second, 0, FILE_BEGIN);
    q55_read("h2_free", second, 4);
    q55_seek("h2_8", second, 8, FILE_BEGIN);
    q55_read("h2_span", second, 4);
    q55_seek("h1_12", first, 12, FILE_BEGIN);
    q55_read("h1_own", first, 4);
    q55_seek("h1_20", first, 20, FILE_BEGIN);
    q55_read("h1_on_h2s", first, 4);
    Q55_CALL("unlock_none", UnlockFile(first, 40, 0, 5, 0));
    Q55_CALL("unlock_part", UnlockFile(first, 10, 0, 5, 0));
    Q55_CALL("unlock_by_h2", UnlockFile(second, 10, 0, 10, 0));
    Q55_CALL("unlock", UnlockFile(first, 10, 0, 10, 0));
    Q55_CALL("unlock_again", UnlockFile(first, 10, 0, 10, 0));
    Q55_CALL("unlock2", UnlockFile(second, 20, 0, 5, 0));
    Q55_CALL("lock_past", LockFile(first, 1000, 0, 10, 0));
    Q55_CALL("unlock_past", UnlockFile(first, 1000, 0, 10, 0));
    Q55_CALL("lock_zero", LockFile(first, 5, 0, 0, 0));
    Q55_CALL("unlock_zero", UnlockFile(first, 5, 0, 0, 0));
    Q55_CALL("lock_4g", LockFile(first, 0, 1, 10, 0));
    Q55_CALL("unlock_4g", UnlockFile(first, 0, 1, 10, 0));
    Q55_CALL("lock_bad", LockFile(Q55_BAD_HANDLE, 0, 0, 1, 0));

    /* A lock its handle never undid, once the handle is closed. */
    Q55_CALL("lock_kept", LockFile(first, 30, 0, 10, 0));
    CloseHandle(first);
    q55_seek("h2_30", second, 30, FILE_BEGIN);
    q55_read("after_close", second, 4);
    CloseHandle(second);
    q55_remove("lock.dat");
}

/* ---- attr ------------------------------------------------------------------ */

static void q55_set_attributes(const char *label, const char *path, DWORD value)
{
    BOOL done;
    DWORD error;

    q55_arm();
    done = SetFileAttributesA(path, value);
    error = GetLastError();
    probe_start("setattr");
    probe_str("f", label);
    probe_hex("v", value);
    probe_u32("r", (DWORD) done);
    q55_err(error);
    probe_hex("a", GetFileAttributesA(path));
    probe_end();
}

static void q55_get_attributes(const char *label, const char *path)
{
    DWORD value;
    DWORD error;

    q55_arm();
    value = GetFileAttributesA(path);
    error = GetLastError();
    probe_start("getattr");
    probe_str("f", label);
    probe_hex("a", value);
    q55_err(error);
    probe_end();
}

static void q55_attr(void)
{
    /* No DIRECTORY or VOLUME bit: a file is never turned into either. */
    static const DWORD values[8] = {
        FILE_ATTRIBUTE_READONLY,
        FILE_ATTRIBUTE_HIDDEN,
        FILE_ATTRIBUTE_SYSTEM,
        FILE_ATTRIBUTE_ARCHIVE,
        FILE_ATTRIBUTE_NORMAL,
        0,
        FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM |
            FILE_ATTRIBUTE_ARCHIVE,
        FILE_ATTRIBUTE_NORMAL | FILE_ATTRIBUTE_READONLY,
    };
    const char *path;
    const char *directory;
    HANDLE file;
    DWORD index;

    probe_phase("attr");
    q55_make("attr.txt", 3);
    path = q55_at(1, "attr.txt");
    q55_get_attributes("new", path);
    for (index = 0; index < 8; index++) {
        q55_set_attributes("file", path, values[index]);
    }
    q55_set_attributes("temporary", path, 0x100);
    q55_set_attributes("archive", path, FILE_ATTRIBUTE_ARCHIVE);

    q55_set_attributes("ro", path, FILE_ATTRIBUTE_READONLY);
    file =
        q55_open("ro_w", path, GENERIC_WRITE, Q55_SHARE_ALL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("ro_rw", path, Q55_RW, Q55_SHARE_ALL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file =
        q55_open("ro_r", path, GENERIC_READ, Q55_SHARE_ALL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("ro_openalw", path, GENERIC_WRITE, Q55_SHARE_ALL, OPEN_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    file = q55_open("ro_truncate", path, GENERIC_WRITE, Q55_SHARE_ALL, TRUNCATE_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    q55_close(file);
    q55_set_attributes("plain", path, FILE_ATTRIBUTE_NORMAL);

    /* What writing does to the archive bit. */
    file = q55_open("rw", path, Q55_RW, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    q55_get_attributes("opened", path);
    if (file != INVALID_HANDLE_VALUE) {
        q55_write("arch", file, "a", 1);
        CloseHandle(file);
    }
    q55_get_attributes("written", path);

    CreateDirectoryA(q55_at(1, "adir"), NULL);
    directory = q55_at(1, "adir");
    q55_get_attributes("dir", directory);
    q55_set_attributes("dir", directory, FILE_ATTRIBUTE_HIDDEN);
    q55_set_attributes("dir", directory, FILE_ATTRIBUTE_READONLY);
    q55_set_attributes("dir", directory, FILE_ATTRIBUTE_NORMAL);
    q55_set_attributes("dir", directory, 0);
    q55_get_attributes("dir_slash", q55_at(1, "adir\\"));
    q55_get_attributes("file_slash", q55_at(1, "attr.txt\\"));
    RemoveDirectoryA(q55_at(1, "adir"));
    q55_get_attributes("root", "C:\\");
    q55_get_attributes("root_noslash", "C:");
    q55_get_attributes("missing", q55_at(1, "nope.txt"));
    q55_get_attributes("missing_dir", q55_at(1, "nodir\\nope.txt"));
    q55_get_attributes("wildcard", q55_at(1, "att*.txt"));
    q55_get_attributes("empty", "");
    q55_set_attributes("missing", q55_at(1, "nope.txt"), FILE_ATTRIBUTE_HIDDEN);
    q55_remove("attr.txt");
}

/* ---- times ----------------------------------------------------------------- */

/*
 * Fixed times, in UTC: 0 1996-07-15 13:45:27.1234567 (odd seconds, a 100 ns
 * remainder), 1 1995-08-24 09:30:01.005, 2 2000-02-29 10:11:13.5,
 * 3 1999-12-31 23:59:58 (even), 4 1970-01-01 (before FAT's epoch),
 * 5 1979-12-31 23:59:59, 6 2107-12-31 23:59:58 (FAT's last).
 */
static const FILETIME q55_fixed[7] = {
    {0xE156CC07UL, 0x01BB7253UL}, {0x2F9835D0UL, 0x01BA7204UL}, {0x4EE881C0UL, 0x01BF829DUL},
    {0x243C1300UL, 0x01BF53EBUL}, {0xD53E8000UL, 0x019DB1DEUL}, {0xE13CE980UL, 0x01A8E79FUL},
    {0x66D29300UL, 0x023868B8UL},
};

static void q55_time_line(const char *label, const char *which, const FILETIME *time)
{
    SYSTEMTIME system;

    probe_start("ftime");
    probe_str("f", label);
    probe_str("k", which);
    probe_hex("hi", time->dwHighDateTime);
    probe_hex("lo", time->dwLowDateTime);
    probe_zero(&system, sizeof(system));
    if (FileTimeToSystemTime(time, &system)) {
        q55_text_reset();
        q55_text_number(system.wYear, 4);
        q55_text_char('-');
        q55_text_number(system.wMonth, 2);
        q55_text_char('-');
        q55_text_number(system.wDay, 2);
        probe_str("d", q55_text);
        q55_text_reset();
        q55_text_number(system.wHour, 2);
        q55_text_char(':');
        q55_text_number(system.wMinute, 2);
        q55_text_char(':');
        q55_text_number(system.wSecond, 2);
        q55_text_char('.');
        q55_text_number(system.wMilliseconds, 3);
        probe_str("t", q55_text);
        probe_u32("dow", system.wDayOfWeek);
    } else {
        probe_str("d", "bad");
    }
    probe_end();
}

static void q55_three_times(const char *label, const FILETIME *created, const FILETIME *accessed,
                            const FILETIME *written)
{
    q55_time_line(label, "c", created);
    q55_time_line(label, "a", accessed);
    q55_time_line(label, "w", written);
}

/* Read a file's times through a fresh handle, so nothing cached answers. */
static void q55_read_times(const char *label, const char *name)
{
    HANDLE file;
    FILETIME created;
    FILETIME accessed;
    FILETIME written;
    BOOL done = FALSE;
    DWORD error;

    probe_zero(&created, sizeof(created));
    probe_zero(&accessed, sizeof(accessed));
    probe_zero(&written, sizeof(written));
    file = CreateFileA(q55_at(0, name), GENERIC_READ, Q55_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    q55_arm();
    if (file != INVALID_HANDLE_VALUE) {
        done = GetFileTime(file, &created, &accessed, &written);
    }
    error = GetLastError();
    q55_close(file);
    probe_start("gettime");
    probe_str("f", label);
    probe_u32("open", file != INVALID_HANDLE_VALUE);
    probe_u32("r", (DWORD) done);
    q55_err(error);
    probe_end();
    q55_three_times(label, &created, &accessed, &written);
}

static void q55_set_times(const char *label, const char *name, const FILETIME *created,
                          const FILETIME *accessed, const FILETIME *written)
{
    HANDLE file;
    BOOL done = FALSE;
    DWORD error;

    file =
        CreateFileA(q55_at(0, name), Q55_RW, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    q55_arm();
    if (file != INVALID_HANDLE_VALUE) {
        done = SetFileTime(file, created, accessed, written);
    }
    error = GetLastError();
    q55_close(file);
    probe_start("settime");
    probe_str("f", label);
    probe_u32("open", file != INVALID_HANDLE_VALUE);
    probe_u32("r", (DWORD) done);
    q55_err(error);
    probe_end();
}

static int q55_same_time(const FILETIME *one, const FILETIME *two)
{
    return one->dwLowDateTime == two->dwLowDateTime && one->dwHighDateTime == two->dwHighDateTime;
}

/* Whether a write made around SetFileTime leaves the time it set. */
static void q55_write_and_set(const char *label, int set_first)
{
    HANDLE file;
    FILETIME set;
    FILETIME created;
    FILETIME accessed;
    FILETIME written;
    DWORD count;

    set = q55_fixed[3];
    q55_make("tw.dat", 4);
    file = CreateFileA(q55_at(0, "tw.dat"), Q55_RW, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    if (set_first) {
        SetFileTime(file, NULL, NULL, &set);
        WriteFile(file, "z", 1, &count, NULL);
    } else {
        WriteFile(file, "z", 1, &count, NULL);
        SetFileTime(file, NULL, NULL, &set);
    }
    CloseHandle(file);
    probe_zero(&written, sizeof(written));
    file = CreateFileA(q55_at(0, "tw.dat"), GENERIC_READ, Q55_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        GetFileTime(file, &created, &accessed, &written);
        CloseHandle(file);
    }
    probe_start("wset");
    probe_str("f", label);
    probe_str("kept", q55_same_time(&written, &set) ? "yes" : "no");
    probe_end();
    q55_remove("tw.dat");
}

static void q55_system_to_file(const char *label, WORD year, WORD month, WORD day, WORD hour,
                               WORD milliseconds)
{
    SYSTEMTIME system;
    FILETIME time;
    BOOL done;
    DWORD error;

    probe_zero(&system, sizeof(system));
    probe_zero(&time, sizeof(time));
    system.wYear = year;
    system.wMonth = month;
    system.wDay = day;
    system.wDayOfWeek = 6;
    system.wHour = hour;
    system.wMinute = 45;
    system.wSecond = 27;
    system.wMilliseconds = milliseconds;
    q55_arm();
    done = SystemTimeToFileTime(&system, &time);
    error = GetLastError();
    probe_start("s2f");
    probe_str("f", label);
    probe_u32("r", (DWORD) done);
    q55_err(error);
    probe_hex("hi", time.dwHighDateTime);
    probe_hex("lo", time.dwLowDateTime);
    probe_end();
}

static void q55_dos(const char *label, const FILETIME *time)
{
    WORD date = 0xEEEE;
    WORD clock = 0xEEEE;
    BOOL done;
    DWORD error;

    q55_arm();
    done = FileTimeToDosDateTime(time, &date, &clock);
    error = GetLastError();
    probe_start("dos");
    probe_str("f", label);
    probe_u32("r", (DWORD) done);
    q55_err(error);
    probe_hex("date", date);
    probe_hex("time", clock);
    probe_end();
}

static void q55_times(void)
{
    TIME_ZONE_INFORMATION zone;
    FILETIME converted;
    FILETIME largest;
    HANDLE file;
    BOOL done;
    DWORD answer;
    DWORD error;

    probe_phase("times");
    probe_zero(&zone, sizeof(zone));
    answer = GetTimeZoneInformation(&zone);
    probe_start("tz");
    probe_u32("r", answer);
    probe_s32("bias", zone.Bias);
    probe_s32("sbias", zone.StandardBias);
    probe_s32("dbias", zone.DaylightBias);
    probe_u32("dmonth", zone.DaylightDate.wMonth);
    probe_end();

    q55_make("time.dat", 10);
    q55_set_times("all", "time.dat", &q55_fixed[1], &q55_fixed[2], &q55_fixed[0]);
    q55_read_times("all", "time.dat");
    q55_set_times("write_only", "time.dat", NULL, NULL, &q55_fixed[3]);
    q55_read_times("write_only", "time.dat");
    q55_set_times("access_only", "time.dat", NULL, &q55_fixed[0], NULL);
    q55_read_times("access_only", "time.dat");
    q55_set_times("none", "time.dat", NULL, NULL, NULL);
    q55_set_times("y1970", "time.dat", NULL, NULL, &q55_fixed[4]);
    q55_read_times("y1970", "time.dat");
    q55_set_times("y1979", "time.dat", NULL, NULL, &q55_fixed[5]);
    q55_read_times("y1979", "time.dat");
    q55_set_times("y2107", "time.dat", NULL, NULL, &q55_fixed[6]);
    q55_read_times("y2107", "time.dat");
    file = CreateFileA(q55_at(0, "time.dat"), GENERIC_READ, Q55_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        Q55_CALL("set_on_r", SetFileTime(file, NULL, NULL, &q55_fixed[3]));
        CloseHandle(file);
    }
    Q55_CALL("set_bad", SetFileTime(Q55_BAD_HANDLE, NULL, NULL, &q55_fixed[3]));
    Q55_CALL("get_bad", GetFileTime(Q55_BAD_HANDLE, NULL, NULL, &converted));
    q55_remove("time.dat");
    q55_write_and_set("set_then_write", 1);
    q55_write_and_set("write_then_set", 0);

    /* The conversions, on fixed values only. */
    q55_time_line("fixed", "0", &q55_fixed[0]);
    q55_time_line("fixed", "1", &q55_fixed[1]);
    q55_time_line("fixed", "4", &q55_fixed[4]);
    largest.dwHighDateTime = 0x80000000UL;
    largest.dwLowDateTime = 0;
    q55_time_line("huge", "-", &largest);
    probe_zero(&converted, sizeof(converted));
    q55_arm();
    done = FileTimeToLocalFileTime(&q55_fixed[0], &converted);
    error = GetLastError();
    q55_answer("to_local", (long) done, error);
    q55_time_line("to_local", "0", &converted);
    probe_zero(&converted, sizeof(converted));
    q55_arm();
    done = LocalFileTimeToFileTime(&q55_fixed[0], &converted);
    error = GetLastError();
    q55_answer("from_local", (long) done, error);
    q55_time_line("from_local", "0", &converted);
    q55_system_to_file("ok_999", 1996, 7, 15, 13, 999);
    q55_system_to_file("ms_1000", 1996, 7, 15, 13, 1000);
    q55_system_to_file("feb30", 1996, 2, 30, 13, 0);
    q55_system_to_file("feb29_97", 1997, 2, 29, 13, 0);
    q55_system_to_file("hour24", 1996, 7, 15, 24, 0);
    q55_system_to_file("y1601", 1601, 1, 1, 0, 0);
    q55_system_to_file("y1600", 1600, 12, 31, 0, 0);
    q55_system_to_file("y30827", 30827, 12, 31, 0, 0);
    q55_dos("t0", &q55_fixed[0]);
    q55_dos("t1", &q55_fixed[1]);
    q55_dos("y1970", &q55_fixed[4]);
    q55_dos("y1979", &q55_fixed[5]);
    q55_dos("y2107", &q55_fixed[6]);
}

/* ---- info ------------------------------------------------------------------ */

static void q55_info(void)
{
    BY_HANDLE_FILE_INFORMATION first;
    BY_HANDLE_FILE_INFORMATION second;
    BY_HANDLE_FILE_INFORMATION other;
    HANDLE file;
    HANDLE again;
    HANDLE different;
    BOOL done;
    DWORD error;

    probe_phase("info");
    q55_make("info.dat", 10);
    q55_make("info2.dat", 3);
    q55_set_times("info", "info.dat", &q55_fixed[1], &q55_fixed[2], &q55_fixed[0]);
    SetFileAttributesA(q55_at(0, "info.dat"), FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_READONLY);
    file = q55_open("info", q55_at(1, "info.dat"), GENERIC_READ, Q55_SHARE_ALL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    again = q55_open("info_again", q55_at(1, "info.dat"), GENERIC_READ, Q55_SHARE_ALL,
                     OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    different = q55_open("info2", q55_at(1, "info2.dat"), GENERIC_READ, Q55_SHARE_ALL,
                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    probe_zero(&first, sizeof(first));
    probe_zero(&second, sizeof(second));
    probe_zero(&other, sizeof(other));
    q55_arm();
    done = file != INVALID_HANDLE_VALUE ? GetFileInformationByHandle(file, &first) : FALSE;
    error = GetLastError();
    if (again != INVALID_HANDLE_VALUE) {
        GetFileInformationByHandle(again, &second);
    }
    if (different != INVALID_HANDLE_VALUE) {
        GetFileInformationByHandle(different, &other);
    }
    probe_start("binfo");
    probe_u32("r", (DWORD) done);
    q55_err(error);
    probe_hex("attr", first.dwFileAttributes);
    probe_u32("links", first.nNumberOfLinks);
    probe_u32("szhi", first.nFileSizeHigh);
    probe_u32("szlo", first.nFileSizeLow);
    probe_end();
    q55_three_times("binfo", &first.ftCreationTime, &first.ftLastAccessTime,
                    &first.ftLastWriteTime);
    probe_start("bmachine");
    probe_hex("serial", first.dwVolumeSerialNumber);
    probe_hex("ihi", first.nFileIndexHigh);
    probe_hex("ilo", first.nFileIndexLow);
    probe_end();
    probe_start("bsame");
    probe_str("again_idx", first.nFileIndexHigh == second.nFileIndexHigh &&
                                   first.nFileIndexLow == second.nFileIndexLow
                               ? "same"
                               : "diff");
    probe_str("other_idx", first.nFileIndexHigh == other.nFileIndexHigh &&
                                   first.nFileIndexLow == other.nFileIndexLow
                               ? "same"
                               : "diff");
    probe_str("other_ser",
              first.dwVolumeSerialNumber == other.dwVolumeSerialNumber ? "same" : "diff");
    probe_u32("other_size", other.nFileSizeLow);
    probe_end();
    if (file != INVALID_HANDLE_VALUE) {
        Q55_CALL("type_file", GetFileType(file));
    }
    Q55_CALL("type_bad", GetFileType(Q55_BAD_HANDLE));
    Q55_CALL("info_bad", GetFileInformationByHandle(Q55_BAD_HANDLE, &other));
    q55_close(file);
    q55_close(again);
    q55_close(different);
    q55_remove("info.dat");
    q55_remove("info2.dat");
}

/* ---- delete ---------------------------------------------------------------- */

static void q55_exists(const char *label, const char *name)
{
    probe_start("exists");
    probe_str("f", label);
    probe_u32("e", q55_attributes(name) != 0xFFFFFFFF);
    probe_end();
}

static void q55_delete(void)
{
    HANDLE file;

    probe_phase("delete");
    q55_make("del.dat", 5);
    file = q55_open("del_shared", q55_at(1, "del.dat"), Q55_RW, Q55_SHARE_ALL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    Q55_CALL("del_open_shared", DeleteFileA(q55_at(1, "del.dat")));
    q55_exists("open_shared", "del.dat");
    /* Nothing is written through it: if the delete went through, its clusters are free. */
    q55_close(file);
    q55_exists("closed", "del.dat");
    q55_remove("del.dat");

    q55_make("del.dat", 5);
    file = q55_open("del_excl", q55_at(1, "del.dat"), GENERIC_READ, 0, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    Q55_CALL("del_open_excl", DeleteFileA(q55_at(1, "del.dat")));
    q55_close(file);
    q55_exists("open_excl", "del.dat");
    q55_remove("del.dat");

    q55_make("del.dat", 5);
    SetFileAttributesA(q55_at(1, "del.dat"), FILE_ATTRIBUTE_READONLY);
    Q55_CALL("del_ro", DeleteFileA(q55_at(1, "del.dat")));
    q55_exists("ro", "del.dat");
    q55_make("hid.dat", 5);
    SetFileAttributesA(q55_at(1, "hid.dat"), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
    Q55_CALL("del_hidden", DeleteFileA(q55_at(1, "hid.dat")));
    q55_exists("hidden", "hid.dat");
    q55_remove("del.dat");
    q55_remove("hid.dat");

    Q55_CALL("del_missing", DeleteFileA(q55_at(1, "nope.dat")));
    Q55_CALL("del_missing_dir", DeleteFileA(q55_at(1, "nodir\\nope.dat")));
    Q55_CALL("del_empty", DeleteFileA(""));
    CreateDirectoryA(q55_at(1, "ddir"), NULL);
    Q55_CALL("del_dir", DeleteFileA(q55_at(1, "ddir")));
    q55_exists("dir", "ddir");
    RemoveDirectoryA(q55_at(1, "ddir"));

    q55_make("w1.tmp", 1);
    q55_make("w2.tmp", 1);
    Q55_CALL("del_wildcard", DeleteFileA(q55_at(1, "w*.tmp")));
    q55_exists("w1", "w1.tmp");
    q55_exists("w2", "w2.tmp");
    q55_remove("w1.tmp");
    q55_remove("w2.tmp");

    q55_make("close.dat", 1);
    file = CreateFileA(q55_at(1, "close.dat"), GENERIC_READ, Q55_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    Q55_CALL("close1", CloseHandle(file));
    Q55_CALL("close2", CloseHandle(file));
    Q55_CALL("close_null", CloseHandle(NULL));
    Q55_CALL("close_bad", CloseHandle(Q55_BAD_HANDLE));
    q55_remove("close.dat");
}

void w95t_entry(void)
{
    BOOL made;
    DWORD error;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    probe_begin(Q55_ID);
    CreateDirectoryA(Q55_TMP, NULL);
    q55_wipe(Q55_WORK, 0);
    q55_arm();
    made = CreateDirectoryA(Q55_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", (DWORD) made);
    q55_err(error);
    probe_end();
    probe_check(made, "work directory");
    if (made) {
        q55_create();
        q55_share();
        q55_io();
        q55_lock();
        q55_attr();
        q55_times();
        q55_info();
        q55_delete();
        probe_phase("cleanup");
        q55_wipe(Q55_WORK, 0);
        probe_start("cleanup");
        probe_u32("gone", GetFileAttributesA(Q55_WORK) == 0xFFFFFFFF);
        probe_end();
        RemoveDirectoryA(Q55_TMP);
    }
    probe_finish();
}
