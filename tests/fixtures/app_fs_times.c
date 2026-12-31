/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The file times program (ADR-179): files on C:, served by the FAT server from
 * the disk tests/disks/mount.txt makes. It sets a file's three times and reads
 * them back as FAT keeps them (Q55FILE times: the creation time to the
 * hundredth, the access time a date, the write time to the even second); has
 * a close date the access today unless SetFileTime set it, and the write time
 * land at the close (Q70FIO stamp); keeps a write time set through later
 * writes (Q55FILE wset); finds the same times a search finds (Q70FIO tcmp);
 * refuses what Q55FILE's answers refused; reads one index for every handle
 * to a file and another for another file (Q55FILE bsame); and dates a file by
 * the clock a program has set. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long dwLowDateTime;
    unsigned long dwHighDateTime;
} FILETIME;

typedef struct
{
    unsigned short wYear;
    unsigned short wMonth;
    unsigned short wDayOfWeek;
    unsigned short wDay;
    unsigned short wHour;
    unsigned short wMinute;
    unsigned short wSecond;
    unsigned short wMilliseconds;
} SYSTEMTIME;

typedef struct
{
    unsigned long dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    unsigned long nFileSizeHigh;
    unsigned long nFileSizeLow;
    unsigned long dwReserved0;
    unsigned long dwReserved1;
    char cFileName[260];
    char cAlternateFileName[14];
} WIN32_FIND_DATAA;

typedef struct
{
    unsigned long dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    unsigned long dwVolumeSerialNumber;
    unsigned long nFileSizeHigh;
    unsigned long nFileSizeLow;
    unsigned long nNumberOfLinks;
    unsigned long nFileIndexHigh;
    unsigned long nFileIndexLow;
} BY_HANDLE_FILE_INFORMATION;

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall FlushFileBuffers(void *hFile);
__declspec(dllimport) int __stdcall DuplicateHandle(void *hSourceProcessHandle,
                                                    void *hSourceHandle,
                                                    void *hTargetProcessHandle,
                                                    void **lpTargetHandle,
                                                    unsigned long dwDesiredAccess,
                                                    int bInheritHandle, unsigned long dwOptions);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) int __stdcall SetFileTime(void *hFile, const FILETIME *lpCreationTime,
                                                const FILETIME *lpLastAccessTime,
                                                const FILETIME *lpLastWriteTime);
__declspec(dllimport) int __stdcall GetFileTime(void *hFile, FILETIME *lpCreationTime,
                                                FILETIME *lpLastAccessTime,
                                                FILETIME *lpLastWriteTime);
__declspec(dllimport) int __stdcall GetFileInformationByHandle(
    void *hFile, BY_HANDLE_FILE_INFORMATION *lpFileInformation);
__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName,
                                                    WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindClose(void *hFindFile);
__declspec(dllimport) void __stdcall GetSystemTime(SYSTEMTIME *lpSystemTime);
__declspec(dllimport) int __stdcall SetLocalTime(const SYSTEMTIME *lpSystemTime);
__declspec(dllimport) int __stdcall FileTimeToLocalFileTime(const FILETIME *lpFileTime,
                                                            FILETIME *lpLocalFileTime);
__declspec(dllimport) int __stdcall FileTimeToSystemTime(const FILETIME *lpFileTime,
                                                         SYSTEMTIME *lpSystemTime);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x00000001UL
#define FILE_SHARE_WRITE 0x00000002UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x00000080UL
#define FILE_ATTRIBUTE_ARCHIVE 0x00000020UL
#define INVALID_HANDLE_VALUE ((void *) -1)

#define ERROR_ACCESS_DENIED 5UL
#define ERROR_INVALID_DATA 13UL

/* A last error no call here sets, to see it kept. */
#define KEPT 0x1234UL

#define TIMES_FILE "C:\\W95T\\TIMES.DAT"
#define OTHER_FILE "C:\\W95T\\OTHER.DAT"
#define ALWAYS_FILE "C:\\W95T\\ALWAYS.DAT"
#define MADE_FILE "C:\\W95T\\MADE.DAT"
#define FLUSHED_FILE "C:\\W95T\\FLUSHED.DAT"
#define DUP_FILE "C:\\W95T\\DUP.DAT"
#define DUPLICATE_SAME_ACCESS 2UL

/*
 * Q55FILE's fixed moments (Q55FILE.C, q55_fixed) and what Windows 95 read back
 * after setting them: 1995-08-24 09:30:01.005 as a creation time keeps its odd
 * second (09:30:01.000), 2000-02-29 10:11:13.5 as an access time its date,
 * 1996-07-15 13:45:27.1234567 as a write time the even second (13:45:26).
 */
static const FILETIME creation_set = {0x2F9835D0UL, 0x01BA7204UL};
static const FILETIME creation_read = {0x2F977280UL, 0x01BA7204UL};
static const FILETIME access_set = {0x4EE881C0UL, 0x01BF829DUL};
static const FILETIME access_read = {0xEBCC8000UL, 0x01BF8247UL};
static const FILETIME write_set = {0xE156CC07UL, 0x01BB7253UL};
static const FILETIME write_read = {0xE0AB5F00UL, 0x01BB7253UL};
/* 1979-12-31 23:59:59, before FAT's first day, and 2107-12-31 23:59:58, its last. */
static const FILETIME before_fat = {0xE13CE980UL, 0x01A8E79FUL};
static const FILETIME fat_last = {0x66D29300UL, 0x023868B8UL};
/* 1995-08-24 09:30:00.000, a creation time on an even second, which FAT keeps whole. */
static const FILETIME always_set = {0x2EFEDC00UL, 0x01BA7204UL};

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int same_time(const FILETIME *a, const FILETIME *b)
{
    return a->dwLowDateTime == b->dwLowDateTime && a->dwHighDateTime == b->dwHighDateTime;
}

static void *open_for(const char *name, unsigned long access, unsigned long disposition)
{
    void *file;

    CALL(file = CreateFileA(name, access, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, disposition,
                            FILE_ATTRIBUTE_NORMAL, 0));

    return file;
}

static int close_file(void *file)
{
    int closed;

    CALL(closed = CloseHandle(file));

    return closed;
}

/* A file made with some bytes in it, closed. */
static int make_file(const char *name, unsigned long count)
{
    void *file = open_for(name, GENERIC_READ | GENERIC_WRITE, CREATE_ALWAYS);
    unsigned long written = 0;
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = WriteFile(file, "0123456789", count, &written, 0));
    right = right && written == count;

    return close_file(file) && right;
}

/* The three times a search finds for a name, without opening it. */
static int found_times(const char *name, FILETIME times[3])
{
    WIN32_FIND_DATAA data;
    void *search;
    int closed;

    CALL(search = FindFirstFileA(name, &data));
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    times[0] = data.ftCreationTime;
    times[1] = data.ftLastAccessTime;
    times[2] = data.ftLastWriteTime;
    CALL(closed = FindClose(search));

    return closed;
}

/* Today's date, as the system's clock has it. */
static void today(SYSTEMTIME *date)
{
    CALL(GetSystemTime(date));
}

/* Whether a time is a date alone, and one of two days (the clock may pass midnight between). */
static int is_day(const FILETIME *time, const SYSTEMTIME *first, const SYSTEMTIME *second)
{
    SYSTEMTIME read;
    int converted;

    CALL(converted = FileTimeToSystemTime(time, &read));
    if (!converted || read.wHour != 0 || read.wMinute != 0 || read.wSecond != 0 ||
        read.wMilliseconds != 0) {
        return 0;
    }

    return (read.wYear == first->wYear && read.wMonth == first->wMonth &&
            read.wDay == first->wDay) ||
           (read.wYear == second->wYear && read.wMonth == second->wMonth &&
            read.wDay == second->wDay);
}

/* Q55FILE times: each time set reads back as FAT keeps it, and only the times given change. */
static int set_and_read(void)
{
    FILETIME times[3];
    void *file = open_for(TIMES_FILE, GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    SetLastError(KEPT);
    CALL(right = SetFileTime(file, &creation_set, &access_set, &write_set));
    right = right && GetLastError() == KEPT;
    CALL(right = right && GetFileTime(file, &times[0], &times[1], &times[2]));
    right = right && same_time(&times[0], &creation_read) && same_time(&times[1], &access_read) &&
            same_time(&times[2], &write_read);
    CALL(right = right && SetFileTime(file, 0, 0, 0));
    CALL(right = right && GetFileTime(file, 0, 0, &times[2]));
    right = right && same_time(&times[2], &write_read);

    return close_file(file) && right;
}

/*
 * Q70FIO stamp: the access date stays while a file is open and a close dates
 * it today; the write time lands at the close of an open that wrote; an
 * access date SetFileTime set is kept by the close.
 */
static int stamped_at_close(void)
{
    FILETIME found[3];
    SYSTEMTIME first;
    SYSTEMTIME second;
    unsigned long written = 0;
    void *file = open_for(TIMES_FILE, GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = SetFileTime(file, &creation_set, &access_set, &write_set));
    right = close_file(file) && right;
    right = right && found_times(TIMES_FILE, found) && same_time(&found[1], &access_read);

    today(&first);
    file = open_for(TIMES_FILE, GENERIC_READ, OPEN_EXISTING);
    right = right && file != INVALID_HANDLE_VALUE && close_file(file);
    today(&second);
    right = right && found_times(TIMES_FILE, found) && is_day(&found[1], &first, &second) &&
            same_time(&found[0], &creation_read) && same_time(&found[2], &write_read);

    file = open_for(TIMES_FILE, GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = right && SetFileTime(file, 0, &access_set, &write_set));
    right = close_file(file) && right;
    file = open_for(TIMES_FILE, GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = right && WriteFile(file, "z", 1, &written, 0) && written == 1);
    right = right && found_times(TIMES_FILE, found) && same_time(&found[1], &access_read) &&
            same_time(&found[2], &write_read);
    today(&first);
    right = close_file(file) && right;
    today(&second);
    right = right && found_times(TIMES_FILE, found) && is_day(&found[1], &first, &second) &&
            !same_time(&found[2], &write_read);

    return right;
}

/* Q55FILE wset: a write time set stays through a later write and the close. */
static int write_time_kept(void)
{
    FILETIME found[3];
    unsigned long written = 0;
    void *file = open_for(TIMES_FILE, GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = WriteFile(file, "abc", 3, &written, 0) && written == 3);
    CALL(right = right && SetFileTime(file, 0, 0, &write_set));
    CALL(right = right && WriteFile(file, "def", 3, &written, 0) && written == 3);
    right = close_file(file) && right;

    return right && found_times(TIMES_FILE, found) && same_time(&found[2], &write_read);
}

/* Q70FIO tcmp: a search finds the times GetFileTime reads. */
static int search_agrees(void)
{
    FILETIME found[3];
    FILETIME read[3];
    void *file = open_for(TIMES_FILE, GENERIC_READ, OPEN_EXISTING);
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = GetFileTime(file, &read[0], &read[1], &read[2]));
    right = close_file(file) && right;
    right = right && found_times(TIMES_FILE, found);

    /* The close may have moved the access date, so only creation and write are compared. */
    return right && same_time(&found[0], &read[0]) && same_time(&found[2], &read[2]);
}

/*
 * Q55FILE set_on_r, y1979 and y2107: no times through a reader; a time before
 * 1980 sets nothing; one in 2107 reads back as 0.
 */
static int refusals(void)
{
    FILETIME times[3];
    void *file = open_for(TIMES_FILE, GENERIC_READ, OPEN_EXISTING);
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    SetLastError(KEPT);
    CALL(right = !SetFileTime(file, 0, 0, &write_set) && GetLastError() == ERROR_ACCESS_DENIED);
    right = close_file(file) && right;

    file = open_for(TIMES_FILE, GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = right && SetFileTime(file, 0, 0, &write_set));
    SetLastError(KEPT);
    CALL(right = right && !SetFileTime(file, 0, 0, &before_fat) &&
                 GetLastError() == ERROR_INVALID_DATA);
    CALL(right = right && GetFileTime(file, 0, 0, &times[2]));
    right = right && same_time(&times[2], &write_read);
    CALL(right = right && SetFileTime(file, 0, 0, &fat_last));
    CALL(right = right && GetFileTime(file, 0, 0, &times[2]));
    right = right && times[2].dwLowDateTime == 0 && times[2].dwHighDateTime == 0;

    return close_file(file) && right;
}

/* Q55FILE info and bsame: one index for every handle to a file, another for another file. */
static int information(void)
{
    BY_HANDLE_FILE_INFORMATION first;
    BY_HANDLE_FILE_INFORMATION again;
    BY_HANDLE_FILE_INFORMATION other;
    FILETIME read[3];
    void *file = open_for(TIMES_FILE, GENERIC_READ, OPEN_EXISTING);
    void *second = open_for(TIMES_FILE, GENERIC_READ, OPEN_EXISTING);
    void *third = open_for(OTHER_FILE, GENERIC_READ, OPEN_EXISTING);
    int right = file != INVALID_HANDLE_VALUE && second != INVALID_HANDLE_VALUE &&
                third != INVALID_HANDLE_VALUE;

    CALL(right = right && GetFileInformationByHandle(file, &first));
    CALL(right = right && GetFileInformationByHandle(second, &again));
    CALL(right = right && GetFileInformationByHandle(third, &other));
    CALL(right = right && GetFileTime(file, &read[0], &read[1], &read[2]));
    right = right && first.nFileIndexHigh == again.nFileIndexHigh &&
            first.nFileIndexLow == again.nFileIndexLow &&
            (first.nFileIndexHigh != other.nFileIndexHigh ||
             first.nFileIndexLow != other.nFileIndexLow) &&
            first.dwVolumeSerialNumber == other.dwVolumeSerialNumber &&
            first.dwFileAttributes == FILE_ATTRIBUTE_ARCHIVE && first.nFileSizeHigh == 0 &&
            first.nFileSizeLow == 10 && other.nFileSizeLow == 3 && first.nNumberOfLinks == 1 &&
            same_time(&first.ftCreationTime, &read[0]) &&
            same_time(&first.ftLastWriteTime, &read[2]);
    if (file != INVALID_HANDLE_VALUE) {
        right = close_file(file) && right;
    }
    if (second != INVALID_HANDLE_VALUE) {
        right = close_file(second) && right;
    }
    if (third != INVALID_HANDLE_VALUE) {
        right = close_file(third) && right;
    }

    return right;
}

static int same_times(const FILETIME a[3], const FILETIME b[3])
{
    return same_time(&a[0], &b[0]) && same_time(&a[1], &b[1]) && same_time(&a[2], &b[2]);
}

/* Whether a time is later than another. */
static int later(const FILETIME *a, const FILETIME *b)
{
    return a->dwHighDateTime > b->dwHighDateTime ||
           (a->dwHighDateTime == b->dwHighDateTime && a->dwLowDateTime > b->dwLowDateTime);
}

/*
 * Q76STAMP always: CREATE_ALWAYS over a file whose times were set back keeps
 * all three while it is open, through the entry and the handle; its close
 * stamps the write time, the file having been emptied, and keeps the
 * creation time set. The write time is set back too: a made file's, rounded
 * up to the next even second, is the very stamp a close a moment later gives
 * whenever an even second starts between them.
 */
static int always_dated(void)
{
    FILETIME before[3];
    FILETIME times[3];
    void *file;
    int right = make_file(ALWAYS_FILE, 10);

    file = open_for(ALWAYS_FILE, GENERIC_WRITE, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = SetFileTime(file, &always_set, 0, &always_set) && right);
    right = close_file(file) && right && found_times(ALWAYS_FILE, before);
    file = open_for(ALWAYS_FILE, GENERIC_WRITE, CREATE_ALWAYS);
    right = file != INVALID_HANDLE_VALUE && right && found_times(ALWAYS_FILE, times) &&
            same_times(times, before);
    CALL(right = GetFileTime(file, &times[0], &times[1], &times[2]) && right);
    right = right && same_times(times, before);
    right = close_file(file) && right;
    right = right && found_times(ALWAYS_FILE, times) && same_time(&times[0], &always_set) &&
            same_time(&before[2], &always_set) && !same_time(&times[2], &always_set);
    CALL(right = DeleteFileA(ALWAYS_FILE) && right);

    return right;
}

/*
 * Q76STAMP now: a file made gets the even second after its close as its
 * write time, later than the creation time FAT keeps to the second.
 */
static int made_rounded(void)
{
    FILETIME times[3];
    int right = make_file(MADE_FILE, 4) && found_times(MADE_FILE, times) &&
                later(&times[2], &times[0]);

    CALL(right = DeleteFileA(MADE_FILE) && right);

    return right;
}

/*
 * Q76STAMP flushstamp: a flush stamps what was written, and the close 2.1 s
 * later stamps it again, though nothing was written since.
 */
static int flushed_twice(void)
{
    FILETIME flushed[3];
    FILETIME closed[3];
    unsigned long written = 0;
    void *file;
    int right = make_file(FLUSHED_FILE, 4);

    file = open_for(FLUSHED_FILE, GENERIC_WRITE, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = WriteFile(file, "ab", 2, &written, 0) && FlushFileBuffers(file) && right);
    right = right && found_times(FLUSHED_FILE, flushed);
    CALL(Sleep(2100));
    right = close_file(file) && right && found_times(FLUSHED_FILE, closed) &&
            later(&closed[2], &flushed[2]);
    CALL(right = DeleteFileA(FLUSHED_FILE) && right);

    return right;
}

/*
 * Q76STAMP access, dup_first: closing the first of two handles to an open
 * dates the file's access, though the open lasts through the other.
 */
static int duplicate_dated(void)
{
    FILETIME times[3];
    void *file;
    void *copy = INVALID_HANDLE_VALUE;
    int right = make_file(DUP_FILE, 4);

    file = open_for(DUP_FILE, GENERIC_WRITE, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = SetFileTime(file, 0, &always_set, 0) && right);
    right = close_file(file) && right;
    file = open_for(DUP_FILE, GENERIC_READ, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = DuplicateHandle(GetCurrentProcess(), file, GetCurrentProcess(), &copy, 0, 0,
                                 DUPLICATE_SAME_ACCESS) &&
                 right);
    right = close_file(file) && right && found_times(DUP_FILE, times) &&
            later(&times[1], &always_set);
    if (copy != INVALID_HANDLE_VALUE) {
        right = close_file(copy) && right;
    }
    CALL(right = DeleteFileA(DUP_FILE) && right);

    return right;
}

/* A file made once a program has set the clock is dated by it. */
static int dated_by_clock(void)
{
    static const SYSTEMTIME set = {1996, 7, 0, 4, 12, 34, 56, 500};
    FILETIME times[3];
    FILETIME local;
    SYSTEMTIME made;
    int right;

    CALL(right = SetLocalTime(&set));
    right = make_file(MADE_FILE, 4) && found_times(MADE_FILE, times) && right;
    CALL(right = FileTimeToLocalFileTime(&times[2], &local) && right);
    CALL(right = FileTimeToSystemTime(&local, &made) && right);
    CALL(right = DeleteFileA(MADE_FILE) && right);

    return right && made.wYear == 1996 && made.wMonth == 7 && made.wDay == 4 &&
           made.wHour == 12 && made.wMinute == 34;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int deleted;

    if (make_file(TIMES_FILE, 10) && make_file(OTHER_FILE, 3)) {
        if (set_and_read()) {
            checks |= APP_FS_TIMES_SET;
        }
        if (stamped_at_close()) {
            checks |= APP_FS_TIMES_CLOSE;
        }
        if (write_time_kept()) {
            checks |= APP_FS_TIMES_KEPT;
        }
        if (search_agrees()) {
            checks |= APP_FS_TIMES_FIND;
        }
        if (make_file(TIMES_FILE, 10) && information()) {
            checks |= APP_FS_TIMES_INFORMATION;
        }
        if (refusals()) {
            checks |= APP_FS_TIMES_REFUSALS;
        }
        if (always_dated()) {
            checks |= APP_FS_TIMES_ALWAYS;
        }
        if (made_rounded()) {
            checks |= APP_FS_TIMES_MADE;
        }
        if (flushed_twice()) {
            checks |= APP_FS_TIMES_FLUSHED;
        }
        if (duplicate_dated()) {
            checks |= APP_FS_TIMES_DUPLICATE;
        }
        if (dated_by_clock()) {
            checks |= APP_FS_TIMES_CLOCK;
        }
    }
    CALL(deleted = DeleteFileA(TIMES_FILE));
    CALL(deleted = DeleteFileA(OTHER_FILE) && deleted);
    if (stack_balanced && deleted) {
        checks |= APP_FS_TIMES_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
