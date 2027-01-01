/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The CD program (ADR-466): D: is the CD-ROM drive on the secondary
 * channel's master, served by the CD server over the ATAPI component. With
 * the disc tests/cds/files.txt makes in it, its root and a folder are
 * listed, files read, names found by their long names and their 8.3 ones,
 * and what would change the disc refused. Built with FS_CD_EMPTY, it holds
 * the empty drive to Windows 95's answers (Q77DRV nomedia). It reports what
 * it found in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall SetFileAttributesA(const char *lpFileName,
                                                       unsigned long dwFileAttributes);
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
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) int __stdcall CopyFileA(const char *lpExistingFileName,
                                              const char *lpNewFileName, int bFailIfExists);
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
__declspec(dllimport) int __stdcall FileTimeToLocalFileTime(const FILETIME *lpFileTime,
                                                            FILETIME *lpLocalFileTime);
__declspec(dllimport) int __stdcall FileTimeToDosDateTime(const FILETIME *lpFileTime,
                                                          unsigned short *lpFatDate,
                                                          unsigned short *lpFatTime);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x1UL
#define CREATE_NEW 1UL
#define OPEN_EXISTING 3UL
#define FILE_BEGIN 0UL
#define FILE_ATTRIBUTE_READONLY 0x01UL
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL

#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define ERROR_ACCESS_DENIED 5UL
#define ERROR_INVALID_DRIVE 15UL
#define ERROR_NO_MORE_FILES 18UL
#define ERROR_NOT_READY 21UL

#define DRIVE_FIXED 3U
#define DRIVE_CDROM 5U
/* A last error no call sets, to see one kept. */
#define KEPT_ERROR 1234UL

/* D:'s bit in GetLogicalDrives, beside C:'s. */
#define DRIVES_C_AND_D 0x0000000CUL
/* tests/cds/files.txt's sizes, and README.TXT's stamp as FAT keeps one. */
#define README_SIZE 3000UL
#define LONG_SIZE 100UL
#define BIG_SIZE 70000UL
#define README_DATE ((15U << 9) | (8U << 5) | 24U)
#define README_TIME (12U << 11)
/* What a fill line puts in a file: 62 'x' and CR LF, over and over. */
#define FILL_LINE 64UL

static unsigned long before_call;
static int stack_balanced = 1;
static unsigned char buffer[0x8000];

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

/* The bytes a fill line puts at @p offset of its file, for @p count of them. */
static int filled(const unsigned char *bytes, unsigned long offset, unsigned long count)
{
    for (unsigned long i = 0; i < count; i++) {
        unsigned long at = (offset + i) % FILL_LINE;
        unsigned char want = at == FILL_LINE - 2 ? '\r' : at == FILL_LINE - 1 ? '\n' : 'x';

        if (bytes[i] != want) {
            return 0;
        }
    }

    return 1;
}

#ifndef FS_CD_EMPTY

static int found(const WIN32_FIND_DATAA *data, const char *name, unsigned long attributes,
                 unsigned long size)
{
    return app_text_equal(data->cFileName, name) && data->dwFileAttributes == attributes &&
           data->nFileSizeLow == size && data->nFileSizeHigh == 0;
}

/*
 * Q77MED's listing: "." and ".." first, a directory's attributes and its
 * size, a file read only; the root lists its dots too (PROVISIONAL), and
 * Joliet's names come as recorded, in the disc's order.
 */
static int check_list(void)
{
    WIN32_FIND_DATAA data;
    void *search;
    int right;
    int next;

    CALL(search = FindFirstFileA("D:\\*", &data));
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = found(&data, ".", FILE_ATTRIBUTE_DIRECTORY, 2048);
    CALL(next = FindNextFileA(search, &data));
    right = right && next && found(&data, "..", FILE_ATTRIBUTE_DIRECTORY, 2048);
    CALL(next = FindNextFileA(search, &data));
    right = right && next &&
            found(&data, "A long file name.txt", FILE_ATTRIBUTE_READONLY, LONG_SIZE);
    CALL(next = FindNextFileA(search, &data));
    right = right && next && found(&data, "DIR", FILE_ATTRIBUTE_DIRECTORY, 2048);
    CALL(next = FindNextFileA(search, &data));
    right = right && next && found(&data, "README.TXT", FILE_ATTRIBUTE_READONLY, README_SIZE);
    CALL(next = FindNextFileA(search, &data));
    right = right && !next && failed_with(ERROR_NO_MORE_FILES);
    CALL(next = FindClose(search));

    CALL(search = FindFirstFileA("d:\\dir\\*.txt", &data));
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = right && found(&data, "BIG.TXT", FILE_ATTRIBUTE_READONLY, BIG_SIZE);
    CALL(next = FindNextFileA(search, &data));
    right = right && !next && failed_with(ERROR_NO_MORE_FILES);
    CALL(FindClose(search));

    CALL(search = FindFirstFileA("D:\\*.EXE", &data));

    return right && search == INVALID_HANDLE_VALUE && failed_with(ERROR_FILE_NOT_FOUND);
}

/* A file read whole, past its end nothing more, its size what it holds. */
static int check_read(void)
{
    void *file;
    unsigned long got = 0;
    unsigned long size;
    int read;
    int right;

    CALL(file = CreateFileA("D:\\README.TXT", GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(size = GetFileSize(file, 0));
    CALL(read = ReadFile(file, buffer, sizeof(buffer), &got, 0));
    right = size == README_SIZE && read && got == README_SIZE && filled(buffer, 0, got);
    CALL(read = ReadFile(file, buffer, sizeof(buffer), &got, 0));
    right = right && read && got == 0;
    CALL(read = CloseHandle(file));

    return right && read;
}

/* A file longer than two of the protocol's reads, read across them, and from a place moved to. */
static int check_big(void)
{
    void *file;
    unsigned long total = 0;
    unsigned long got;
    unsigned long moved;
    int right = 1;

    CALL(file = CreateFileA("D:\\DIR\\BIG.TXT", GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    for (;;) {
        int read;

        got = 0;
        CALL(read = ReadFile(file, buffer, sizeof(buffer), &got, 0));
        if (!read || got == 0) {
            right = right && read;
            break;
        }
        right = right && filled(buffer, total, got);
        total += got;
    }
    CALL(moved = SetFilePointer(file, 65537, 0, FILE_BEGIN));
    got = 0;
    CALL(ReadFile(file, buffer, 100, &got, 0));
    right = right && total == BIG_SIZE && moved == 65537 && got == 100 &&
            filled(buffer, 65537, got);
    CALL(CloseHandle(file));

    return right;
}

/*
 * Names: a long one in any case, its 8.3 name too, a directory's and a
 * file's attributes, and a name not there in a folder there or not.
 */
static int check_names(void)
{
    void *file;
    unsigned long attributes;
    int right = 1;

    CALL(file = CreateFileA("D:\\a LONG file NAME.TXT", GENERIC_READ, FILE_SHARE_READ, 0,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0));
    right = right && file != INVALID_HANDLE_VALUE && GetFileSize(file, 0) == LONG_SIZE;
    if (file != INVALID_HANDLE_VALUE) {
        CALL(CloseHandle(file));
    }
    CALL(file = CreateFileA("D:\\A_LONG_F.TXT", GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, 0));
    right = right && file != INVALID_HANDLE_VALUE && GetFileSize(file, 0) == LONG_SIZE;
    if (file != INVALID_HANDLE_VALUE) {
        CALL(CloseHandle(file));
    }
    CALL(attributes = GetFileAttributesA("D:\\DIR"));
    right = right && attributes == FILE_ATTRIBUTE_DIRECTORY;
    CALL(attributes = GetFileAttributesA("D:\\dir\\big.txt"));
    right = right && attributes == FILE_ATTRIBUTE_READONLY;
    CALL(attributes = GetFileAttributesA("D:\\NONE.TXT"));
    right = right && attributes == INVALID_FILE_ATTRIBUTES && failed_with(ERROR_FILE_NOT_FOUND);
    CALL(attributes = GetFileAttributesA("D:\\NODIR\\NONE.TXT"));

    return right && attributes == INVALID_FILE_ATTRIBUTES && failed_with(ERROR_PATH_NOT_FOUND);
}

/*
 * What would change the disc is denied, a copy of a larger file over one there
 * too: it is not the room that it lacks (Q138CD).
 */
static int check_refused(void)
{
    void *file;
    int done;
    int right = 1;

    CALL(file = CreateFileA("D:\\README.TXT", GENERIC_WRITE, 0, 0, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, 0));
    right = right && file == INVALID_HANDLE_VALUE && failed_with(ERROR_ACCESS_DENIED);
    CALL(file = CreateFileA("D:\\NEW.TXT", GENERIC_READ, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                            0));
    right = right && file == INVALID_HANDLE_VALUE && failed_with(ERROR_ACCESS_DENIED);
    CALL(done = CreateDirectoryA("D:\\NEW", 0));
    right = right && !done && failed_with(ERROR_ACCESS_DENIED);
    CALL(done = DeleteFileA("D:\\README.TXT"));
    right = right && !done && failed_with(ERROR_ACCESS_DENIED);
    CALL(done = SetFileAttributesA("D:\\README.TXT", FILE_ATTRIBUTE_NORMAL));
    right = right && !done && failed_with(ERROR_ACCESS_DENIED);
    CALL(done = CopyFileA("D:\\DIR\\BIG.TXT", "C:\\OVER.TXT", 0));
    right = right && done;
    CALL(done = CopyFileA("C:\\OVER.TXT", "D:\\README.TXT", 0));
    right = right && !done && failed_with(ERROR_ACCESS_DENIED);
    CALL(done = SetFileAttributesA("C:\\OVER.TXT", FILE_ATTRIBUTE_NORMAL));
    CALL(done = DeleteFileA("C:\\OVER.TXT") && done);

    return right && done;
}

/* Q77MED's free space, and a time as the disc recorded it; D: beside C:. */
static int check_volume(void)
{
    unsigned long per_cluster = 0;
    unsigned long sector = 0;
    unsigned long free_clusters = 1;
    unsigned long clusters = 0;
    char label[32];
    unsigned long serial = 0;
    WIN32_FIND_DATAA data;
    FILETIME local;
    unsigned short date = 0;
    unsigned short time = 0;
    void *search;
    int right;
    unsigned long drives;

    CALL(right = GetDiskFreeSpaceA("D:\\", &per_cluster, &sector, &free_clusters, &clusters));
    right = right && per_cluster == 16 && sector == 2048 && free_clusters == 0 && clusters != 0;
    CALL(right = right && GetVolumeInformationA("D:\\", label, sizeof(label), &serial, 0, 0, 0, 0));
    right = right && app_text_equal(label, "F95FILES") && serial != 0;
    CALL(search = FindFirstFileA("D:\\README.TXT", &data));
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(FindClose(search));
    CALL(right = right && FileTimeToLocalFileTime(&data.ftLastWriteTime, &local) &&
                 FileTimeToDosDateTime(&local, &date, &time));
    CALL(drives = GetLogicalDrives());

    return right && date == README_DATE && time == README_TIME &&
           (drives & DRIVES_C_AND_D) == DRIVES_C_AND_D;
}

/*
 * Q77DRV dtype and Q77MED: D: is a CD-ROM drive, the error kept; its volume
 * is CDFS, with names of 255 characters and flags 0x00004002.
 */
static int check_type(void)
{
    unsigned int type;
    unsigned long longest = 0;
    unsigned long flags = 0;
    char system[8];
    int right;

    SetLastError(KEPT_ERROR);
    CALL(type = GetDriveTypeA("D:\\"));
    right = type == DRIVE_CDROM && failed_with(KEPT_ERROR);
    CALL(right = right && GetVolumeInformationA("D:\\", 0, 0, 0, &longest, &flags, system,
                                                 sizeof(system)));

    return right && longest == 255 && flags == 0x00004002UL && app_text_equal(system, "CDFS");
}

/*
 * One file held open many times at once: a program keeps its resource files
 * open, and a game runs from its CD (the CD server's opens, as the FAT
 * server's; PROVISIONAL: Windows 95's limit is unmeasured).
 */
#define MANY_OPENS 100

static int check_many_held(void)
{
    static void *held[MANY_OPENS];
    unsigned long got = 0;
    int right = 1;
    int read;
    int i;

    for (i = 0; i < MANY_OPENS; i++) {
        CALL(held[i] = CreateFileA("D:\\README.TXT", GENERIC_READ, FILE_SHARE_READ, 0,
                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0));
        right = right && held[i] != INVALID_HANDLE_VALUE;
    }
    if (right) {
        CALL(read = ReadFile(held[MANY_OPENS - 1], buffer, 10, &got, 0));
        right = read && got == 10 && filled(buffer, 0, got);
    }
    for (i = 0; i < MANY_OPENS; i++) {
        if (held[i] != INVALID_HANDLE_VALUE) {
            CALL(read = CloseHandle(held[i]));
            right = right && read;
        }
    }

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (check_type()) {
        checks |= APP_FS_CD_TYPE;
    }
    if (check_list()) {
        checks |= APP_FS_CD_LIST;
    }
    if (check_read()) {
        checks |= APP_FS_CD_READ;
    }
    if (check_big()) {
        checks |= APP_FS_CD_BIG;
    }
    if (check_names()) {
        checks |= APP_FS_CD_NAMES;
    }
    if (check_refused()) {
        checks |= APP_FS_CD_REFUSED;
    }
    if (check_volume()) {
        checks |= APP_FS_CD_VOLUME;
    }
    if (check_many_held()) {
        checks |= APP_FS_CD_MANY;
    }
    if (stack_balanced) {
        checks |= APP_FS_CD_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}

#else

/*
 * Q77DRV nomedia on D:: the root not ready, a name under it denied, a file
 * not opened, a search not made, a directory not made current.
 */
static int check_empty_names(void)
{
    WIN32_FIND_DATAA data;
    void *handle;
    unsigned long attributes;
    int done;
    int right;

    CALL(attributes = GetFileAttributesA("D:\\"));
    right = attributes == INVALID_FILE_ATTRIBUTES && failed_with(ERROR_NOT_READY);
    CALL(attributes = GetFileAttributesA("D:\\README.TXT"));
    right = right && attributes == INVALID_FILE_ATTRIBUTES && failed_with(ERROR_ACCESS_DENIED);
    CALL(handle = CreateFileA("D:\\README.TXT", GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, 0));
    right = right && handle == INVALID_HANDLE_VALUE && failed_with(ERROR_NOT_READY);
    CALL(handle = FindFirstFileA("D:\\*", &data));
    right = right && handle == INVALID_HANDLE_VALUE && failed_with(ERROR_NOT_READY);
    CALL(done = SetCurrentDirectoryA("D:\\"));
    right = right && !done && failed_with(ERROR_NOT_READY);
    CALL(done = CreateDirectoryA("D:\\NEW", 0));
    right = right && !done && failed_with(ERROR_ACCESS_DENIED);
    CALL(done = DeleteFileA("D:\\README.TXT"));

    return right && !done && failed_with(ERROR_ACCESS_DENIED);
}

/* No free space to tell (15), no volume (21, its serial 0), and D: there all the same. */
static int check_empty_volume(void)
{
    unsigned long per_cluster = 7;
    unsigned long sector = 7;
    unsigned long free_clusters = 7;
    unsigned long clusters = 7;
    unsigned long serial = 0x12345678UL;
    char label[32];
    int right;

    CALL(right = GetDiskFreeSpaceA("D:\\", &per_cluster, &sector, &free_clusters, &clusters));
    right = !right && failed_with(ERROR_INVALID_DRIVE) && per_cluster == 7 && clusters == 7;
    CALL(right = right && !GetVolumeInformationA("D:\\", label, sizeof(label), &serial, 0, 0, 0,
                                                 0));

    return right && failed_with(ERROR_NOT_READY) && serial == 0 &&
           (GetLogicalDrives() & DRIVES_C_AND_D) == DRIVES_C_AND_D;
}

/* Q77DRV dtype: an empty CD-ROM drive is one all the same, the error kept, and C: fixed. */
static int check_empty_type(void)
{
    unsigned int type;
    int right;

    SetLastError(KEPT_ERROR);
    CALL(type = GetDriveTypeA("D:\\"));
    right = type == DRIVE_CDROM && failed_with(KEPT_ERROR);
    CALL(type = GetDriveTypeA("C:\\"));

    return right && type == DRIVE_FIXED;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (check_empty_type()) {
        checks |= APP_FS_CD_EMPTY_TYPE;
    }
    if (check_empty_names()) {
        checks |= APP_FS_CD_EMPTY_NAMES;
    }
    if (check_empty_volume()) {
        checks |= APP_FS_CD_EMPTY_VOLUME;
    }
    if (stack_balanced) {
        checks |= APP_FS_CD_EMPTY_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}

#endif
