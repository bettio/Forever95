/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The disc-change program (ADR-466): D:'s disc is changed while a file and a
 * search on it are kept open, as Q77MED changed Windows 95's. The program
 * asks for each change on its output, which the test's script answers, and
 * waits until D:'s label says it came. The kept file's first read fails with
 * 30 and its later ones with 31, its size and seek still answered; the kept
 * search goes on with 31; a file on the new disc reads. With the first disc
 * put back, a file kept open on it reads again. It reports what it found in
 * its exit status (ADR-029).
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
__declspec(dllimport) unsigned long __stdcall GetFileSize(void *hFile,
                                                          unsigned long *lpFileSizeHigh);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile,
                                                             long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName,
                                                    WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindNextFileA(void *hFindFile,
                                                  WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindClose(void *hFindFile);
__declspec(dllimport) int __stdcall GetVolumeInformationA(
    const char *lpRootPathName, char *lpVolumeNameBuffer, unsigned long nVolumeNameSize,
    unsigned long *lpVolumeSerialNumber, unsigned long *lpMaximumComponentLength,
    unsigned long *lpFileSystemFlags, char *lpFileSystemNameBuffer,
    unsigned long nFileSystemNameSize);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x1UL
#define OPEN_EXISTING 3UL
#define FILE_BEGIN 0UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL

#define ERROR_READ_FAULT 30UL
#define ERROR_GEN_FAILURE 31UL

/* How long the program waits for a disc it asked for: 30 s, in tenths. */
#define CHANGE_POLLS 300
#define CHANGE_POLL_MILLISECONDS 100UL
#define README_SIZE 3000UL

static unsigned long before_call;
static int stack_balanced = 1;
static unsigned char buffer[512];

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int failed_with(unsigned long error)
{
    int right = GetLastError() == error;

    SetLastError(0);

    return right;
}

static void *open_read(const char *name)
{
    void *file;

    CALL(file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, 0));

    return file;
}

/* A line for the test's script, then D:'s label polled until it is @p label. */
static int ask_for(const char *line, const char *label)
{
    char got[33];

    app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), line);
    for (int poll = 0; poll < CHANGE_POLLS; poll++) {
        int answered;

        got[0] = '\0';
        CALL(answered = GetVolumeInformationA("D:\\", got, sizeof(got), 0, 0, 0, 0, 0));
        if (answered && app_text_equal(got, label)) {
            return 1;
        }
        Sleep(CHANGE_POLL_MILLISECONDS);
    }

    return 0;
}

/* Q77MED kept: 30, then 31 with the size and the seek still answered; the search 31; closes. */
static int check_swapped(void *kept, void *search)
{
    WIN32_FIND_DATAA data;
    unsigned long got = 1;
    unsigned long size;
    unsigned long moved;
    int read;
    int right;

    CALL(read = ReadFile(kept, buffer, sizeof(buffer), &got, 0));
    right = !read && got == 0 && failed_with(ERROR_READ_FAULT);
    CALL(size = GetFileSize(kept, 0));
    CALL(moved = SetFilePointer(kept, 0, 0, FILE_BEGIN));
    right = right && size == README_SIZE && moved == 0;
    CALL(read = ReadFile(kept, buffer, sizeof(buffer), &got, 0));
    right = right && !read && got == 0 && failed_with(ERROR_GEN_FAILURE);
    CALL(read = FindNextFileA(search, &data));
    right = right && !read && failed_with(ERROR_GEN_FAILURE);
    CALL(read = FindClose(search));
    right = right && read;
    CALL(read = CloseHandle(kept));

    return right && read;
}

/* A file only the new disc holds reads. */
static int check_new(void)
{
    void *file = open_read("D:\\OTHER.TXT");
    unsigned long got = 0;
    int read;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(read = ReadFile(file, buffer, sizeof(buffer), &got, 0));
    CALL(CloseHandle(file));

    return read && got == 500;
}

/* The first disc put back: a file kept open on it, and not read meanwhile, reads again. */
static int check_back(void *kept)
{
    unsigned long got = 0;
    int read;

    CALL(read = ReadFile(kept, buffer, 100, &got, 0));
    CALL(CloseHandle(kept));

    return read && got == 100 && buffer[0] == 'x';
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WIN32_FIND_DATAA data;
    unsigned long got = 0;
    void *kept = open_read("D:\\README.TXT");
    void *kept_back = open_read("D:\\DIR\\BIG.TXT");
    void *search;

    CALL(search = FindFirstFileA("D:\\*", &data));
    if (kept != INVALID_HANDLE_VALUE && kept_back != INVALID_HANDLE_VALUE &&
        search != INVALID_HANDLE_VALUE && ReadFile(kept, buffer, 100, &got, 0) && got == 100 &&
        ask_for("swap the disc now\n", "F95OTHER")) {
        if (check_swapped(kept, search)) {
            checks |= APP_FS_CD_CHANGE_SWAPPED;
        }
        if (check_new()) {
            checks |= APP_FS_CD_CHANGE_NEW;
        }
        if (ask_for("put the first disc back\n", "F95FILES") && check_back(kept_back)) {
            checks |= APP_FS_CD_CHANGE_BACK;
        }
    }
    if (stack_balanced) {
        checks |= APP_FS_CD_CHANGE_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
