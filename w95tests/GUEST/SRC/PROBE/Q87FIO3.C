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
 * Files VII: what Q75FIO2 and Q76STAMP left open. Three entries share this
 * program, each with its own trace:
 *
 *   Q87FIO3  (no mode word), in C:\W95T\TMP\Q87:
 *     - dostime: DosDateTimeToFileTime with months 14 and 15, and with a
 *       date of 0 under a time, taken by name as Q75FIO2 took it;
 *     - tempname: GetTempFileNameA choosing its own number six times with
 *       the files kept, again once they are gone, after 100 ms and 1 s, in
 *       another directory, with another prefix and from a child: the step
 *       from one number to the next and the numbers' high word;
 *     - clock: how GetSystemTime, GetSystemTimeAsFileTime and GetTickCount
 *       step, and the creation times of files made in quick succession and
 *       of a copy, to the hundredth;
 *     - ofdel: OpenFile's OF_DELETE over an OFSTRUCT filled first, for names
 *       of other lengths, cases and directories than Q75FIO2's one;
 *     - alias: an alias made again as a name of its own after its long name
 *       was renamed away or deleted, with and without a sibling alias, in
 *       another directory, in small letters, and the long name made again;
 *       and aliases made fresh, to tell a rule of the name from one of the
 *       history;
 *     - locks: one-byte locks taken on three files in turn, each until
 *       refused, 1,500 locks or 2 s, the earlier files' locks kept;
 *     - devopen: LPT1 and PRN in every name form, opened with no access, to
 *       read, to write and both, and COM1 and AUX as "X.txt" and "X.": the
 *       open and the last error it leaves; nothing is read or written;
 *     - con: three children (this program with /q87kid): one started as
 *       usual, one detached, one with a console of its own; each frees and
 *       allocates consoles in turn and asks GetConsoleMode of CONIN$,
 *       CONOUT$ and its standard handles, nothing read;
 *   Q87TIME  (/times), in C:\W95T\TMP\Q87T, about 31 s:
 *     - setup: eight long-named files renamed or moved away, for late;
 *     - always: files made at an even second's half; 4 s on, two truncated
 *       by CREATE_ALWAYS, written and closed at an even and an odd second's
 *       half, one truncated and closed unwritten, one opened as it is and
 *       written: the write time each close leaves, against its second;
 *     - twoopen: two opens of one file, one of them written, closed in
 *       either order 2.2 s apart, and two readers; and FlushFileBuffers on
 *       an open that wrote nothing, then its close;
 *     - mapclose: the access date as a file mapped to read is closed, its
 *       view unmapped and its mapping closed, in two orders;
 *     - inherit: the access date as a child's inherited handle goes, before
 *       and after the parent's own;
 *     - late: the aliases of setup made again 18 s and 30 s after it;
 *   Q87PORT  (/ports, or /portn N for one case): a child for each call that
 *     may never return: a write of five bytes to COM1, LPT1, AUX and PRN,
 *     then a read of eight from each, each on a thread of its own; a read
 *     still waiting after 2 s is purged, then its handle closed; a guard
 *     closes any box. The parent ends a child that has not ended in 8 s
 *     from a thread of its own, and starts none past 36 s.
 *
 * Q87FIO3 and Q87TIME empty and make their work directories first and remove
 * them last, and put the current directory back; Q87PORT makes no file. Every
 * call is made with the last
 * error set to a sentinel, and a line says "err=keep" when the call left it
 * alone. Children never print: they answer through the shared block
 * Q87SHARE, one call a slot, and the parent prints their slots once they
 * end, or once it has given up on them. Machine-dependent values (numbers,
 * ticks, clock readings, times taken) are printed on lines of their own.
 */

#include "PROBE.H"

#define Q87_ID "Q87FIO3"
#define Q87_TIME_ID "Q87TIME"
#define Q87_PORT_ID "Q87PORT"
#define Q87_KID "/q87kid"
#define Q87_TIMES "/times"
#define Q87_PORTS "/ports"
#define Q87_PORTN "/portn"
#define Q87_DEPTH "Q87DEPTH"
#define Q87_SHARE "Q87SHARE"
#define Q87_UP "Q87KIDUP"
#define Q87_GO "Q87KIDGO"
#define Q87_TMP "C:\\W95T\\TMP"
#define Q87_WORK "C:\\W95T\\TMP\\Q87"
#define Q87_TWORK "C:\\W95T\\TMP\\Q87T"
#define Q87_SENTINEL 0xDEADUL
#define Q87_FILL 0xEEEEEEEEUL
#define Q87_RW (GENERIC_READ | GENERIC_WRITE)
#define Q87_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q87_KID_CODE 0x87000000UL
#define Q87_SLOTS 40
#define Q87_TEXT 28
#define Q87_KID_MS 10000UL
#define Q87_STOP_MS 3000UL
#define Q87_FAR 99999L
#define Q87_POLL_MS 2600
#define Q87_WINDOW_MS 80
#define Q87_TEMPS 16
#define Q87_LOCK_CAP 1500
#define Q87_LOCK_MS 2000
#define Q87_IO_MS 2000
#define Q87_PURGE_MS 1000
#define Q87_PORT_WAIT_MS 8000UL
#define Q87_PORT_LATE_MS 36000UL
/* No console child starts after this, so that TSTRUN's 60 s are never reached. */
#define Q87_CON_LATE_MS 40000UL
#define Q87_LATE1_MS 18000UL
#define Q87_LATE2_MS 30000UL

/* DOS packs a date and a time into a word each; the seconds go in 2 s units. */
#define Q87_DATE(year, month, day)                                                                 \
    ((((DWORD) (year) - 1980) << 9) | ((DWORD) (month) << 5) | (DWORD) (day))
#define Q87_CLOCK(hour, minute, units) (((DWORD) (hour) << 11) | ((DWORD) (minute) << 5) | (units))

/* How the parent prints a slot's extra values. */
#define Q87_X 0x01
#define Q87_XHEX 0x02
#define Q87_Y 0x04
#define Q87_T 0x08

/* The children's cases. */
#define Q87_KID_TEMP 1
#define Q87_KID_HOLD 2
#define Q87_KID_QUICK 3
#define Q87_KID_CON_A 4
#define Q87_KID_CON_B 5
#define Q87_KID_CON_C 6
#define Q87_KID_PORT 0x10

typedef BOOL(WINAPI *Q87DosToFile)(DWORD date, DWORD clock, FILETIME *out);
typedef VOID(WINAPI *Q87FileNow)(FILETIME *out);
typedef BOOL(WINAPI *Q87Timeouts)(HANDLE file, COMMTIMEOUTS *timeouts);
typedef BOOL(WINAPI *Q87Purge)(HANDLE file, DWORD flags);

/* One call a child made, for its parent to print. */
typedef struct Q87Slot
{
    char label[16];
    DWORD flags;
    long r;
    DWORD err;
    DWORD x;
    DWORD y;
    char text[Q87_TEXT];
} Q87Slot;

typedef struct Q87Share
{
    DWORD kase;
    DWORD arg;
    volatile DWORD stage;
    volatile DWORD count;
    Q87Slot slots[Q87_SLOTS];
} Q87Share;

/*
 * A long-named file whose alias is made again once the file is gone: made in
 * <work>\sub after its sibling, if it has one; renamed to away_sub\away_name,
 * or deleted when away_name is NULL; its alias made again in remake_sub, in
 * small letters if lower is set, or its long name made again if again is.
 */
typedef struct Q87AliasCase
{
    const char *label;
    const char *sub;
    const char *sibling;
    const char *name;
    const char *away_sub;
    const char *away_name;
    const char *remake_sub;
    int lower;
    int again;
} Q87AliasCase;

typedef struct Q87Alias
{
    const Q87AliasCase *is;
    char alias[16];
    FILETIME created;
    int ready;
    int gone;
} Q87Alias;

static const char *q87_work = Q87_WORK;
static char q87_paths[4][MAX_PATH];
static char q87_text[MAX_PATH];
static char q87_field[40];
static char q87_original[MAX_PATH];
static BYTE q87_data[64];
static Q87Share *q87_share;
static DWORD q87_started;
static int q87_clock_ms;
static DWORD q87_second = 0xFFFF;
static DWORD q87_changed;
static DWORD q87_polled;
static int q87_synced;

/* 1995-08-24 09:30:01.005 UTC, Q55FILE's second time. */
static const FILETIME q87_old = {0x2F9835D0UL, 0x01BA7204UL};

/* ---- helpers --------------------------------------------------------------- */

/* "<directory>\<name>" in one of four buffers, so that one call can take two. */
static const char *q87_in(DWORD slot, const char *directory, const char *name)
{
    lstrcpyA(q87_paths[slot], directory);
    lstrcatA(q87_paths[slot], "\\");
    lstrcatA(q87_paths[slot], name);
    return q87_paths[slot];
}

static const char *q87_at(DWORD slot, const char *name)
{
    return q87_in(slot, q87_work, name);
}

/* "<work>\<sub>\<name>". */
static const char *q87_sub(DWORD slot, const char *sub, const char *name)
{
    lstrcpyA(q87_paths[slot], q87_work);
    lstrcatA(q87_paths[slot], "\\");
    lstrcatA(q87_paths[slot], sub);
    lstrcatA(q87_paths[slot], "\\");
    lstrcatA(q87_paths[slot], name);
    return q87_paths[slot];
}

static void q87_arm(void)
{
    SetLastError(Q87_SENTINEL);
}

static void q87_err_as(const char *key, DWORD error)
{
    if (error == Q87_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* The answer of the call passed as the argument, and the last error it left;
 * the caller arms the sentinel before. */
static void q87_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q87_err_as("err", error);
    probe_end();
}

/* A phase opened, with a line naming it. */
static void q87_phase(const char *name)
{
    probe_phase(name);
    probe_start("ph");
    probe_str("p", name);
    probe_end();
}

/* How long a phase took, on a line of its own. */
static void q87_took(const char *phase, DWORD since)
{
    DWORD now = GetTickCount();

    probe_start("tm");
    probe_str("p", phase);
    probe_u32("ms", now - since);
    probe_end();
}

/* @p value in decimal, at least @p width digits, at text[used]; the new length. */
static DWORD q87_dec(char *text, DWORD used, DWORD value, DWORD width)
{
    char digits[12];
    DWORD count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0 && count < 10);
    while (count < width && count < 10) {
        digits[count++] = '0';
    }
    while (count > 0) {
        text[used++] = digits[--count];
    }
    text[used] = '\0';
    return used;
}

/* @p value's eight hex digits at text[used]; the new length. */
static DWORD q87_hex8(char *text, DWORD used, DWORD value)
{
    static const char table[] = "0123456789ABCDEF";
    int shift;

    for (shift = 28; shift >= 0; shift -= 4) {
        text[used++] = table[(value >> shift) & 0xF];
    }
    text[used] = '\0';
    return used;
}

/* Up to eight bytes as hex digits in q87_field. */
static const char *q87_bytes(const BYTE *bytes, DWORD count)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;
    DWORD used = 0;

    for (index = 0; index < count && index < 8; index++) {
        q87_field[used++] = table[bytes[index] >> 4];
        q87_field[used++] = table[bytes[index] & 0xF];
    }
    if (used == 0) {
        q87_field[used++] = '-';
    }
    q87_field[used] = '\0';
    return q87_field;
}

/* Removes everything under @p directory, then the directory itself. */
static void q87_wipe(const char *directory, DWORD depth)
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
                q87_wipe(child, depth + 1);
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

/* A file of @p count bytes "ABC...", made whole and closed. */
static BOOL q87_make_path(const char *path, DWORD count)
{
    HANDLE file;
    DWORD index;
    DWORD written = 0;

    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(path, Q87_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    for (index = 0; index < count && index < sizeof(q87_data); index++) {
        q87_data[index] = (BYTE) ('A' + index % 26);
    }
    if (count != 0) {
        WriteFile(file, q87_data, count < sizeof(q87_data) ? count : sizeof(q87_data), &written,
                  NULL);
    }
    CloseHandle(file);
    return TRUE;
}

static BOOL q87_make(const char *name, DWORD count)
{
    return q87_make_path(q87_at(0, name), count);
}

static void q87_remove_path(const char *path)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path);
}

static void q87_copy_time(FILETIME *to, const FILETIME *from)
{
    to->dwLowDateTime = from->dwLowDateTime;
    to->dwHighDateTime = from->dwHighDateTime;
}

static const char *q87_relation(const FILETIME *one, const FILETIME *two)
{
    if (one->dwHighDateTime == two->dwHighDateTime && one->dwLowDateTime == two->dwLowDateTime) {
        return "same";
    }
    if (one->dwHighDateTime > two->dwHighDateTime ||
        (one->dwHighDateTime == two->dwHighDateTime && one->dwLowDateTime > two->dwLowDateTime)) {
        return "newer";
    }
    return "older";
}

/* (one - two) in units of @p unit 100 ns ticks, within 429 s either way;
 * Q87_FAR past that. Only 32-bit arithmetic: no runtime helper. */
static long q87_between(const FILETIME *one, const FILETIME *two, DWORD unit)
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
        return negative ? -Q87_FAR : Q87_FAR;
    }
    return negative ? -(long) (low / unit) : (long) (low / unit);
}

/* Whole seconds, rounded toward the earlier moment, so that 0.9 s before is -1. */
static long q87_seconds(const FILETIME *one, const FILETIME *two)
{
    long tenths = q87_between(one, two, 1000000UL);

    if (tenths == Q87_FAR || tenths == -Q87_FAR) {
        return tenths;
    }
    return tenths >= 0 ? tenths / 10 : -((-tenths + 9) / 10);
}

static long q87_ms(const FILETIME *one, const FILETIME *two)
{
    return q87_between(one, two, 10000UL);
}

/* A name's three times as FindFirstFileA reports them; FALSE when not found. */
static BOOL q87_found(const char *path, FILETIME *times)
{
    WIN32_FIND_DATAA found;
    HANDLE find;

    probe_zero(times, 3 * sizeof(FILETIME));
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(path, &found);
    if (find == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    FindClose(find);
    q87_copy_time(&times[0], &found.ftCreationTime);
    q87_copy_time(&times[1], &found.ftLastAccessTime);
    q87_copy_time(&times[2], &found.ftLastWriteTime);
    return TRUE;
}

static BOOL q87_set_times(const char *path, const FILETIME *created, const FILETIME *accessed,
                          const FILETIME *written)
{
    HANDLE file;
    BOOL done;

    file =
        CreateFileA(path, Q87_RW, Q87_SHARE_ALL, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    done = SetFileTime(file, created, accessed, written);
    CloseHandle(file);
    return done;
}

/* A clock reading's second as a FILETIME, its milliseconds dropped. */
static void q87_floor(const SYSTEMTIME *at, FILETIME *out)
{
    SYSTEMTIME whole;

    whole.wYear = at->wYear;
    whole.wMonth = at->wMonth;
    whole.wDayOfWeek = at->wDayOfWeek;
    whole.wDay = at->wDay;
    whole.wHour = at->wHour;
    whole.wMinute = at->wMinute;
    whole.wSecond = at->wSecond;
    whole.wMilliseconds = 0;
    out->dwLowDateTime = 0;
    out->dwHighDateTime = 0;
    SystemTimeToFileTime(&whole, out);
}

/*
 * Polls the clock until it is @p ms to @p ms + 80 past a second of the
 * parity asked for; FALSE when that does not come within 2.6 s. A clock that
 * never shows milliseconds is read as the tick count since its second
 * changed, once a change has been seen between two close polls (Q76STAMP's).
 */
static BOOL q87_wait_for(DWORD odd, DWORD ms, SYSTEMTIME *at)
{
    DWORD start = GetTickCount();
    DWORD tick;
    DWORD into;

    for (;;) {
        tick = GetTickCount();
        GetSystemTime(at);
        if (at->wMilliseconds != 0) {
            q87_clock_ms = 1;
        }
        if (at->wSecond != q87_second) {
            q87_synced = q87_second != 0xFFFF && tick - q87_polled <= 30;
            q87_second = at->wSecond;
            q87_changed = tick;
        }
        q87_polled = tick;
        into = q87_clock_ms ? at->wMilliseconds : tick - q87_changed;
        if ((q87_clock_ms || q87_synced) && (DWORD) (at->wSecond & 1) == odd && into >= ms &&
            into < ms + Q87_WINDOW_MS) {
            return TRUE;
        }
        if (tick - start > Q87_POLL_MS) {
            return FALSE;
        }
        Sleep(0);
    }
}

/* ---- the shared block and the children -------------------------------------- */

static void q87_share_open(void)
{
    HANDLE mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, Q87_SHARE);

    if (mapping != NULL) {
        q87_share = (Q87Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
}

/* A child's slot: the call's label, answer and error, and what else it gives. */
static void q87_put(const char *label, DWORD flags, long r, DWORD error, DWORD x, DWORD y,
                    const char *text)
{
    Q87Slot *slot;
    DWORD index;

    if (q87_share == NULL || q87_share->count >= Q87_SLOTS) {
        return;
    }
    slot = &q87_share->slots[q87_share->count];
    for (index = 0; index < 15 && label[index] != '\0'; index++) {
        slot->label[index] = label[index];
    }
    slot->label[index] = '\0';
    slot->flags = flags;
    slot->r = r;
    slot->err = error;
    slot->x = x;
    slot->y = y;
    index = 0;
    if (text != NULL) {
        for (; index + 1 < Q87_TEXT && text[index] != '\0'; index++) {
            slot->text[index] = text[index];
        }
    }
    slot->text[index] = '\0';
    q87_share->count++;
}

static void q87_kid_lines(const char *who)
{
    DWORD count = q87_share->count;
    DWORD index;
    Q87Slot *slot;

    if (count > Q87_SLOTS) {
        count = Q87_SLOTS;
    }
    for (index = 0; index < count; index++) {
        slot = &q87_share->slots[index];
        slot->label[15] = '\0';
        slot->text[Q87_TEXT - 1] = '\0';
        probe_start("kid");
        probe_str("k", who);
        probe_str("f", slot->label[0] != '\0' ? slot->label : "-");
        probe_s32("r", slot->r);
        q87_err_as("err", slot->err);
        if ((slot->flags & Q87_X) != 0) {
            probe_u32("x", slot->x);
        }
        if ((slot->flags & Q87_XHEX) != 0) {
            probe_hex("x", slot->x);
        }
        if ((slot->flags & Q87_Y) != 0) {
            probe_u32("y", slot->y);
        }
        if ((slot->flags & Q87_T) != 0) {
            probe_str("t", slot->text[0] != '\0' ? slot->text : "-");
        }
        probe_end();
    }
}

/* This program again with "/q87kid <case>", sharing its standard handles and
 * every inheritable handle; the last error as CreateProcessA left it. */
static BOOL q87_spawn(DWORD kase, DWORD flags, const char *directory, PROCESS_INFORMATION *process)
{
    static char path[MAX_PATH];
    static char command[MAX_PATH + 32];
    STARTUPINFOA startup;
    DWORD length;

    probe_zero(process, sizeof(*process));
    length = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        SetLastError(ERROR_BAD_PATHNAME);
        return FALSE;
    }
    lstrcpyA(command, "\"");
    lstrcatA(command, path);
    lstrcatA(command, "\" " Q87_KID " ");
    q87_hex8(command, (DWORD) lstrlenA(command), kase);
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    return CreateProcessA(path, command, NULL, NULL, TRUE, flags, NULL, directory, &startup,
                          process);
}

static DWORD WINAPI q87_terminator(LPVOID parameter)
{
    TerminateProcess((HANDLE) parameter, 0xDEADUL);
    return 0;
}

/* TerminateProcess from a thread of its own, so that a child caught in a call
 * that never returns cannot hold this process too; TRUE when the child ended. */
static BOOL q87_stop(HANDLE process)
{
    HANDLE thread;
    DWORD id;

    thread = CreateThread(NULL, 0, q87_terminator, (LPVOID) process, 0, &id);
    if (thread != NULL) {
        WaitForSingleObject(thread, Q87_STOP_MS);
        CloseHandle(thread);
    }
    return WaitForSingleObject(process, 1000) == WAIT_OBJECT_0;
}

/* The block emptied for the child's case, and the child started. */
static BOOL q87_kid_start(const char *who, DWORD kase, DWORD flags, const char *directory,
                          DWORD arg, PROCESS_INFORMATION *process)
{
    BOOL started;
    DWORD error;

    if (q87_share == NULL) {
        probe_start("spawn");
        probe_str("k", who);
        probe_u32("ok", 0);
        probe_str("err", "share");
        probe_end();
        return FALSE;
    }
    probe_zero(q87_share, sizeof(*q87_share));
    q87_share->kase = kase;
    q87_share->arg = arg;
    q87_arm();
    started = q87_spawn(kase, flags, directory, process);
    error = GetLastError();
    probe_start("spawn");
    probe_str("k", who);
    probe_u32("ok", started != 0);
    q87_err_as("err", error);
    probe_end();
    return started;
}

/* Waits for the child, ends it if it has not ended, and prints its slots. */
static void q87_kid_end(const char *who, PROCESS_INFORMATION *process, DWORD wait_ms)
{
    DWORD waited;
    DWORD code = 0xFFFFFFFFUL;
    DWORD stopped = 0;

    waited = WaitForSingleObject(process->hProcess, wait_ms);
    if (waited != WAIT_OBJECT_0) {
        stopped = q87_stop(process->hProcess) ? 1 : 2;
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    /* A child that would not end keeps its handle: a call may still be using it. */
    if (stopped != 2) {
        CloseHandle(process->hProcess);
    }
    probe_start("ended");
    probe_str("k", who);
    probe_u32("late", waited != WAIT_OBJECT_0);
    probe_u32("stop", stopped);
    probe_hex("code", code);
    probe_u32("stage", q87_share->stage);
    probe_u32("n", q87_share->count);
    probe_end();
    q87_kid_lines(who);
}

static void q87_kid_run(const char *who, DWORD kase, DWORD flags, const char *directory,
                        DWORD wait_ms)
{
    PROCESS_INFORMATION process;

    if (q87_kid_start(who, kase, flags, directory, 0, &process)) {
        q87_kid_end(who, &process, wait_ms);
    }
}

/* ---- dostime --------------------------------------------------------------- */

typedef struct Q87Dos
{
    const char *label;
    DWORD date;
    DWORD clock;
} Q87Dos;

static const Q87Dos q87_dos_cases[18] = {
    {"month14", Q87_DATE(1996, 14, 15), Q87_CLOCK(13, 45, 13)},
    {"month15", Q87_DATE(1996, 15, 15), Q87_CLOCK(13, 45, 13)},
    {"m14d31", Q87_DATE(1996, 14, 31), Q87_CLOCK(13, 45, 13)},
    {"m15d31", Q87_DATE(1996, 15, 31), Q87_CLOCK(13, 45, 13)},
    {"m15d0", Q87_DATE(1996, 15, 0), Q87_CLOCK(13, 45, 13)},
    {"m14y1980", Q87_DATE(1980, 14, 1), 0},
    {"m15y2106", Q87_DATE(2106, 15, 31), Q87_CLOCK(23, 59, 29)},
    {"m14y2107", Q87_DATE(2107, 14, 15), Q87_CLOCK(13, 45, 13)},
    {"m15y2107", Q87_DATE(2107, 15, 31), Q87_CLOCK(23, 59, 29)},
    {"d0t", 0, Q87_CLOCK(13, 45, 13)},
    {"d0s2", 0, Q87_CLOCK(0, 0, 1)},
    {"d0max", 0, Q87_CLOCK(31, 63, 31)},
    {"d0t0", 0, 0},
    {"d1t0", 0x0001, 0},
    {"d20t0", 0x0020, 0},
    {"d21t0", 0x0021, 0},
    {"d21t", 0x0021, Q87_CLOCK(13, 45, 13)},
    {"d1t", 0x0001, Q87_CLOCK(13, 45, 13)},
};

static void q87_dos(Q87DosToFile call, const Q87Dos *dos)
{
    FILETIME out;
    SYSTEMTIME system;
    char day[12];
    char clock[12];
    BOOL done;
    BOOL read;
    DWORD error;

    out.dwLowDateTime = Q87_FILL;
    out.dwHighDateTime = Q87_FILL;
    q87_arm();
    done = call(dos->date, dos->clock, &out);
    error = GetLastError();
    probe_zero(&system, sizeof(system));
    read = FileTimeToSystemTime(&out, &system);
    lstrcpyA(day, "-");
    lstrcpyA(clock, "-");
    if (read) {
        q87_dec(day, q87_dec(day, q87_dec(day, 0, system.wYear, 4), system.wMonth, 2), system.wDay,
                2);
        q87_dec(clock, q87_dec(clock, q87_dec(clock, 0, system.wHour, 2), system.wMinute, 2),
                system.wSecond, 2);
    }
    probe_start("dos");
    probe_str("c", dos->label);
    probe_u32("r", done != 0);
    q87_err_as("err", error);
    probe_hex("hi", out.dwHighDateTime);
    probe_hex("lo", out.dwLowDateTime);
    probe_str("t", day);
    probe_str("h", clock);
    probe_end();
}

static void q87_dostime(void)
{
    /* By name, as Q75FIO2 took it, so that the words reach it as given. */
    Q87DosToFile call =
        (Q87DosToFile) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "DosDateTimeToFileTime");
    DWORD index;

    q87_phase("dostime");
    if (call == NULL) {
        probe_start("miss");
        probe_str("f", "DosDateTimeToFileTime");
        probe_end();
        return;
    }
    for (index = 0; index < 18; index++) {
        q87_dos(call, &q87_dos_cases[index]);
    }
}

/* ---- tempname -------------------------------------------------------------- */

typedef struct Q87Temp
{
    const char *label;
    UINT answer;
    DWORD error;
    DWORD tick;
    SYSTEMTIME at;
    int made;
    int named;
    char name[MAX_PATH];
} Q87Temp;

static Q87Temp q87_temps[Q87_TEMPS];
static DWORD q87_temp_count;

/* Whether a temporary name is "<prefix><answer's low word in hex>.TMP". */
static int q87_temp_named(const char *name, const char *prefix, UINT answer)
{
    static const char table[] = "0123456789ABCDEF";
    char want[16];
    const char *tail = name;
    DWORD index;
    DWORD used;
    int shift;
    int started = 0;

    for (index = 0; name[index] != '\0'; index++) {
        if (name[index] == '\\') {
            tail = name + index + 1;
        }
    }
    lstrcpyA(want, prefix);
    used = (DWORD) lstrlenA(want);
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

static Q87Temp *q87_temp(const char *label, const char *directory, const char *prefix)
{
    Q87Temp *temp;

    if (q87_temp_count >= Q87_TEMPS) {
        return NULL;
    }
    temp = &q87_temps[q87_temp_count++];
    temp->label = label;
    temp->name[0] = '\0';
    temp->tick = GetTickCount();
    GetSystemTime(&temp->at);
    q87_arm();
    temp->answer = GetTempFileNameA(directory, prefix, 0, temp->name);
    temp->error = GetLastError();
    temp->made = temp->name[0] != '\0' && GetFileAttributesA(temp->name) != 0xFFFFFFFFUL;
    temp->named = q87_temp_named(temp->name, prefix, temp->answer);
    return temp;
}

static void q87_temp_drop(DWORD from, DWORD to)
{
    DWORD index;

    for (index = from; index < to && index < q87_temp_count; index++) {
        if (q87_temps[index].made) {
            DeleteFileA(q87_temps[index].name);
        }
    }
}

/* The child's call: whether its file was made, the error, the number and the tick. */
static void q87_kid_temp(void)
{
    static char name[MAX_PATH];
    UINT answer;
    DWORD error;
    DWORD tick = GetTickCount();
    int made;

    name[0] = '\0';
    q87_arm();
    answer = GetTempFileNameA(Q87_WORK, "Q87", 0, name);
    error = GetLastError();
    made = name[0] != '\0' && GetFileAttributesA(name) != 0xFFFFFFFFUL;
    q87_put("tn", Q87_T, (long) made, error, (DWORD) answer, tick,
            q87_temp_named(name, "Q87", answer) ? "named" : "other");
    if (made) {
        DeleteFileA(name);
    }
}

/* "same" when two numbers' high words are equal, else the difference. */
static void q87_temp_high(UINT answer, UINT previous)
{
    long high = (long) ((answer >> 16) & 0xFFFF) - (long) ((previous >> 16) & 0xFFFF);

    if (high == 0) {
        probe_str("hi", "same");
    } else {
        probe_s32("hi", high);
    }
}

static void q87_temp_line(const Q87Temp *temp, UINT previous)
{
    long step = (long) (temp->answer - previous);

    probe_start("tn");
    probe_str("c", temp->label);
    probe_u32("ok", temp->answer != 0);
    q87_err_as("err", temp->error);
    probe_u32("made", temp->made);
    probe_u32("named", temp->named);
    probe_s32("step", step);
    q87_temp_high(temp->answer, previous);
    probe_end();
}

static void q87_temp_machine(const char *label, UINT answer, DWORD tick, const SYSTEMTIME *at)
{
    char clock[16];
    DWORD used;

    used = q87_dec(clock, 0, at->wHour, 2);
    clock[used++] = ':';
    used = q87_dec(clock, used, at->wMinute, 2);
    clock[used++] = ':';
    used = q87_dec(clock, used, at->wSecond, 2);
    clock[used++] = '.';
    q87_dec(clock, used, at->wMilliseconds, 3);
    probe_start("tnm");
    probe_str("c", label);
    probe_hex("r", answer);
    probe_hex("tick", tick);
    probe_str("st", clock);
    probe_end();
}

static void q87_tempname(void)
{
    static const char *const kept[6] = {"k0", "k1", "k2", "k3", "k4", "k5"};
    PROCESS_INFORMATION process;
    SYSTEMTIME kid_at;
    DWORD since = GetTickCount();
    DWORD index;
    UINT previous;
    UINT kid_answer = 0;
    Q87Slot *slot;

    q87_phase("tempname");
    q87_temp_count = 0;
    CreateDirectoryA(q87_at(0, "TD"), NULL);
    for (index = 0; index < 6; index++) {
        q87_temp(kept[index], q87_work, "Q87");
    }
    q87_temp_drop(0, 6);
    q87_temp("gone", q87_work, "Q87");
    Sleep(100);
    q87_temp("ms100", q87_work, "Q87");
    q87_temp_drop(6, 8);
    Sleep(1000);
    q87_temp("s1", q87_work, "Q87");
    q87_temp("subdir", q87_at(0, "TD"), "Q87");
    q87_temp("prefix", q87_work, "Z87");
    previous = q87_temps[0].answer;
    for (index = 0; index < q87_temp_count; index++) {
        q87_temp_line(&q87_temps[index], previous);
        previous = q87_temps[index].answer;
    }
    /* From another process, then here again: one count for the machine, or one a process? */
    GetSystemTime(&kid_at);
    if (q87_kid_start("temp", Q87_KID_TEMP, 0, NULL, 0, &process)) {
        q87_kid_end("temp", &process, Q87_KID_MS);
        if (q87_share->count > 0) {
            slot = &q87_share->slots[0];
            kid_answer = (UINT) slot->x;
            probe_start("tnk");
            probe_s32("step", (long) (kid_answer - previous));
            q87_temp_high(kid_answer, previous);
            probe_end();
            q87_temp_machine("kid", kid_answer, slot->y, &kid_at);
            previous = kid_answer;
        }
    }
    q87_temp("after_kid", q87_work, "Q87");
    q87_temp_line(&q87_temps[q87_temp_count - 1], previous);
    for (index = 0; index < q87_temp_count; index++) {
        q87_temp_machine(q87_temps[index].label, q87_temps[index].answer, q87_temps[index].tick,
                         &q87_temps[index].at);
    }
    q87_temp_drop(8, q87_temp_count);
    RemoveDirectoryA(q87_at(0, "TD"));
    q87_took("tempname", since);
}

/* ---- clock ----------------------------------------------------------------- */

/* Steps of up to sixteen changes: their least and greatest, and the first eight. */
typedef struct Q87Steps
{
    DWORD reads;
    DWORD changes;
    DWORD steps[16];
    DWORD odd;
    DWORD nonzero;
} Q87Steps;

static void q87_steps_add(Q87Steps *steps, DWORD step)
{
    if (steps->changes < 16) {
        steps->steps[steps->changes] = step;
    }
    steps->changes++;
}

/* "a,b,c,d" of four steps from @p first, in q87_field. */
static const char *q87_four(const Q87Steps *steps, DWORD first)
{
    DWORD used = 0;
    DWORD index;
    DWORD count = steps->changes < 16 ? steps->changes : 16;

    q87_field[0] = '\0';
    for (index = first; index < first + 4 && index < count; index++) {
        if (used != 0) {
            q87_field[used++] = ',';
        }
        used = q87_dec(q87_field, used, steps->steps[index] < 9999 ? steps->steps[index] : 9999, 1);
    }
    if (used == 0) {
        lstrcpyA(q87_field, "-");
    }
    return q87_field;
}

static void q87_steps_lines(const char *source, const Q87Steps *steps)
{
    DWORD count = steps->changes < 16 ? steps->changes : 16;
    DWORD least = 0xFFFFFFFFUL;
    DWORD most = 0;
    DWORD index;

    for (index = 0; index < count; index++) {
        if (steps->steps[index] < least) {
            least = steps->steps[index];
        }
        if (steps->steps[index] > most) {
            most = steps->steps[index];
        }
    }
    probe_start("clk");
    probe_str("src", source);
    probe_u32("moved", steps->changes != 0);
    probe_u32("nz", steps->nonzero != 0);
    probe_u32("odd", steps->odd != 0);
    probe_end();
    /* The steps themselves are the machine's: Q60PROV saw GetTickCount step 12 to 16 ms. */
    probe_start("clkm");
    probe_str("src", source);
    probe_u32("reads", steps->reads);
    probe_u32("n", steps->changes);
    probe_u32("min", count != 0 ? least : 0);
    probe_u32("max", most);
    probe_str("s1", q87_four(steps, 0));
    probe_str("s2", q87_four(steps, 4));
    probe_end();
}

static void q87_clock_system(void)
{
    Q87Steps steps;
    SYSTEMTIME at;
    DWORD start = GetTickCount();
    DWORD last = 0xFFFFFFFFUL;
    DWORD now;

    probe_zero(&steps, sizeof(steps));
    for (;;) {
        GetSystemTime(&at);
        steps.reads++;
        now = (DWORD) at.wMinute * 60000UL + (DWORD) at.wSecond * 1000UL + at.wMilliseconds;
        if (at.wMilliseconds != 0) {
            steps.nonzero++;
        }
        if (at.wMilliseconds % 10 != 0) {
            steps.odd++;
        }
        if (last != 0xFFFFFFFFUL && now != last) {
            q87_steps_add(&steps, (now + 3600000UL - last) % 3600000UL);
        }
        last = now;
        if (steps.changes >= 16 || GetTickCount() - start >= 400) {
            break;
        }
    }
    q87_steps_lines("st", &steps);
}

/* GetSystemTimeAsFileTime, by name: steps in milliseconds; "odd" counts the
 * steps that are not whole milliseconds. */
static void q87_clock_file(void)
{
    Q87FileNow call =
        (Q87FileNow) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetSystemTimeAsFileTime");
    Q87Steps steps;
    FILETIME now;
    DWORD start = GetTickCount();
    DWORD last = 0;
    DWORD delta;
    int first = 1;

    if (call == NULL) {
        probe_start("miss");
        probe_str("f", "GetSystemTimeAsFileTime");
        probe_end();
        return;
    }
    probe_zero(&steps, sizeof(steps));
    for (;;) {
        call(&now);
        steps.reads++;
        if (now.dwLowDateTime % 10000UL != 0) {
            steps.nonzero++;
        }
        if (!first && now.dwLowDateTime != last) {
            delta = now.dwLowDateTime - last;
            if (delta % 10000UL != 0) {
                steps.odd++;
            }
            q87_steps_add(&steps, delta / 10000UL);
        }
        first = 0;
        last = now.dwLowDateTime;
        if (steps.changes >= 16 || GetTickCount() - start >= 400) {
            break;
        }
    }
    q87_steps_lines("ft", &steps);
}

static void q87_clock_tick(void)
{
    Q87Steps steps;
    DWORD start = GetTickCount();
    DWORD last = start;
    DWORD now;

    probe_zero(&steps, sizeof(steps));
    for (;;) {
        now = GetTickCount();
        steps.reads++;
        if (now != last) {
            q87_steps_add(&steps, now - last);
        }
        last = now;
        if (steps.changes >= 16 || now - start >= 400) {
            break;
        }
    }
    q87_steps_lines("tick", &steps);
}

/* Whether @p time is in [from - 10 ms, to + 10 ms], at the hundredth. */
static int q87_inside(const FILETIME *time, const FILETIME *from, const FILETIME *to)
{
    return q87_ms(time, from) >= -10 && q87_ms(time, to) <= 10;
}

/* A time's milliseconds, and whether it holds anything finer. */
static DWORD q87_time_ms(const FILETIME *time, int *finer)
{
    SYSTEMTIME system;
    FILETIME back;

    probe_zero(&system, sizeof(system));
    *finer = 0;
    if (!FileTimeToSystemTime(time, &system)) {
        return 0xFFFF;
    }
    back.dwLowDateTime = 0;
    back.dwHighDateTime = 0;
    SystemTimeToFileTime(&system, &back);
    *finer = back.dwLowDateTime != time->dwLowDateTime;
    return system.wMilliseconds;
}

static void q87_quick_files(void)
{
    static const char *const names[6] = {"QC0.DAT", "QC1.DAT", "QC2.DAT",
                                         "QC3.DAT", "QC4.DAT", "QC5.DAT"};
    SYSTEMTIME before[6];
    SYSTEMTIME after[6];
    SYSTEMTIME copy_before;
    SYSTEMTIME copy_after;
    FILETIME from;
    FILETIME to;
    FILETIME times[3];
    FILETIME source[3];
    FILETIME previous;
    HANDLE file;
    DWORD index;
    DWORD written;
    DWORD error;
    DWORD ms;
    BOOL made[6];
    BOOL found;
    BOOL copied;
    int finer;

    for (index = 0; index < 6; index++) {
        GetSystemTime(&before[index]);
        file = CreateFileA(q87_at(0, names[index]), Q87_RW, 0, NULL, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, NULL);
        made[index] = file != INVALID_HANDLE_VALUE;
        if (made[index]) {
            WriteFile(file, "q", 1, &written, NULL);
            CloseHandle(file);
        }
        GetSystemTime(&after[index]);
    }
    previous.dwLowDateTime = 0;
    previous.dwHighDateTime = 0;
    for (index = 0; index < 6; index++) {
        found = q87_found(q87_at(0, names[index]), times);
        SystemTimeToFileTime(&before[index], &from);
        SystemTimeToFileTime(&after[index], &to);
        ms = q87_time_ms(&times[0], &finer);
        probe_start("qc");
        probe_u32("k", index);
        probe_u32("ok", made[index] && found);
        probe_u32("in", found && q87_inside(&times[0], &from, &to));
        probe_u32("cs", ms % 10 == 0);
        probe_u32("fine", finer);
        probe_end();
        /* Two makes may fall in one step of the clock or not: the machine's. */
        probe_start("qcm");
        probe_u32("k", index);
        probe_str("prev", index == 0 ? "-" : q87_relation(&times[0], &previous));
        probe_u32("b", before[index].wMilliseconds);
        probe_u32("a", after[index].wMilliseconds);
        probe_u32("c", ms);
        probe_end();
        q87_copy_time(&previous, &times[0]);
    }
    /* A copy is a file made: does its creation time get the hundredths too? */
    q87_found(q87_at(0, names[0]), source);
    Sleep(100);
    GetSystemTime(&copy_before);
    q87_arm();
    copied = CopyFileA(q87_at(1, names[0]), q87_at(2, "QCC.DAT"), FALSE);
    error = GetLastError();
    GetSystemTime(&copy_after);
    found = q87_found(q87_at(0, "QCC.DAT"), times);
    SystemTimeToFileTime(&copy_before, &from);
    SystemTimeToFileTime(&copy_after, &to);
    ms = q87_time_ms(&times[0], &finer);
    probe_start("qcp");
    probe_u32("r", copied != 0);
    q87_err_as("err", error);
    probe_u32("in", found && q87_inside(&times[0], &from, &to));
    probe_u32("cs", ms % 10 == 0);
    probe_u32("fine", finer);
    probe_str("src", q87_relation(&times[0], &source[0]));
    probe_str("w", q87_relation(&times[2], &source[2]));
    probe_end();
    probe_start("qcpm");
    probe_u32("b", copy_before.wMilliseconds);
    probe_u32("a", copy_after.wMilliseconds);
    probe_u32("c", ms);
    probe_end();
    for (index = 0; index < 6; index++) {
        q87_remove_path(q87_at(0, names[index]));
    }
    q87_remove_path(q87_at(0, "QCC.DAT"));
}

static void q87_clock(void)
{
    DWORD since = GetTickCount();

    q87_phase("clock");
    q87_clock_system();
    q87_clock_file();
    q87_clock_tick();
    q87_quick_files();
    q87_took("clock", since);
}

/* ---- ofdel ----------------------------------------------------------------- */

/* Four bytes as text, what is not printable as '?'. */
static const char *q87_four_text(const BYTE *bytes)
{
    DWORD index;

    for (index = 0; index < 4; index++) {
        BYTE value = bytes[index];

        q87_field[index] =
            value >= 0x20 && value < 0x7F && value != '|' && value != ';' ? (char) value : '?';
    }
    q87_field[4] = '\0';
    return q87_field;
}

/* Where the four bytes at the struct's offset 4 stand in its path; -1 if nowhere. */
static long q87_four_at(const OFSTRUCT *info, DWORD length)
{
    const BYTE *bytes = (const BYTE *) info;
    DWORD at;
    DWORD index;

    for (at = 0; at + 4 <= length; at++) {
        for (index = 0; index < 4; index++) {
            if ((BYTE) info->szPathName[at + index] != bytes[4 + index]) {
                break;
            }
        }
        if (index == 4) {
            return (long) at;
        }
    }
    return -1;
}

/*
 * OF_DELETE of @p name (in the work directory, or given relative to it with
 * it current) over an OFSTRUCT filled with @p fill: Q75FIO2 found path bytes
 * in Reserved1 and Reserved2 ("f.da" of "...\of.dat").
 */
static void q87_of_case(const char *label, const char *name, BYTE fill, int relative, int make)
{
    OFSTRUCT info;
    BYTE *bytes = (BYTE *) &info;
    HFILE answer;
    DWORD error;
    DWORD length;
    DWORD tail = 0;
    DWORD at;
    long four_at;
    int gone;

    if (make) {
        q87_make(name, 10);
    }
    for (at = 0; at < sizeof(info); at++) {
        bytes[at] = fill;
    }
    if (relative) {
        SetCurrentDirectoryA(q87_work);
    }
    q87_arm();
    answer = OpenFile(relative ? name : q87_at(1, name), &info, OF_DELETE);
    error = GetLastError();
    if (relative) {
        SetCurrentDirectoryA(q87_original[0] != '\0' ? q87_original : "C:\\W95T");
    }
    gone = GetFileAttributesA(q87_at(0, name)) == 0xFFFFFFFFUL;
    for (length = 0; length < OFS_MAXPATHNAME && info.szPathName[length] != '\0'; length++) {
    }
    for (at = length + 1; at < OFS_MAXPATHNAME; at++) {
        if ((BYTE) info.szPathName[at] != fill) {
            tail++;
        }
    }
    four_at = q87_four_at(&info, length);
    probe_start("ofd");
    probe_str("c", label);
    probe_str("fill", fill != 0 ? "cc" : "00");
    probe_str("hf", answer == HFILE_ERROR ? "err" : (answer == 0 ? "0" : "set"));
    q87_err_as("err", error);
    probe_u32("gone", gone);
    probe_u32("cb", info.cBytes);
    probe_u32("fixed", info.fFixedDisk);
    probe_u32("ec", info.nErrCode);
    probe_end();
    probe_start("ofdr");
    probe_str("c", label);
    probe_str("fill", fill != 0 ? "cc" : "00");
    probe_hex("r1", info.Reserved1);
    probe_hex("r2", info.Reserved2);
    probe_str("txt", q87_four_text(bytes + 4));
    probe_s32("at", four_at);
    probe_u32("len", length);
    probe_u32("tail", tail);
    probe_end();
    q87_remove_path(q87_at(0, name));
}

static void q87_ofdel(void)
{
    q87_phase("ofdel");
    CreateDirectoryA(q87_at(0, "OD"), NULL);
    q87_of_case("of_dat", "of.dat", 0x00, 0, 1);
    q87_of_case("of_dat", "of.dat", 0xCC, 0, 1);
    q87_of_case("x_dat", "x.dat", 0xCC, 0, 1);
    q87_of_case("eight", "abcdefgh.txt", 0xCC, 0, 1);
    q87_of_case("long", "Long OF Name.txt", 0xCC, 0, 1);
    q87_of_case("upper", "OFUP.DAT", 0xCC, 0, 1);
    q87_of_case("deeper", "OD\\of.dat", 0xCC, 0, 1);
    q87_of_case("relative", "rel.dat", 0xCC, 1, 1);
    q87_of_case("missing", "none.dat", 0xCC, 0, 0);
    RemoveDirectoryA(q87_at(0, "OD"));
}

/* ---- alias ----------------------------------------------------------------- */

/* The entry an exact name finds. */
static BOOL q87_entry(const char *path, WIN32_FIND_DATAA *found)
{
    HANDLE find;

    probe_zero(found, sizeof(*found));
    find = FindFirstFileA(path, found);
    if (find == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    FindClose(find);
    return TRUE;
}

static BOOL q87_create_new(const char *path, DWORD *error_out)
{
    HANDLE file;
    DWORD written = 0;

    q87_arm();
    file = CreateFileA(path, Q87_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    *error_out = GetLastError();
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    WriteFile(file, "efgh", 4, &written, NULL);
    CloseHandle(file);
    return TRUE;
}

/* A name made fresh with CREATE_NEW, and the entry it then has. */
static void q87_fresh(const char *label, const char *sub, const char *name)
{
    WIN32_FIND_DATAA found;
    DWORD error;
    BOOL made;
    BOOL listed;

    made = q87_create_new(q87_sub(0, sub, name), &error);
    listed = q87_entry(q87_sub(0, sub, name), &found);
    probe_start("alf");
    probe_str("c", label);
    probe_u32("ok", made != 0);
    q87_err_as("err", error);
    probe_str("n", listed ? found.cFileName : "none");
    probe_str("alt",
              listed && found.cAlternateFileName[0] != '\0' ? found.cAlternateFileName : "-");
    probe_end();
}

/* The long-named file made with its creation time set back and its alias read,
 * after its sibling if it has one; then renamed or moved away, or deleted. */
static void q87_alias_prepare(Q87Alias *alias)
{
    WIN32_FIND_DATAA found;
    DWORD error;
    DWORD length;

    alias->alias[0] = '\0';
    alias->ready = 0;
    alias->gone = 0;
    if (alias->is->sibling != NULL) {
        q87_create_new(q87_sub(0, alias->is->sub, alias->is->sibling), &error);
    }
    if (!q87_create_new(q87_sub(0, alias->is->sub, alias->is->name), &error)) {
        return;
    }
    q87_set_times(q87_sub(0, alias->is->sub, alias->is->name), &q87_old, NULL, NULL);
    if (!q87_entry(q87_sub(0, alias->is->sub, alias->is->name), &found)) {
        return;
    }
    for (length = 0; length < 15 && found.cAlternateFileName[length] != '\0'; length++) {
        alias->alias[length] = found.cAlternateFileName[length];
    }
    alias->alias[length] = '\0';
    q87_copy_time(&alias->created, &found.ftCreationTime);
    alias->ready = length != 0;
}

static void q87_alias_vanish(Q87Alias *alias)
{
    if (!alias->ready) {
        return;
    }
    if (alias->is->away_name != NULL) {
        alias->gone = MoveFileA(q87_sub(0, alias->is->sub, alias->is->name),
                                q87_sub(1, alias->is->away_sub, alias->is->away_name)) != 0;
    } else {
        alias->gone = DeleteFileA(q87_sub(0, alias->is->sub, alias->is->name)) != 0;
    }
}

static void q87_alias_setup_line(const Q87Alias *alias)
{
    probe_start("alm");
    probe_str("c", alias->is->label);
    probe_u32("ok", alias->ready);
    probe_str("alias", alias->alias[0] != '\0' ? alias->alias : "-");
    probe_u32("gone", alias->gone);
    probe_end();
}

/* The alias made again as a name of its own (in small letters if asked), or
 * the long name made again, and the entry that is then there. */
static void q87_alias_remake(const char *when, Q87Alias *alias)
{
    WIN32_FIND_DATAA found;
    char name[16];
    const char *path;
    DWORD error;
    DWORD index;
    BOOL made;
    BOOL listed;
    BOOL by_long;

    if (!alias->ready || !alias->gone) {
        probe_start("al");
        probe_str("t", when);
        probe_str("c", alias->is->label);
        probe_str("skip", "setup");
        probe_end();
        return;
    }
    for (index = 0; index < 15 && alias->alias[index] != '\0'; index++) {
        char value = alias->alias[index];

        name[index] =
            alias->is->lower && value >= 'A' && value <= 'Z' ? (char) (value - 'A' + 'a') : value;
    }
    name[index] = '\0';
    path = alias->is->again ? q87_sub(0, alias->is->remake_sub, alias->is->name)
                            : q87_sub(0, alias->is->remake_sub, name);
    made = q87_create_new(path, &error);
    listed = q87_entry(path, &found);
    by_long = !alias->is->again && GetFileAttributesA(q87_sub(2, alias->is->remake_sub,
                                                              alias->is->name)) != 0xFFFFFFFFUL;
    probe_start("al");
    probe_str("t", when);
    probe_str("c", alias->is->label);
    probe_u32("ok", made != 0);
    q87_err_as("err", error);
    if (listed) {
        probe_str("n", found.cFileName[0] != '\0' ? found.cFileName : "-");
        probe_str("alt", found.cAlternateFileName[0] != '\0' ? found.cAlternateFileName : "-");
        probe_str("cr", q87_relation(&found.ftCreationTime, &alias->created));
    } else {
        probe_str("n", "none");
    }
    probe_u32("long", by_long);
    probe_end();
}

/* The cases made at once: renamed away (in place, to another directory, made
 * again elsewhere or in small letters), deleted, each with and without a
 * sibling whose alias is ~1, and the long name made again. */
static const Q87AliasCase q87_now_cases[8] = {
    {"ren1", "A1", NULL, "Q87 Rn1 Name.txt", "A1", "Q87AW1.TMP", "A1", 0, 0},
    {"del1", "A1", NULL, "Q87 Dl1 Name.txt", NULL, NULL, "A1", 0, 0},
    {"ren2", "A3", "Q87 Rn2 Name A.txt", "Q87 Rn2 Name B.txt", "A3", "Q87AW2.TMP", "A3", 0, 0},
    {"del2", "A4", "Q87 Dl2 Name A.txt", "Q87 Dl2 Name B.txt", NULL, NULL, "A4", 0, 0},
    {"renx", "A1", NULL, "Q87 Rx1 Name.txt", "A1", "Q87AW3.TMP", "A2", 0, 0},
    {"mvdir", "A1", NULL, "Q87 Mv1 Name.txt", "A2", "Q87AW4.TMP", "A1", 0, 0},
    {"lower", "A1", NULL, "Q87 Lw1 Name.txt", "A1", "Q87AW5.TMP", "A1", 1, 0},
    {"again", "A1", NULL, "Q87 Ag1 Name.txt", "A1", "Q87AW6.TMP", "A1", 0, 1},
};

/* The same shapes made 18 s and 30 s after their files went (Q87TIME). */
static const Q87AliasCase q87_late_cases[8] = {
    {"ren1", "A1", NULL, "Q87 Ra1 Name.txt", "A1", "Q87LA1.TMP", "A1", 0, 0},
    {"renx", "A1", NULL, "Q87 Rb1 Name.txt", "A1", "Q87LB1.TMP", "A2", 0, 0},
    {"mvdir", "A1", NULL, "Q87 Rc1 Name.txt", "A2", "Q87LC1.TMP", "A1", 0, 0},
    {"lower", "A1", NULL, "Q87 Rd1 Name.txt", "A1", "Q87LD1.TMP", "A1", 1, 0},
    {"ren1", "A3", NULL, "Q87 Ra2 Name.txt", "A3", "Q87LA2.TMP", "A3", 0, 0},
    {"renx", "A3", NULL, "Q87 Rb2 Name.txt", "A3", "Q87LB2.TMP", "A4", 0, 0},
    {"mvdir", "A3", NULL, "Q87 Rc2 Name.txt", "A4", "Q87LC2.TMP", "A3", 0, 0},
    {"lower", "A3", NULL, "Q87 Rd2 Name.txt", "A3", "Q87LD2.TMP", "A3", 1, 0},
};

static Q87Alias q87_now_aliases[8];
static Q87Alias q87_late_aliases[8];

static void q87_alias_dirs(void)
{
    CreateDirectoryA(q87_at(0, "A1"), NULL);
    CreateDirectoryA(q87_at(0, "A2"), NULL);
    CreateDirectoryA(q87_at(0, "A3"), NULL);
    CreateDirectoryA(q87_at(0, "A4"), NULL);
    CreateDirectoryA(q87_at(0, "A5"), NULL);
}

static void q87_alias(void)
{
    DWORD index;

    q87_phase("alias");
    q87_alias_dirs();
    /* No history: an 8.3 name, a "~2" alone, then "~1" and "~2" side by side. */
    q87_fresh("plain", "A5", "Q87PLAIN.TXT");
    q87_fresh("fresh2", "A5", "Q87FR2~2.TXT");
    q87_fresh("sib1", "A5", "Q87SB2~1.TXT");
    q87_fresh("sib2", "A5", "Q87SB2~2.TXT");
    for (index = 0; index < 8; index++) {
        q87_now_aliases[index].is = &q87_now_cases[index];
        q87_alias_prepare(&q87_now_aliases[index]);
        q87_alias_vanish(&q87_now_aliases[index]);
        q87_alias_setup_line(&q87_now_aliases[index]);
        q87_alias_remake("now", &q87_now_aliases[index]);
    }
}

/* ---- locks ----------------------------------------------------------------- */

static void q87_lock_fill(const char *label, HANDLE file, DWORD *count_out)
{
    DWORD count = 0;
    DWORD error = Q87_SENTINEL;
    DWORD start = GetTickCount();
    DWORD took;
    BOOL done = TRUE;
    const char *stop;

    while (count < Q87_LOCK_CAP && GetTickCount() - start < Q87_LOCK_MS) {
        q87_arm();
        done = LockFile(file, 1000 + count * 2, 0, 1, 0);
        error = GetLastError();
        if (!done) {
            break;
        }
        count++;
    }
    took = GetTickCount() - start;
    stop = !done ? "refused" : (count >= Q87_LOCK_CAP ? "cap" : "time");
    *count_out = count;
    probe_start("lfill");
    probe_str("f", label);
    probe_str("stop", stop);
    if (!done) {
        probe_u32("n", count);
        q87_err_as("err", error);
    } else if (count >= Q87_LOCK_CAP) {
        probe_u32("n", count);
    }
    probe_end();
    probe_start("lfillm");
    probe_str("f", label);
    probe_u32("n", count);
    probe_u32("ms", took);
    probe_end();
}

static void q87_locks(void)
{
    static const char *const names[3] = {"L1.DAT", "L2.DAT", "L3.DAT"};
    HANDLE files[3];
    DWORD counts[3];
    DWORD index;
    DWORD unlocked;
    DWORD at;
    DWORD since = GetTickCount();

    q87_phase("locks");
    for (index = 0; index < 3; index++) {
        q87_make(names[index], 64);
        files[index] = CreateFileA(q87_at(0, names[index]), Q87_RW, Q87_SHARE_ALL, NULL,
                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        counts[index] = 0;
    }
    for (index = 0; index < 3; index++) {
        if (files[index] == INVALID_HANDLE_VALUE) {
            probe_start("lfill");
            probe_str("f", names[index]);
            probe_str("stop", "open");
            probe_end();
            continue;
        }
        q87_lock_fill(names[index], files[index], &counts[index]);
    }
    if (files[0] != INVALID_HANDLE_VALUE) {
        /* One more on the first file, every lock still held. */
        q87_arm();
        q87_answer("more_l1", (long) LockFile(files[0], 900, 0, 1, 0));
        UnlockFile(files[0], 900, 0, 1, 0);
    }
    for (index = 0; index < 3; index++) {
        unlocked = 0;
        for (at = 0; at < counts[index]; at++) {
            if (UnlockFile(files[index], 1000 + at * 2, 0, 1, 0)) {
                unlocked++;
            }
        }
        probe_start("lunfill");
        probe_str("f", names[index]);
        probe_u32("all", unlocked == counts[index]);
        probe_end();
    }
    for (index = 0; index < 3; index++) {
        if (files[index] == INVALID_HANDLE_VALUE) {
            continue;
        }
        q87_arm();
        q87_answer(index == 0 ? "again_l1" : (index == 1 ? "again_l2" : "again_l3"),
                   (long) LockFile(files[index], 1000, 0, 1, 0));
        UnlockFile(files[index], 1000, 0, 1, 0);
        CloseHandle(files[index]);
        q87_remove_path(q87_at(0, names[index]));
    }
    q87_took("locks", since);
}

/* ---- devopen --------------------------------------------------------------- */

static const char *const q87_forms[5] = {"bare", "txt", "colon", "dir", "dot"};
static const char *const q87_access_names[4] = {"n", "r", "w", "rw"};
static const char *const q87_access_errors[4] = {"ne", "re", "we", "rwe"};
static const DWORD q87_accesses[4] = {0, GENERIC_READ, GENERIC_WRITE, Q87_RW};

/* "X", "X.txt", "X:", the work directory's "X", "X." */
static void q87_device_name(char *out, const char *device, DWORD form)
{
    out[0] = '\0';
    if (form == 3) {
        lstrcpyA(out, q87_work);
        lstrcatA(out, "\\");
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

/* One name form opened four ways, each closed at once: whether it opened and
 * the last error the open left, a success's included. */
static void q87_devopen_case(const char *device, DWORD form)
{
    HANDLE file;
    DWORD errors[4];
    BOOL opened[4];
    DWORD type = 0;
    DWORD access;

    q87_device_name(q87_text, device, form);
    for (access = 0; access < 4; access++) {
        q87_arm();
        file = CreateFileA(q87_text, q87_accesses[access], Q87_SHARE_ALL, NULL, OPEN_EXISTING, 0,
                           NULL);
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
    probe_str("f", q87_forms[form]);
    for (access = 0; access < 4; access++) {
        probe_u32(q87_access_names[access], opened[access] != 0);
        q87_err_as(q87_access_errors[access], errors[access]);
    }
    probe_u32("ty", type);
    probe_end();
}

static void q87_devopen(void)
{
    DWORD form;

    q87_phase("devopen");
    for (form = 0; form < 5; form++) {
        q87_devopen_case("LPT1", form);
    }
    for (form = 0; form < 5; form++) {
        q87_devopen_case("PRN", form);
    }
    q87_devopen_case("COM1", 1);
    q87_devopen_case("COM1", 4);
    q87_devopen_case("AUX", 1);
    q87_devopen_case("AUX", 4);
}

/* ---- con ------------------------------------------------------------------- */

/* AllocConsole with the standard handles put back after it: x and y say
 * whether it changed the input's and the output's. */
static void q87_con_alloc(const char *label, HANDLE *input_out, HANDLE *output_out)
{
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE errors = GetStdHandle(STD_ERROR_HANDLE);
    BOOL answer;
    DWORD error;

    q87_arm();
    answer = AllocConsole();
    error = GetLastError();
    *input_out = GetStdHandle(STD_INPUT_HANDLE);
    *output_out = GetStdHandle(STD_OUTPUT_HANDLE);
    SetStdHandle(STD_INPUT_HANDLE, input);
    SetStdHandle(STD_OUTPUT_HANDLE, output);
    SetStdHandle(STD_ERROR_HANDLE, errors);
    q87_put(label, Q87_X | Q87_Y, (long) answer, error, *input_out != input, *output_out != output,
            NULL);
}

static void q87_con_free(const char *label)
{
    BOOL answer;
    DWORD error;

    q87_arm();
    answer = FreeConsole();
    error = GetLastError();
    q87_put(label, 0, (long) answer, error, 0, 0, NULL);
}

/* GetConsoleMode of a handle; its mode in x, 0xEEEEEEEE when left alone. */
static void q87_con_mode(const char *label, HANDLE handle)
{
    DWORD mode = Q87_FILL;
    BOOL answer;
    DWORD error;

    q87_arm();
    answer = GetConsoleMode(handle, &mode);
    error = GetLastError();
    q87_put(label, Q87_XHEX, (long) answer, error, mode, 0, NULL);
}

/* CONIN$ or CONOUT$ opened with @p access, and its mode; an open that fails
 * gives r=-1 with the open's error. */
static void q87_con_open_mode(const char *label, const char *name, DWORD access)
{
    HANDLE handle;
    DWORD error;

    q87_arm();
    handle = CreateFileA(name, access, Q87_SHARE_ALL, NULL, OPEN_EXISTING, 0, NULL);
    error = GetLastError();
    if (handle == INVALID_HANDLE_VALUE) {
        q87_put(label, 0, -1, error, 0, 0, NULL);
        return;
    }
    q87_con_mode(label, handle);
    CloseHandle(handle);
}

/* Started as any program is, on its parent's console. */
static void q87_kid_con_a(void)
{
    HANDLE input;
    HANDLE output;
    HANDLE handle;
    BOOL answer;
    DWORD error;

    q87_con_open_mode("m_inh_in", "CONIN$", Q87_RW);
    q87_con_free("free_inh");
    q87_con_free("free_none");
    q87_con_alloc("alloc1", &input, &output);
    q87_con_free("free_at_once");
    q87_con_alloc("alloc2", &input, &output);
    q87_con_mode("m_std_in", input);
    q87_con_mode("m_std_out", output);
    q87_con_open_mode("m_in_rw", "CONIN$", Q87_RW);
    q87_con_open_mode("m_in_r", "CONIN$", GENERIC_READ);
    q87_con_open_mode("m_in_w", "CONIN$", GENERIC_WRITE);
    q87_con_open_mode("m_out_rw", "CONOUT$", Q87_RW);
    handle = CreateFileA("CONIN$", Q87_RW, Q87_SHARE_ALL, NULL, OPEN_EXISTING, 0, NULL);
    if (handle != INVALID_HANDLE_VALUE) {
        q87_arm();
        answer = SetConsoleMode(handle, ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT);
        error = GetLastError();
        q87_put("set_in", 0, (long) answer, error, 0, 0, NULL);
        q87_con_mode("m_in_set", handle);
        CloseHandle(handle);
    }
    q87_con_free("free_used");
    q87_con_alloc("alloc3", &input, &output);
    q87_con_alloc("alloc_att", &input, &output);
    q87_con_free("free_last");
}

/* Started with DETACHED_PROCESS: no console at all. */
static void q87_kid_con_b(void)
{
    HANDLE input;
    HANDLE output;

    q87_con_open_mode("m_none_in", "CONIN$", Q87_RW);
    q87_con_free("free_none");
    q87_con_alloc("alloc1", &input, &output);
    q87_con_mode("m_std_in", input);
    q87_con_open_mode("m_in_rw", "CONIN$", Q87_RW);
    q87_con_open_mode("m_out_rw", "CONOUT$", Q87_RW);
    q87_con_free("free1");
    q87_con_alloc("alloc2", &input, &output);
    q87_con_free("free2");
}

/* Started with CREATE_NEW_CONSOLE: a console the system made for it. */
static void q87_kid_con_c(void)
{
    HANDLE input;
    HANDLE output;

    q87_con_open_mode("m_sys_in", "CONIN$", Q87_RW);
    q87_con_mode("m_sys_std", GetStdHandle(STD_INPUT_HANDLE));
    q87_con_alloc("alloc_att", &input, &output);
    q87_con_free("free_sys");
    q87_con_alloc("alloc1", &input, &output);
    q87_con_free("free1");
}

/* A console child, unless the probe has run too long to wait for one more. */
static void q87_con_kid(const char *who, DWORD kase, DWORD flags)
{
    if (GetTickCount() - q87_started > Q87_CON_LATE_MS) {
        probe_start("late");
        probe_str("skipped", who);
        probe_end();
        return;
    }
    q87_kid_run(who, kase, flags, NULL, Q87_KID_MS);
}

static void q87_con(void)
{
    DWORD since = GetTickCount();

    q87_phase("con");
    q87_con_kid("conA", Q87_KID_CON_A, 0);
    q87_con_kid("conB", Q87_KID_CON_B, DETACHED_PROCESS);
    q87_con_kid("conC", Q87_KID_CON_C, CREATE_NEW_CONSOLE);
    q87_took("con", since);
}

/* ---- Q87TIME: always ------------------------------------------------------- */

/* A write time against a close: whole seconds after the close's second, or
 * "same" when it is still @p before's. */
static void q87_against(const char *key, const FILETIME *time, const FILETIME *before,
                        const FILETIME *base)
{
    if (time->dwLowDateTime == before->dwLowDateTime &&
        time->dwHighDateTime == before->dwHighDateTime) {
        probe_str(key, "same");
    } else {
        probe_s32(key, q87_seconds(time, base));
    }
}

/* Opens @p name with @p disposition, writes three bytes unless @p bytes is 0,
 * and closes it; the clock as it closed in @p at. */
static BOOL q87_touch(const char *name, DWORD disposition, DWORD bytes, SYSTEMTIME *at)
{
    HANDLE file;
    DWORD written = 0;

    file = CreateFileA(q87_at(0, name), Q87_RW, 0, NULL, disposition, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        GetSystemTime(at);
        return FALSE;
    }
    if (bytes != 0) {
        WriteFile(file, "xyz", bytes, &written, NULL);
    }
    CloseHandle(file);
    GetSystemTime(at);
    return TRUE;
}

static void q87_always(void)
{
    static const char *const names[4] = {"AW1.DAT", "AW2.DAT", "AW3.DAT", "AW4.DAT"};
    static const char *const kinds[4] = {"always_w", "always_w", "always_0", "open_w"};
    static const char *const parities[4] = {"even", "odd", "odd", "even"};
    SYSTEMTIME made_at;
    SYSTEMTIME made_end;
    SYSTEMTIME closed[4];
    FILETIME made_base;
    FILETIME before[4][3];
    FILETIME after[3];
    FILETIME base;
    BOOL hit_made;
    BOOL hits[2];
    BOOL touched[4];
    DWORD index;
    DWORD since = GetTickCount();

    q87_phase("always");
    hit_made = q87_wait_for(0, 500, &made_at);
    for (index = 0; index < 4; index++) {
        q87_make(names[index], 10);
    }
    GetSystemTime(&made_end);
    q87_floor(&made_at, &made_base);
    for (index = 0; index < 4; index++) {
        q87_found(q87_at(0, names[index]), before[index]);
    }
    probe_start("awm");
    probe_u32("hit", hit_made != 0);
    probe_u32("same", made_at.wSecond == made_end.wSecond);
    probe_s32("w", q87_seconds(&before[0][2], &made_base));
    probe_end();
    /* 3.6 s, then the next even second's half: 4 s after the make. */
    Sleep(3600);
    hits[0] = q87_wait_for(0, 500, &closed[0]);
    touched[0] = q87_touch(names[0], CREATE_ALWAYS, 3, &closed[0]);
    touched[3] = q87_touch(names[3], OPEN_EXISTING, 3, &closed[3]);
    hits[1] = q87_wait_for(1, 500, &closed[1]);
    touched[1] = q87_touch(names[1], CREATE_ALWAYS, 3, &closed[1]);
    touched[2] = q87_touch(names[2], CREATE_ALWAYS, 0, &closed[2]);
    for (index = 0; index < 4; index++) {
        q87_found(q87_at(0, names[index]), after);
        q87_floor(&closed[index], &base);
        probe_start("aw");
        probe_str("f", kinds[index]);
        probe_str("par", parities[index]);
        probe_u32("hit", hits[index == 0 || index == 3 ? 0 : 1] != 0);
        probe_u32("ok", touched[index] != 0);
        probe_str("c", q87_relation(&after[0], &before[index][0]));
        probe_str("w", q87_relation(&after[2], &before[index][2]));
        q87_against("ws", &after[2], &before[index][2], &base);
        probe_s32("made", q87_seconds(&after[2], &made_base));
        probe_end();
        probe_start("awc");
        probe_str("f", kinds[index]);
        probe_u32("s", closed[index].wSecond);
        probe_u32("ms", closed[index].wMilliseconds);
        probe_end();
        q87_remove_path(q87_at(0, names[index]));
    }
    q87_took("always", since);
}

/* ---- Q87TIME: twoopen, mapclose, inherit ------------------------------------ */

static void q87_stamp_line(const char *label, const FILETIME *before, const FILETIME *previous,
                           const FILETIME *after)
{
    FILETIME now;
    SYSTEMTIME at;
    long from_now;

    GetSystemTime(&at);
    SystemTimeToFileTime(&at, &now);
    from_now = q87_seconds(&after[2], &now);
    /* Against now only as near or far: the second a close falls in is the run's. */
    probe_start("stamp");
    probe_str("f", label);
    probe_str("c", q87_relation(&after[0], &before[0]));
    probe_str("a", q87_relation(&after[1], &before[1]));
    probe_str("w", q87_relation(&after[2], &before[2]));
    probe_str("wp", previous != NULL ? q87_relation(&after[2], &previous[2]) : "-");
    if (from_now >= -3 && from_now <= 3) {
        probe_str("wn", "now");
    } else if (from_now == -Q87_FAR || from_now == Q87_FAR) {
        probe_str("wn", "far");
    } else {
        probe_s32("wn", from_now);
    }
    probe_end();
}

/* The file's times set back, then read. */
static void q87_back(const char *name, FILETIME *before)
{
    q87_set_times(q87_at(0, name), &q87_old, &q87_old, &q87_old);
    q87_found(q87_at(0, name), before);
}

static HANDLE q87_open_rw(const char *name, DWORD access)
{
    return CreateFileA(q87_at(0, name), access, Q87_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
}

/* Two opens of TO.DAT, @p writer_first saying which closes first. */
static void q87_two_pair(const char *first_label, const char *second_label, int writer_first)
{
    FILETIME before[3];
    FILETIME middle[3];
    FILETIME after[3];
    HANDLE writer;
    HANDLE other;
    DWORD written = 0;

    q87_back("TO.DAT", before);
    writer = q87_open_rw("TO.DAT", Q87_RW);
    other = q87_open_rw("TO.DAT", Q87_RW);
    if (writer == INVALID_HANDLE_VALUE || other == INVALID_HANDLE_VALUE) {
        probe_start("stamp");
        probe_str("f", first_label);
        probe_str("skip", "open");
        probe_end();
        if (writer != INVALID_HANDLE_VALUE) {
            CloseHandle(writer);
        }
        if (other != INVALID_HANDLE_VALUE) {
            CloseHandle(other);
        }
        return;
    }
    WriteFile(writer, "w", 1, &written, NULL);
    CloseHandle(writer_first ? writer : other);
    q87_found(q87_at(0, "TO.DAT"), middle);
    q87_stamp_line(first_label, before, NULL, middle);
    Sleep(2200);
    CloseHandle(writer_first ? other : writer);
    q87_found(q87_at(0, "TO.DAT"), after);
    q87_stamp_line(second_label, before, middle, after);
}

static void q87_twoopen(void)
{
    FILETIME before[3];
    FILETIME middle[3];
    FILETIME after[3];
    HANDLE one;
    HANDLE two;
    DWORD since = GetTickCount();

    q87_phase("twoopen");
    q87_make("TO.DAT", 10);
    q87_two_pair("wfirst_w", "wfirst_o", 1);
    q87_two_pair("ofirst_o", "ofirst_w", 0);
    q87_back("TO.DAT", before);
    one = q87_open_rw("TO.DAT", GENERIC_READ);
    two = q87_open_rw("TO.DAT", GENERIC_READ);
    if (one != INVALID_HANDLE_VALUE) {
        CloseHandle(one);
    }
    q87_found(q87_at(0, "TO.DAT"), middle);
    q87_stamp_line("read_1", before, NULL, middle);
    if (two != INVALID_HANDLE_VALUE) {
        CloseHandle(two);
    }
    q87_found(q87_at(0, "TO.DAT"), after);
    q87_stamp_line("read_2", before, middle, after);
    /* A flush with nothing written, then the close. */
    q87_back("TO.DAT", before);
    one = q87_open_rw("TO.DAT", Q87_RW);
    if (one != INVALID_HANDLE_VALUE) {
        q87_arm();
        q87_answer("flush_none", (long) FlushFileBuffers(one));
        q87_found(q87_at(0, "TO.DAT"), middle);
        q87_stamp_line("flush_none", before, NULL, middle);
        CloseHandle(one);
        q87_found(q87_at(0, "TO.DAT"), after);
        q87_stamp_line("flush_close", before, middle, after);
    }
    q87_remove_path(q87_at(0, "TO.DAT"));
    q87_took("twoopen", since);
}

/* MP.DAT mapped to read, one byte read through the view, then its file, view
 * and mapping let go in the order @p order names ("fvm" or "mvf"). */
static void q87_map_case(const char *order)
{
    FILETIME before[3];
    FILETIME previous[3];
    FILETIME after[3];
    HANDLE file;
    HANDLE mapping = NULL;
    BYTE *view = NULL;
    BYTE first = 0;
    DWORD index;
    char label[8];

    q87_back("MP.DAT", before);
    file = q87_open_rw("MP.DAT", GENERIC_READ);
    if (file != INVALID_HANDLE_VALUE) {
        mapping = CreateFileMappingA(file, NULL, PAGE_READONLY, 0, 0, NULL);
    }
    if (mapping != NULL) {
        view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
    }
    if (view != NULL) {
        first = view[0];
    }
    probe_start("mp");
    probe_str("o", order);
    probe_u32("file", file != INVALID_HANDLE_VALUE);
    probe_u32("map", mapping != NULL);
    probe_u32("view", view != NULL);
    probe_hex("b", first);
    probe_end();
    q87_copy_time(&previous[0], &before[0]);
    q87_copy_time(&previous[1], &before[1]);
    q87_copy_time(&previous[2], &before[2]);
    for (index = 0; index < 3; index++) {
        char what = order[index];

        if (what == 'f' && file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
        } else if (what == 'v' && view != NULL) {
            UnmapViewOfFile(view);
        } else if (what == 'm' && mapping != NULL) {
            CloseHandle(mapping);
        }
        q87_found(q87_at(0, "MP.DAT"), after);
        label[0] = order[0];
        label[1] = order[1];
        label[2] = order[2];
        label[3] = '_';
        label[4] = what;
        label[5] = '\0';
        q87_stamp_line(label, before, previous, after);
        q87_copy_time(&previous[0], &after[0]);
        q87_copy_time(&previous[1], &after[1]);
        q87_copy_time(&previous[2], &after[2]);
    }
}

static void q87_mapclose(void)
{
    q87_phase("mapclose");
    q87_make("MP.DAT", 64);
    q87_map_case("fvm");
    q87_map_case("mvf");
    q87_arm();
    q87_answer("mp_del", (long) DeleteFileA(q87_at(0, "MP.DAT")));
}

/* The child's side: one byte read through the handle its parent gave it. */
static void q87_kid_inherited(int hold)
{
    HANDLE up = CreateEventA(NULL, FALSE, FALSE, Q87_UP);
    HANDLE go = CreateEventA(NULL, FALSE, FALSE, Q87_GO);
    BYTE one[4];
    DWORD got = 0xFFFF;
    DWORD error;
    BOOL done;

    q87_arm();
    done = ReadFile((HANDLE) q87_share->arg, one, 1, &got, NULL);
    error = GetLastError();
    q87_put("read", Q87_X, (long) done, error, got, 0, NULL);
    q87_share->stage = 1;
    if (hold && up != NULL && go != NULL) {
        SetEvent(up);
        q87_share->stage = WaitForSingleObject(go, 5000) == WAIT_OBJECT_0 ? 2 : 3;
    }
}

static HANDLE q87_open_inheritable(const char *name)
{
    SECURITY_ATTRIBUTES security;

    probe_zero(&security, sizeof(security));
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;
    return CreateFileA(q87_at(0, name), GENERIC_READ, Q87_SHARE_ALL, &security, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
}

static void q87_inherit(void)
{
    PROCESS_INFORMATION process;
    FILETIME before[3];
    FILETIME middle[3];
    FILETIME after[3];
    HANDLE file;
    HANDLE up = CreateEventA(NULL, FALSE, FALSE, Q87_UP);
    HANDLE go = CreateEventA(NULL, FALSE, FALSE, Q87_GO);
    DWORD waited;
    DWORD since = GetTickCount();

    q87_phase("inherit");
    q87_make("IH.DAT", 10);
    /* The parent's handle closed while the child holds its copy. */
    q87_back("IH.DAT", before);
    file = q87_open_inheritable("IH.DAT");
    if (file != INVALID_HANDLE_VALUE && up != NULL && go != NULL &&
        q87_kid_start("hold", Q87_KID_HOLD, 0, NULL, (DWORD) file, &process)) {
        waited = WaitForSingleObject(up, 5000);
        probe_start("kidup");
        probe_u32("late", waited != WAIT_OBJECT_0);
        probe_end();
        CloseHandle(file);
        q87_found(q87_at(0, "IH.DAT"), middle);
        q87_stamp_line("ih_parent", before, NULL, middle);
        SetEvent(go);
        WaitForSingleObject(process.hProcess, 5000);
        q87_found(q87_at(0, "IH.DAT"), after);
        q87_stamp_line("ih_kid", before, middle, after);
        q87_kid_end("hold", &process, Q87_KID_MS);
    } else if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    /* The child's copy gone first, at its exit. */
    q87_back("IH.DAT", before);
    file = q87_open_inheritable("IH.DAT");
    if (file != INVALID_HANDLE_VALUE &&
        q87_kid_start("quick", Q87_KID_QUICK, 0, NULL, (DWORD) file, &process)) {
        WaitForSingleObject(process.hProcess, 5000);
        q87_found(q87_at(0, "IH.DAT"), middle);
        q87_stamp_line("ih2_kid", before, NULL, middle);
        CloseHandle(file);
        q87_found(q87_at(0, "IH.DAT"), after);
        q87_stamp_line("ih2_parent", before, middle, after);
        q87_kid_end("quick", &process, Q87_KID_MS);
    } else if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    if (up != NULL) {
        CloseHandle(up);
    }
    if (go != NULL) {
        CloseHandle(go);
    }
    q87_remove_path(q87_at(0, "IH.DAT"));
    q87_took("inherit", since);
}

/* ---- Q87TIME: late ----------------------------------------------------------- */

static void q87_late_setup(void)
{
    DWORD index;

    q87_phase("setup");
    q87_alias_dirs();
    /* Every file made first, then every one sent away, as Q76STAMP's setup. */
    for (index = 0; index < 8; index++) {
        q87_late_aliases[index].is = &q87_late_cases[index];
        q87_alias_prepare(&q87_late_aliases[index]);
    }
    for (index = 0; index < 8; index++) {
        q87_alias_vanish(&q87_late_aliases[index]);
        q87_alias_setup_line(&q87_late_aliases[index]);
    }
}

/* Waits until @p ms after @p since; whether the phases between ran past it. */
static void q87_until(DWORD since, DWORD ms, const char *label)
{
    DWORD over = GetTickCount() - since > ms;

    while (GetTickCount() - since < ms) {
        Sleep(100);
    }
    probe_start("waited");
    probe_str("f", label);
    probe_u32("over", over);
    probe_end();
}

static void q87_late(DWORD from, const char *when)
{
    DWORD index;

    q87_phase(when);
    for (index = from; index < from + 4; index++) {
        q87_alias_remake(when, &q87_late_aliases[index]);
    }
}

static void q87_times(void)
{
    DWORD set_up;

    q87_late_setup();
    set_up = GetTickCount();
    q87_always();
    q87_twoopen();
    q87_mapclose();
    q87_inherit();
    q87_until(set_up, Q87_LATE1_MS, "s18");
    q87_late(0, "late18");
    q87_until(set_up, Q87_LATE2_MS, "s30");
    q87_late(4, "late30");
}

/* ---- Q87PORT: the children ---------------------------------------------------- */

static const char *const q87_ports[4] = {"COM1", "LPT1", "AUX", "PRN"};
static const char *const q87_port_labels[8] = {"com1_w", "lpt1_w", "aux_w", "prn_w",
                                               "com1_r", "lpt1_r", "aux_r", "prn_r"};

static HANDLE q87_io_file;
static int q87_io_read;
static volatile LONG q87_io_done;
static BOOL q87_io_answer;
static DWORD q87_io_count;
static DWORD q87_io_error;
static BYTE q87_io_bytes[16];

static DWORD WINAPI q87_io(LPVOID unused)
{
    BOOL answer;
    DWORD count = 0xFFFF;
    DWORD error;

    (void) unused;
    SetLastError(Q87_SENTINEL);
    if (q87_io_read) {
        answer = ReadFile(q87_io_file, q87_io_bytes, 8, &count, NULL);
    } else {
        answer = WriteFile(q87_io_file, "Q87\r\n", 5, &count, NULL);
    }
    error = GetLastError();
    q87_io_answer = answer;
    q87_io_count = count;
    q87_io_error = error;
    q87_io_done = 1;
    return 0;
}

/* Waits for the call's thread to say it ended, @p ms at most. */
static int q87_io_wait(DWORD ms)
{
    DWORD start = GetTickCount();

    while (!q87_io_done && GetTickCount() - start < ms) {
        Sleep(50);
    }
    return q87_io_done != 0;
}

/* The guard: any dialog box that comes up while the child runs, closed. */
static HWND q87_box_seen[32];
static DWORD q87_box_seen_count;
static HWND q87_boxes[8];
static DWORD q87_box_rounds[8];
static DWORD q87_box_count;
static char q87_box_title[24];
static volatile LONG q87_guard_stop;

static int q87_is_box(HWND window)
{
    char name[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0 && IsWindowVisible(window);
}

static BOOL CALLBACK q87_box_snap(HWND window, LPARAM unused)
{
    (void) unused;
    if (q87_is_box(window) && q87_box_seen_count < 32) {
        q87_box_seen[q87_box_seen_count++] = window;
    }
    return TRUE;
}

static BOOL CALLBACK q87_box_spot(HWND window, LPARAM unused)
{
    DWORD index;

    (void) unused;
    if (!q87_is_box(window)) {
        return TRUE;
    }
    for (index = 0; index < q87_box_seen_count; index++) {
        if (q87_box_seen[index] == window) {
            return TRUE;
        }
    }
    for (index = 0; index < q87_box_count; index++) {
        if (q87_boxes[index] == window) {
            return TRUE;
        }
    }
    if (q87_box_count < 8) {
        if (q87_box_count == 0) {
            GetWindowTextA(window, q87_box_title, sizeof(q87_box_title));
        }
        q87_boxes[q87_box_count++] = window;
    }
    return TRUE;
}

/* WM_CLOSE, then IDCANCEL, then IDOK, in turn, a round of 250 ms each. */
static DWORD WINAPI q87_guard(LPVOID unused)
{
    DWORD index;
    DWORD round;

    (void) unused;
    while (!q87_guard_stop) {
        EnumWindows(q87_box_spot, 0);
        for (index = 0; index < q87_box_count; index++) {
            if (!IsWindow(q87_boxes[index])) {
                continue;
            }
            round = q87_box_rounds[index]++ % 3;
            if (round == 0) {
                PostMessageA(q87_boxes[index], WM_CLOSE, 0, 0);
            } else {
                PostMessageA(q87_boxes[index], WM_COMMAND, round == 1 ? IDCANCEL : IDOK, 0);
            }
        }
        Sleep(250);
    }
    return 0;
}

static void q87_kid_port(DWORD number)
{
    Q87Timeouts get_timeouts =
        (Q87Timeouts) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetCommTimeouts");
    Q87Purge purge = (Q87Purge) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "PurgeComm");
    const char *device = q87_ports[number & 3];
    COMMTIMEOUTS timeouts;
    HANDLE guard;
    HANDLE thread = NULL;
    DWORD id;
    DWORD error;
    DWORD position;
    DWORD used;
    BOOL answer;
    int closed = 0;
    int ended = 0;
    char text[Q87_TEXT];

    q87_io_read = number >= 4;
    q87_guard_stop = 0;
    EnumWindows(q87_box_snap, 0);
    guard = CreateThread(NULL, 0, q87_guard, NULL, 0, &id);
    q87_arm();
    q87_io_file = CreateFileA(device, Q87_RW, 0, NULL, OPEN_EXISTING, 0, NULL);
    error = GetLastError();
    q87_put("open_rw", 0, q87_io_file != INVALID_HANDLE_VALUE, error, 0, 0, NULL);
    if (q87_io_file == INVALID_HANDLE_VALUE) {
        q87_arm();
        q87_io_file = CreateFileA(device, q87_io_read ? GENERIC_READ : GENERIC_WRITE, 0, NULL,
                                  OPEN_EXISTING, 0, NULL);
        error = GetLastError();
        q87_put("open_one", 0, q87_io_file != INVALID_HANDLE_VALUE, error, 0, 0, NULL);
    }
    if (q87_io_file != INVALID_HANDLE_VALUE) {
        if (get_timeouts != NULL) {
            timeouts.ReadIntervalTimeout = Q87_FILL;
            timeouts.ReadTotalTimeoutMultiplier = Q87_FILL;
            timeouts.ReadTotalTimeoutConstant = Q87_FILL;
            timeouts.WriteTotalTimeoutMultiplier = Q87_FILL;
            timeouts.WriteTotalTimeoutConstant = Q87_FILL;
            q87_arm();
            answer = get_timeouts(q87_io_file, &timeouts);
            error = GetLastError();
            used = q87_hex8(text, 0, timeouts.ReadTotalTimeoutMultiplier);
            text[used++] = ',';
            q87_hex8(text, used, timeouts.WriteTotalTimeoutConstant);
            q87_put("timeouts", Q87_XHEX | Q87_Y | Q87_T, (long) answer, error,
                    timeouts.ReadIntervalTimeout, timeouts.ReadTotalTimeoutConstant, text);
        }
        q87_share->stage = 1;
        q87_io_done = 0;
        thread = CreateThread(NULL, 0, q87_io, NULL, 0, &id);
        if (thread == NULL) {
            q87_put("thread", 0, 0, GetLastError(), 0, 0, NULL);
        } else {
            ended = q87_io_wait(Q87_IO_MS);
            if (!ended && purge != NULL) {
                q87_share->stage = 2;
                q87_arm();
                answer = purge(q87_io_file,
                               PURGE_RXABORT | PURGE_RXCLEAR | PURGE_TXABORT | PURGE_TXCLEAR);
                error = GetLastError();
                q87_put("purge", 0, (long) answer, error, 0, 0, NULL);
                ended = q87_io_wait(Q87_PURGE_MS);
            }
            if (!ended) {
                q87_share->stage = 3;
                q87_arm();
                answer = CloseHandle(q87_io_file);
                error = GetLastError();
                closed = 1;
                q87_put("close_mid", 0, (long) answer, error, 0, 0, NULL);
                ended = q87_io_wait(Q87_PURGE_MS);
            }
            q87_put(q87_io_read ? "read" : "write", Q87_X | Q87_Y | Q87_T,
                    ended ? (long) q87_io_answer : -1, ended ? q87_io_error : Q87_SENTINEL,
                    ended ? q87_io_count : 0xFFFF, (DWORD) ended,
                    ended && q87_io_read && q87_io_count <= 8
                        ? q87_bytes(q87_io_bytes, q87_io_count)
                        : "-");
            if (ended && !closed) {
                q87_arm();
                position = SetFilePointer(q87_io_file, 0, NULL, FILE_CURRENT);
                error = GetLastError();
                q87_put("pos", 0, (long) position, error, 0, 0, NULL);
            }
        }
        if (!closed) {
            q87_arm();
            answer = CloseHandle(q87_io_file);
            error = GetLastError();
            q87_put("close", 0, (long) answer, error, 0, 0, NULL);
        }
    }
    q87_guard_stop = 1;
    if (guard != NULL) {
        WaitForSingleObject(guard, 1000);
        CloseHandle(guard);
    }
    q87_put("boxes", Q87_T, (long) q87_box_count, Q87_SENTINEL, 0, 0,
            q87_box_count != 0 && q87_box_title[0] != '\0' ? q87_box_title : "-");
    q87_share->stage = ended ? 0x10 : 0x20 | q87_share->stage;
}

static void q87_ports_mode(void)
{
    DWORD first = 0;
    DWORD last = 7;
    DWORD number;
    DWORD start = GetTickCount();

    if (probe_has_argument(Q87_PORTN)) {
        first = probe_argument_hex(Q87_PORTN) & 7;
        last = first;
    }
    for (number = first; number <= last; number++) {
        q87_phase(q87_port_labels[number]);
        if (GetTickCount() - start > Q87_PORT_LATE_MS) {
            probe_start("late");
            probe_str("skipped", q87_port_labels[number]);
            probe_end();
            continue;
        }
        q87_kid_run(q87_port_labels[number], Q87_KID_PORT + number, 0, NULL, Q87_PORT_WAIT_MS);
    }
}

/* ---- the child's entry ------------------------------------------------------ */

static void q87_kid_main(void)
{
    DWORD kase = probe_argument_hex(Q87_KID);

    q87_share_open();
    if (q87_share == NULL || q87_share->kase != kase) {
        ExitProcess(Q87_KID_CODE | 0xEE);
    }
    if (kase == Q87_KID_TEMP) {
        q87_kid_temp();
    } else if (kase == Q87_KID_HOLD) {
        q87_kid_inherited(1);
    } else if (kase == Q87_KID_QUICK) {
        q87_kid_inherited(0);
    } else if (kase == Q87_KID_CON_A) {
        q87_kid_con_a();
    } else if (kase == Q87_KID_CON_B) {
        q87_kid_con_b();
    } else if (kase == Q87_KID_CON_C) {
        q87_kid_con_c();
    } else if (kase >= Q87_KID_PORT && kase < Q87_KID_PORT + 8) {
        q87_kid_port(kase - Q87_KID_PORT);
    }
    ExitProcess(Q87_KID_CODE | (q87_share->stage & 0xFFUL));
}

/* ---- the entry --------------------------------------------------------------- */

static BOOL q87_work_make(void)
{
    BOOL made;
    DWORD error;

    CreateDirectoryA(Q87_TMP, NULL);
    q87_wipe(q87_work, 0);
    q87_arm();
    made = CreateDirectoryA(q87_work, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q87_err_as("err", error);
    probe_end();
    probe_check(made, "work directory");
    return made;
}

static void q87_cleanup(void)
{
    char current[MAX_PATH];
    DWORD gone;

    q87_phase("cleanup");
    SetCurrentDirectoryA(q87_original[0] != '\0' ? q87_original : "C:\\W95T");
    q87_wipe(q87_work, 0);
    gone = GetFileAttributesA(q87_work) == 0xFFFFFFFFUL;
    probe_start("cleanup");
    probe_u32("gone", gone);
    probe_end();
    current[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, current);
    probe_start("cwd_back");
    probe_str("same", lstrcmpiA(current, q87_original) == 0 ? "yes" : "no");
    probe_end();
    RemoveDirectoryA(Q87_TMP);
}

static void q87_finish(void)
{
    probe_start("timem");
    probe_u32("ms", GetTickCount() - q87_started);
    probe_end();
    probe_finish();
}

void w95t_entry(void)
{
    char depth[8];
    DWORD length;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(Q87_KID)) {
        q87_kid_main();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q87_DEPTH, depth, sizeof(depth)) != 0) {
        /* Started again without its word: never run the probe twice. */
        ExitProcess(Q87_KID_CODE | 0xEF);
    }
    SetEnvironmentVariableA(Q87_DEPTH, "1");
    q87_started = GetTickCount();
    q87_original[0] = '\0';
    length = GetCurrentDirectoryA(MAX_PATH, q87_original);
    if (length == 0 || length >= MAX_PATH) {
        lstrcpyA(q87_original, "C:\\W95T");
    }
    q87_share_open();
    if (probe_has_argument(Q87_PORTS) || probe_has_argument(Q87_PORTN)) {
        probe_begin(Q87_PORT_ID);
        probe_start("share");
        probe_u32("ok", q87_share != NULL);
        probe_end();
        q87_ports_mode();
        q87_finish();
    }
    if (probe_has_argument(Q87_TIMES)) {
        probe_begin(Q87_TIME_ID);
        q87_work = Q87_TWORK;
        if (q87_work_make()) {
            q87_times();
            q87_cleanup();
        }
        q87_finish();
    }
    probe_begin(Q87_ID);
    q87_work = Q87_WORK;
    probe_start("share");
    probe_u32("ok", q87_share != NULL);
    probe_end();
    if (q87_work_make()) {
        q87_dostime();
        q87_tempname();
        q87_clock();
        q87_ofdel();
        q87_alias();
        q87_locks();
        q87_devopen();
        q87_con();
        q87_cleanup();
    }
    q87_finish();
}
