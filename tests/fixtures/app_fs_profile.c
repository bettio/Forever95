/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The profile files program (ADR-191): INI files on C:, over the disk
 * tests/disks/mount.txt makes, which has no C:\WINDOWS, and named init by its
 * suite so it can unmount C: and mount it again. A write stays in the cache
 * until a flush, which reads the file again after (Q71INI cache); reading
 * another file writes it back; a file that is not there says 2 once, 3 when
 * its directory is not either; a file deleted behind a write is made again
 * at the flush, which says 2. SYSTEM.INI, from the boot's module, and WIN.INI
 * stand in for the files C: lacks, and keep in memory what C: cannot take;
 * once C:\WINDOWS is there, SYSTEM.INI is made from its text. An unmount
 * writes back what the cache holds first, and a file on C: while it is not
 * mounted is as on a drive with no medium: read, the default; written,
 * refused; and nothing kept for when it is mounted again. A file too long to
 * be read whole is read up to the cut, takes the writes that keep its text
 * within it, and is written back cut. A change the cache holds is in the
 * file half a second later, and a file that a write starts is there at once. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                    void *lpSecurityAttributes);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned long __stdcall GetPrivateProfileStringA(
    const char *lpAppName, const char *lpKeyName, const char *lpDefault, char *lpReturnedString,
    unsigned long nSize, const char *lpFileName);
__declspec(dllimport) unsigned int __stdcall GetPrivateProfileIntA(const char *lpAppName,
                                                                   const char *lpKeyName,
                                                                   int nDefault,
                                                                   const char *lpFileName);
__declspec(dllimport) int __stdcall WritePrivateProfileStringA(const char *lpAppName,
                                                               const char *lpKeyName,
                                                               const char *lpString,
                                                               const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetProfileStringA(const char *lpAppName,
                                                                const char *lpKeyName,
                                                                const char *lpDefault,
                                                                char *lpReturnedString,
                                                                unsigned long nSize);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x1UL
#define FILE_SHARE_WRITE 0x2UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL

#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define ERROR_ACCESS_DENIED 5UL
#define ERROR_NOT_READY 21UL

/* What every call is made with, so a line can say when one left it alone (Q71INI). */
#define SENTINEL 0xDEADUL

/* Init's calls, which the suite lets this program make (kernel/win32/user_startup.h). */
#define SYSCALL_INIT_MOUNT 0xF012UL
#define SYSCALL_INIT_UNMOUNT 0xF013UL

static unsigned long before_call;
static int stack_balanced = 1;
static char text[256];
static char raw[256];
static char big[0x10100];

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long init_call(unsigned long id, unsigned long letter)
{
    unsigned long unused = 0;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(letter), "+d"(unused) : : "memory");

    return id;
}

static unsigned long length_of(const char *string)
{
    unsigned long length = 0;

    while (string[length] != '\0') {
        length++;
    }

    return length;
}

/* A file's bytes, read past the profile calls, are exactly @p expected. */
static int raw_is(const char *name, const char *expected)
{
    unsigned long done = 0;
    unsigned long length = length_of(expected);
    void *file;
    int read;

    CALL(file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(read = ReadFile(file, raw, sizeof(raw), &done, 0));
    CloseHandle(file);

    return read && done == length && app_bytes_equal(raw, expected, length);
}

/* A file's bytes replaced past the profile calls. */
static int raw_write(const char *name, const char *bytes)
{
    unsigned long done = 0;
    unsigned long length = length_of(bytes);
    void *file;
    int written;

    CALL(file = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(written = WriteFile(file, bytes, length, &done, 0));
    CloseHandle(file);

    return written && done == length;
}

static int absent(const char *name)
{
    unsigned long attributes;

    CALL(attributes = GetFileAttributesA(name));

    return attributes == INVALID_FILE_ATTRIBUTES;
}

/* The value read, and the last error the read left, @p error or the sentinel kept. */
static int reads(const char *file, const char *section, const char *key, const char *expected,
                 unsigned long error)
{
    unsigned long got;
    unsigned long length = length_of(expected);

    SetLastError(SENTINEL);
    CALL(got = GetPrivateProfileStringA(section, key, "d", text, sizeof(text), file));

    return got == length && app_bytes_equal(text, expected, length + 1) &&
           GetLastError() == error;
}

static int writes(const char *file, const char *section, const char *key, const char *value,
                  int answer, unsigned long error)
{
    int got;

    SetLastError(SENTINEL);
    CALL(got = WritePrivateProfileStringA(section, key, value, file));

    return (got != 0) == (answer != 0) && GetLastError() == error;
}

/* The flush always answers FALSE; what it leaves of the last error says what it found. */
static int flushes(const char *file, unsigned long error)
{
    return writes(file, 0, 0, 0, 0, error);
}

/* Q71INI C1: a write stays in the cache until the flush, and the flush lets the cache go. */
static int check_cache(void)
{
    return writes("C:\\P1.INI", "s", "k", "u", 1, ERROR_FILE_NOT_FOUND) &&
           flushes("C:\\P1.INI", SENTINEL) && writes("C:\\P1.INI", "s", "k", "v", 1, SENTINEL) &&
           raw_is("C:\\P1.INI", "[s]\r\nk=u\r\n") && flushes("C:\\P1.INI", SENTINEL) &&
           raw_is("C:\\P1.INI", "[s]\r\nk=v\r\n") && raw_write("C:\\P1.INI", "[s]\r\nk=w\r\n") &&
           reads("C:\\P1.INI", "s", "k", "w", SENTINEL) &&
           raw_write("C:\\P1.INI", "[s]\r\nk=x\r\n") && reads("C:\\P1.INI", "s", "k", "w", SENTINEL);
}

/* Reading another file writes back what the cache held (PROVISIONAL). */
static int check_evict(void)
{
    return writes("C:\\P2.INI", "s", "k", "0", 1, ERROR_FILE_NOT_FOUND) &&
           flushes("C:\\P2.INI", SENTINEL) && writes("C:\\P2.INI", "s", "k", "1", 1, SENTINEL) &&
           raw_is("C:\\P2.INI", "[s]\r\nk=0\r\n") &&
           reads("C:\\P1.INI", "s", "k", "x", SENTINEL) &&
           raw_is("C:\\P2.INI", "[s]\r\nk=1\r\n");
}

/* Q71INI names: 2 once for a file that is not there, 3 when its directory is not either. */
static int check_missing(void)
{
    unsigned int number;
    int right = reads("C:\\NONE.INI", "s", "k", "d", ERROR_FILE_NOT_FOUND) &&
                reads("C:\\NONE.INI", "s", "k", "d", SENTINEL);

    SetLastError(SENTINEL);
    CALL(number = GetPrivateProfileIntA("s", "k", 5, "C:\\NONE.INI"));
    right = right && number == 5 && GetLastError() == SENTINEL;

    return right && absent("C:\\NONE.INI") &&
           writes("C:\\NODIR\\X.INI", "s", "k", "v", 0, ERROR_PATH_NOT_FOUND) &&
           flushes("C:\\NODIR\\X.INI", SENTINEL) &&
           reads("C:\\NODIR\\X.INI", "s", "k", "d", ERROR_PATH_NOT_FOUND);
}

/* Q71INI rewritten: a file deleted behind a write is made again at the flush, which says 2. */
static int check_deleted(void)
{
    int deleted;

    if (!(writes("C:\\P3.INI", "s", "k", "7", 1, ERROR_FILE_NOT_FOUND) &&
          flushes("C:\\P3.INI", SENTINEL) && reads("C:\\P3.INI", "s", "k", "7", SENTINEL) &&
          writes("C:\\P3.INI", "s", "k", "77", 1, SENTINEL))) {
        return 0;
    }
    CALL(deleted = DeleteFileA("C:\\P3.INI"));

    return deleted && reads("C:\\P3.INI", "s", "k", "77", SENTINEL) && absent("C:\\P3.INI") &&
           writes("C:\\P3.INI", "s", "j", "8", 1, SENTINEL) &&
           flushes("C:\\P3.INI", ERROR_FILE_NOT_FOUND) &&
           raw_is("C:\\P3.INI", "[s]\r\nk=77\r\nj=8\r\n");
}

/*
 * SYSTEM.INI and WIN.INI stand in for the files C: lacks, saying nothing,
 * and keep what C: cannot take; with C:\WINDOWS there, SYSTEM.INI is made.
 */
static int check_stand_in(void)
{
    unsigned long got;
    int made;
    int right = reads("SYSTEM.INI", "boot", "shell", "X.EXE", SENTINEL);

    SetLastError(SENTINEL);
    CALL(got = GetProfileStringA("none", "k", "d", text, sizeof(text)));
    right = right && got == 1 && text[0] == 'd' && GetLastError() == SENTINEL;
    right = right && writes("SYSTEM.INI", "extra", "k", "1", 1, SENTINEL) &&
            flushes("SYSTEM.INI", SENTINEL) && reads("SYSTEM.INI", "extra", "k", "1", SENTINEL);
    if (!right) {
        return 0;
    }
    CALL(made = CreateDirectoryA("C:\\WINDOWS", 0));

    return made && writes("SYSTEM.INI", "extra", "k2", "2", 1, SENTINEL) &&
           flushes("SYSTEM.INI", SENTINEL) &&
           raw_is("C:\\WINDOWS\\SYSTEM.INI",
                  "[boot]\r\nshell=X.EXE\r\n\r\n[extra]\r\nk=1\r\nk2=2\r\n") &&
           reads("SYSTEM.INI", "boot", "shell", "X.EXE", SENTINEL);
}

/*
 * An unmount writes back what the cache holds first; meanwhile a file there
 * is as on a drive with no medium (Q77DRV ini): read, the default saying 5,
 * written, refused saying 21, and nothing kept for when C: is mounted again.
 */
static int check_unmount(void)
{
    if (!writes("C:\\P4.INI", "s", "k", "4", 1, ERROR_FILE_NOT_FOUND) ||
        init_call(SYSCALL_INIT_UNMOUNT, 'C') != 0) {
        return 0;
    }

    int right = writes("C:\\P5.INI", "s", "k", "5", 0, ERROR_NOT_READY) &&
                reads("C:\\P5.INI", "s", "k", "d", ERROR_ACCESS_DENIED) &&
                flushes("C:\\P5.INI", SENTINEL);

    return init_call(SYSCALL_INIT_MOUNT, 'C') == 0 && right &&
           raw_is("C:\\P4.INI", "[s]\r\nk=4\r\n") && reads("C:\\P1.INI", "s", "k", "x", SENTINEL) &&
           reads("C:\\P5.INI", "s", "k", "d", ERROR_FILE_NOT_FOUND) && absent("C:\\P5.INI");
}

/* A file that a write starts is there at once, for a program that deletes what it has written. */
static int check_new(void)
{
    int there;

    if (!writes("C:\\P7.INI", "s", "k", "7", 1, ERROR_FILE_NOT_FOUND)) {
        return 0;
    }
    CALL(there = DeleteFileA("C:\\P7.INI"));

    return there && absent("C:\\P7.INI");
}

/*
 * Q78PROF tpoll: a change the cache holds is not in the file at once, and is
 * half a second later, with no profile call between.
 */
static int check_by_time(void)
{
    if (!writes("C:\\P6.INI", "s", "k", "5", 1, ERROR_FILE_NOT_FOUND) ||
        !flushes("C:\\P6.INI", SENTINEL) || !writes("C:\\P6.INI", "s", "k", "6", 1, SENTINEL) ||
        !raw_is("C:\\P6.INI", "[s]\r\nk=5\r\n")) {
        return 0;
    }
    CALL(Sleep(600));

    return raw_is("C:\\P6.INI", "[s]\r\nk=6\r\n") && flushes("C:\\P6.INI", SENTINEL) &&
           raw_is("C:\\P6.INI", "[s]\r\nk=6\r\n");
}

/* A file's size, read past the profile calls into big. */
static int size_is(const char *name, unsigned long expected)
{
    unsigned long done = 0;
    void *file;
    int read;

    CALL(file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(read = ReadFile(file, big, sizeof(big), &done, 0));
    CloseHandle(file);

    return read && done == expected;
}

/*
 * Q78PROF cut: only a file's first 65,501 bytes are read, so [t] at its end
 * is not there. A write that needs more, a section of its own, is refused
 * and the file kept whole (w_last); one that keeps the text within them is
 * taken, and the write-back leaves the file 65,501 bytes long (w_first),
 * though a refused write came between.
 */
static int check_cut(void)
{
    static const char head[] = "[s]\r\nk=v\r\n";
    static const char tail[] = "[t]\r\nlast=1\r\n";
    unsigned long at = 0;
    unsigned long index;
    unsigned long whole;

    for (index = 0; head[index] != '\0'; index++) {
        big[at++] = head[index];
    }
    while (at < 0x10000UL) {
        big[at++] = ';';
        for (index = 0; index < 60; index++) {
            big[at++] = 'x';
        }
        big[at++] = '\r';
        big[at++] = '\n';
    }
    for (index = 0; tail[index] != '\0'; index++) {
        big[at++] = tail[index];
    }
    big[at] = '\0';
    whole = at;

    return raw_write("C:\\CUT.INI", big) && reads("C:\\CUT.INI", "s", "k", "v", SENTINEL) &&
           reads("C:\\CUT.INI", "t", "last", "d", SENTINEL) &&
           writes("C:\\CUT.INI", "t", "last", "2", 0, SENTINEL) &&
           flushes("C:\\CUT.INI", SENTINEL) && size_is("C:\\CUT.INI", whole) &&
           writes("C:\\CUT.INI", "s", "k", "w", 1, SENTINEL) &&
           writes("C:\\CUT.INI", "t", "last", "2", 0, SENTINEL) &&
           flushes("C:\\CUT.INI", SENTINEL) && size_is("C:\\CUT.INI", 65501UL) &&
           reads("C:\\CUT.INI", "s", "k", "w", SENTINEL);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (check_cache()) {
        checks |= APP_FS_PROFILE_CACHE;
    }
    if (check_evict()) {
        checks |= APP_FS_PROFILE_EVICT;
    }
    if (check_missing()) {
        checks |= APP_FS_PROFILE_MISSING;
    }
    if (check_deleted()) {
        checks |= APP_FS_PROFILE_DELETED;
    }
    if (check_stand_in()) {
        checks |= APP_FS_PROFILE_STAND_IN;
    }
    if (check_unmount()) {
        checks |= APP_FS_PROFILE_UNMOUNT;
    }
    if (check_cut()) {
        checks |= APP_FS_PROFILE_CUT;
    }
    if (check_by_time()) {
        checks |= APP_FS_PROFILE_BY_TIME;
    }
    if (check_new()) {
        checks |= APP_FS_PROFILE_NEW;
    }
    if (stack_balanced) {
        checks |= APP_FS_PROFILE_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
