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
 * Files V: the quick rules on C: that Q55FILE, Q56DIR, Q69NAME and Q70FIO left
 * open, none of them needing a wait.
 *
 * A console program with no window of its own. It works only inside
 * C:\W95T\TMP\Q75, which it empties and makes first and removes last, and it
 * puts the current directory back as it found it. Every call is made with the
 * last error set to a sentinel, and a line says "err=keep" when the call left
 * it alone.
 *
 *   - dostime: DosDateTimeToFileTime on stamps that name no moment, and with
 *     bits above the low word, taken by name so that a DWORD reaches it;
 *   - cmp: CompareFileTime on equal times and on words across 0x80000000;
 *   - volinfo: GetVolumeInformationA on C: asking for one output at a time;
 *   - nul: every disposition on NUL and CREATE_NEW in five spellings, the
 *     position after writes, and the calls a device has no use for (flush,
 *     end, size, locks, times, information) on NUL and on COM1;
 *   - locks: the lock table filled until it refuses (300 locks or 5 s at
 *     most), lengths at and past 4 GiB, locks of no bytes in another handle's
 *     range, and reads and writes of no bytes there;
 *   - copyattr: what CopyFileA gives a copy of a file with each attribute;
 *   - ports: COM2-COM4, LPT2 and LPT3 looked up, found, and opened with no
 *     access and with both, then closed: nothing is read or written;
 *   - lopen: _lopen's mode 3 and share values 0x50-0x70, a read and a write
 *     through each, and what a second open then gets;
 *   - devfind: FindNextFileA and FindClose after a search for a device;
 *   - fullpath: GetFullPathNameA of names 256 to 284 characters long, as one
 *     name, as several, and as a whole path;
 *   - devopen: NUL, COM1 and AUX opened to read, to write and both, LPT1 and
 *     PRN to read only, bare, with ':' and below a directory;
 *   - ofstruct: OpenFile's six usual styles over an OFSTRUCT filled with 0x00
 *     and with 0xCC first, every field printed;
 *   - tempname: GetTempFileNameA choosing its own number, twice with the
 *     first file kept and once 100 ms after both are gone;
 *   - nobuf: FILE_FLAG_NO_BUFFERING writes and reads at odd offsets and sizes;
 *   - dupmore: DuplicateHandle asking more access than its source has;
 *   - con: in a child (this program with /q75con), so that a console read
 *     that never ends cannot hold the probe: AllocConsole while attached,
 *     FreeConsole, "CON" with no console, AllocConsole again, then "CON" in
 *     five spellings opened three ways, each with GetFileType,
 *     GetConsoleMode, a ReadFile with its input queued first and on a thread
 *     of its own, and a WriteFile; the dispositions; FreeConsole. Only a
 *     handle GetConsoleMode takes is read: one it refuses, such as "CON.TXT"
 *     opened for reading, is the character device's, and a read there waits
 *     for the keyboard, which queued records never reach. While it waits,
 *     the process's next console call waits too, and TerminateProcess
 *     returns neither for it nor for a parent caught ending it.
 *
 * Paths inside the work directory are printed with it written "@".
 * Machine-dependent values (the temporary numbers and the tick count) are
 * printed on lines of their own. With /q75time each phase also prints the
 * milliseconds since the start, on a line of its own.
 */

#include "PROBE.H"

#define Q75_ID "Q75FIO2"
#define Q75_TMP "C:\\W95T\\TMP"
#define Q75_WORK "C:\\W95T\\TMP\\Q75"
#define Q75_SENTINEL 0xDEADUL
#define Q75_FILL 0xEEEEEEEEUL
#define Q75_RW (GENERIC_READ | GENERIC_WRITE)
#define Q75_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q75_CON "/q75con"
#define Q75_TIME "/q75time"
#define Q75_LOCK_CAP 300
#define Q75_LOCK_MS 5000
#define Q75_CHILD_MS 15000
#define Q75_READ_MS 1500
#define Q75_LONG 600
#define Q75_CODE 0x75000000UL

/* DOS packs a date and a time into a word each; the seconds go in 2 s units. */
#define Q75_DATE(year, month, day)                                                                 \
    ((((DWORD) (year) - 1980) << 9) | ((DWORD) (month) << 5) | (DWORD) (day))
#define Q75_CLOCK(hour, minute, units) (((DWORD) (hour) << 11) | ((DWORD) (minute) << 5) | (units))

typedef BOOL(WINAPI *Q75DosToFile)(DWORD date, DWORD clock, FILETIME *out);

typedef struct Q75Read
{
    HANDLE file;
    BOOL done;
    DWORD got;
    DWORD error;
} Q75Read;

static char q75_paths[3][MAX_PATH];
static char q75_long[Q75_LONG];
static char q75_text[Q75_LONG];
static char q75_want[Q75_LONG];
static char q75_field[32];
static char q75_label[32];
static char q75_original[MAX_PATH];
static BYTE q75_data[4096];
static DWORD q75_started;
static int q75_timed;
static HANDLE q75_conin = INVALID_HANDLE_VALUE;
static Q75Read q75_reading;
static BYTE q75_con_bytes[16];
static int q75_blocked;

/* 1996-07-15 13:45:27.1234567 UTC, Q55FILE's first time. */
static const FILETIME q75_fixed = {0xE156CC07UL, 0x01BB7253UL};

static const char *const q75_forms[5] = {"bare", "txt", "colon", "dir", "dot"};
static const char *const q75_accesses[3] = {"r", "w", "rw"};
static const DWORD q75_access_values[3] = {GENERIC_READ, GENERIC_WRITE, Q75_RW};

/* ---- helpers --------------------------------------------------------------- */

/* Three buffers, so that a call taking two paths can name both. */
static const char *q75_at(DWORD slot, const char *name)
{
    lstrcpyA(q75_paths[slot], Q75_WORK "\\");
    lstrcatA(q75_paths[slot], name);
    return q75_paths[slot];
}

static void q75_arm(void)
{
    SetLastError(Q75_SENTINEL);
}

static void q75_err_as(const char *key, DWORD error)
{
    if (error == Q75_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* The answer of the call passed as the argument, and the last error it left;
 * the caller arms the sentinel before. */
static void q75_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q75_err_as("err", error);
    probe_end();
}

static void q75_phase(const char *name)
{
    DWORD now = GetTickCount();

    probe_phase(name);
    if (q75_timed) {
        probe_start("tick");
        probe_str("p", name);
        probe_u32("ms", now - q75_started);
        probe_end();
    }
}

/* Two labels joined, for the cases a loop makes. */
static const char *q75_join(const char *one, const char *two)
{
    lstrcpyA(q75_label, one);
    lstrcatA(q75_label, two);
    return q75_label;
}

/* Up to twelve bytes as hex digits, so that a value fits one field. */
static const char *q75_hex(const BYTE *bytes, DWORD count)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;
    DWORD used = 0;

    for (index = 0; index < count && index < 12; index++) {
        q75_field[used++] = table[bytes[index] >> 4];
        q75_field[used++] = table[bytes[index] & 0xF];
    }
    if (used == 0) {
        q75_field[used++] = '-';
    }
    q75_field[used] = '\0';
    return q75_field;
}

static char q75_upper(char value)
{
    return value >= 'a' && value <= 'z' ? (char) (value - 'a' + 'A') : value;
}

/* A path in q75_text with the work directory (in any case) written "@". */
static DWORD q75_subst(const char *path)
{
    static const char work[] = Q75_WORK;
    DWORD used = 0;
    DWORD index = 0;

    while (work[index] != '\0' && q75_upper(path[index]) == work[index]) {
        index++;
    }
    if (work[index] == '\0' && (path[index] == '\\' || path[index] == '\0')) {
        q75_text[used++] = '@';
    } else {
        index = 0;
    }
    while (path[index] != '\0' && used + 1 < Q75_LONG) {
        q75_text[used++] = path[index++];
    }
    q75_text[used] = '\0';
    return used;
}

/* A path after q75_subst on a line of its own: its first 48 characters and
 * its length. */
static void q75_path_line(const char *label, const char *path)
{
    char chunk[25];
    DWORD length = q75_subst(path);
    DWORD index;

    for (index = 0; index < 24 && 24 + index < length; index++) {
        chunk[index] = q75_text[24 + index];
    }
    chunk[index] = '\0';
    probe_start("path");
    probe_str("c", label);
    probe_u32("len", length);
    probe_str("p1", length != 0 ? q75_text : "-");
    probe_str("p2", chunk[0] != '\0' ? chunk : "-");
    probe_end();
}

/* A file of @p count bytes "ABC...", made whole and closed. */
static void q75_make(const char *name, DWORD count)
{
    HANDLE file;
    DWORD index;
    DWORD written = 0;

    SetFileAttributesA(q75_at(0, name), FILE_ATTRIBUTE_NORMAL);
    file =
        CreateFileA(q75_at(0, name), Q75_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    for (index = 0; index < count && index < 64; index++) {
        q75_data[index] = (BYTE) ('A' + index % 26);
    }
    if (count != 0) {
        WriteFile(file, q75_data, count < 64 ? count : 64, &written, NULL);
    }
    CloseHandle(file);
}

static void q75_remove(const char *name)
{
    SetFileAttributesA(q75_at(0, name), FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(q75_at(0, name));
}

static DWORD q75_size_of(const char *name)
{
    HANDLE file;
    DWORD size;

    file = CreateFileA(q75_at(0, name), GENERIC_READ, Q75_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0xFFFFFFFF;
    }
    size = GetFileSize(file, NULL);
    CloseHandle(file);
    return size;
}

static void q75_exists(const char *label, const char *name)
{
    DWORD attributes = GetFileAttributesA(q75_at(0, name));
    DWORD size = attributes != 0xFFFFFFFF ? q75_size_of(name) : 0;

    probe_start("exists");
    probe_str("f", label);
    probe_u32("e", attributes != 0xFFFFFFFF);
    if (attributes != 0xFFFFFFFF) {
        probe_hex("a", attributes);
        probe_s32("size", (long) size);
    }
    probe_end();
}

static HANDLE q75_open(const char *label, const char *path, DWORD access, DWORD share,
                       DWORD disposition, DWORD flags)
{
    HANDLE file;
    DWORD error;

    q75_arm();
    file = CreateFileA(path, access, share, NULL, disposition, flags, NULL);
    error = GetLastError();
    probe_start("open");
    probe_str("f", label);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q75_err_as("err", error);
    probe_end();
    return file;
}

static void q75_read(const char *label, HANDLE file, BYTE *into, DWORD count)
{
    DWORD got = 0xFFFF;
    DWORD error;
    DWORD position;
    BOOL done;

    probe_zero(into, count < 16 ? 16 : count);
    q75_arm();
    done = ReadFile(file, into, count, &got, NULL);
    error = GetLastError();
    position = SetFilePointer(file, 0, NULL, FILE_CURRENT);
    probe_start("read");
    probe_str("f", label);
    probe_u32("ok", done != 0);
    probe_u32("n", got);
    q75_err_as("err", error);
    probe_s32("pos", (long) position);
    probe_str("b", q75_hex(into, got <= count && got < 4 ? got : (got <= count ? 4 : 0)));
    probe_end();
}

static void q75_write(const char *label, HANDLE file, const void *bytes, DWORD count)
{
    DWORD written = 0xFFFF;
    DWORD error;
    DWORD position;
    DWORD size;
    BOOL done;

    q75_arm();
    done = WriteFile(file, bytes, count, &written, NULL);
    error = GetLastError();
    position = SetFilePointer(file, 0, NULL, FILE_CURRENT);
    size = GetFileSize(file, NULL);
    probe_start("write");
    probe_str("f", label);
    probe_u32("ok", done != 0);
    probe_u32("n", written);
    q75_err_as("err", error);
    probe_s32("pos", (long) position);
    probe_s32("size", (long) size);
    probe_end();
}

/* Removes everything under @p directory, then the directory itself. */
static void q75_wipe(const char *directory, DWORD depth)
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
                q75_wipe(child, depth + 1);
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

/* "CON", "CON.txt", "CON:", the work directory's "CON", "CON." */
static void q75_device_name(char *out, const char *device, DWORD form)
{
    out[0] = '\0';
    if (form == 3) {
        lstrcpyA(out, Q75_WORK "\\");
    }
    lstrcatA(out, device);
    if (form == 1) {
        lstrcatA(out, ".txt");
    } else if (form == 2) {
        lstrcatA(out, ":");
    } else if (form == 4) {
        lstrcatA(out, ".");
    }
}

/* 'o' opened, 's' sharing violation, 'a' access denied, 'e' anything else. */
static char q75_outcome(BOOL opened, DWORD error)
{
    if (opened) {
        return 'o';
    }
    if (error == ERROR_SHARING_VIOLATION) {
        return 's';
    }
    return error == ERROR_ACCESS_DENIED ? 'a' : 'e';
}

/* ---- dostime --------------------------------------------------------------- */

static void q75_dos(Q75DosToFile call, const char *label, DWORD date, DWORD clock)
{
    FILETIME out;
    BOOL done;
    DWORD error;

    out.dwLowDateTime = Q75_FILL;
    out.dwHighDateTime = Q75_FILL;
    q75_arm();
    done = call(date, clock, &out);
    error = GetLastError();
    probe_start("dos");
    probe_str("c", label);
    probe_u32("r", done != 0);
    q75_err_as("err", error);
    probe_hex("hi", out.dwHighDateTime);
    probe_hex("lo", out.dwLowDateTime);
    probe_end();
}

static void q75_dostime(void)
{
    /* By name, so that bits above a date's or a time's low word reach the call. */
    Q75DosToFile call =
        (Q75DosToFile) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "DosDateTimeToFileTime");
    DWORD date = Q75_DATE(1996, 7, 15);
    DWORD clock = Q75_CLOCK(13, 45, 13);

    q75_phase("dostime");
    if (call == NULL) {
        probe_start("miss");
        probe_str("f", "DosDateTimeToFileTime");
        probe_end();
        return;
    }
    q75_dos(call, "ok", date, clock);
    q75_dos(call, "zero", 0, 0);
    q75_dos(call, "month0", Q75_DATE(1996, 0, 15), clock);
    q75_dos(call, "month13", Q75_DATE(1996, 13, 15), clock);
    q75_dos(call, "day0", Q75_DATE(1996, 7, 0), clock);
    q75_dos(call, "apr31", Q75_DATE(1996, 4, 31), clock);
    q75_dos(call, "feb29_96", Q75_DATE(1996, 2, 29), clock);
    q75_dos(call, "feb30_96", Q75_DATE(1996, 2, 30), clock);
    q75_dos(call, "feb29_97", Q75_DATE(1997, 2, 29), clock);
    q75_dos(call, "minute59", date, Q75_CLOCK(13, 59, 0));
    q75_dos(call, "minute60", date, Q75_CLOCK(13, 60, 0));
    q75_dos(call, "minute61", date, Q75_CLOCK(13, 61, 0));
    q75_dos(call, "hour23", date, Q75_CLOCK(23, 59, 29));
    q75_dos(call, "hour24", date, Q75_CLOCK(24, 0, 0));
    q75_dos(call, "hour31", date, Q75_CLOCK(31, 59, 29));
    q75_dos(call, "units29", date, Q75_CLOCK(13, 45, 29));
    q75_dos(call, "units30", date, Q75_CLOCK(13, 45, 30));
    q75_dos(call, "units31", date, Q75_CLOCK(13, 45, 31));
    q75_dos(call, "y2107", Q75_DATE(2107, 12, 31), Q75_CLOCK(23, 59, 29));
    /* Year 128 of the count needs a bit past the date's word. */
    q75_dos(call, "y2108", Q75_DATE(2108, 1, 1), 0);
    q75_dos(call, "date_hi", 0x10000UL | date, clock);
    q75_dos(call, "clock_hi", date, 0x10000UL | clock);
}

/* ---- cmp ------------------------------------------------------------------- */

static void q75_compare(const char *label, DWORD high1, DWORD low1, DWORD high2, DWORD low2)
{
    FILETIME one;
    FILETIME two;

    one.dwHighDateTime = high1;
    one.dwLowDateTime = low1;
    two.dwHighDateTime = high2;
    two.dwLowDateTime = low2;
    q75_arm();
    q75_answer(label, CompareFileTime(&one, &two));
}

static void q75_cmp(void)
{
    q75_phase("cmp");
    q75_compare("equal", 0x01BB7253UL, 0xE156CC07UL, 0x01BB7253UL, 0xE156CC07UL);
    q75_compare("zero", 0, 0, 0, 0);
    q75_compare("low_less", 1, 1, 1, 2);
    q75_compare("high_less", 1, 0xFFFFFFFFUL, 2, 0);
    q75_compare("high_cross", 0x7FFFFFFFUL, 0, 0x80000000UL, 0);
    q75_compare("high_cross_rev", 0x80000000UL, 0, 0x7FFFFFFFUL, 0);
    q75_compare("high_top", 0xFFFFFFFFUL, 0, 0, 0);
    q75_compare("high_top_rev", 0, 0, 0xFFFFFFFFUL, 0);
    q75_compare("low_cross", 5, 0x7FFFFFFFUL, 5, 0x80000000UL);
    q75_compare("low_cross_rev", 5, 0x80000000UL, 5, 0x7FFFFFFFUL);
    q75_compare("low_top", 5, 0xFFFFFFFFUL, 5, 0);
}

/* ---- volinfo --------------------------------------------------------------- */

#define Q75_V_NAME 0x01
#define Q75_V_SERIAL 0x02
#define Q75_V_MAX 0x04
#define Q75_V_FLAGS 0x08
#define Q75_V_FS 0x10

static void q75_volume(const char *label, DWORD asked)
{
    char name[32];
    char system[32];
    DWORD serial = Q75_FILL;
    DWORD longest = Q75_FILL;
    DWORD flags = Q75_FILL;
    BOOL done;
    DWORD error;

    lstrcpyA(name, "#");
    lstrcpyA(system, "#");
    q75_arm();
    done = GetVolumeInformationA(
        "C:\\", (asked & Q75_V_NAME) != 0 ? name : NULL,
        (asked & Q75_V_NAME) != 0 ? sizeof(name) : 0, (asked & Q75_V_SERIAL) != 0 ? &serial : NULL,
        (asked & Q75_V_MAX) != 0 ? &longest : NULL, (asked & Q75_V_FLAGS) != 0 ? &flags : NULL,
        (asked & Q75_V_FS) != 0 ? system : NULL, (asked & Q75_V_FS) != 0 ? sizeof(system) : 0);
    error = GetLastError();
    probe_start("vol");
    probe_str("c", label);
    probe_u32("r", done != 0);
    q75_err_as("err", error);
    probe_str("name", (asked & Q75_V_NAME) == 0 ? "x" : (name[0] != '\0' ? name : "-"));
    probe_str("ser", (asked & Q75_V_SERIAL) == 0 ? "x" : (serial == Q75_FILL ? "keep" : "new"));
    if ((asked & Q75_V_MAX) != 0) {
        probe_u32("max", longest);
    } else {
        probe_str("max", "x");
    }
    if ((asked & Q75_V_FLAGS) != 0) {
        probe_hex("flags", flags);
    } else {
        probe_str("flags", "x");
    }
    probe_str("fs", (asked & Q75_V_FS) == 0 ? "x" : (system[0] != '\0' ? system : "-"));
    probe_end();
}

static void q75_volinfo(void)
{
    q75_phase("volinfo");
    q75_volume("fs_only", Q75_V_FS);
    q75_volume("serial_only", Q75_V_SERIAL);
    q75_volume("none", 0);
    q75_volume("max_flags", Q75_V_MAX | Q75_V_FLAGS);
    q75_volume("name_only", Q75_V_NAME);
    q75_volume("all", Q75_V_NAME | Q75_V_SERIAL | Q75_V_MAX | Q75_V_FLAGS | Q75_V_FS);
}

/* ---- nul ------------------------------------------------------------------- */

static void q75_create_device(const char *label, const char *name, DWORD access, DWORD disposition)
{
    HANDLE file;
    DWORD error;
    DWORD type = 0;

    q75_arm();
    file = CreateFileA(name, access, Q75_SHARE_ALL, NULL, disposition, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        type = GetFileType(file);
        CloseHandle(file);
    }
    probe_start("mk");
    probe_str("c", label);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q75_err_as("err", error);
    probe_u32("ty", type);
    probe_end();
}

static void q75_position(const char *label, HANDLE file)
{
    DWORD position = SetFilePointer(file, 0, NULL, FILE_CURRENT);

    probe_start("pos");
    probe_str("f", label);
    probe_s32("p", (long) position);
    probe_end();
}

static void q75_device_op(const char *device, const char *op, long result)
{
    DWORD error = GetLastError();

    probe_start("dop");
    probe_str("d", device);
    probe_str("op", op);
    probe_s32("r", result);
    q75_err_as("err", error);
    probe_end();
}

/* The calls a file answers and a character device has no use for. */
static void q75_device_ops(const char *device, HANDLE file)
{
    FILETIME created;
    FILETIME accessed;
    FILETIME written;
    BY_HANDLE_FILE_INFORMATION info;

    q75_arm();
    q75_device_op(device, "flush", (long) FlushFileBuffers(file));
    q75_arm();
    q75_device_op(device, "end", (long) SetEndOfFile(file));
    q75_arm();
    q75_device_op(device, "size", (long) GetFileSize(file, NULL));
    q75_arm();
    q75_device_op(device, "lock", (long) LockFile(file, 0, 0, 1, 0));
    q75_arm();
    q75_device_op(device, "unlock", (long) UnlockFile(file, 0, 0, 1, 0));
    q75_arm();
    q75_device_op(device, "gettime", (long) GetFileTime(file, &created, &accessed, &written));
    q75_arm();
    q75_device_op(device, "settime", (long) SetFileTime(file, NULL, NULL, &q75_fixed));
    q75_arm();
    q75_device_op(device, "info", (long) GetFileInformationByHandle(file, &info));
    q75_arm();
    q75_device_op(device, "type", (long) GetFileType(file));
}

static void q75_nul(void)
{
    WIN32_FIND_DATAA found;
    HANDLE file;
    HANDLE find;
    DWORD form;
    DWORD count = 0;
    DWORD error;

    q75_phase("nul");
    /* A spelling that is not the device makes its file here, and is wiped. */
    SetCurrentDirectoryA(Q75_WORK);
    for (form = 0; form < 5; form++) {
        q75_device_name(q75_long, "NUL", form);
        q75_create_device(q75_join("new_", q75_forms[form]), q75_long, Q75_RW, CREATE_NEW);
    }
    q75_create_device("new_r", "NUL", GENERIC_READ, CREATE_NEW);
    q75_create_device("new_none", "NUL", 0, CREATE_NEW);
    q75_create_device("always", "NUL", Q75_RW, CREATE_ALWAYS);
    q75_create_device("existing", "NUL", Q75_RW, OPEN_EXISTING);
    q75_create_device("open_always", "NUL", Q75_RW, OPEN_ALWAYS);
    q75_create_device("truncate", "NUL", Q75_RW, TRUNCATE_EXISTING);

    file = q75_open("nul_rw", "NUL", Q75_RW, Q75_SHARE_ALL, OPEN_EXISTING, 0);
    if (file != INVALID_HANDLE_VALUE) {
        q75_position("nul_start", file);
        q75_write("nul_w5", file, "abcde", 5);
        q75_write("nul_w3", file, "xyz", 3);
        q75_arm();
        q75_answer("nul_seek10", (long) SetFilePointer(file, 10, NULL, FILE_BEGIN));
        q75_write("nul_w2", file, "zz", 2);
        q75_read("nul_r4", file, q75_data, 4);
        q75_arm();
        q75_answer("nul_seek_end", (long) SetFilePointer(file, 0, NULL, FILE_END));
        q75_device_ops("nul", file);
        CloseHandle(file);
    }
    q75_arm();
    file = CreateFileA("COM1", Q75_RW, 0, NULL, OPEN_EXISTING, 0, NULL);
    error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        q75_device_ops("com1", file);
        CloseHandle(file);
    } else {
        probe_start("dop");
        probe_str("d", "com1");
        probe_str("op", "open");
        probe_s32("r", 0);
        q75_err_as("err", error);
        probe_end();
    }
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(Q75_WORK "\\*.*", &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (lstrcmpA(found.cFileName, ".") != 0 && lstrcmpA(found.cFileName, "..") != 0) {
                count++;
                probe_start("nulmade");
                probe_str("n", found.cFileName);
                probe_end();
            }
            probe_zero(&found, sizeof(found));
        } while (count < 8 && FindNextFileA(find, &found));
        FindClose(find);
    }
    probe_start("nulfound");
    probe_u32("n", count);
    probe_end();
    SetCurrentDirectoryA(q75_original[0] != '\0' ? q75_original : "C:\\");
}

/* ---- locks ----------------------------------------------------------------- */

static HANDLE q75_lock_handle(void)
{
    return CreateFileA(q75_at(1, "lk.dat"), Q75_RW, Q75_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
}

static void q75_lock_fill(HANDLE file)
{
    DWORD count = 0;
    DWORD unlocked = 0;
    DWORD error = Q75_SENTINEL;
    DWORD start = GetTickCount();
    DWORD index;
    BOOL done = TRUE;
    const char *stop;

    while (count < Q75_LOCK_CAP && GetTickCount() - start < Q75_LOCK_MS) {
        q75_arm();
        done = LockFile(file, 1000 + count * 2, 0, 1, 0);
        error = GetLastError();
        if (!done) {
            break;
        }
        count++;
    }
    stop = !done ? "refused" : (count >= Q75_LOCK_CAP ? "cap" : "time");
    for (index = 0; index < count; index++) {
        if (UnlockFile(file, 1000 + index * 2, 0, 1, 0)) {
            unlocked++;
        }
    }
    probe_start("fill");
    probe_u32("n", count);
    probe_str("stop", stop);
    if (!done) {
        q75_err_as("err", error);
    }
    probe_u32("unlocked", unlocked);
    probe_end();
}

static void q75_locks(void)
{
    HANDLE first;
    HANDLE second;

    q75_phase("locks");
    q75_make("lk.dat", 64);
    first = q75_lock_handle();
    second = q75_lock_handle();
    if (first == INVALID_HANDLE_VALUE || second == INVALID_HANDLE_VALUE) {
        probe_start("lk");
        probe_u32("open", 0);
        probe_end();
        if (first != INVALID_HANDLE_VALUE) {
            CloseHandle(first);
        }
        if (second != INVALID_HANDLE_VALUE) {
            CloseHandle(second);
        }
        q75_remove("lk.dat");
        return;
    }
    q75_lock_fill(first);
    /* What one handle could take after the table filled, once it is empty again. */
    q75_arm();
    q75_answer("after_fill", (long) LockFile(first, 900, 0, 1, 0));
    q75_arm();
    q75_answer("after_fill_un", (long) UnlockFile(first, 900, 0, 1, 0));

    q75_arm();
    q75_answer("len_hi1", (long) LockFile(first, 0, 0, 10, 1));
    q75_arm();
    q75_answer("len_hi1_un", (long) UnlockFile(first, 0, 0, 10, 1));
    q75_arm();
    q75_answer("len_max", (long) LockFile(first, 0, 0, 0xFFFFFFFFUL, 0));
    q75_arm();
    q75_answer("len_max_un", (long) UnlockFile(first, 0, 0, 0xFFFFFFFFUL, 0));
    q75_arm();
    q75_answer("len_wrap", (long) LockFile(first, 100, 0, 0xFFFFFFFFUL, 0));
    q75_arm();
    q75_answer("len_wrap_un", (long) UnlockFile(first, 100, 0, 0xFFFFFFFFUL, 0));
    /* Whatever those left locked goes with the handle. */
    CloseHandle(first);
    first = q75_lock_handle();
    if (first == INVALID_HANDLE_VALUE) {
        CloseHandle(second);
        q75_remove("lk.dat");
        return;
    }

    q75_arm();
    q75_answer("lock_10_10", (long) LockFile(first, 10, 0, 10, 0));
    q75_arm();
    q75_answer("zero_other", (long) LockFile(second, 12, 0, 0, 0));
    q75_arm();
    q75_answer("zero_other_un", (long) UnlockFile(second, 12, 0, 0, 0));
    q75_arm();
    q75_answer("zero_edge", (long) LockFile(second, 10, 0, 0, 0));
    q75_arm();
    q75_answer("zero_edge_un", (long) UnlockFile(second, 10, 0, 0, 0));
    q75_arm();
    q75_answer("zero_own", (long) LockFile(first, 12, 0, 0, 0));
    q75_arm();
    q75_answer("zero_own_un", (long) UnlockFile(first, 12, 0, 0, 0));
    SetFilePointer(second, 12, NULL, FILE_BEGIN);
    q75_read("rd0_locked", second, q75_data, 0);
    SetFilePointer(second, 12, NULL, FILE_BEGIN);
    q75_write("wr0_locked", second, "", 0);
    SetFilePointer(second, 12, NULL, FILE_BEGIN);
    q75_read("rd1_locked", second, q75_data, 1);
    SetFilePointer(second, 12, NULL, FILE_BEGIN);
    q75_write("wr1_locked", second, "z", 1);
    SetFilePointer(second, 20, NULL, FILE_BEGIN);
    q75_read("rd0_after", second, q75_data, 0);
    q75_arm();
    q75_answer("unlock_10_10", (long) UnlockFile(first, 10, 0, 10, 0));
    CloseHandle(first);
    CloseHandle(second);
    q75_remove("lk.dat");
}

/* ---- copyattr -------------------------------------------------------------- */

static void q75_copy_case(const char *label, DWORD attributes)
{
    DWORD before;
    DWORD after;
    DWORD copy;
    DWORD error;
    BOOL done;

    q75_make("ca.dat", 5);
    SetFileAttributesA(q75_at(0, "ca.dat"), attributes);
    before = GetFileAttributesA(q75_at(0, "ca.dat"));
    q75_remove("cb.dat");
    q75_arm();
    done = CopyFileA(q75_at(1, "ca.dat"), q75_at(2, "cb.dat"), FALSE);
    error = GetLastError();
    copy = GetFileAttributesA(q75_at(0, "cb.dat"));
    after = GetFileAttributesA(q75_at(0, "ca.dat"));
    probe_start("cpa");
    probe_str("c", label);
    probe_hex("src", before);
    probe_u32("r", done != 0);
    q75_err_as("err", error);
    probe_hex("dst", copy);
    probe_hex("after", after);
    probe_end();
    q75_remove("ca.dat");
    q75_remove("cb.dat");
}

static void q75_copyattr(void)
{
    q75_phase("copyattr");
    q75_copy_case("normal", FILE_ATTRIBUTE_NORMAL);
    q75_copy_case("archive", FILE_ATTRIBUTE_ARCHIVE);
    q75_copy_case("ro", FILE_ATTRIBUTE_READONLY);
    q75_copy_case("hidden", FILE_ATTRIBUTE_HIDDEN);
    q75_copy_case("system", FILE_ATTRIBUTE_SYSTEM);
    q75_copy_case("ro_hid_sys",
                  FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
}

/* ---- ports ----------------------------------------------------------------- */

static void q75_port(const char *name)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    HANDLE file;
    DWORD attributes;
    DWORD attribute_error;
    DWORD find_error;
    DWORD none_error;
    DWORD both_error;
    BOOL none_ok;
    BOOL both_ok;

    q75_arm();
    attributes = GetFileAttributesA(name);
    attribute_error = GetLastError();
    probe_zero(&found, sizeof(found));
    q75_arm();
    find = FindFirstFileA(name, &found);
    find_error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    q75_arm();
    file = CreateFileA(name, 0, Q75_SHARE_ALL, NULL, OPEN_EXISTING, 0, NULL);
    none_error = GetLastError();
    none_ok = file != INVALID_HANDLE_VALUE;
    if (none_ok) {
        CloseHandle(file);
    }
    q75_arm();
    file = CreateFileA(name, Q75_RW, 0, NULL, OPEN_EXISTING, 0, NULL);
    both_error = GetLastError();
    both_ok = file != INVALID_HANDLE_VALUE;
    if (both_ok) {
        CloseHandle(file);
    }
    probe_start("port");
    probe_str("d", name);
    probe_hex("a", attributes);
    q75_err_as("ae", attribute_error);
    probe_u32("fo", find != INVALID_HANDLE_VALUE);
    q75_err_as("fe", find_error);
    probe_u32("co", none_ok != 0);
    q75_err_as("ce", none_error);
    probe_u32("rw", both_ok != 0);
    q75_err_as("rwe", both_error);
    probe_end();
    if (find != INVALID_HANDLE_VALUE) {
        probe_start("portn");
        probe_str("d", name);
        probe_str("n", found.cFileName[0] != '\0' ? found.cFileName : "-");
        probe_hex("a", found.dwFileAttributes);
        probe_u32("sz", found.nFileSizeLow);
        probe_end();
    }
}

static void q75_ports(void)
{
    q75_phase("ports");
    q75_port("COM2");
    q75_port("COM3");
    q75_port("COM4");
    q75_port("LPT2");
    q75_port("LPT3");
}

/* ---- lopen ----------------------------------------------------------------- */

static const int q75_lopen_modes[7] = {
    3, 3 | 0x50, 3 | 0x60, 3 | 0x70, OF_READWRITE | 0x50, OF_READWRITE | 0x60, OF_READWRITE | 0x70,
};
static const char *const q75_lopen_names[7] = {
    "m3", "m3s50", "m3s60", "m3s70", "rws50", "rws60", "rws70",
};

/*
 * One line per mode: the open, a read of 2 and a write of 2 through it, and
 * in "got" what a second open gets while it is held: CreateFileA sharing all
 * to read, to write and both, then _lopen OF_READ.
 */
static void q75_lopen_case(DWORD index)
{
    const char *path = q75_at(1, "lo.dat");
    char got[8];
    BYTE two[4];
    HFILE file;
    HFILE again;
    HANDLE other;
    DWORD used = 0;
    DWORD error;
    DWORD read_error = Q75_SENTINEL;
    DWORD write_error = Q75_SENTINEL;
    DWORD access;
    UINT taken = 0xFFFF;
    UINT put = 0xFFFF;
    DWORD size;

    q75_make("lo.dat", 10);
    q75_arm();
    file = _lopen(path, q75_lopen_modes[index]);
    error = GetLastError();
    if (file != HFILE_ERROR) {
        q75_arm();
        taken = _lread(file, two, 2);
        read_error = GetLastError();
        _llseek(file, 0, 0);
        q75_arm();
        put = _lwrite(file, "zz", 2);
        write_error = GetLastError();
        for (access = 0; access < 3; access++) {
            q75_arm();
            other = CreateFileA(path, q75_access_values[access], Q75_SHARE_ALL, NULL, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, NULL);
            got[used++] = q75_outcome(other != INVALID_HANDLE_VALUE, GetLastError());
            if (other != INVALID_HANDLE_VALUE) {
                CloseHandle(other);
            }
        }
        q75_arm();
        again = _lopen(path, OF_READ);
        got[used++] = q75_outcome(again != HFILE_ERROR, GetLastError());
        if (again != HFILE_ERROR) {
            _lclose(again);
        }
        _lclose(file);
    }
    got[used] = '\0';
    size = q75_size_of("lo.dat");
    probe_start("lop");
    probe_str("m", q75_lopen_names[index]);
    probe_u32("ok", file != HFILE_ERROR);
    q75_err_as("err", error);
    probe_s32("rd", (long) taken);
    q75_err_as("re", read_error);
    probe_s32("wr", (long) put);
    q75_err_as("we", write_error);
    probe_str("got", used != 0 ? got : "-");
    probe_s32("size", (long) size);
    probe_end();
    q75_remove("lo.dat");
}

static void q75_lopen(void)
{
    DWORD index;

    q75_phase("lopen");
    for (index = 0; index < 7; index++) {
        q75_lopen_case(index);
    }
}

/* ---- devfind --------------------------------------------------------------- */

static void q75_devfind_case(const char *device)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    char name[16];
    DWORD find_error;
    DWORD next_error = Q75_SENTINEL;
    DWORD close_error = Q75_SENTINEL;
    DWORD index;
    BOOL more = FALSE;
    BOOL closed = FALSE;

    name[0] = '\0';
    probe_zero(&found, sizeof(found));
    q75_arm();
    find = FindFirstFileA(device, &found);
    find_error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        for (index = 0; index < 15 && found.cFileName[index] != '\0'; index++) {
            name[index] = found.cFileName[index];
        }
        name[index] = '\0';
        probe_zero(&found, sizeof(found));
        q75_arm();
        more = FindNextFileA(find, &found);
        next_error = GetLastError();
        q75_arm();
        closed = FindClose(find);
        close_error = GetLastError();
    }
    probe_start("dvf");
    probe_str("d", device);
    probe_u32("fo", find != INVALID_HANDLE_VALUE);
    q75_err_as("fe", find_error);
    probe_str("n", name[0] != '\0' ? name : "-");
    probe_u32("nx", more != 0);
    q75_err_as("ne", next_error);
    probe_u32("fc", closed != 0);
    q75_err_as("ce", close_error);
    probe_end();
}

static void q75_devfind(void)
{
    q75_phase("devfind");
    q75_devfind_case("NUL");
    q75_devfind_case("CON");
    q75_devfind_case("COM1");
    q75_devfind_case("LPT1");
    q75_devfind_case("AUX");
    q75_devfind_case("PRN");
}

/* ---- fullpath -------------------------------------------------------------- */

static const DWORD q75_full_lengths[8] = {256, 257, 259, 260, 261, 270, 283, 284};

/* @p prefix, then @p letter up to @p length characters, in names of at most
 * @p part characters each. */
static void q75_build(const char *prefix, DWORD length, DWORD part, char letter)
{
    DWORD used;
    DWORD run = 0;

    lstrcpyA(q75_long, prefix);
    used = (DWORD) lstrlenA(q75_long);
    while (used < length && used + 1 < Q75_LONG) {
        if (run == part && used + 1 < length) {
            q75_long[used++] = '\\';
            run = 0;
        } else {
            q75_long[used++] = letter;
            run++;
        }
    }
    q75_long[used] = '\0';
}

static int q75_same(const char *one, const char *two)
{
    DWORD index = 0;

    while (one[index] != '\0' && one[index] == two[index]) {
        index++;
    }
    return one[index] == two[index];
}

static void q75_full_case(const char *shape, DWORD length, const char *prefix, DWORD part)
{
    char *file_part = NULL;
    DWORD answer;
    DWORD error;
    int same;

    q75_build(prefix, length, part, prefix[0] != '\0' ? 'a' : (part < 200 ? 'h' : 'g'));
    if (prefix[0] != '\0') {
        lstrcpyA(q75_want, q75_long);
    } else {
        lstrcpyA(q75_want, Q75_WORK "\\");
        lstrcatA(q75_want, q75_long);
    }
    q75_text[0] = '\0';
    q75_arm();
    answer = GetFullPathNameA(q75_long, Q75_LONG, q75_text, &file_part);
    error = GetLastError();
    same = answer != 0 && answer < Q75_LONG && q75_same(q75_text, q75_want);
    probe_start("gfp");
    probe_str("s", shape);
    probe_u32("len", (DWORD) lstrlenA(q75_long));
    probe_u32("r", answer);
    q75_err_as("err", error);
    probe_u32("same", same != 0);
    probe_end();
}

static void q75_fullpath(void)
{
    DWORD index;

    q75_phase("fullpath");
    SetCurrentDirectoryA(Q75_WORK);
    for (index = 0; index < 8; index++) {
        q75_full_case("one", q75_full_lengths[index], "", Q75_LONG);
        q75_full_case("split", q75_full_lengths[index], "", 100);
        q75_full_case("whole", q75_full_lengths[index], Q75_WORK "\\", 100);
    }
    SetCurrentDirectoryA(q75_original[0] != '\0' ? q75_original : "C:\\");
}

/* ---- devopen --------------------------------------------------------------- */

static void q75_devopen_case(const char *device, DWORD form, int read_only)
{
    HANDLE file;
    DWORD errors[3];
    BOOL opened[3];
    DWORD type = 0;
    DWORD access;

    q75_device_name(q75_long, device, form);
    for (access = 0; access < 3; access++) {
        opened[access] = FALSE;
        errors[access] = Q75_SENTINEL;
        if (read_only && access != 0) {
            continue;
        }
        q75_arm();
        file = CreateFileA(q75_long, q75_access_values[access], Q75_SHARE_ALL, NULL, OPEN_EXISTING,
                           0, NULL);
        errors[access] = GetLastError();
        opened[access] = file != INVALID_HANDLE_VALUE;
        if (opened[access]) {
            if (type == 0) {
                type = GetFileType(file);
            }
            CloseHandle(file);
        }
    }
    probe_start("dvo");
    probe_str("d", device);
    probe_str("f", q75_forms[form]);
    for (access = 0; access < 3; access++) {
        if (read_only && access != 0) {
            probe_str(q75_accesses[access], "x");
            continue;
        }
        probe_u32(q75_accesses[access], opened[access] != 0);
        q75_err_as(access == 0 ? "re" : (access == 1 ? "we" : "rwe"), errors[access]);
    }
    probe_u32("ty", type);
    probe_end();
}

static void q75_devopen(void)
{
    static const DWORD forms[3] = {0, 2, 3};
    DWORD index;

    q75_phase("devopen");
    for (index = 0; index < 3; index++) {
        q75_devopen_case("NUL", forms[index], 0);
        q75_devopen_case("COM1", forms[index], 0);
        q75_devopen_case("AUX", forms[index], 0);
        q75_devopen_case("LPT1", forms[index], 1);
        q75_devopen_case("PRN", forms[index], 1);
    }
}

/* ---- ofstruct -------------------------------------------------------------- */

static const UINT q75_of_styles[6] = {
    OF_READ, OF_READ | OF_SHARE_EXCLUSIVE, OF_CREATE, OF_CREATE | OF_READWRITE, OF_DELETE, OF_EXIST,
};
static const char *const q75_of_names[6] = {"read",      "excl",   "create",
                                            "create_rw", "delete", "exist"};

/* A file's write time as DOS stamps it, local; 0xFFFF each when not found. */
static void q75_dos_stamp(const char *path, WORD *date, WORD *clock)
{
    WIN32_FIND_DATAA found;
    FILETIME local;
    HANDLE find;

    *date = 0xFFFF;
    *clock = 0xFFFF;
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(path, &found);
    if (find == INVALID_HANDLE_VALUE) {
        return;
    }
    FindClose(find);
    if (!FileTimeToLocalFileTime(&found.ftLastWriteTime, &local) ||
        !FileTimeToDosDateTime(&local, date, clock)) {
        *date = 0xFFFF;
        *clock = 0xFFFF;
    }
}

/* What a reserved word holds: the fill, the file's DOS date or time before
 * or after the call, or its value. */
static void q75_word(const char *key, WORD value, BYTE fill, const WORD *stamps)
{
    if (value == (WORD) (fill * 0x101)) {
        probe_str(key, "fill");
    } else if (value == stamps[0]) {
        probe_str(key, "date0");
    } else if (value == stamps[1]) {
        probe_str(key, "time0");
    } else if (value == stamps[2]) {
        probe_str(key, "date1");
    } else if (value == stamps[3]) {
        probe_str(key, "time1");
    } else {
        probe_hex(key, value);
    }
}

static void q75_of_case(DWORD index, BYTE fill)
{
    OFSTRUCT info;
    char path[OFS_MAXPATHNAME + 1];
    WORD stamps[4];
    HFILE answer;
    DWORD error;
    DWORD length;
    DWORD tail = 0;
    DWORD at;
    BYTE *bytes = (BYTE *) &info;
    UINT style = q75_of_styles[index];

    q75_make("of.dat", 10);
    q75_dos_stamp(q75_at(0, "of.dat"), &stamps[0], &stamps[1]);
    for (at = 0; at < sizeof(info); at++) {
        bytes[at] = fill;
    }
    q75_arm();
    answer = OpenFile(q75_at(1, "of.dat"), &info, style);
    error = GetLastError();
    if (answer != HFILE_ERROR && (style & (OF_DELETE | OF_EXIST)) == 0) {
        _lclose(answer);
    }
    q75_dos_stamp(q75_at(0, "of.dat"), &stamps[2], &stamps[3]);
    for (length = 0; length < OFS_MAXPATHNAME && info.szPathName[length] != '\0'; length++) {
        path[length] = info.szPathName[length];
    }
    path[length] = '\0';
    for (at = length + 1; at < OFS_MAXPATHNAME; at++) {
        if ((BYTE) info.szPathName[at] != fill) {
            tail++;
        }
    }
    probe_start("of");
    probe_str("c", q75_of_names[index]);
    probe_str("fill", fill != 0 ? "cc" : "00");
    probe_str("hf", answer == HFILE_ERROR ? "err" : (answer == 0 ? "0" : "set"));
    q75_err_as("err", error);
    probe_u32("cb", info.cBytes);
    probe_u32("fixed", info.fFixedDisk);
    probe_u32("ec", info.nErrCode);
    probe_end();
    probe_start("ofr");
    probe_str("c", q75_of_names[index]);
    probe_str("fill", fill != 0 ? "cc" : "00");
    q75_word("r1", info.Reserved1, fill, stamps);
    q75_word("r2", info.Reserved2, fill, stamps);
    probe_u32("len", length);
    probe_u32("tail", tail);
    probe_end();
    q75_path_line(q75_join(fill != 0 ? "cc_" : "00_", q75_of_names[index]), path);
}

static void q75_ofstruct(void)
{
    DWORD index;

    q75_phase("ofstruct");
    for (index = 0; index < 6; index++) {
        q75_of_case(index, 0x00);
    }
    for (index = 0; index < 6; index++) {
        q75_of_case(index, 0xCC);
    }
    q75_remove("of.dat");
}

/* ---- tempname -------------------------------------------------------------- */

/* Whether a temporary name ends in "Q75" and the answer's low word in hex. */
static int q75_temp_named(const char *name, UINT answer)
{
    static const char table[] = "0123456789ABCDEF";
    char want[16];
    const char *tail = name;
    DWORD index;
    DWORD used = 0;
    int shift;
    int started = 0;

    for (index = 0; name[index] != '\0'; index++) {
        if (name[index] == '\\') {
            tail = name + index + 1;
        }
    }
    lstrcpyA(want, "Q75");
    used = 3;
    for (shift = 12; shift >= 0; shift -= 4) {
        DWORD digit = (answer >> shift) & 0xF;

        if (digit != 0 || started || shift == 0) {
            want[used++] = table[digit];
            started = 1;
        }
    }
    want[used] = '\0';
    lstrcatA(want, ".TMP");
    return lstrcmpiA(tail, want) == 0;
}

static void q75_tempname(void)
{
    static char names[3][MAX_PATH];
    static const char *const labels[3] = {"first", "second", "later"};
    UINT answers[3];
    DWORD errors[3];
    DWORD ticks[3];
    DWORD made[3];
    DWORD index;

    q75_phase("tempname");
    for (index = 0; index < 3; index++) {
        if (index == 2) {
            DeleteFileA(names[0]);
            DeleteFileA(names[1]);
            Sleep(100);
        }
        names[index][0] = '\0';
        ticks[index] = GetTickCount();
        q75_arm();
        answers[index] = GetTempFileNameA(Q75_WORK, "Q75", 0, names[index]);
        errors[index] = GetLastError();
        made[index] = names[index][0] != '\0' && GetFileAttributesA(names[index]) != 0xFFFFFFFF;
    }
    DeleteFileA(names[2]);
    for (index = 0; index < 3; index++) {
        probe_start("tn");
        probe_str("c", labels[index]);
        probe_u32("ok", answers[index] != 0);
        q75_err_as("err", errors[index]);
        probe_u32("made", made[index]);
        probe_u32("named", q75_temp_named(names[index], answers[index]));
        probe_s32("step", (long) (answers[index] - answers[0]));
        probe_end();
    }
    /* The numbers and the tick counts are the machine's: lines of their own. */
    for (index = 0; index < 3; index++) {
        probe_start("tnm");
        probe_str("c", labels[index]);
        probe_hex("r", answers[index]);
        probe_hex("tick", ticks[index]);
        probe_end();
    }
}

/* ---- nobuf ----------------------------------------------------------------- */

static void q75_write_at(const char *label, HANDLE file, DWORD offset, const BYTE *bytes,
                         DWORD count)
{
    SetFilePointer(file, (LONG) offset, NULL, FILE_BEGIN);
    q75_write(label, file, bytes, count);
}

static void q75_read_at(const char *label, HANDLE file, DWORD offset, BYTE *into, DWORD count)
{
    SetFilePointer(file, (LONG) offset, NULL, FILE_BEGIN);
    q75_read(label, file, into, count);
}

static void q75_nobuf(void)
{
    static const DWORD offsets[3] = {0, 100, 512};
    static const DWORD sizes[3] = {1, 512, 1000};
    static const char *const offset_names[3] = {"at0", "at100", "at512"};
    static const char *const size_names[3] = {"r1", "r512", "r1000"};
    BYTE *aligned = q75_data + ((512 - ((DWORD) q75_data & 511)) & 511);
    HANDLE file;
    DWORD index;
    DWORD size;

    q75_phase("nobuf");
    for (index = 0; index < 2048; index++) {
        aligned[index] = (BYTE) ('a' + index % 26);
    }
    q75_remove("nb.dat");
    file = q75_open("nobuf", q75_at(1, "nb.dat"), Q75_RW, 0, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_NO_BUFFERING);
    if (file != INVALID_HANDLE_VALUE) {
        q75_write_at("w512at0", file, 0, aligned, 512);
        q75_write_at("w512at512", file, 512, aligned, 512);
        q75_write_at("w512at100", file, 100, aligned, 512);
        q75_write_at("w512at4096", file, 4096, aligned, 512);
        q75_write_at("w100at0", file, 0, aligned, 100);
        for (index = 0; index < 9; index++) {
            lstrcpyA(q75_label, size_names[index % 3]);
            lstrcatA(q75_label, offset_names[index / 3]);
            q75_read_at(q75_label, file, offsets[index / 3], aligned + 1024, sizes[index % 3]);
        }
        size = GetFileSize(file, NULL);
        CloseHandle(file);
        probe_start("nbsize");
        probe_s32("size", (long) size);
        probe_end();
    }
    q75_exists("nobuf", "nb.dat");
    q75_remove("nb.dat");
}

/* ---- dupmore --------------------------------------------------------------- */

static void q75_dup_case(const char *label, HANDLE source, DWORD access)
{
    HANDLE copy = INVALID_HANDLE_VALUE;
    BOOL done;

    q75_arm();
    done =
        DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), &copy, access, FALSE, 0);
    q75_answer(label, (long) done);
    if (!done) {
        return;
    }
    SetFilePointer(copy, 0, NULL, FILE_BEGIN);
    q75_write(q75_join(label, "_w"), copy, "zz", 2);
    SetFilePointer(copy, 0, NULL, FILE_BEGIN);
    q75_read(q75_join(label, "_r"), copy, q75_data, 2);
    CloseHandle(copy);
}

static void q75_dupmore(void)
{
    HANDLE source;

    q75_phase("dupmore");
    q75_make("dm.dat", 10);
    source = q75_open("dup_src", q75_at(1, "dm.dat"), GENERIC_READ, Q75_SHARE_ALL, OPEN_EXISTING,
                      FILE_ATTRIBUTE_NORMAL);
    if (source != INVALID_HANDLE_VALUE) {
        q75_dup_case("dup_rw", source, Q75_RW);
        q75_dup_case("dup_w", source, GENERIC_WRITE);
        q75_write("src_w", source, "yy", 2);
        CloseHandle(source);
    }
    q75_exists("dupmore", "dm.dat");
    q75_remove("dm.dat");
}

/* ---- con: the child --------------------------------------------------------- */

static DWORD WINAPI q75_reader(LPVOID unused)
{
    (void) unused;
    SetLastError(Q75_SENTINEL);
    q75_reading.done = ReadFile(q75_reading.file, q75_con_bytes, 8, &q75_reading.got, NULL);
    q75_reading.error = GetLastError();
    return 0;
}

/* Key presses written into the console's input: "x" and Return, or Return
 * alone, which ends a cooked read. */
static void q75_queue(int with_x)
{
    INPUT_RECORD records[4];
    DWORD written = 0;
    DWORD count = 0;
    DWORD index;

    if (q75_conin == INVALID_HANDLE_VALUE) {
        return;
    }
    probe_zero(records, sizeof(records));
    for (index = with_x ? 0 : 2; index < 4; index++) {
        records[count].EventType = KEY_EVENT;
        records[count].Event.KeyEvent.bKeyDown = (index % 2) == 0;
        records[count].Event.KeyEvent.wRepeatCount = 1;
        records[count].Event.KeyEvent.wVirtualKeyCode = index < 2 ? 'X' : VK_RETURN;
        records[count].Event.KeyEvent.wVirtualScanCode = index < 2 ? 0x2D : 0x1C;
        records[count].Event.KeyEvent.uChar.AsciiChar = index < 2 ? 'x' : '\r';
        count++;
    }
    WriteConsoleInputA(q75_conin, records, count, &written);
}

/*
 * A read on a thread of its own, its input queued first, then a Return more
 * if it has not ended. One that still does not end keeps its handle and
 * thread, and no later handle is read. Returns whether this read was left so.
 */
static int q75_con_read(const char *form, const char *access, HANDLE file)
{
    HANDLE thread = NULL;
    DWORD id = 0;
    DWORD waited = WAIT_TIMEOUT;
    DWORD got;

    if (q75_blocked) {
        probe_start("conrd");
        probe_str("f", form);
        probe_str("a", access);
        probe_str("skip", "blocked");
        probe_end();
        return 0;
    }
    FlushConsoleInputBuffer(q75_conin);
    q75_queue(1);
    probe_zero(q75_con_bytes, sizeof(q75_con_bytes));
    q75_reading.file = file;
    q75_reading.done = FALSE;
    q75_reading.got = 0xFFFF;
    q75_reading.error = Q75_SENTINEL;
    thread = CreateThread(NULL, 0, q75_reader, NULL, 0, &id);
    if (thread != NULL) {
        waited = WaitForSingleObject(thread, Q75_READ_MS);
        if (waited != WAIT_OBJECT_0) {
            q75_queue(0);
            waited = WaitForSingleObject(thread, Q75_READ_MS);
        }
    }
    got = q75_reading.got;
    probe_start("conrd");
    probe_str("f", form);
    probe_str("a", access);
    probe_u32("ended", waited == WAIT_OBJECT_0);
    if (waited == WAIT_OBJECT_0) {
        probe_u32("ok", q75_reading.done != 0);
        probe_u32("n", got);
        q75_err_as("err", q75_reading.error);
        probe_str("b", q75_hex(q75_con_bytes, got <= 8 ? got : 0));
    }
    probe_end();
    if (thread != NULL) {
        CloseHandle(thread);
    }
    if (thread != NULL && waited != WAIT_OBJECT_0) {
        q75_blocked = 1;
        return 1;
    }
    FlushConsoleInputBuffer(q75_conin);
    return 0;
}

static void q75_con_case(DWORD form, DWORD access)
{
    HANDLE file;
    DWORD error;
    DWORD type = 0;
    DWORD mode = Q75_FILL;
    DWORD mode_error = Q75_SENTINEL;
    DWORD written = 0xFFFF;
    DWORD write_error;
    BOOL mode_ok = FALSE;
    BOOL write_ok;

    q75_device_name(q75_long, "CON", form);
    q75_arm();
    file = CreateFileA(q75_long, q75_access_values[access], Q75_SHARE_ALL, NULL, OPEN_EXISTING, 0,
                       NULL);
    error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        type = GetFileType(file);
        q75_arm();
        mode_ok = GetConsoleMode(file, &mode);
        mode_error = GetLastError();
    }
    probe_start("con");
    probe_str("f", q75_forms[form]);
    probe_str("a", q75_accesses[access]);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q75_err_as("err", error);
    if (file != INVALID_HANDLE_VALUE) {
        probe_u32("ty", type);
        probe_u32("mr", mode_ok != 0);
        probe_hex("m", mode);
        q75_err_as("me", mode_error);
    }
    probe_end();
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    if (!mode_ok) {
        probe_start("conrd");
        probe_str("f", q75_forms[form]);
        probe_str("a", q75_accesses[access]);
        probe_str("skip", "nomode");
        probe_end();
    } else if (q75_con_read(q75_forms[form], q75_accesses[access], file)) {
        return;
    }
    q75_arm();
    write_ok = WriteFile(file, "q", 1, &written, NULL);
    write_error = GetLastError();
    probe_start("conwr");
    probe_str("f", q75_forms[form]);
    probe_str("a", q75_accesses[access]);
    probe_u32("ok", write_ok != 0);
    probe_u32("n", written);
    q75_err_as("err", write_error);
    probe_end();
    CloseHandle(file);
}

/* "CON" and its siblings opened by a process with no console at all. */
static void q75_con_none(const char *name, DWORD access)
{
    HANDLE file;
    DWORD error;

    q75_arm();
    file =
        CreateFileA(name, q75_access_values[access], Q75_SHARE_ALL, NULL, OPEN_EXISTING, 0, NULL);
    error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    probe_start("conn");
    probe_str("n", name);
    probe_str("a", q75_accesses[access]);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q75_err_as("err", error);
    probe_end();
}

static void q75_con_disposition(const char *label, DWORD access, DWORD disposition)
{
    HANDLE file;
    DWORD error;
    DWORD mode = Q75_FILL;
    BOOL mode_ok = FALSE;

    q75_arm();
    file = CreateFileA("CON", q75_access_values[access], Q75_SHARE_ALL, NULL, disposition, 0, NULL);
    error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        mode_ok = GetConsoleMode(file, &mode);
        CloseHandle(file);
    }
    probe_start("cond");
    probe_str("d", label);
    probe_str("a", q75_accesses[access]);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q75_err_as("err", error);
    probe_u32("mr", mode_ok != 0);
    probe_end();
}

static void q75_console_line(const char *tag, const char *label, BOOL answer, DWORD error)
{
    probe_start(tag);
    probe_str("c", label);
    probe_u32("r", answer != 0);
    q75_err_as("err", error);
    probe_end();
}

/* The standard handles stay TSTRUN's file, so the lines keep their way. */
static BOOL q75_alloc(DWORD *error)
{
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE errors = GetStdHandle(STD_ERROR_HANDLE);
    BOOL answer;

    q75_arm();
    answer = AllocConsole();
    *error = GetLastError();
    SetStdHandle(STD_INPUT_HANDLE, input);
    SetStdHandle(STD_OUTPUT_HANDLE, output);
    SetStdHandle(STD_ERROR_HANDLE, errors);
    return answer;
}

static void q75_con_child(void)
{
    DWORD error;
    DWORD form;
    DWORD access;
    BOOL answer;

    answer = q75_alloc(&error);
    q75_console_line("alloc", "attached", answer, error);
    q75_arm();
    answer = FreeConsole();
    error = GetLastError();
    q75_console_line("free", "attached", answer, error);
    for (access = 0; access < 3; access++) {
        q75_con_none("CON", access);
    }
    q75_con_none("CONIN$", 0);
    q75_con_none("CONOUT$", 1);
    answer = q75_alloc(&error);
    q75_console_line("alloc", "own", answer, error);
    if (answer) {
        q75_conin = CreateFileA("CONIN$", Q75_RW, Q75_SHARE_ALL, NULL, OPEN_EXISTING, 0, NULL);
        for (form = 0; form < 5; form++) {
            for (access = 0; access < 3; access++) {
                q75_con_case(form, access);
            }
        }
        q75_con_disposition("new", 0, CREATE_NEW);
        q75_con_disposition("always", 0, CREATE_ALWAYS);
        q75_con_disposition("open_always", 0, OPEN_ALWAYS);
        q75_con_disposition("truncate", 0, TRUNCATE_EXISTING);
        q75_con_disposition("always", 1, CREATE_ALWAYS);
        if (q75_conin != INVALID_HANDLE_VALUE) {
            FlushConsoleInputBuffer(q75_conin);
            CloseHandle(q75_conin);
            q75_conin = INVALID_HANDLE_VALUE;
        }
        q75_arm();
        answer = FreeConsole();
        error = GetLastError();
        q75_console_line("free", "own", answer, error);
        q75_con_none("CON", 0);
    }
    ExitProcess(Q75_CODE | (DWORD) q75_blocked);
}

/* ---- con: the parent -------------------------------------------------------- */

static void q75_con(void)
{
    PROCESS_INFORMATION process;
    DWORD waited;
    DWORD code = 0xFFFFFFFF;
    DWORD error;

    q75_phase("con");
    /* The child writes its own lines; this one waits for it before the next. */
    probe_start("spawn");
    probe_str("c", "con");
    probe_end();
    q75_arm();
    if (!probe_spawn_self(Q75_CON, &process)) {
        error = GetLastError();
        probe_start("spawned");
        probe_str("c", "con");
        probe_u32("ok", 0);
        q75_err_as("err", error);
        probe_end();
        return;
    }
    waited = WaitForSingleObject(process.hProcess, Q75_CHILD_MS);
    if (waited != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, 5000);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("ended");
    probe_str("c", "con");
    probe_u32("stopped", waited != WAIT_OBJECT_0);
    probe_hex("code", code);
    probe_end();
}

void w95t_entry(void)
{
    char current[MAX_PATH];
    BOOL made;
    DWORD error;
    DWORD gone;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q75_ID);
    if (probe_has_argument(Q75_CON)) {
        q75_con_child();
    }
    q75_timed = probe_has_argument(Q75_TIME);
    q75_started = GetTickCount();
    q75_original[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q75_original);
    CreateDirectoryA(Q75_TMP, NULL);
    q75_wipe(Q75_WORK, 0);
    q75_arm();
    made = CreateDirectoryA(Q75_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q75_err_as("err", error);
    probe_end();
    probe_check(made, "work directory");
    if (made) {
        q75_dostime();
        q75_cmp();
        q75_volinfo();
        q75_nul();
        q75_locks();
        q75_copyattr();
        q75_ports();
        q75_lopen();
        q75_devfind();
        q75_fullpath();
        q75_devopen();
        q75_ofstruct();
        q75_tempname();
        q75_nobuf();
        q75_dupmore();
        q75_con();
        q75_phase("cleanup");
        if (q75_original[0] != '\0') {
            SetCurrentDirectoryA(q75_original);
        }
        q75_wipe(Q75_WORK, 0);
        gone = GetFileAttributesA(Q75_WORK) == 0xFFFFFFFF;
        probe_start("cleanup");
        probe_u32("gone", gone);
        probe_end();
        current[0] = '\0';
        GetCurrentDirectoryA(MAX_PATH, current);
        probe_start("cwd_back");
        probe_str("same", q75_same(current, q75_original) ? "yes" : "no");
        probe_end();
        RemoveDirectoryA(Q75_TMP);
    }
    probe_finish();
}
