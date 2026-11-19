/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The files program (ADR-179): files on C:, served by the FAT server from the
 * disk tests/disks/mount.txt makes. It makes a file and writes it, reads it
 * back through seeks, opens it with every disposition as Q55FILE's disp
 * lines answered, shares it as Q55FILE's share lines did, cuts and grows it,
 * reads through a duplicate handle at the position the other left, reads the
 * file the disk was made with, and has a child of its own open a file for
 * itself alone and end without closing it, which must leave the file free.
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow, cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput, *hStdOutput, *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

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
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) unsigned long __stdcall GetFileSize(void *hFile,
                                                          unsigned long *lpFileSizeHigh);
__declspec(dllimport) unsigned long __stdcall GetFileType(void *hFile);
__declspec(dllimport) int __stdcall SetEndOfFile(void *hFile);
__declspec(dllimport) int __stdcall FlushFileBuffers(void *hFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned int __stdcall _lwrite(void *hFile, const char *lpBuffer,
                                                     unsigned int uBytes);
__declspec(dllimport) int __stdcall DuplicateHandle(void *hSourceProcessHandle,
                                                    void *hSourceHandle,
                                                    void *hTargetProcessHandle,
                                                    void **lpTargetHandle,
                                                    unsigned long dwDesiredAccess,
                                                    int bInheritHandle, unsigned long dwOptions);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall LockFile(void *hFile, unsigned long dwFileOffsetLow,
                                             unsigned long dwFileOffsetHigh,
                                             unsigned long nNumberOfBytesToLockLow,
                                             unsigned long nNumberOfBytesToLockHigh);
__declspec(dllimport) int __stdcall UnlockFile(void *hFile, unsigned long dwFileOffsetLow,
                                               unsigned long dwFileOffsetHigh,
                                               unsigned long nNumberOfBytesToUnlockLow,
                                               unsigned long nNumberOfBytesToUnlockHigh);
__declspec(dllimport) int __stdcall CopyFileA(const char *lpExistingFileName,
                                              const char *lpNewFileName, int bFailIfExists);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall SetFileAttributesA(const char *lpFileName,
                                                       unsigned long dwFileAttributes);
__declspec(dllimport) int __stdcall GetFileTime(void *hFile, void *lpCreationTime,
                                                void *lpLastAccessTime, void *lpLastWriteTime);
__declspec(dllimport) long __stdcall _lopen(const char *lpPathName, int iReadWrite);
__declspec(dllimport) long __stdcall _lcreat(const char *lpPathName, int iAttribute);
__declspec(dllimport) unsigned int __stdcall _lread(long hFile, void *lpBuffer, unsigned int uBytes);
__declspec(dllimport) long __stdcall _lclose(long hFile);
__declspec(dllimport) long __stdcall _hread(long hFile, void *lpBuffer, long lBytes);
__declspec(dllimport) long __stdcall _hwrite(long hFile, const char *lpBuffer, long lBytes);
__declspec(dllimport) long __stdcall _llseek(long hFile, long lOffset, int iOrigin);
__declspec(dllimport) unsigned long __stdcall GetTempPathA(unsigned long nBufferLength,
                                                           char *lpBuffer);
__declspec(dllimport) unsigned int __stdcall GetTempFileNameA(const char *lpPathName,
                                                              const char *lpPrefixString,
                                                              unsigned int uUnique,
                                                              char *lpTempFileName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName,
                                                            const char *lpValue);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define READ_WRITE (GENERIC_READ | GENERIC_WRITE)
#define FILE_SHARE_READ 1UL
#define FILE_SHARE_WRITE 2UL
#define SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define CREATE_NEW 1UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define OPEN_ALWAYS 4UL
#define TRUNCATE_EXISTING 5UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define FILE_BEGIN 0UL
#define FILE_CURRENT 1UL
#define FILE_END 2UL
#define FILE_TYPE_DISK 1UL
#define FILE_TYPE_UNKNOWN 0UL
#define DUPLICATE_SAME_ACCESS 2UL
#define INFINITE 0xFFFFFFFFUL

#define ERROR_INVALID_FUNCTION 1UL
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define ERROR_ACCESS_DENIED 5UL
#define ERROR_INVALID_HANDLE 6UL
#define ERROR_SHARING_VIOLATION 32UL
#define ERROR_LOCK_VIOLATION 33UL
#define ERROR_NOT_SUPPORTED 50UL
#define ERROR_FILE_EXISTS 80UL
#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_NEGATIVE_SEEK 131UL
#define ERROR_BAD_PATHNAME 161UL
#define ERROR_ALREADY_EXISTS 183UL
#define ERROR_NOT_CONNECTED 2250UL

/* A last error no call here sets, to see it kept. */
#define KEPT 0x1234UL

#define NEW_FILE "C:\\W95T\\NEW.TXT"
#define MADE_FILE "C:\\W95T\\MADE.TXT"
#define HELD_FILE "C:\\W95T\\HELD.TXT"
#define HELLO "Hello, disk"
#define HELLO_LENGTH 11UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *open_file(const char *name, unsigned long access, unsigned long share,
                       unsigned long disposition)
{
    void *file;

    CALL(file = CreateFileA(name, access, share, 0, disposition, FILE_ATTRIBUTE_NORMAL, 0));
    return file;
}

/* An open refused with the error expected; the error put back to 0. */
static int refused(const char *name, unsigned long access, unsigned long share,
                   unsigned long disposition, unsigned long error)
{
    void *file;
    unsigned long got;

    SetLastError(0);
    file = open_file(name, access, share, disposition);
    got = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    SetLastError(0);
    return file == INVALID_HANDLE_VALUE && got == error;
}

/* An open that works, leaving the last error as expected (KEPT for kept), then closed. */
static int opened(const char *name, unsigned long access, unsigned long share,
                  unsigned long disposition, unsigned long error, unsigned long size)
{
    void *file;
    unsigned long got;
    unsigned long got_size;

    SetLastError(KEPT);
    file = open_file(name, access, share, disposition);
    got = GetLastError();
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(got_size = GetFileSize(file, 0));
    CloseHandle(file);
    SetLastError(0);
    return got == error && got_size == size;
}

static int read_is(void *file, unsigned long count, const char *expected, unsigned long length)
{
    char buffer[64];
    unsigned long got = 0xFFFF;
    int done;

    CALL(done = ReadFile(file, buffer, count, &got, 0));
    return done && got == length && app_bytes_equal(buffer, expected, length);
}

/* Made, typed as a disk file, written, sized, closed with the error set to 0. */
static int check_create(void)
{
    void *file;
    unsigned long written = 0;
    unsigned long type;
    unsigned long size;
    int closed;

    SetLastError(KEPT);
    file = open_file(NEW_FILE, READ_WRITE, 0, CREATE_NEW);
    if (file == INVALID_HANDLE_VALUE || GetLastError() != KEPT) {
        return 0;
    }
    CALL(type = GetFileType(file));
    CALL(WriteFile(file, HELLO, HELLO_LENGTH, &written, 0));
    CALL(size = GetFileSize(file, 0));
    CALL(closed = CloseHandle(file));
    return type == FILE_TYPE_DISK && written == HELLO_LENGTH && size == HELLO_LENGTH && closed &&
           GetLastError() == 0;
}

/*
 * Q55FILE seek and seekhi: refused with the error expected, the position
 * kept, and a high word given set to -1.
 */
static int seek_refused(void *file, long distance, int with_high, unsigned long method,
                        unsigned long error, int high_given)
{
    long high = with_high;
    unsigned long moved;
    unsigned long got;

    SetLastError(0);
    CALL(moved = SetFilePointer(file, distance, high_given ? &high : 0, method));
    got = GetLastError();
    SetLastError(0);
    return moved == 0xFFFFFFFFUL && got == error && (!high_given || high == -1);
}

/* Reads through seeks, the end, a seek before the start refused and the position kept. */
static int check_read(void)
{
    void *file = open_file(NEW_FILE, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING);
    unsigned long moved[3];
    unsigned long error;
    unsigned long written = 0;
    int wrote;
    int flushed;
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = read_is(file, 4, "Hell", 4);
    CALL(moved[0] = SetFilePointer(file, 2, 0, FILE_CURRENT));
    right = right && moved[0] == 6 && read_is(file, 40, " disk", 5) && read_is(file, 40, "", 0);
    CALL(moved[1] = SetFilePointer(file, -3, 0, FILE_END));
    right = right && moved[1] == 8 && read_is(file, 3, "isk", 3);
    SetLastError(0);
    CALL(moved[2] = SetFilePointer(file, -20, 0, FILE_CURRENT));
    error = GetLastError();
    right = right && moved[2] == 0xFFFFFFFFUL && error == ERROR_NEGATIVE_SEEK &&
            read_is(file, 4, "", 0);
    right = right && seek_refused(file, -5, 0, FILE_BEGIN, ERROR_INVALID_PARAMETER, 0) &&
            seek_refused(file, 4, 1, FILE_BEGIN, ERROR_INVALID_PARAMETER, 1) &&
            seek_refused(file, 0, 0, 3, ERROR_INVALID_PARAMETER, 0) && read_is(file, 4, "", 0);
    SetLastError(0);
    CALL(wrote = WriteFile(file, "x", 1, &written, 0));
    right = right && !wrote && GetLastError() == ERROR_ACCESS_DENIED;
    SetLastError(0);
    CALL(flushed = FlushFileBuffers(file));
    right = right && !flushed && GetLastError() == ERROR_ACCESS_DENIED;
    SetLastError(0);
    CloseHandle(file);
    return right;
}

/* Q55FILE disp and open, on a file that is there and one that is not. */
static int check_dispositions(void)
{
    return refused(NEW_FILE, READ_WRITE, 0, CREATE_NEW, ERROR_FILE_EXISTS) &&
           opened(NEW_FILE, READ_WRITE, 0, OPEN_EXISTING, KEPT, HELLO_LENGTH) &&
           opened(NEW_FILE, READ_WRITE, 0, OPEN_ALWAYS, ERROR_ALREADY_EXISTS, HELLO_LENGTH) &&
           refused(NEW_FILE, GENERIC_READ, 0, TRUNCATE_EXISTING, ERROR_ACCESS_DENIED) &&
           refused("C:\\W95T\\NONE.TXT", READ_WRITE, 0, OPEN_EXISTING, ERROR_FILE_NOT_FOUND) &&
           refused("C:\\W95T\\NONE.TXT", READ_WRITE, 0, TRUNCATE_EXISTING,
                   ERROR_FILE_NOT_FOUND) &&
           opened(MADE_FILE, READ_WRITE, 0, OPEN_ALWAYS, 0, 0) &&
           opened(MADE_FILE, READ_WRITE, 0, CREATE_ALWAYS, ERROR_ALREADY_EXISTS, 0) &&
           refused(NEW_FILE, READ_WRITE, 0, 0, ERROR_INVALID_PARAMETER) &&
           refused(NEW_FILE, READ_WRITE, 0, 6, ERROR_INVALID_PARAMETER) &&
           refused("C:\\W95T", GENERIC_READ, SHARE_ALL, OPEN_EXISTING, ERROR_ACCESS_DENIED) &&
           refused("C:\\W95T\\", GENERIC_READ, SHARE_ALL, OPEN_EXISTING, ERROR_PATH_NOT_FOUND) &&
           refused("C:\\NODIR\\X.TXT", READ_WRITE, 0, CREATE_ALWAYS, ERROR_PATH_NOT_FOUND) &&
           refused("C:\\W95T\\A*B", READ_WRITE, 0, CREATE_NEW, ERROR_FILE_NOT_FOUND) &&
           refused("C:\\W95T\\A<B", READ_WRITE, 0, CREATE_NEW, ERROR_BAD_PATHNAME) &&
           refused("", GENERIC_READ, 0, OPEN_EXISTING, ERROR_BAD_PATHNAME);
}

/* A template is refused before anything else is looked at (Q70FIO). */
static int check_template(void)
{
    void *file;
    unsigned long error;

    SetLastError(0);
    CALL(file = CreateFileA(NEW_FILE, GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, (void *) 0x104));
    error = GetLastError();
    SetLastError(0);
    return file == INVALID_HANDLE_VALUE && error == ERROR_NOT_SUPPORTED;
}

/* A second open beside a first, as Q55FILE's share lines answered. */
static int second_open(unsigned long access1, unsigned long share1, unsigned long access2,
                       unsigned long share2, int allowed)
{
    void *first = open_file(NEW_FILE, access1, share1, OPEN_EXISTING);
    int right;

    if (first == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = allowed ? opened(NEW_FILE, access2, share2, OPEN_EXISTING, KEPT, HELLO_LENGTH)
                    : refused(NEW_FILE, access2, share2, OPEN_EXISTING, ERROR_SHARING_VIOLATION);
    CloseHandle(first);
    SetLastError(0);
    return right;
}

static int check_sharing(void)
{
    return second_open(GENERIC_READ, FILE_SHARE_READ, GENERIC_READ, FILE_SHARE_READ, 1) &&
           second_open(GENERIC_READ, FILE_SHARE_READ, GENERIC_READ, 0, 0) &&
           second_open(GENERIC_READ, FILE_SHARE_READ, GENERIC_WRITE, SHARE_ALL, 0) &&
           second_open(GENERIC_READ, FILE_SHARE_READ, 0, SHARE_ALL, 1) &&
           second_open(GENERIC_READ, FILE_SHARE_WRITE, 0, SHARE_ALL, 0) &&
           second_open(GENERIC_WRITE, FILE_SHARE_READ, GENERIC_READ, FILE_SHARE_WRITE, 1) &&
           second_open(READ_WRITE, FILE_SHARE_READ, GENERIC_READ, SHARE_ALL, 1) &&
           second_open(READ_WRITE, FILE_SHARE_READ, GENERIC_READ, FILE_SHARE_READ, 0) &&
           second_open(0, 0, GENERIC_READ, SHARE_ALL, 0) &&
           second_open(GENERIC_READ, 0, READ_WRITE, SHARE_ALL, 0);
}

static unsigned long size_of(void *file)
{
    unsigned long size;

    CALL(size = GetFileSize(file, 0));
    return size;
}

/*
 * The end set where the position is, shorter and longer; writing nothing
 * changes nothing, but _lwrite of nothing sets the end too (Q70FIO). What a
 * file grown so holds is not looked at: Windows 95's answer is unmeasured.
 */
static int check_end(void)
{
    void *file = open_file(MADE_FILE, READ_WRITE, 0, OPEN_EXISTING);
    unsigned long written = 0;
    unsigned int lwritten;
    int right;
    int ended;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(WriteFile(file, "0123456789", 10, &written, 0));
    SetFilePointer(file, 4, 0, FILE_BEGIN);
    CALL(ended = SetEndOfFile(file));
    right = written == 10 && ended && size_of(file) == 4;
    SetFilePointer(file, 12, 0, FILE_BEGIN);
    CALL(ended = SetEndOfFile(file));
    right = right && ended && size_of(file) == 12;
    SetFilePointer(file, 6, 0, FILE_BEGIN);
    written = 1;
    CALL(WriteFile(file, "", 0, &written, 0));
    right = right && written == 0 && size_of(file) == 12;
    CALL(lwritten = _lwrite(file, "", 0));
    right = right && lwritten == 0 && size_of(file) == 6;
    SetFilePointer(file, 0, 0, FILE_BEGIN);
    right = right && read_is(file, 4, "0123", 4);
    CloseHandle(file);
    SetLastError(0);
    return right;
}

/* A duplicate names the same open: a read through one moves the other. */
static int check_duplicate(void)
{
    void *file = open_file(NEW_FILE, GENERIC_READ, SHARE_ALL, OPEN_EXISTING);
    void *copy = 0;
    unsigned long position;
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = DuplicateHandle(GetCurrentProcess(), file, GetCurrentProcess(), &copy, 0, 0,
                                 DUPLICATE_SAME_ACCESS));
    right = right && read_is(file, 3, "Hel", 3);
    CALL(position = SetFilePointer(copy, 0, 0, FILE_CURRENT));
    right = right && position == 3 && read_is(copy, 2, "lo", 2) && read_is(file, 1, ",", 1);
    CloseHandle(copy);
    CloseHandle(file);
    SetLastError(0);
    return right;
}

/* The file the disk was made with, read from the pages the boot carried. */
static int check_disk_file(void)
{
    static const char text[] = "A file on the disk fs.mount reads.\r\n";
    void *file = open_file("c:\\w95t\\rev.txt", GENERIC_READ, SHARE_ALL, OPEN_EXISTING);
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = size_of(file) == sizeof(text) - 1 && read_is(file, 63, text, sizeof(text) - 1);
    CloseHandle(file);
    SetLastError(0);
    return right;
}

/* The child opens HELD.TXT for itself alone and ends without closing it. */
static void child(void)
{
    void *file = open_file(HELD_FILE, READ_WRITE, 0, CREATE_ALWAYS);

    ExitProcess(file != INVALID_HANDLE_VALUE ? 7 : 8);
}

/* What the child left open is closed with it: the file can be had for this process alone. */
static int check_child_end(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char command[] = "APP.EXE /child";
    void *file;
    unsigned int i;
    int right;

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    CALL(right = CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started));
    if (!right) {
        return 0;
    }
    CALL(WaitForSingleObject(started.hProcess, INFINITE));
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    file = open_file(HELD_FILE, READ_WRITE, 0, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CloseHandle(file);
    SetLastError(0);
    return 1;
}

static int is_child(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'c') {
            return 1;
        }
    }
    return 0;
}

#define LOCK_FILE "C:\\W95T\\LOCK.DAT"
#define SOURCE_FILE "C:\\W95T\\SRC.TXT"
#define COPY_FILE "C:\\W95T\\DST1.TXT"
#define REFUSED_COPY "C:\\W95T\\DST3.TXT"

/* A file made with the bytes given and closed; false if it could not be. */
static int made_with(const char *name, const char *bytes, unsigned long count)
{
    void *file = open_file(name, READ_WRITE, SHARE_ALL, CREATE_ALWAYS);
    unsigned long written = 0;
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = WriteFile(file, bytes, count, &written, 0) && written == count);
    CloseHandle(file);
    SetLastError(0);
    return right;
}

/* A lock or unlock answered as expected: TRUE with the error kept, or FALSE with it. */
static int locked(void *file, unsigned long offset, unsigned long high, unsigned long length,
                  int lock, unsigned long error)
{
    int done;
    unsigned long got;

    SetLastError(KEPT);
    if (lock) {
        CALL(done = LockFile(file, offset, high, length, 0));
    } else {
        CALL(done = UnlockFile(file, offset, high, length, 0));
    }
    got = GetLastError();
    SetLastError(0);
    return error == KEPT ? done && got == KEPT : !done && got == error;
}

/* A read at a place refused as a locked range, nothing read. */
static int read_locked(void *file, unsigned long offset, unsigned long count)
{
    char buffer[16];
    unsigned long got = 0xFFFF;
    int done;

    CALL(SetFilePointer(file, (long) offset, 0, FILE_BEGIN));
    CALL(done = ReadFile(file, buffer, count, &got, 0));
    return !done && got == 0 && GetLastError() == ERROR_LOCK_VIOLATION;
}

static int read_at(void *file, unsigned long offset, const char *expected)
{
    CALL(SetFilePointer(file, (long) offset, 0, FILE_BEGIN));
    return read_is(file, 4, expected, 4);
}

/* Q75FIO2 fill: 300 ranges of a byte each, all taken and all given back. */
static int many_locked(void *file)
{
    unsigned long at;
    int right = 1;

    for (at = 0; at < 300; at++) {
        right = right && locked(file, at, 0, 1, 1, KEPT);
    }
    for (at = 0; at < 300; at++) {
        right = locked(file, at, 0, 1, 0, KEPT) && right;
    }
    return right;
}

/*
 * Q55FILE lock: ranges an open locks, refused to every other open of the file
 * and shared by its own duplicates (Q70FIO), unlocked only as they were
 * locked, and undone when the open is closed. Q75FIO2 fill and len_wrap: 300
 * of them at once, and none whose end passes 4 GiB, from 0 the whole of it.
 */
static int check_locks(void)
{
    void *first;
    void *second;
    void *copy = 0;
    unsigned long written = 0xFFFF;
    int right = made_with(LOCK_FILE, "0123456789012345678901234567890123456789", 40);

    first = open_file(LOCK_FILE, READ_WRITE, SHARE_ALL, OPEN_EXISTING);
    second = open_file(LOCK_FILE, READ_WRITE, SHARE_ALL, OPEN_EXISTING);
    if (!right || first == INVALID_HANDLE_VALUE || second == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = many_locked(first) && locked(first, 100, 0, 0xFFFFFFFFUL, 1, ERROR_LOCK_VIOLATION) &&
            locked(first, 100, 0, 0xFFFFFFFFUL, 0, ERROR_LOCK_VIOLATION) &&
            locked(first, 0, 0, 0xFFFFFFFFUL, 1, KEPT) && locked(first, 0, 0, 0xFFFFFFFFUL, 0, KEPT);
    CALL(right = DuplicateHandle(GetCurrentProcess(), first, GetCurrentProcess(), &copy, 0, 0,
                                 DUPLICATE_SAME_ACCESS) &&
                 right);
    right = right && locked(first, 10, 0, 10, 1, KEPT) &&
            locked(first, 10, 0, 10, 1, ERROR_LOCK_VIOLATION) &&
            locked(first, 15, 0, 10, 1, ERROR_LOCK_VIOLATION) &&
            locked(second, 12, 0, 2, 1, ERROR_LOCK_VIOLATION) &&
            locked(second, 20, 0, 5, 1, KEPT) && read_locked(second, 12, 4) &&
            read_at(second, 0, "0123") && read_locked(second, 8, 4) &&
            read_at(first, 12, "2345") && read_at(copy, 14, "4567") && read_locked(first, 20, 4);
    CALL(SetFilePointer(second, 12, 0, FILE_BEGIN));
    CALL(right = right && !WriteFile(second, "zz", 2, &written, 0) && written == 0 &&
                 GetLastError() == ERROR_LOCK_VIOLATION);
    right = right && locked(first, 40, 0, 5, 0, ERROR_LOCK_VIOLATION) &&
            locked(first, 10, 0, 5, 0, ERROR_LOCK_VIOLATION) &&
            locked(second, 10, 0, 10, 0, ERROR_LOCK_VIOLATION) &&
            locked(copy, 10, 0, 10, 0, KEPT) && locked(first, 10, 0, 10, 0, ERROR_LOCK_VIOLATION) &&
            locked(second, 20, 0, 5, 0, KEPT) && locked(first, 1000, 0, 10, 1, KEPT) &&
            locked(first, 1000, 0, 10, 0, KEPT) && locked(first, 5, 0, 0, 1, KEPT) &&
            locked(first, 5, 0, 0, 0, KEPT) && locked(first, 0, 1, 10, 1, ERROR_INVALID_PARAMETER) &&
            locked(first, 30, 0, 5, 1, KEPT) && read_locked(second, 30, 4);
    CloseHandle(copy);
    CloseHandle(first);
    right = right && read_at(second, 30, "0123");
    CloseHandle(second);
    CALL(right = right && DeleteFileA(LOCK_FILE));
    SetLastError(0);
    return right;
}

/* A copy answered as expected: TRUE with the last error 0, or FALSE with the error. */
static int copied(const char *from, const char *to, int fail_if_there, unsigned long error)
{
    int done;
    unsigned long got;

    SetLastError(KEPT);
    CALL(done = CopyFileA(from, to, fail_if_there));
    got = GetLastError();
    SetLastError(0);
    return error == 0 ? done && got == 0 : !done && got == error;
}

static unsigned long attributes_of(const char *name)
{
    unsigned long attributes;

    CALL(attributes = GetFileAttributesA(name));
    return attributes;
}

/* Whether two files' write times are the same. */
static int same_write_time(const char *first_name, const char *second_name)
{
    unsigned long first_time[2] = {1, 1};
    unsigned long second_time[2] = {2, 2};
    void *first = open_file(first_name, GENERIC_READ, SHARE_ALL, OPEN_EXISTING);
    void *second = open_file(second_name, GENERIC_READ, SHARE_ALL, OPEN_EXISTING);
    int right = first != INVALID_HANDLE_VALUE && second != INVALID_HANDLE_VALUE;

    CALL(right = right && GetFileTime(first, 0, 0, first_time) &&
                 GetFileTime(second, 0, 0, second_time));
    if (first != INVALID_HANDLE_VALUE) {
        CloseHandle(first);
    }
    if (second != INVALID_HANDLE_VALUE) {
        CloseHandle(second);
    }
    SetLastError(0);
    return right && first_time[0] == second_time[0] && first_time[1] == second_time[1];
}

/*
 * Q56DIR copy: the bytes, attributes and write time copied, the last error
 * 0; a name that is there refused when asked, a file onto itself always; a
 * read-only, open or directory copy refused, as a directory to copy; a file
 * held for itself alone refused 32, one written by another open copied.
 */
static int check_copy(void)
{
    void *held;
    int right = made_with(SOURCE_FILE, "12345", 5);

    CALL(right = right && SetFileAttributesA(SOURCE_FILE, 0x22));
    right = right && copied(SOURCE_FILE, COPY_FILE, 0, 0) && attributes_of(COPY_FILE) == 0x22 &&
            same_write_time(SOURCE_FILE, COPY_FILE) && opened(COPY_FILE, GENERIC_READ, SHARE_ALL,
                                                              OPEN_EXISTING, KEPT, 5) &&
            copied(SOURCE_FILE, COPY_FILE, 1, ERROR_FILE_EXISTS) &&
            copied(SOURCE_FILE, COPY_FILE, 0, 0) &&
            copied(SOURCE_FILE, SOURCE_FILE, 0, ERROR_FILE_EXISTS) &&
            opened(SOURCE_FILE, GENERIC_READ, SHARE_ALL, OPEN_EXISTING, KEPT, 5) &&
            copied("C:\\W95T\\NOPE.TXT", REFUSED_COPY, 0, ERROR_FILE_NOT_FOUND) &&
            copied(SOURCE_FILE, "C:\\W95T\\NOPE\\X.TXT", 0, ERROR_PATH_NOT_FOUND) &&
            copied("C:\\W95T", REFUSED_COPY, 0, ERROR_ACCESS_DENIED) &&
            copied(SOURCE_FILE, "C:\\W95T", 0, ERROR_ACCESS_DENIED);
    CALL(right = right && SetFileAttributesA(COPY_FILE, 0x01));
    right = right && copied(SOURCE_FILE, COPY_FILE, 0, ERROR_ACCESS_DENIED);
    CALL(right = right && SetFileAttributesA(COPY_FILE, FILE_ATTRIBUTE_NORMAL));

    held = open_file(SOURCE_FILE, GENERIC_READ, 0, OPEN_EXISTING);
    right = right && held != INVALID_HANDLE_VALUE &&
            copied(SOURCE_FILE, REFUSED_COPY, 0, ERROR_SHARING_VIOLATION) &&
            attributes_of(REFUSED_COPY) == 0xFFFFFFFFUL;
    if (held != INVALID_HANDLE_VALUE) {
        CloseHandle(held);
    }
    held = open_file(SOURCE_FILE, GENERIC_WRITE, FILE_SHARE_READ, OPEN_EXISTING);
    right = right && held != INVALID_HANDLE_VALUE && copied(SOURCE_FILE, REFUSED_COPY, 0, 0);
    if (held != INVALID_HANDLE_VALUE) {
        CloseHandle(held);
    }
    held = open_file(COPY_FILE, GENERIC_READ, SHARE_ALL, OPEN_EXISTING);
    right = right && held != INVALID_HANDLE_VALUE &&
            copied(SOURCE_FILE, COPY_FILE, 0, ERROR_ACCESS_DENIED);
    if (held != INVALID_HANDLE_VALUE) {
        CloseHandle(held);
    }
    SetLastError(0);
    CALL(right = right && SetFileAttributesA(SOURCE_FILE, FILE_ATTRIBUTE_NORMAL) &&
                 DeleteFileA(SOURCE_FILE) && DeleteFileA(COPY_FILE) && DeleteFileA(REFUSED_COPY));
    SetLastError(0);
    return right;
}

#define FILE_TYPE_CHAR 2UL
#define HFILE_ERROR (-1L)
#define OF_READ 0
#define OF_WRITE 1
#define OF_READWRITE 2
#define OF_SHARE_EXCLUSIVE 0x10
#define OF_SHARE_DENY_WRITE 0x20
#define LFILE "C:\\W95T\\LFILE.TXT"
#define HFILE "C:\\W95T\\HFILE.TXT"

/* A call on an open device: done keeping the last error, or refused with its own. */
static int device_call_is(int done, int expected, unsigned long error)
{
    unsigned long got = GetLastError();

    SetLastError(KEPT);
    return done == expected && got == (expected ? KEPT : error);
}

/*
 * Q55FILE nul, Q70FIO nul and Q69NAME dv: NUL opens under any name that ends
 * in it, on any drive, as a character device that is always empty, reads
 * nothing and takes every byte; it is found there by CREATE_ALWAYS (183).
 * Q75FIO2 nul and dop: its position moves past what is written, and it
 * flushes and ends doing nothing, with no locks (1) and no information (50).
 */
static int check_nul(void)
{
    char buffer[8];
    unsigned long count = 0xFFFF;
    unsigned long type;
    unsigned long position;
    int done;
    void *writer = open_file("NUL", GENERIC_WRITE, SHARE_ALL, OPEN_EXISTING);
    void *reader = open_file("C:\\W95T\\NUL.TXT", GENERIC_READ, SHARE_ALL, OPEN_EXISTING);
    int right = writer != INVALID_HANDLE_VALUE && reader != INVALID_HANDLE_VALUE;

    CALL(right = right && WriteFile(writer, "abcde", 5, &count, 0) && count == 5);
    CALL(type = GetFileType(writer));
    right = right && type == FILE_TYPE_CHAR && size_of(writer) == 0;
    CALL(position = SetFilePointer(writer, 0, 0, FILE_CURRENT));
    right = right && position == 5;
    SetLastError(KEPT);
    CALL(done = FlushFileBuffers(writer));
    right = right && device_call_is(done, 1, 0);
    CALL(done = SetEndOfFile(writer));
    right = right && device_call_is(done, 1, 0);
    CALL(done = LockFile(writer, 0, 0, 1, 0));
    right = right && device_call_is(done, 0, ERROR_INVALID_FUNCTION);
    count = 0xFFFF;
    CALL(right = right && ReadFile(reader, buffer, sizeof(buffer), &count, 0) && count == 0);
    CALL(position = SetFilePointer(reader, 5, 0, FILE_BEGIN));
    right = right && position == 5;
    CALL(right = right && !WriteFile(reader, "x", 1, &count, 0) && count == 0 &&
                 GetLastError() == ERROR_ACCESS_DENIED);
    if (writer != INVALID_HANDLE_VALUE) {
        CloseHandle(writer);
    }
    if (reader != INVALID_HANDLE_VALUE) {
        CloseHandle(reader);
    }
    right = right && opened("NUL:", READ_WRITE, SHARE_ALL, CREATE_ALWAYS, ERROR_ALREADY_EXISTS, 0) &&
            opened("c:\\nope\\nul", GENERIC_READ, SHARE_ALL, OPEN_EXISTING, KEPT, 0) &&
            opened("Z:\\NUL.", GENERIC_READ, SHARE_ALL, OPEN_EXISTING, KEPT, 0);
    SetLastError(0);
    return right;
}

/*
 * Q64CON open and Q69NAME dv: CON opened to read or to write is the console's
 * input or its output, which takes what is written; asked for no access, the
 * bare name opens nothing (2) and "CON.txt" a character device. CLOCK$ opens
 * in a directory as a device of no known type. Q75FIO2 dvo, port and dop:
 * asked for access, COM1 opens bare and in a directory, flushes and has no
 * end or size (6), LPT1 opens leaving 2250, and COM2, which the machine
 * lacks, does not open (2).
 */
static int check_devices(void)
{
    void *port;
    int done;
    unsigned long count = 0;
    unsigned long input_type;
    unsigned long named_type;
    unsigned long clock_type;
    void *output = open_file("CON", GENERIC_WRITE, SHARE_ALL, OPEN_EXISTING);
    void *input = open_file("con", GENERIC_READ, SHARE_ALL, OPEN_EXISTING);
    void *named = open_file("CON.txt", 0, SHARE_ALL, OPEN_EXISTING);
    void *clock = open_file("C:\\W95T\\CLOCK$", 0, SHARE_ALL, OPEN_EXISTING);
    int right = output != INVALID_HANDLE_VALUE && input != INVALID_HANDLE_VALUE &&
                named != INVALID_HANDLE_VALUE && clock != INVALID_HANDLE_VALUE;

    CALL(right = right && WriteFile(output, "con", 3, &count, 0) && count == 3);
    CALL(input_type = GetFileType(input));
    CALL(named_type = GetFileType(named));
    CALL(clock_type = GetFileType(clock));
    right = right && input_type == FILE_TYPE_CHAR && named_type == FILE_TYPE_CHAR &&
            clock_type == FILE_TYPE_UNKNOWN;
    if (output != INVALID_HANDLE_VALUE) {
        CloseHandle(output);
    }
    if (input != INVALID_HANDLE_VALUE) {
        CloseHandle(input);
    }
    if (named != INVALID_HANDLE_VALUE) {
        CloseHandle(named);
    }
    if (clock != INVALID_HANDLE_VALUE) {
        CloseHandle(clock);
    }
    right = right && refused("CON", 0, SHARE_ALL, OPEN_EXISTING, ERROR_FILE_NOT_FOUND) &&
            opened("C:\\W95T\\COM1", READ_WRITE, SHARE_ALL, OPEN_EXISTING, KEPT, 0xFFFFFFFFUL) &&
            opened("LPT1", GENERIC_READ, SHARE_ALL, OPEN_EXISTING, ERROR_NOT_CONNECTED,
                   0xFFFFFFFFUL) &&
            refused("COM2", READ_WRITE, SHARE_ALL, OPEN_EXISTING, ERROR_FILE_NOT_FOUND);
    port = open_file("COM1", READ_WRITE, SHARE_ALL, OPEN_EXISTING);
    right = right && port != INVALID_HANDLE_VALUE;
    SetLastError(KEPT);
    CALL(done = FlushFileBuffers(port));
    right = right && device_call_is(done, 1, 0);
    CALL(done = SetEndOfFile(port));
    right = right && device_call_is(done, 0, ERROR_INVALID_HANDLE);
    if (port != INVALID_HANDLE_VALUE) {
        CloseHandle(port);
    }
    SetLastError(0);
    return right;
}

/*
 * Q70FIO lcr and lop: _lcreat makes a file, or empties one that is there (183),
 * with the attributes given to one it makes; _lopen opens one for reading or
 * writing, a read-only one not for writing (5), sharing as its mode says (a
 * reader that denies writing lets readers open beside it and no writer, r
 * denyw), and not one that is not there (2).
 */
static int check_lfile(void)
{
    char buffer[8];
    long file;
    long held;
    unsigned int got;
    unsigned long error;
    int right = 1;

    SetLastError(KEPT);
    CALL(file = _lcreat(LFILE, 1));
    error = GetLastError();
    right = file != HFILE_ERROR && error == 0;
    CALL(got = _lwrite((void *) file, "abc", 3));
    right = right && got == 3;
    CALL(right = _lclose(file) == 0 && right);
    right = right && attributes_of(LFILE) == 0x21;
    SetLastError(KEPT);
    CALL(file = _lopen(LFILE, OF_WRITE));
    right = right && file == HFILE_ERROR && GetLastError() == ERROR_ACCESS_DENIED;
    CALL(file = _lopen(LFILE, OF_READ));
    right = right && file != HFILE_ERROR;
    CALL(got = _lread(file, buffer, sizeof(buffer)));
    right = right && got == 3 && app_bytes_equal(buffer, "abc", 3);
    CALL(right = _lclose(file) == 0 && right);
    CALL(right = right && SetFileAttributesA(LFILE, FILE_ATTRIBUTE_NORMAL));
    SetLastError(KEPT);
    CALL(file = _lcreat(LFILE, 0));
    right = right && file != HFILE_ERROR && GetLastError() == ERROR_ALREADY_EXISTS &&
            size_of((void *) file) == 0;
    CALL(right = _lclose(file) == 0 && right);
    CALL(held = _lopen(LFILE, OF_READWRITE | OF_SHARE_EXCLUSIVE));
    right = right && held != HFILE_ERROR &&
            refused(LFILE, GENERIC_READ, SHARE_ALL, OPEN_EXISTING, ERROR_SHARING_VIOLATION);
    if (held != HFILE_ERROR) {
        CALL(_lclose(held));
    }
    CALL(held = _lopen(LFILE, OF_READ | OF_SHARE_DENY_WRITE));
    right = right && held != HFILE_ERROR &&
            refused(LFILE, READ_WRITE, SHARE_ALL, OPEN_EXISTING, ERROR_SHARING_VIOLATION) &&
            opened(LFILE, GENERIC_READ, SHARE_ALL, OPEN_EXISTING, KEPT, 0);
    if (held != HFILE_ERROR) {
        CALL(_lclose(held));
    }
    SetLastError(KEPT);
    CALL(file = _lopen("C:\\W95T\\NOPE.TXT", OF_READ));
    right = right && file == HFILE_ERROR && GetLastError() == ERROR_FILE_NOT_FOUND;
    CALL(right = right && DeleteFileA(LFILE));
    SetLastError(0);
    return right;
}

/*
 * Q70FIO hwrite_at4, hread100, hread_eof and hread_bad: _hwrite and _hread
 * answer as _lwrite and _lread do, each moving all it is asked for, and
 * writing nothing cuts the file at the position. Q70FIO seek_origin3:
 * _llseek refuses an origin of 3 and leaves the last error alone.
 */
static int check_hfile(void)
{
    char buffer[16];
    long file;
    long got;
    int right;

    CALL(file = _lcreat(HFILE, 0));
    right = file != HFILE_ERROR;
    CALL(got = _hwrite(file, "abcdefgh", 8));
    right = right && got == 8;
    CALL(got = _llseek(file, 0, 0));
    CALL(got = _hread(file, buffer, 8));
    right = right && got == 8 && app_bytes_equal(buffer, "abcdefgh", 8);
    CALL(got = _llseek(file, 4, 0));
    right = right && got == 4;
    CALL(got = _hwrite(file, "", 0));
    right = right && got == 0 && size_of((void *) file) == 4;
    SetLastError(KEPT);
    CALL(got = _llseek(file, 0, 3));
    right = right && got == HFILE_ERROR && GetLastError() == KEPT;
    CALL(got = _llseek(file, 0, 0));
    app_fill(buffer, 'x', sizeof(buffer));
    CALL(got = _hread(file, buffer, sizeof(buffer)));
    right = right && got == 4 && app_bytes_equal(buffer, "abcd", 4);
    CALL(got = _hread(file, buffer, sizeof(buffer)));
    right = right && got == 0;
    CALL(right = _lclose(file) == 0 && right);
    SetLastError(KEPT);
    CALL(got = _hread(file, buffer, 4));
    right = right && got == HFILE_ERROR && GetLastError() == ERROR_INVALID_HANDLE;
    CALL(right = right && DeleteFileA(HFILE));
    SetLastError(0);
    return right;
}

/* "C:\\W95T\\", the number's low sixteen bits in capital hexadecimal, ".TMP". */
static int temp_named(const char *name, unsigned int number)
{
    static const char digits[] = "0123456789ABCDEF";
    char expected[32] = "C:\\W95T\\";
    unsigned long length = app_strlen(expected);
    int shift;
    int started = 0;

    for (shift = 12; shift >= 0; shift -= 4) {
        unsigned int digit = (number >> shift) & 0xFU;

        if (digit != 0 || started || shift == 0) {
            expected[length++] = digits[digit];
            started = 1;
        }
    }
    expected[length++] = '.';
    expected[length++] = 'T';
    expected[length++] = 'M';
    expected[length++] = 'P';
    expected[length] = '\0';
    return app_text_equal(name, expected);
}

/*
 * Q70FIO tp, tp0 and tp3: GetTempPathA answers TMP's directory, or else
 * TEMP's, with a '\' after it, and the size it needs, the buffer left alone,
 * when the buffer is short. Q70FIO tf: GetTempFileNameA names a number given without making
 * a file or touching the last error, cuts the prefix to three characters and
 * writes the number's low sixteen bits without padding, leaves a missing
 * directory's path in the buffer, and with no number makes the file and
 * sets error 0, taking another number while the first one's file is there.
 * Q75FIO2 tn: once both files are gone, it takes the second number again.
 */
static int check_temp(void)
{
    char buffer[300];
    char second[300];
    unsigned long got;
    unsigned int number;
    unsigned int next;
    int right;

    CALL(right = SetEnvironmentVariableA("TMP", "C:\\W95T"));
    CALL(got = GetTempPathA(sizeof(buffer), buffer));
    right = right && got == 8 && app_text_equal(buffer, "C:\\W95T\\");
    CALL(right = SetEnvironmentVariableA("TMP", 0) && right);
    app_fill(buffer, 'x', sizeof(buffer));
    SetLastError(KEPT);
    CALL(got = GetTempPathA(sizeof(buffer), buffer));
    right = right && got == 16 && app_text_equal(buffer, "C:\\WINDOWS\\TEMP\\") &&
            GetLastError() == KEPT;
    CALL(got = GetTempPathA(0, 0));
    right = right && got == 17;
    app_fill(buffer, 'x', sizeof(buffer));
    CALL(got = GetTempPathA(3, buffer));
    right = right && got == 17 && app_all_bytes_are(buffer, 'x', sizeof(buffer));

    SetLastError(KEPT);
    CALL(number = GetTempFileNameA("C:\\W95T", "Q70LONG", 0x12345, buffer));
    right = right && number == 0x12345 && app_text_equal(buffer, "C:\\W95T\\Q702345.TMP") &&
            GetLastError() == KEPT && attributes_of(buffer) == 0xFFFFFFFFUL;
    CALL(number = GetTempFileNameA("C:\\W95T\\", "ab", 0xA, buffer));
    right = right && number == 0xA && app_text_equal(buffer, "C:\\W95T\\abA.TMP");
    CALL(number = GetTempFileNameA(".", "", 0x10, buffer));
    right = right && number == 0x10 && app_text_equal(buffer, "C:\\10.TMP");
    SetLastError(KEPT);
    CALL(number = GetTempFileNameA("C:\\W95T\\NODIR", "Q70", 0x12, buffer));
    right = right && number == 0 && GetLastError() == ERROR_PATH_NOT_FOUND &&
            app_text_equal(buffer, "C:\\W95T\\NODIR");
    SetLastError(KEPT);
    CALL(number = GetTempFileNameA("C:\\W95T", "", 0, buffer));
    right = right && number != 0 && GetLastError() == 0 && temp_named(buffer, number) &&
            attributes_of(buffer) != 0xFFFFFFFFUL;
    CALL(next = GetTempFileNameA("C:\\W95T", "", 0, second));
    right = right && next != 0 && next != number && temp_named(second, next) &&
            attributes_of(second) != 0xFFFFFFFFUL;
    CALL(right = right && DeleteFileA(buffer));
    CALL(right = DeleteFileA(second) && right);
    CALL(number = GetTempFileNameA("C:\\W95T", "", 0, buffer));
    right = right && number == next && attributes_of(buffer) != 0xFFFFFFFFUL;
    CALL(right = DeleteFileA(buffer) && right);
    SetLastError(0);
    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (is_child()) {
        child();
    }
    SetLastError(0);
    if (check_create()) {
        checks |= APP_FS_FILES_CREATE;
    }
    if (check_read()) {
        checks |= APP_FS_FILES_READ;
    }
    if (check_dispositions() && check_template()) {
        checks |= APP_FS_FILES_DISPOSITIONS;
    }
    if (check_sharing()) {
        checks |= APP_FS_FILES_SHARING;
    }
    if (check_end()) {
        checks |= APP_FS_FILES_END;
    }
    if (check_duplicate()) {
        checks |= APP_FS_FILES_DUPLICATE;
    }
    if (check_disk_file()) {
        checks |= APP_FS_FILES_DISK_FILE;
    }
    if (check_child_end()) {
        checks |= APP_FS_FILES_CHILD_END;
    }
    if (check_locks()) {
        checks |= APP_FS_FILES_LOCKS;
    }
    if (check_copy()) {
        checks |= APP_FS_FILES_COPY;
    }
    if (check_nul()) {
        checks |= APP_FS_FILES_NUL;
    }
    if (check_lfile()) {
        checks |= APP_FS_FILES_LFILE;
    }
    if (check_hfile()) {
        checks |= APP_FS_FILES_HFILE;
    }
    if (check_temp()) {
        checks |= APP_FS_FILES_TEMP;
    }
    if (check_devices()) {
        checks |= APP_FS_FILES_DEVICES;
    }
    if (stack_balanced) {
        checks |= APP_FS_FILES_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
