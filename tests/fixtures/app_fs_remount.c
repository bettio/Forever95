/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The remount program (ADR-183): named init by its suite, it unmounts C: and
 * mounts it again with init's calls, over the disk tests/disks/mount.txt
 * makes. The file it wrote and kept open, and the searches it kept going, as
 * many as the server keeps, are closed by the unmount. What it wrote is on
 * the disk when C: is mounted again, a new open reads it, and the server has
 * every search to give again. The old handle and the old searches are asked
 * of nobody: each answers ERROR_NOT_READY, where the server would answer
 * ERROR_INVALID_HANDLE for a name it no longer knows, and each still closes.
 * A mount of a drive mounted already changes nothing, and a drive nobody
 * serves is no drive. It reports what it found in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName,
                                                    WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindNextFileA(void *hFindFile,
                                                  WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindClose(void *hFindFile);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define INVALID_FILE_SIZE 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x1UL
#define FILE_SHARE_WRITE 0x2UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FILE_BEGIN 0UL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL

#define ERROR_ACCESS_DENIED 5UL
#define ERROR_INVALID_DRIVE 15UL
#define ERROR_NOT_READY 21UL

/* Init's calls, which the suite lets this program make (kernel/win32/user_startup.h). */
#define SYSCALL_INIT_MOUNT 0xF012UL
#define SYSCALL_INIT_UNMOUNT 0xF013UL

/* The searches the FAT server keeps at once (components/fat/search.h). */
#define SEARCHES 32

#define KEPT_NAME "C:\\KEEP.TXT"
#define KEPT_TEXT "kept"
#define KEPT_LENGTH 4UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/*
 * The file written before the unmount, kept open across it, and the searches
 * kept going, as many as the server has; the first is asked again after.
 */
static void *kept = INVALID_HANDLE_VALUE;
static void *searches[SEARCHES];
/* The file opened again after the mount. */
static void *fresh = INVALID_HANDLE_VALUE;
static WIN32_FIND_DATAA found;

static unsigned long init_call(unsigned long id, unsigned long letter)
{
    unsigned long unused = 0;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(letter), "+d"(unused) : : "memory");

    return id;
}

/* The last error is not ready, put back to 0 for the next call. */
static int not_ready(void)
{
    int right = GetLastError() == ERROR_NOT_READY;

    SetLastError(0);

    return right;
}

/* The file read from its start holds what was written into it. */
static int reads_kept(void *file)
{
    char back[8];
    unsigned long done = 0;
    int read;

    CALL(SetFilePointer(file, 0, 0, FILE_BEGIN));
    CALL(read = ReadFile(file, back, sizeof(back), &done, 0));

    return read && done == KEPT_LENGTH && app_bytes_equal(back, KEPT_TEXT, KEPT_LENGTH);
}

/* As many searches as the server keeps at once, each started. */
static int searches_open(void **out)
{
    int right = 1;

    for (int i = 0; i < SEARCHES; i++) {
        CALL(out[i] = FindFirstFileA("C:\\W95T\\*.*", &found));
        right = right && out[i] != INVALID_HANDLE_VALUE;
    }

    return right;
}

static int searches_closed(void **handles)
{
    int right = 1;
    int closed;

    for (int i = 0; i < SEARCHES; i++) {
        CALL(closed = FindClose(handles[i]));
        right = right && closed;
    }

    return right;
}

/* C: as the kernel mounted it when the list offered it; a mount of it changes nothing. */
static int check_before(void)
{
    unsigned long done = 0;
    int written;

    CALL(kept = CreateFileA(KEPT_NAME, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, 0,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0));
    if (kept == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(written = WriteFile(kept, KEPT_TEXT, KEPT_LENGTH, &done, 0));
    if (!searches_open(searches)) {
        return 0;
    }

    return written && done == KEPT_LENGTH &&
           init_call(SYSCALL_INIT_MOUNT, 'C') == 0 &&
           init_call(SYSCALL_INIT_MOUNT, 'Z') == ERROR_INVALID_DRIVE &&
           init_call(SYSCALL_INIT_UNMOUNT, 'Z') == ERROR_INVALID_DRIVE && reads_kept(kept);
}

/*
 * Unmounted, C: answers nothing, a file under its root denied (5, Q77DRV
 * attr), and unmounting it again is no error.
 */
static int check_unmounted(void)
{
    unsigned long attributes;

    if (init_call(SYSCALL_INIT_UNMOUNT, 'C') != 0) {
        return 0;
    }
    SetLastError(0);
    CALL(attributes = GetFileAttributesA(KEPT_NAME));

    return attributes == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_ACCESS_DENIED &&
           init_call(SYSCALL_INIT_UNMOUNT, 'C') == 0;
}

/*
 * Mounted again, the file is there with what was written into it before the
 * unmount, and the server has every search to give again.
 */
static int check_mounted(void)
{
    static void *again[SEARCHES];
    unsigned long attributes;

    if (init_call(SYSCALL_INIT_MOUNT, 'C') != 0) {
        return 0;
    }
    CALL(attributes = GetFileAttributesA(KEPT_NAME));
    CALL(fresh = CreateFileA(KEPT_NAME, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0));

    int opened = searches_open(again);

    return searches_closed(again) && opened && attributes == FILE_ATTRIBUTE_ARCHIVE &&
           fresh != INVALID_HANDLE_VALUE && reads_kept(fresh);
}

/*
 * The handle and the searches from before the unmount reach no server, and
 * close; the open made since is untouched by their closes.
 */
static int check_stale(void)
{
    unsigned long done = 0;
    unsigned long size;
    char byte;
    int done_call;

    SetLastError(0);
    CALL(done_call = ReadFile(kept, &byte, 1, &done, 0));
    if (done_call || !not_ready()) {
        return 0;
    }
    CALL(done_call = WriteFile(kept, "x", 1, &done, 0));
    if (done_call || !not_ready()) {
        return 0;
    }
    CALL(size = GetFileSize(kept, 0));
    if (size != INVALID_FILE_SIZE || !not_ready()) {
        return 0;
    }
    CALL(done_call = FindNextFileA(searches[0], &found));
    if (done_call || !not_ready()) {
        return 0;
    }
    CALL(done_call = CloseHandle(kept));
    if (!done_call || !searches_closed(searches)) {
        return 0;
    }

    int right = reads_kept(fresh);

    CALL(CloseHandle(fresh));

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (check_before()) {
        checks |= APP_FS_REMOUNT_BEFORE;
    }
    if (check_unmounted()) {
        checks |= APP_FS_REMOUNT_UNMOUNTED;
    }
    if (check_mounted()) {
        checks |= APP_FS_REMOUNT_MOUNTED;
    }
    if (check_stale()) {
        checks |= APP_FS_REMOUNT_STALE;
    }
    if (stack_balanced) {
        checks |= APP_FS_REMOUNT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
