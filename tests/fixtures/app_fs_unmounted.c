/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The unmounted program (ADR-183): C: offered by the FAT server over the disk
 * tests/disks/mount.txt makes, and never mounted, as in a boot whose init has
 * not mounted it yet or went on without it. The drive is there, and every
 * call that would read or change it answers ERROR_NOT_READY, as a drive
 * with no medium in it would. It reports what it found in its exit status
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

__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName,
                                                    WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) int __stdcall GetDiskFreeSpaceA(const char *lpRootPathName,
                                                      unsigned long *lpSectorsPerCluster,
                                                      unsigned long *lpBytesPerSector,
                                                      unsigned long *lpNumberOfFreeClusters,
                                                      unsigned long *lpTotalNumberOfClusters);
__declspec(dllimport) int __stdcall GetVolumeInformationA(
    const char *lpRootPathName, char *lpVolumeNameBuffer, unsigned long nVolumeNameSize,
    unsigned long *lpVolumeSerialNumber, unsigned long *lpMaximumComponentLength,
    unsigned long *lpFileSystemFlags, char *lpFileSystemNameBuffer,
    unsigned long nFileSystemNameSize);
__declspec(dllimport) unsigned long __stdcall GetLogicalDrives(void);
__declspec(dllimport) unsigned int __stdcall GetDriveTypeA(const char *lpRootPathName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x1UL
#define CREATE_NEW 1UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define DRIVE_FIXED 3U

#define ERROR_ACCESS_DENIED 5UL
#define ERROR_INVALID_DRIVE 15UL
#define ERROR_NOT_READY 21UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The last error is the one expected, put back to 0 for the next call. */
static int failed_with(unsigned long error)
{
    int right = GetLastError() == error;

    SetLastError(0);

    return right;
}

static int not_ready(void)
{
    return failed_with(ERROR_NOT_READY);
}

static int attributes_not_ready(const char *name)
{
    unsigned long got;

    SetLastError(0);
    CALL(got = GetFileAttributesA(name));

    return got == INVALID_FILE_ATTRIBUTES && not_ready();
}

/*
 * Q77DRV attr_root and attr: the root is not ready, and a name under it is
 * denied (5), as a directory made current is (PROVISIONAL).
 */
static int check_names(void)
{
    unsigned long got;
    int changed;

    if (!attributes_not_ready("C:\\")) {
        return 0;
    }
    SetLastError(0);
    CALL(got = GetFileAttributesA("C:\\W95T"));
    if (got != INVALID_FILE_ATTRIBUTES || !failed_with(ERROR_ACCESS_DENIED)) {
        return 0;
    }
    CALL(got = GetFileAttributesA("C:\\W95T\\REV.TXT"));
    if (got != INVALID_FILE_ATTRIBUTES || !failed_with(ERROR_ACCESS_DENIED)) {
        return 0;
    }
    CALL(changed = SetCurrentDirectoryA("C:\\W95T"));

    return !changed && failed_with(ERROR_ACCESS_DENIED);
}

static int open_not_ready(const char *name, unsigned long access, unsigned long disposition)
{
    void *file;

    SetLastError(0);
    CALL(file = CreateFileA(name, access, FILE_SHARE_READ, 0, disposition, FILE_ATTRIBUTE_NORMAL,
                            0));

    return file == INVALID_HANDLE_VALUE && not_ready();
}

/* Nothing is opened, found, made or deleted. */
static int check_files(void)
{
    static WIN32_FIND_DATAA found;
    void *search;
    int made;
    int deleted;

    if (!open_not_ready("C:\\W95T\\REV.TXT", GENERIC_READ, OPEN_EXISTING) ||
        !open_not_ready("C:\\NEW.TXT", GENERIC_WRITE, CREATE_NEW)) {
        return 0;
    }

    SetLastError(0);
    CALL(search = FindFirstFileA("C:\\*.*", &found));
    if (search != INVALID_HANDLE_VALUE || !not_ready()) {
        return 0;
    }
    CALL(made = CreateDirectoryA("C:\\NEWDIR", 0));
    if (made || !failed_with(ERROR_ACCESS_DENIED)) {
        return 0;
    }
    CALL(deleted = DeleteFileA("C:\\W95T\\REV.TXT"));

    return !deleted && failed_with(ERROR_ACCESS_DENIED);
}

/*
 * Q77DRV free c=cd and cdvol: no free space (15), the outputs untouched, and
 * no information but a serial written; yet the drive is there, and fixed.
 */
static int check_volume(void)
{
    unsigned long answers[4] = {9, 9, 9, 9};
    unsigned long serial = 9;
    unsigned long longest = 0;
    unsigned long flags = 0;
    char name[32];
    char system[16];
    unsigned long drives;
    unsigned int type;
    int done;

    SetLastError(0);
    CALL(done = GetDiskFreeSpaceA("C:\\", &answers[0], &answers[1], &answers[2], &answers[3]));
    if (done || !failed_with(ERROR_INVALID_DRIVE) || answers[0] != 9 || answers[3] != 9) {
        return 0;
    }
    CALL(done = GetVolumeInformationA("C:\\", name, sizeof(name), &serial, &longest, &flags, system,
                                      sizeof(system)));
    if (done || !not_ready() || serial == 9) {
        return 0;
    }
    CALL(drives = GetLogicalDrives());
    CALL(type = GetDriveTypeA("C:\\"));

    return drives == 0x4UL && type == DRIVE_FIXED;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (check_names()) {
        checks |= APP_FS_UNMOUNTED_NAMES;
    }
    if (check_files()) {
        checks |= APP_FS_UNMOUNTED_FILES;
    }
    if (check_volume()) {
        checks |= APP_FS_UNMOUNTED_VOLUME;
    }
    if (stack_balanced) {
        checks |= APP_FS_UNMOUNTED_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
