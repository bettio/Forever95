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
 * Files VI: the times on C: that only a wait shows, beyond Q55FILE's and
 * Q70FIO's stamps.
 *
 * A console program with no window. It works inside C:\W95T\TMP\Q76, which it
 * empties and makes first and removes last, and makes and removes files whose
 * names start with "Q76" in C:\'s root. Every call is made with the last
 * error set to a sentinel, and a line says "err=keep" when the call left it
 * alone. The phases run in this order, so that one wait of 16 s serves the
 * tunnelling cases and holds the phases that wait anyway:
 *
 *   - tunnel: a long-named file whose creation time was set back, deleted,
 *     or renamed away, then its alias made as a name of its own at once, in
 *     a directory of its own and in C:\'s root: the names FindFirstFileA
 *     then reports, the creation time, and whether the long name finds it;
 *   - now: a file made, written and closed at 100, 300, 500, 700 and 900 ms
 *     past an even and an odd second (GetSystemTime polled): its write time
 *     against that second, and where its creation time falls; the clock at
 *     the close and the second stored go on a line of their own;
 *   - setup: four more such files made and taken away, for the late phase;
 *     nothing is deleted or renamed from here until then;
 *   - flushstamp: a write at 100 ms past an even second, FlushFileBuffers
 *     2.1 s later, the close 2.1 s after that: the write time the directory
 *     entry and the handle hold after each, against a file made beside the
 *     write, whose stamp has the same rounding;
 *   - always: CREATE_ALWAYS over a file whose creation time was set back:
 *     its three times after the open, through the entry and the handle, and
 *     after a write and the close, and after a close with no write;
 *   - access: the access date after a close of an open asking no access, of
 *     one asking to read, and of an open and its duplicate in turn, the times
 *     set back each time;
 *   - late: 16 s after the setup phase took its files away, their aliases
 *     made, as in tunnel.
 *
 * Times are printed as relations ("same", "newer", "older") or as whole
 * seconds against a moment of the run, never as the run's own values. With
 * /q76time each phase also prints the milliseconds since the start, on a line
 * of its own.
 */

#include "PROBE.H"

#define Q76_ID "Q76STAMP"
#define Q76_TMP "C:\\W95T\\TMP"
#define Q76_WORK "C:\\W95T\\TMP\\Q76"
#define Q76_SUB "C:\\W95T\\TMP\\Q76\\TUN"
#define Q76_ROOT "C:"
#define Q76_SENTINEL 0xDEADUL
#define Q76_RW (GENERIC_READ | GENERIC_WRITE)
#define Q76_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q76_TIME "/q76time"
#define Q76_TUNNEL_MS 16000
#define Q76_STEP_MS 2100
#define Q76_POLL_MS 2600
/* The now phase starts no case past this, so the entry stays inside 40 s. */
#define Q76_NOW_MS 8000
#define Q76_WINDOW_MS 80
#define Q76_TUNNELS 8
#define Q76_FAR 99999L

typedef struct Q76Tunnel
{
    char alias[16];
    FILETIME created;
    int ready;
    int gone;
} Q76Tunnel;

static char q76_paths[3][MAX_PATH];
static char q76_name[32];
static DWORD q76_started;
static int q76_timed;
static int q76_clock_ms;
static DWORD q76_second = 0xFFFF;
static DWORD q76_changed;
static DWORD q76_polled;
static int q76_synced;
static Q76Tunnel q76_tunnels[Q76_TUNNELS];

/* 1995-08-24 09:30:01.005 UTC, Q55FILE's second time. */
static const FILETIME q76_old = {0x2F9835D0UL, 0x01BA7204UL};

/* The tunnelling cases: four at once, then four 16 s later. */
static const char *const q76_tunnel_places[Q76_TUNNELS] = {
    "sub", "sub", "root", "root", "sub", "sub", "root", "root",
};
static const char *const q76_tunnel_dirs[Q76_TUNNELS] = {
    Q76_SUB, Q76_SUB, Q76_ROOT, Q76_ROOT, Q76_SUB, Q76_SUB, Q76_ROOT, Q76_ROOT,
};
static const char *const q76_tunnel_names[Q76_TUNNELS] = {
    "Q76 Now Delete.txt",  "Q76 Now Rename.txt",  "Q76 Now Delete.txt",  "Q76 Now Rename.txt",
    "Q76 Late Delete.txt", "Q76 Late Rename.txt", "Q76 Late Delete.txt", "Q76 Late Rename.txt",
};
/* Where a rename takes the file; NULL for a delete. */
static const char *const q76_tunnel_aways[Q76_TUNNELS] = {
    NULL, "Q76AWAY1.TMP", NULL, "Q76AWAY1.TMP", NULL, "Q76AWAY2.TMP", NULL, "Q76AWAY2.TMP",
};

/* ---- helpers --------------------------------------------------------------- */

static const char *q76_in(DWORD slot, const char *directory, const char *name)
{
    lstrcpyA(q76_paths[slot], directory);
    lstrcatA(q76_paths[slot], "\\");
    lstrcatA(q76_paths[slot], name);
    return q76_paths[slot];
}

static const char *q76_at(DWORD slot, const char *name)
{
    return q76_in(slot, Q76_WORK, name);
}

static void q76_arm(void)
{
    SetLastError(Q76_SENTINEL);
}

static void q76_err_as(const char *key, DWORD error)
{
    if (error == Q76_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

static void q76_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q76_err_as("err", error);
    probe_end();
}

static void q76_phase(const char *name)
{
    DWORD now = GetTickCount();

    probe_phase(name);
    if (q76_timed) {
        probe_start("tick");
        probe_str("p", name);
        probe_u32("ms", now - q76_started);
        probe_end();
    }
}

/* A file of @p count bytes, made whole and closed. */
static void q76_make(const char *name, DWORD count)
{
    HANDLE file;
    DWORD written = 0;

    SetFileAttributesA(q76_at(0, name), FILE_ATTRIBUTE_NORMAL);
    file =
        CreateFileA(q76_at(0, name), Q76_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    if (count != 0) {
        WriteFile(file, "ABCDEFGHIJKLMNOP", count < 16 ? count : 16, &written, NULL);
    }
    CloseHandle(file);
}

/* Removes everything under @p directory, then the directory itself. */
static void q76_wipe(const char *directory, DWORD depth)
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
                q76_wipe(child, depth + 1);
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

/* The files of the root whose names start with "Q76", which only this probe
 * makes there. */
static DWORD q76_wipe_root(void)
{
    char path[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD removed = 0;
    DWORD rounds = 0;

    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(Q76_ROOT "\\Q76*", &found);
    if (find == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 &&
            lstrlenA(found.cFileName) + 4 < MAX_PATH) {
            lstrcpyA(path, Q76_ROOT "\\");
            lstrcatA(path, found.cFileName);
            SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
            if (DeleteFileA(path)) {
                removed++;
            }
        }
        probe_zero(&found, sizeof(found));
        rounds++;
    } while (rounds < 32 && FindNextFileA(find, &found));
    FindClose(find);
    return removed;
}

static const char *q76_relation(const FILETIME *one, const FILETIME *two)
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
 * Q76_FAR past that. Only 32-bit arithmetic: no runtime helper. */
static long q76_between(const FILETIME *one, const FILETIME *two, DWORD unit)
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
        return negative ? -Q76_FAR : Q76_FAR;
    }
    return negative ? -(long) (low / unit) : (long) (low / unit);
}

static long q76_seconds(const FILETIME *one, const FILETIME *two)
{
    long tenths = q76_between(one, two, 1000000UL);

    return tenths == Q76_FAR || tenths == -Q76_FAR ? tenths : tenths / 10;
}

static long q76_ms(const FILETIME *one, const FILETIME *two)
{
    return q76_between(one, two, 10000UL);
}

static void q76_copy_time(FILETIME *to, const FILETIME *from)
{
    to->dwLowDateTime = from->dwLowDateTime;
    to->dwHighDateTime = from->dwHighDateTime;
}

/* A name's three times as FindFirstFileA reports them; FALSE when not found. */
static BOOL q76_found(const char *path, FILETIME *times)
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
    q76_copy_time(&times[0], &found.ftCreationTime);
    q76_copy_time(&times[1], &found.ftLastAccessTime);
    q76_copy_time(&times[2], &found.ftLastWriteTime);
    return TRUE;
}

static BOOL q76_set_times(const char *path, const FILETIME *created, const FILETIME *accessed,
                          const FILETIME *written)
{
    HANDLE file;
    BOOL done;

    file = CreateFileA(path, Q76_RW, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    done = SetFileTime(file, created, accessed, written);
    CloseHandle(file);
    return done;
}

static void q76_now(FILETIME *now)
{
    SYSTEMTIME system;

    GetSystemTime(&system);
    SystemTimeToFileTime(&system, now);
}

/*
 * Polls the clock until it is @p ms to @p ms + 80 past a second of the
 * parity asked for; FALSE when that does not come within 2.6 s. A clock that
 * never shows milliseconds is read as the tick count since its second
 * changed, once a change has been seen between two close polls.
 */
static BOOL q76_wait_for(DWORD odd, DWORD ms, SYSTEMTIME *at)
{
    DWORD start = GetTickCount();
    DWORD tick;
    DWORD into;

    for (;;) {
        tick = GetTickCount();
        GetSystemTime(at);
        if (at->wMilliseconds != 0) {
            q76_clock_ms = 1;
        }
        if (at->wSecond != q76_second) {
            q76_synced = q76_second != 0xFFFF && tick - q76_polled <= 30;
            q76_second = at->wSecond;
            q76_changed = tick;
        }
        q76_polled = tick;
        into = q76_clock_ms ? at->wMilliseconds : tick - q76_changed;
        if ((q76_clock_ms || q76_synced) && (DWORD) (at->wSecond & 1) == odd && into >= ms &&
            into < ms + Q76_WINDOW_MS) {
            return TRUE;
        }
        if (tick - start > Q76_POLL_MS) {
            return FALSE;
        }
        Sleep(0);
    }
}

static void q76_stamp_line(const char *label, const FILETIME *before, const FILETIME *after)
{
    probe_start("stamp");
    probe_str("f", label);
    probe_str("c", q76_relation(&after[0], &before[0]));
    probe_str("a", q76_relation(&after[1], &before[1]));
    probe_str("w", q76_relation(&after[2], &before[2]));
    probe_end();
}

/* ---- tunnel ---------------------------------------------------------------- */

/* The long-named file made with its creation time set back, its alias read,
 * then deleted or renamed away. */
static void q76_tunnel_prepare(DWORD index)
{
    Q76Tunnel *tunnel = &q76_tunnels[index];
    const char *path = q76_in(0, q76_tunnel_dirs[index], q76_tunnel_names[index]);
    WIN32_FIND_DATAA found;
    HANDLE file;
    HANDLE find;
    DWORD written = 0;
    DWORD length;

    probe_zero(tunnel, sizeof(*tunnel));
    file = CreateFileA(path, Q76_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    WriteFile(file, "abcd", 4, &written, NULL);
    CloseHandle(file);
    q76_set_times(path, &q76_old, NULL, NULL);
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(path, &found);
    if (find == INVALID_HANDLE_VALUE) {
        return;
    }
    FindClose(find);
    for (length = 0; length < 15 && found.cAlternateFileName[length] != '\0'; length++) {
        tunnel->alias[length] = found.cAlternateFileName[length];
    }
    tunnel->alias[length] = '\0';
    q76_copy_time(&tunnel->created, &found.ftCreationTime);
    tunnel->ready = length != 0;
}

static void q76_tunnel_vanish(DWORD index)
{
    Q76Tunnel *tunnel = &q76_tunnels[index];
    const char *path = q76_in(0, q76_tunnel_dirs[index], q76_tunnel_names[index]);

    if (!tunnel->ready) {
        return;
    }
    if (q76_tunnel_aways[index] != NULL) {
        tunnel->gone =
            MoveFileA(path, q76_in(1, q76_tunnel_dirs[index], q76_tunnel_aways[index])) != 0;
    } else {
        tunnel->gone = DeleteFileA(path) != 0;
    }
}

static void q76_tunnel_setup_line(const char *when, DWORD index)
{
    Q76Tunnel *tunnel = &q76_tunnels[index];

    probe_start("tunm");
    probe_str("t", when);
    probe_str("p", q76_tunnel_places[index]);
    probe_str("w", q76_tunnel_aways[index] != NULL ? "ren" : "del");
    probe_u32("ok", tunnel->ready);
    probe_str("alias", tunnel->alias[0] != '\0' ? tunnel->alias : "-");
    probe_u32("gone", tunnel->gone);
    probe_end();
}

/* The alias made as a name of its own, and what the directory then says. */
static void q76_tunnel_remake(const char *when, DWORD index)
{
    Q76Tunnel *tunnel = &q76_tunnels[index];
    const char *path;
    WIN32_FIND_DATAA found;
    HANDLE file;
    HANDLE find;
    DWORD written = 0;
    DWORD error;
    DWORD by_long;

    if (!tunnel->ready || !tunnel->gone) {
        probe_start("tun");
        probe_str("t", when);
        probe_str("p", q76_tunnel_places[index]);
        probe_str("w", q76_tunnel_aways[index] != NULL ? "ren" : "del");
        probe_str("skip", "setup");
        probe_end();
        return;
    }
    path = q76_in(1, q76_tunnel_dirs[index], tunnel->alias);
    q76_arm();
    file = CreateFileA(path, Q76_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, "efgh", 4, &written, NULL);
        CloseHandle(file);
    }
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(path, &found);
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    by_long = GetFileAttributesA(q76_in(2, q76_tunnel_dirs[index], q76_tunnel_names[index])) !=
              0xFFFFFFFF;
    probe_start("tun");
    probe_str("t", when);
    probe_str("p", q76_tunnel_places[index]);
    probe_str("w", q76_tunnel_aways[index] != NULL ? "ren" : "del");
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q76_err_as("err", error);
    if (find != INVALID_HANDLE_VALUE) {
        probe_str("n", found.cFileName[0] != '\0' ? found.cFileName : "-");
        probe_str("alt", found.cAlternateFileName[0] != '\0' ? found.cAlternateFileName : "-");
        probe_str("c", q76_relation(&found.ftCreationTime, &tunnel->created));
    } else {
        probe_str("n", "none");
    }
    probe_u32("long", by_long);
    probe_end();
}

/* The four cases at once, each removed again before the next begins. */
static void q76_tunnel(void)
{
    DWORD index;

    q76_phase("tunnel");
    for (index = 0; index < 4; index++) {
        q76_tunnel_prepare(index);
        q76_tunnel_vanish(index);
        q76_tunnel_setup_line("now", index);
        q76_tunnel_remake("now", index);
    }
    q76_wipe(Q76_SUB, 0);
    CreateDirectoryA(Q76_SUB, NULL);
    q76_wipe_root();
}

/* The four late ones made and taken away together. Nothing is deleted or
 * renamed after this until the late phase, so that nothing else can take
 * their place in a cache of names. */
static void q76_setup(void)
{
    DWORD index;

    q76_phase("setup");
    /* Both of a place first, so that their aliases differ. */
    for (index = 4; index < Q76_TUNNELS; index++) {
        q76_tunnel_prepare(index);
    }
    for (index = 4; index < Q76_TUNNELS; index++) {
        q76_tunnel_vanish(index);
        q76_tunnel_setup_line("late", index);
    }
}

static void q76_late(void)
{
    DWORD index;

    q76_phase("late");
    for (index = 4; index < Q76_TUNNELS; index++) {
        q76_tunnel_remake("late", index);
    }
}

/* ---- now ------------------------------------------------------------------- */

/* Where a creation time falls: inside the call's window, on an even second,
 * on a whole second, or elsewhere. */
static const char *q76_place(const FILETIME *created, const FILETIME *from, const FILETIME *to)
{
    SYSTEMTIME system;

    if (q76_ms(created, from) >= -60 && q76_ms(created, to) <= 60) {
        return "in";
    }
    probe_zero(&system, sizeof(system));
    if (FileTimeToSystemTime(created, &system) && system.wMilliseconds == 0) {
        return (system.wSecond & 1) == 0 ? "even" : "whole";
    }
    return "other";
}

static void q76_now_case(DWORD index, DWORD odd, DWORD ms)
{
    SYSTEMTIME start;
    SYSTEMTIME end;
    FILETIME from;
    FILETIME to;
    FILETIME base;
    FILETIME times[3];
    HANDLE file;
    DWORD written = 0;
    SYSTEMTIME stored;
    BOOL hit;
    BOOL found;
    long second;
    const char *place;

    lstrcpyA(q76_name, "NOW00.DAT");
    q76_name[3] = (char) ('0' + index / 10);
    q76_name[4] = (char) ('0' + index % 10);
    hit = q76_wait_for(odd, ms, &start);
    file = CreateFileA(q76_at(0, q76_name), Q76_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, "n", 1, &written, NULL);
        CloseHandle(file);
    }
    GetSystemTime(&end);
    SystemTimeToFileTime(&start, &from);
    SystemTimeToFileTime(&end, &to);
    start.wMilliseconds = 0;
    SystemTimeToFileTime(&start, &base);
    found = q76_found(q76_at(0, q76_name), times);
    second = q76_seconds(&times[2], &base);
    place = found ? q76_place(&times[0], &from, &to) : "-";
    probe_zero(&stored, sizeof(stored));
    FileTimeToSystemTime(&times[2], &stored);
    probe_start("now");
    probe_u32("k", index);
    probe_str("par", odd ? "odd" : "even");
    probe_u32("ms", ms);
    probe_u32("hit", hit != 0);
    probe_u32("same", start.wSecond == end.wSecond);
    probe_u32("found", found != 0);
    probe_s32("w", second);
    probe_str("c", place);
    probe_end();
    /* The clock at the close and the second stored: the run's own, on a line of its own. */
    probe_start("nowm");
    probe_u32("k", index);
    probe_u32("close_s", end.wSecond);
    probe_u32("close_ms", end.wMilliseconds);
    probe_u32("stored_s", stored.wSecond);
    probe_u32("stored_ms", stored.wMilliseconds);
    probe_end();
}

static void q76_now_phase(void)
{
    static const DWORD odds[10] = {0, 0, 0, 0, 0, 1, 1, 1, 1, 1};
    static const DWORD offsets[10] = {100, 300, 500, 700, 900, 100, 300, 500, 700, 900};
    DWORD start = GetTickCount();
    DWORD index;

    q76_phase("now");
    for (index = 0; index < 10; index++) {
        if (GetTickCount() - start > Q76_NOW_MS) {
            probe_start("now");
            probe_u32("k", index);
            probe_str("skip", "late");
            probe_end();
            continue;
        }
        q76_now_case(index, odds[index], offsets[index]);
    }
}

/* ---- flushstamp ------------------------------------------------------------ */

/* A write time against the reference: "old" when it is still the time set
 * back, else whole seconds after the reference's own stamp. */
static void q76_versus(const char *key, BOOL have, const FILETIME *time, const FILETIME *reference)
{
    long from_old = have ? q76_seconds(time, &q76_old) : 0;

    if (!have) {
        probe_str(key, "-");
    } else if (from_old >= -2 && from_old <= 2) {
        probe_str(key, "old");
    } else {
        probe_s32(key, q76_seconds(time, reference));
    }
}

static void q76_flush_line(const char *label, HANDLE file, const FILETIME *reference)
{
    FILETIME entry[3];
    FILETIME held[3];
    BOOL have_entry;
    BOOL have_held = FALSE;

    have_entry = q76_found(q76_at(0, "FL.DAT"), entry);
    probe_zero(held, sizeof(held));
    if (file != INVALID_HANDLE_VALUE) {
        have_held = GetFileTime(file, &held[0], &held[1], &held[2]);
    }
    probe_start("fs");
    probe_str("k", label);
    q76_versus("entry", have_entry, &entry[2], reference);
    q76_versus("handle", have_held, &held[2], reference);
    probe_end();
}

static void q76_flushstamp(void)
{
    SYSTEMTIME at;
    FILETIME base;
    FILETIME reference[3];
    HANDLE file;
    DWORD written = 0;
    BOOL hit;
    BOOL have;
    long offset;

    q76_phase("flushstamp");
    q76_make("FL.DAT", 10);
    q76_set_times(q76_at(0, "FL.DAT"), &q76_old, &q76_old, &q76_old);
    hit = q76_wait_for(0, 100, &at);
    file = CreateFileA(q76_at(0, "FL.DAT"), Q76_RW, Q76_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    /* Made beside the write: its stamp has the rounding the write's has. */
    q76_make("FLREF.DAT", 1);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, "abc", 3, &written, NULL);
    }
    have = q76_found(q76_at(0, "FLREF.DAT"), reference);
    at.wMilliseconds = 0;
    SystemTimeToFileTime(&at, &base);
    offset = q76_seconds(&reference[2], &base);
    probe_start("fsref");
    probe_u32("hit", hit != 0);
    probe_u32("open", file != INVALID_HANDLE_VALUE);
    probe_u32("ref", have != 0);
    probe_s32("w", offset);
    probe_end();
    if (file == INVALID_HANDLE_VALUE || !have) {
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
        }
        return;
    }
    q76_flush_line("write", file, &reference[2]);
    Sleep(Q76_STEP_MS);
    q76_arm();
    q76_answer("flush", (long) FlushFileBuffers(file));
    q76_flush_line("flush", file, &reference[2]);
    Sleep(Q76_STEP_MS);
    CloseHandle(file);
    q76_flush_line("close", INVALID_HANDLE_VALUE, &reference[2]);
}

/* ---- always ---------------------------------------------------------------- */

static void q76_always_line(const char *label, const FILETIME *before, const FILETIME *times)
{
    FILETIME now;
    long from_now;

    q76_now(&now);
    from_now = q76_seconds(&times[2], &now);
    probe_start("al");
    probe_str("k", label);
    probe_str("c", q76_relation(&times[0], &before[0]));
    probe_str("a", q76_relation(&times[1], &before[1]));
    probe_str("w", q76_relation(&times[2], &before[2]));
    probe_str("wc", q76_relation(&times[2], &times[0]));
    if (from_now >= -3 && from_now <= 3) {
        probe_str("wnow", "now");
    } else if (from_now == -Q76_FAR) {
        probe_str("wnow", "old");
    } else {
        probe_s32("wnow", from_now);
    }
    probe_end();
}

static void q76_always(void)
{
    FILETIME before[3];
    FILETIME times[3];
    HANDLE file;
    DWORD written = 0;
    DWORD error;

    q76_phase("always");
    q76_make("AL.DAT", 10);
    q76_set_times(q76_at(0, "AL.DAT"), &q76_old, NULL, NULL);
    q76_found(q76_at(0, "AL.DAT"), before);
    q76_always_line("before", before, before);
    Sleep(Q76_STEP_MS);
    q76_arm();
    file = CreateFileA(q76_at(0, "AL.DAT"), Q76_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    error = GetLastError();
    probe_start("open");
    probe_str("f", "always");
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q76_err_as("err", error);
    probe_end();
    if (file != INVALID_HANDLE_VALUE) {
        q76_found(q76_at(0, "AL.DAT"), times);
        q76_always_line("open_entry", before, times);
        probe_zero(times, sizeof(times));
        GetFileTime(file, &times[0], &times[1], &times[2]);
        q76_always_line("open_handle", before, times);
        WriteFile(file, "abc", 3, &written, NULL);
        CloseHandle(file);
        q76_found(q76_at(0, "AL.DAT"), times);
        q76_always_line("closed", before, times);
    }
    /* Again with no write between the open and the close. */
    q76_set_times(q76_at(0, "AL.DAT"), &q76_old, NULL, NULL);
    q76_found(q76_at(0, "AL.DAT"), before);
    Sleep(Q76_STEP_MS);
    file = CreateFileA(q76_at(0, "AL.DAT"), Q76_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q76_found(q76_at(0, "AL.DAT"), times);
    q76_always_line("nowrite", before, times);
}

/* ---- access ---------------------------------------------------------------- */

static void q76_access(void)
{
    FILETIME before[3];
    FILETIME after[3];
    const char *path = q76_at(1, "AC.DAT");
    HANDLE file;
    HANDLE copy = INVALID_HANDLE_VALUE;
    DWORD error;
    DWORD got = 0;
    BOOL done;
    BYTE four[4];

    q76_phase("access");
    q76_make("AC.DAT", 10);

    q76_set_times(path, &q76_old, &q76_old, &q76_old);
    q76_found(path, before);
    q76_arm();
    file = CreateFileA(path, 0, Q76_SHARE_ALL, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    probe_start("open");
    probe_str("f", "no_access");
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q76_err_as("err", error);
    probe_end();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q76_found(path, after);
    q76_stamp_line("no_access", before, after);

    q76_set_times(path, &q76_old, &q76_old, &q76_old);
    q76_found(path, before);
    file = CreateFileA(path, GENERIC_READ, Q76_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q76_found(path, after);
    q76_stamp_line("read_open", before, after);

    q76_set_times(path, &q76_old, &q76_old, &q76_old);
    q76_found(path, before);
    file = CreateFileA(path, GENERIC_READ, Q76_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        q76_arm();
        done = DuplicateHandle(GetCurrentProcess(), file, GetCurrentProcess(), &copy, 0, FALSE,
                               DUPLICATE_SAME_ACCESS);
        q76_answer("dup", (long) done);
        CloseHandle(file);
        q76_found(path, after);
        q76_stamp_line("dup_first", before, after);
        if (done) {
            CloseHandle(copy);
        }
        q76_found(path, after);
        q76_stamp_line("dup_both", before, after);
    }

    /* A read through the duplicate alone, the duplicate closed first. */
    q76_set_times(path, &q76_old, &q76_old, &q76_old);
    q76_found(path, before);
    file = CreateFileA(path, GENERIC_READ, Q76_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        copy = INVALID_HANDLE_VALUE;
        done = DuplicateHandle(GetCurrentProcess(), file, GetCurrentProcess(), &copy, 0, FALSE,
                               DUPLICATE_SAME_ACCESS);
        if (done) {
            ReadFile(copy, four, 4, &got, NULL);
            CloseHandle(copy);
        }
        q76_found(path, after);
        q76_stamp_line("dupread_copy", before, after);
        CloseHandle(file);
        q76_found(path, after);
        q76_stamp_line("dupread_both", before, after);
    }
}

void w95t_entry(void)
{
    char current[MAX_PATH];
    char original[MAX_PATH];
    BOOL made;
    DWORD error;
    DWORD tunnelled;
    DWORD waited;
    DWORD removed;
    DWORD gone;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q76_ID);
    q76_timed = probe_has_argument(Q76_TIME);
    q76_started = GetTickCount();
    original[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, original);
    CreateDirectoryA(Q76_TMP, NULL);
    q76_wipe(Q76_WORK, 0);
    removed = q76_wipe_root();
    q76_arm();
    made = CreateDirectoryA(Q76_WORK, NULL);
    error = GetLastError();
    if (made) {
        made = CreateDirectoryA(Q76_SUB, NULL);
    }
    probe_start("work");
    probe_u32("made", made != 0);
    q76_err_as("err", error);
    probe_u32("stale", removed);
    probe_end();
    probe_check(made, "work directory");
    if (made) {
        q76_tunnel();
        q76_now_phase();
        q76_setup();
        tunnelled = GetTickCount();
        q76_flushstamp();
        q76_always();
        q76_access();
        waited = GetTickCount() - tunnelled;
        while (GetTickCount() - tunnelled < Q76_TUNNEL_MS) {
            Sleep(100);
        }
        /* The phases between ran past the wait only if this says so. */
        probe_start("waited");
        probe_u32("over", waited > Q76_TUNNEL_MS);
        probe_end();
        q76_late();
        q76_phase("cleanup");
        SetCurrentDirectoryA(original[0] != '\0' ? original : "C:\\");
        q76_wipe(Q76_WORK, 0);
        removed = q76_wipe_root();
        gone = GetFileAttributesA(Q76_WORK) == 0xFFFFFFFF;
        probe_start("cleanup");
        probe_u32("gone", gone);
        probe_u32("root", removed);
        probe_end();
        current[0] = '\0';
        GetCurrentDirectoryA(MAX_PATH, current);
        probe_start("cwd_back");
        probe_str("same", lstrcmpA(current, original) == 0 ? "yes" : "no");
        probe_end();
        RemoveDirectoryA(Q76_TMP);
    }
    probe_finish();
}
