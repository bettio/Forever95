/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The second drive program (ADR-195): D:, the FAT12 disk in the primary
 * channel's slave, served beside C: by a FAT server of its own. The drives
 * the machine has, D:'s type, volume and free space as Q72FLOP had Windows 95
 * answer them, a file made, found, read and deleted there, and a directory
 * made the current one and left again. It reports what it found in its exit
 * status (ADR-029).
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

__declspec(dllimport) unsigned long __stdcall GetLogicalDrives(void);
__declspec(dllimport) unsigned int __stdcall GetDriveTypeA(const char *lpRootPathName);
__declspec(dllimport) int __stdcall GetVolumeInformationA(
    const char *lpRootPathName, char *lpVolumeNameBuffer, unsigned long nVolumeNameSize,
    unsigned long *lpVolumeSerialNumber, unsigned long *lpMaximumComponentLength,
    unsigned long *lpFileSystemFlags, char *lpFileSystemNameBuffer,
    unsigned long nFileSystemNameSize);
__declspec(dllimport) int __stdcall GetDiskFreeSpaceA(const char *lpRootPathName,
                                                      unsigned long *lpSectorsPerCluster,
                                                      unsigned long *lpBytesPerSector,
                                                      unsigned long *lpNumberOfFreeClusters,
                                                      unsigned long *lpTotalNumberOfClusters);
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
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName,
                                                    WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindClose(void *hFindFile);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) int __stdcall RemoveDirectoryA(const char *lpPathName);
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryA(unsigned long nBufferLength,
                                                                  char *lpBuffer);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define DRIVE_NO_ROOT_DIR 1U
#define DRIVE_FIXED 3U

/* C: and D:. */
#define DRIVES_C_D 0x0000000CUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The machine's drives: C: and D:, a fixed disk, and nothing past them. */
static int check_drives(void)
{
    unsigned long drives;
    unsigned int d_type;
    unsigned int e_type;

    CALL(drives = GetLogicalDrives());
    CALL(d_type = GetDriveTypeA("D:\\"));
    CALL(e_type = GetDriveTypeA("E:\\"));
    return drives == DRIVES_C_D && d_type == DRIVE_FIXED && e_type == DRIVE_NO_ROOT_DIR;
}

/* Q72FLOP vol, floppym and free: W95TFLOP, 1995-0824, FAT, 2928 clusters of 512 bytes. */
static int check_volume(void)
{
    char label[32];
    char file_system[16];
    unsigned long serial = 0;
    unsigned long longest = 0;
    unsigned long flags = 0;
    unsigned long per_cluster = 0;
    unsigned long per_sector = 0;
    unsigned long free_clusters = 0;
    unsigned long total = 0;
    int right;

    CALL(right = GetVolumeInformationA("D:\\", label, sizeof(label), &serial, &longest, &flags,
                                       file_system, sizeof(file_system)));
    right = right && app_text_equal(label, "W95TFLOP") && serial == 0x19950824UL &&
            longest == 255 && flags == 0x4006UL && app_text_equal(file_system, "FAT");
    CALL(right = GetDiskFreeSpaceA("D:\\", &per_cluster, &per_sector, &free_clusters, &total) &&
                 right);
    return right && per_cluster == 1 && per_sector == 512 && free_clusters == 2928 &&
           total == 2928;
}

/* A file made on D:, found, read back and deleted; a directory made and removed. */
static int check_files(void)
{
    WIN32_FIND_DATAA found;
    char buffer[8];
    unsigned long done = 0;
    void *search;
    void *file;
    int right;

    CALL(file = CreateFileA("D:\\A.TXT", GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = WriteFile(file, "abc", 3, &done, 0) && done == 3);
    CALL(CloseHandle(file));
    CALL(search = FindFirstFileA("D:\\*.*", &found));
    right = right && search != INVALID_HANDLE_VALUE && app_text_equal(found.cFileName, "A.TXT") &&
            found.nFileSizeLow == 3;
    if (search != INVALID_HANDLE_VALUE) {
        CALL(FindClose(search));
    }
    CALL(file = CreateFileA("D:\\A.TXT", GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                            0));
    right = right && file != INVALID_HANDLE_VALUE;
    if (file != INVALID_HANDLE_VALUE) {
        CALL(right = ReadFile(file, buffer, sizeof(buffer), &done, 0) && done == 3 &&
                     app_bytes_equal(buffer, "abc", 3) && right);
        CALL(CloseHandle(file));
    }
    CALL(right = DeleteFileA("D:\\A.TXT") && right);
    CALL(right = GetFileAttributesA("D:\\A.TXT") == INVALID_FILE_ATTRIBUTES && right);
    CALL(right = CreateDirectoryA("D:\\SUB", 0) && RemoveDirectoryA("D:\\SUB") && right);
    return right;
}

/* D:\SUB made the current directory, a name with no drive made there, and C: again. */
static int check_current(void)
{
    char current[64];
    unsigned long length;
    void *file;
    int right;

    CALL(right = CreateDirectoryA("D:\\SUB", 0) && SetCurrentDirectoryA("D:\\SUB"));
    CALL(length = GetCurrentDirectoryA(sizeof(current), current));
    right = right && length == 6 && app_text_equal(current, "D:\\SUB");
    CALL(file = CreateFileA("X", GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0));
    right = right && file != INVALID_HANDLE_VALUE;
    if (file != INVALID_HANDLE_VALUE) {
        CALL(CloseHandle(file));
    }
    CALL(right = GetFileAttributesA("D:\\SUB\\X") != INVALID_FILE_ATTRIBUTES && right);
    CALL(right = SetCurrentDirectoryA("C:\\") && DeleteFileA("D:\\SUB\\X") &&
                 RemoveDirectoryA("D:\\SUB") && right);
    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (check_drives()) {
        checks |= APP_FS_D_DRIVES;
    }
    if (check_volume()) {
        checks |= APP_FS_D_VOLUME;
    }
    if (check_files()) {
        checks |= APP_FS_D_FILES;
    }
    if (check_current()) {
        checks |= APP_FS_D_CURRENT;
    }
    if (stack_balanced) {
        checks |= APP_FS_D_STACK_BALANCE;
    }
    SetLastError(0);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
