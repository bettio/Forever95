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
 * answer them, a file made, found, read and deleted there, a directory made
 * the current one and left again, the longest name there is and one past it,
 * the disk filled until a write cannot fit, nor a copy from C: over a file that
 * is there, the root filled until a name cannot, and names relative to each
 * drive in a child started in D:\SUB by a parent in C:\W95T. It reports what it
 * found in its exit status (ADR-029).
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

__declspec(dllimport) unsigned long __stdcall GetLogicalDrives(void);
__declspec(dllimport) unsigned long __stdcall GetLogicalDriveStringsA(unsigned long nBufferLength,
                                                                     char *lpBuffer);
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
__declspec(dllimport) int __stdcall CopyFileA(const char *lpExistingFileName,
                                              const char *lpNewFileName, int bFailIfExists);
__declspec(dllimport) int __stdcall MoveFileA(const char *lpExistingFileName,
                                              const char *lpNewFileName);
__declspec(dllimport) int __stdcall SetFileAttributesA(const char *lpFileName,
                                                       unsigned long dwFileAttributes);
__declspec(dllimport) int __stdcall SetFileTime(void *hFile, const FILETIME *lpCreationTime,
                                                const FILETIME *lpLastAccessTime,
                                                const FILETIME *lpLastWriteTime);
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
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) int __stdcall SetEndOfFile(void *hFile);
__declspec(dllimport) unsigned long __stdcall GetFileSize(void *hFile,
                                                          unsigned long *lpFileSizeHigh);
__declspec(dllimport) unsigned int __stdcall _lwrite(long hFile, const char *lpBuffer,
                                                     unsigned int uBytes);
__declspec(dllimport) unsigned long __stdcall GetFullPathNameA(const char *lpFileName,
                                                               unsigned long nBufferLength,
                                                               char *lpBuffer, char **lpFilePart);
__declspec(dllimport) unsigned long __stdcall GetShortPathNameA(const char *lpszLongPath,
                                                                char *lpszShortPath,
                                                                unsigned long cchBuffer);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_READONLY 0x01UL
#define FILE_ATTRIBUTE_HIDDEN 0x02UL
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define FILE_SHARE_READ 1UL
#define FILE_SHARE_WRITE 2UL
#define DRIVE_NO_ROOT_DIR 1U
#define DRIVE_FIXED 3U
#define FILE_BEGIN 0UL
#define FILE_END 2UL
#define HFILE_ERROR 0xFFFFFFFFU
#define ERROR_ACCESS_DENIED 5UL
#define ERROR_FILE_EXISTS 80UL
#define ERROR_CANNOT_MAKE 82UL
#define ERROR_DISK_FULL 112UL
#define ERROR_BUFFER_OVERFLOW 111UL
#define ERROR_FILENAME_EXCED_RANGE 206UL
#define INFINITE 0xFFFFFFFFUL

/* A last error no call here sets, to see it kept. */
#define KEPT 0x1234UL

/* What the full disk keeps free: less than a write of 32 KB, more than one of 512. */
#define LEFT_CLUSTERS 40UL
/* What it gives back then: room for 32 KB, not for 40. */
#define BACK_CLUSTERS 30UL
#define ROOT_NAMES 260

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

/* What a buffer held before a call, so a byte the call left alone shows. */
#define UNWRITTEN 'X'
#define ERROR_NOACCESS 998UL

static unsigned long drive_strings(unsigned long size, char *buffer)
{
    unsigned long answer;

    for (int index = 0; index < 16; index++) {
        buffer[index] = UNWRITTEN;
    }
    /* A plain call: inlined into the checks' expressions, CALL's second look would not be its own. */
    answer = GetLogicalDriveStringsA(size, size == 0 ? 0 : buffer);

    return answer;
}

/*
 * For C: and D:: each "x:\" in lower case while it fits below the buffer's
 * length, then the list's terminator and the length without it (8), or the
 * length a buffer needs (9), the strings that fitted left written. A buffer it
 * cannot write: 0 and ERROR_NOACCESS (PROVISIONAL, as the kernel's rule is).
 */
static int check_drive_strings(void)
{
    static const char list[9] = {'c', ':', '\\', 0, 'd', ':', '\\', 0, 0};
    char buffer[16];
    int right = 1;

    SetLastError(KEPT);
    right = right && drive_strings(16, buffer) == 8 && app_bytes_equal(buffer, list, 9) &&
            buffer[9] == UNWRITTEN;
    right = right && drive_strings(9, buffer) == 8 && app_bytes_equal(buffer, list, 9) &&
            buffer[9] == UNWRITTEN;
    right = right && drive_strings(8, buffer) == 9 && app_bytes_equal(buffer, list, 4) &&
            buffer[4] == UNWRITTEN;
    right = right && drive_strings(5, buffer) == 9 && app_bytes_equal(buffer, list, 4) &&
            buffer[4] == UNWRITTEN;
    right = right && drive_strings(4, buffer) == 9 && buffer[0] == UNWRITTEN;
    right = right && drive_strings(0, buffer) == 9;
    right = right && GetLastError() == KEPT;

    unsigned long bad;

    CALL(bad = GetLogicalDriveStringsA(10, (char *) 0x1000));

    return right && bad == 0 && GetLastError() == ERROR_NOACCESS;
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
    right = right && per_cluster == 1 && per_sector == 512 && free_clusters == 2928 &&
            total == 2928;
    app_fill(label, 'x', sizeof(label));
    app_fill(file_system, 'x', sizeof(file_system));
    SetLastError(KEPT);
    CALL(right = !GetVolumeInformationA("D:\\", label, 8, &serial, 0, 0, file_system,
                                        sizeof(file_system)) &&
                 GetLastError() == ERROR_BUFFER_OVERFLOW && right);

    return right && label[0] == 'x' && app_text_equal(file_system, "FAT");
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

/* 1999-01-02 03:04:06, a moment no file here is stamped with but by SetFileTime. */
static const FILETIME old_time = {0x8EFE1700UL, 0x01BE35FCUL};

static int same_time(const FILETIME *one, const FILETIME *two)
{
    return one->dwLowDateTime == two->dwLowDateTime && one->dwHighDateTime == two->dwHighDateTime;
}

/* What a search finds of one name: 0 when it finds nothing. */
static int find_one(const char *name, WIN32_FIND_DATAA *found)
{
    void *search;

    CALL(search = FindFirstFileA(name, found));
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(FindClose(search));
    return 1;
}

/* A file of the bytes given, made anew, its three times old_time and then its attributes. */
static int make_dated(const char *name, const char *bytes, unsigned long count,
                      unsigned long attributes)
{
    unsigned long done = 0;
    void *file;
    int right;

    CALL(file = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = WriteFile(file, bytes, count, &done, 0) && done == count);
    CALL(right = SetFileTime(file, &old_time, &old_time, &old_time) && right);
    CALL(CloseHandle(file));
    CALL(right = SetFileAttributesA(name, attributes) && right);
    return right;
}

/* A call's answer and the last error it left, put back to KEPT for the next. */
static int answered(int got, int answer, unsigned long error)
{
    int right = (got != 0) == (answer != 0) && GetLastError() == error;

    SetLastError(KEPT);

    return right;
}

/*
 * Q77DRV xdrive: a copy to another drive has the bytes, attributes and write
 * stamp, a creation time of its own, and the source's access dated today;
 * asked to refuse a name there, 80; onto a name open elsewhere, 5. A move onto a name there is 5, both
 * kept; a read-only source moves, TRUE with 5; an open one is copied and
 * kept, its attributes cleared, TRUE with 5; a directory is 5.
 */
static int check_across(void)
{
    WIN32_FIND_DATAA source;
    WIN32_FIND_DATAA copy;
    char buffer[8];
    unsigned long done = 0;
    void *file;
    int right;
    int got;

    SetLastError(KEPT);
    if (!make_dated("C:\\XS.TXT", "hello", 5, FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_HIDDEN)) {
        return 0;
    }
    CALL(got = CopyFileA("C:\\XS.TXT", "D:\\XS.TXT", 1));
    right = answered(got, 1, 0) && find_one("C:\\XS.TXT", &source) &&
            find_one("D:\\XS.TXT", &copy) &&
            copy.dwFileAttributes == (FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_HIDDEN) &&
            copy.nFileSizeLow == 5 && same_time(&copy.ftLastWriteTime, &old_time) &&
            !same_time(&copy.ftCreationTime, &old_time) &&
            !same_time(&source.ftLastAccessTime, &old_time) &&
            same_time(&source.ftLastWriteTime, &old_time);
    CALL(file = CreateFileA("D:\\XS.TXT", GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                            0));
    if (file != INVALID_HANDLE_VALUE) {
        CALL(right = ReadFile(file, buffer, sizeof(buffer), &done, 0) && done == 5 &&
                     app_bytes_equal(buffer, "hello", 5) && right);
        CALL(CloseHandle(file));
    }
    CALL(got = CopyFileA("C:\\XS.TXT", "D:\\XS.TXT", 1));
    right = answered(got, 0, ERROR_FILE_EXISTS) && right;
    CALL(got = MoveFileA("C:\\XS.TXT", "D:\\XS.TXT"));
    right = answered(got, 0, ERROR_ACCESS_DENIED) && right;
    CALL(right = GetFileAttributesA("C:\\XS.TXT") != INVALID_FILE_ATTRIBUTES && right);

    CALL(right = SetFileAttributesA("C:\\XS.TXT", FILE_ATTRIBUTE_READONLY) && right);
    CALL(got = MoveFileA("C:\\XS.TXT", "D:\\XR.TXT"));
    right = answered(got, 1, ERROR_ACCESS_DENIED) && right;
    CALL(right = GetFileAttributesA("C:\\XS.TXT") == INVALID_FILE_ATTRIBUTES &&
                 GetFileAttributesA("D:\\XR.TXT") == FILE_ATTRIBUTE_READONLY && right);

    right = make_dated("C:\\XO.TXT", "open", 4, FILE_ATTRIBUTE_ARCHIVE) && right;
    CALL(file = CreateFileA("C:\\XO.TXT", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0));
    CALL(got = MoveFileA("C:\\XO.TXT", "D:\\XO.TXT"));
    right = answered(got, 1, ERROR_ACCESS_DENIED) && file != INVALID_HANDLE_VALUE && right;
    if (file != INVALID_HANDLE_VALUE) {
        CALL(CloseHandle(file));
    }
    CALL(right = GetFileAttributesA("C:\\XO.TXT") == FILE_ATTRIBUTE_NORMAL &&
                 GetFileAttributesA("D:\\XO.TXT") == FILE_ATTRIBUTE_ARCHIVE && right);

    CALL(got = MoveFileA("C:\\W95T", "D:\\W95T"));
    right = answered(got, 0, ERROR_ACCESS_DENIED) && right;
    CALL(got = CopyFileA("C:\\W95T", "D:\\W95T", 0));
    right = answered(got, 0, ERROR_ACCESS_DENIED) && right;
    CALL(right = GetFileAttributesA("D:\\W95T") == INVALID_FILE_ATTRIBUTES && right);

    /* PROVISIONAL, as on one drive (Q56DIR dst_shared): a copy's name open elsewhere is 5. */
    CALL(file = CreateFileA("D:\\XS.TXT", GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                            0));
    CALL(got = CopyFileA("C:\\XO.TXT", "D:\\XS.TXT", 0));
    right = answered(got, 0, ERROR_ACCESS_DENIED) && file != INVALID_HANDLE_VALUE && right;
    if (file != INVALID_HANDLE_VALUE) {
        CALL(CloseHandle(file));
    }

    CALL(SetFileAttributesA("D:\\XR.TXT", FILE_ATTRIBUTE_NORMAL));
    CALL(right = DeleteFileA("D:\\XS.TXT") && DeleteFileA("D:\\XR.TXT") &&
                 DeleteFileA("D:\\XO.TXT") && DeleteFileA("C:\\XO.TXT") && right);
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

/* "D:\\" and @p count of one letter: a name in the root of that length. */
static void long_name(char *out, unsigned long count)
{
    unsigned long index;

    out[0] = 'D';
    out[1] = ':';
    out[2] = '\\';
    for (index = 0; index < count; index++) {
        out[3 + index] = 'n';
    }
    out[3 + count] = '\0';
}

/*
 * Q72FLOP lname: a name of 255 characters is made, one of 256 is not, 5;
 * Q77DRV lfd and lat: nor is it found, 5, and a full path of 260 has no
 * attributes, 206.
 */
static int check_long(void)
{
    static char name[264];
    WIN32_FIND_DATAA found;
    void *file;
    unsigned long attributes;
    int right;

    long_name(name, 255);
    CALL(file = CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0));
    right = file != INVALID_HANDLE_VALUE;
    if (file != INVALID_HANDLE_VALUE) {
        CALL(CloseHandle(file));
        CALL(right = DeleteFileA(name) && right);
    }
    long_name(name, 256);
    SetLastError(KEPT);
    CALL(file = CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0));
    right = right && file == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED;
    SetLastError(KEPT);
    CALL(file = FindFirstFileA(name, &found));
    right = right && file == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED;
    SetLastError(KEPT);
    CALL(attributes = GetFileAttributesA(name));
    right = right && attributes == 0xFFFFFFFFUL && GetLastError() == ERROR_ACCESS_DENIED;
    long_name(name, 257);
    SetLastError(KEPT);
    CALL(attributes = GetFileAttributesA(name));

    return right && attributes == 0xFFFFFFFFUL && GetLastError() == ERROR_FILENAME_EXCED_RANGE;
}

/*
 * Q77DRV md_in_full_dir and md_room: with no cluster free, a directory is not
 * made, 112, in the root, which has room for its entry, as in a directory.
 */
static int check_full_directory(void)
{
    unsigned long per_cluster = 0;
    unsigned long per_sector = 0;
    unsigned long free_clusters = 0;
    unsigned long total = 0;
    unsigned long size;
    void *file;
    int right;

    CALL(right = CreateDirectoryA("D:\\FD", 0));
    CALL(file = CreateFileA("D:\\FILL.DAT", GENERIC_WRITE, 0, 0, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL, 0));
    CALL(right = GetDiskFreeSpaceA("D:\\", &per_cluster, &per_sector, &free_clusters, &total) &&
                 right);
    if (!right || file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    size = free_clusters * per_cluster * per_sector;
    CALL(right = SetFilePointer(file, (long) size, 0, FILE_BEGIN) == size && SetEndOfFile(file));
    CALL(right = GetDiskFreeSpaceA("D:\\", &per_cluster, &per_sector, &free_clusters, &total) &&
                 free_clusters == 0 && right);
    SetLastError(KEPT);
    CALL(right = !CreateDirectoryA("D:\\NEWDIR", 0) && GetLastError() == ERROR_DISK_FULL && right);
    SetLastError(KEPT);
    CALL(right = !CreateDirectoryA("D:\\FD\\SUB", 0) && GetLastError() == ERROR_DISK_FULL &&
                 right);
    CALL(CloseHandle(file));
    CALL(right = DeleteFileA("D:\\FILL.DAT") && right);
    CALL(right = RemoveDirectoryA("D:\\FD") && right);

    return right;
}

/*
 * Q72FLOP extend, wf, wfafter, lw and lwafter: a file grown by SetEndOfFile
 * until the disk has 40 clusters left; a 32 KB write they cannot hold is
 * refused whole, 112, writing nothing, through WriteFile and through
 * _lwrite, and a 512-byte write still fits. Then the file gives 30 clusters
 * back, 70 free, and a write of 40 KB is refused before its first 32 KB,
 * which alone would fit (PROVISIONAL: Q72FLOP wrote 32 KB at most).
 */
static int check_full(void)
{
    static char chunk[32768];
    static char wide[40960];
    unsigned long per_cluster = 0;
    unsigned long per_sector = 0;
    unsigned long free_clusters = 0;
    unsigned long total = 0;
    unsigned long done = 0xFFFFUL;
    unsigned long size;
    unsigned long shrunk;
    unsigned int put;
    void *file;
    int right;

    CALL(right = GetDiskFreeSpaceA("D:\\", &per_cluster, &per_sector, &free_clusters, &total));
    CALL(file = CreateFileA("D:\\FILL.DAT", GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (!right || file == INVALID_HANDLE_VALUE || free_clusters <= LEFT_CLUSTERS) {
        return 0;
    }
    size = (free_clusters - LEFT_CLUSTERS) * per_cluster * per_sector;
    CALL(right = SetFilePointer(file, (long) size, 0, FILE_BEGIN) == size && SetEndOfFile(file));
    SetLastError(KEPT);
    CALL(right = !WriteFile(file, chunk, sizeof(chunk), &done, 0) && done == 0 &&
                 GetLastError() == ERROR_DISK_FULL && right);
    CALL(right = GetFileSize(file, 0) == size && right);
    SetLastError(KEPT);
    CALL(put = _lwrite((long) file, chunk, sizeof(chunk)));
    right = right && put == HFILE_ERROR && GetLastError() == ERROR_DISK_FULL;
    CALL(right = GetFileSize(file, 0) == size && right);
    CALL(right = WriteFile(file, chunk, 512, &done, 0) && done == 512 && right);
    CALL(right = GetFileSize(file, 0) == size + 512 && right);
    shrunk = size - BACK_CLUSTERS * per_cluster * per_sector;
    CALL(right = SetFilePointer(file, (long) shrunk, 0, FILE_BEGIN) == shrunk &&
                 SetEndOfFile(file) && right);
    SetLastError(KEPT);
    CALL(right = !WriteFile(file, wide, sizeof(wide), &done, 0) && done == 0 &&
                 GetLastError() == ERROR_DISK_FULL && right);
    CALL(right = GetFileSize(file, 0) == shrunk && right);
    CALL(CloseHandle(file));
    CALL(right = DeleteFileA("D:\\FILL.DAT") && right);
    return right;
}

/* A file of a size, its bytes whatever the disk had there. */
static int make_size(const char *name, unsigned long size)
{
    void *file = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, 0);
    int right = file != INVALID_HANDLE_VALUE &&
                SetFilePointer(file, (long) size, 0, FILE_BEGIN) == size && SetEndOfFile(file);

    return file != INVALID_HANDLE_VALUE && CloseHandle(file) && right;
}

static unsigned long size_of(const char *name)
{
    void *file = CreateFileA(name, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    unsigned long size = 0xFFFFFFFFUL;

    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, 0);
        CloseHandle(file);
    }

    return size;
}

/*
 * A copy from C: that D: has no room for: 112, and nothing of it is left. The
 * file that it was to be written over stays as it was, where Windows 95 loses
 * that one too (Q138OVER full); what fits in its place, its own cluster
 * counted, takes it.
 */
static int check_copy_full(void)
{
    unsigned long per_cluster = 0;
    unsigned long per_sector = 0;
    unsigned long free_clusters = 0;
    unsigned long total = 0;
    unsigned long cluster;
    int right = make_size("C:\\W95T\\BIG.DAT", 65536) && make_size("D:\\SMALL.DAT", 7) &&
                GetDiskFreeSpaceA("D:\\", &per_cluster, &per_sector, &free_clusters, &total);

    cluster = per_cluster * per_sector;
    if (!right || free_clusters <= LEFT_CLUSTERS ||
        !make_size("D:\\FILL.DAT", (free_clusters - LEFT_CLUSTERS) * cluster)) {
        return 0;
    }
    SetLastError(KEPT);
    CALL(right = !CopyFileA("C:\\W95T\\BIG.DAT", "D:\\SMALL.DAT", 0) &&
                 GetLastError() == ERROR_DISK_FULL && size_of("D:\\SMALL.DAT") == 7);
    SetLastError(KEPT);
    CALL(right = !CopyFileA("C:\\W95T\\BIG.DAT", "D:\\NEW.DAT", 0) &&
                 GetLastError() == ERROR_DISK_FULL &&
                 GetFileAttributesA("D:\\NEW.DAT") == 0xFFFFFFFFUL && right);
    CALL(right = make_size("C:\\W95T\\BIG.DAT", (LEFT_CLUSTERS + 1) * cluster) &&
                 CopyFileA("C:\\W95T\\BIG.DAT", "D:\\SMALL.DAT", 0) &&
                 size_of("D:\\SMALL.DAT") == (LEFT_CLUSTERS + 1) * cluster && right);

    return DeleteFileA("D:\\FILL.DAT") && DeleteFileA("D:\\SMALL.DAT") &&
           DeleteFileA("C:\\W95T\\BIG.DAT") && right;
}

/* "D:\\R" and three digits: an 8.3 name, one entry of the root. */
static void root_name(char *out, int number)
{
    out[0] = 'D';
    out[1] = ':';
    out[2] = '\\';
    out[3] = 'R';
    out[4] = (char) ('0' + number / 100);
    out[5] = (char) ('0' + number / 10 % 10);
    out[6] = (char) ('0' + number % 10);
    out[7] = '\0';
}

/*
 * Q72FLOP fill, mk_one and mk_dir: the root's 224 entries filled with names
 * of one entry until one cannot be made, 82; a directory then cannot be
 * made either, 5; a name deleted makes room for one again.
 */
static int check_root(void)
{
    char name[8];
    void *file = 0;
    unsigned long error = 0;
    int made = 0;
    int right;

    for (made = 0; made < ROOT_NAMES; made++) {
        root_name(name, made);
        SetLastError(KEPT);
        CALL(file = CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                                0));
        if (file == INVALID_HANDLE_VALUE) {
            error = GetLastError();
            break;
        }
        CALL(CloseHandle(file));
    }
    right = made > 200 && made < ROOT_NAMES && error == ERROR_CANNOT_MAKE;
    SetLastError(KEPT);
    CALL(right = !CreateDirectoryA("D:\\FULL", 0) && GetLastError() == ERROR_ACCESS_DENIED &&
                 right);
    root_name(name, 0);
    CALL(right = DeleteFileA(name) && right);
    CALL(right = CreateDirectoryA("D:\\FULL", 0) && RemoveDirectoryA("D:\\FULL") && right);
    while (--made > 0) {
        root_name(name, made);
        CALL(right = DeleteFileA(name) && right);
    }
    return right;
}

/*
 * The child, started in D:\SUB by a parent whose current directory is
 * C:\W95T (Q77DRV kid, Q72FLOP cwd): C:X is in C:\W95T, its parent's, and
 * GetShortPathNameA finds C:REV.TXT there; back on C:, D:X is in D:'s root,
 * though D:\SUB was current and holds X, and "D:" alone is the root.
 */
static void child_relative(void)
{
    char full[64];
    char short_path[64];
    char *part = 0;
    unsigned long length;
    void *file;
    int right = 1;

    length = GetFullPathNameA("C:X", sizeof(full), full, &part);
    right = right && length == 9 && app_text_equal(full, "C:\\W95T\\X") && part == full + 8;
    length = GetShortPathNameA("C:REV.TXT", short_path, sizeof(short_path));
    right = right && length == 9 && app_text_equal(short_path, "C:REV.TXT");
    file = CreateFileA("D:X", GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0);
    right = right && file != INVALID_HANDLE_VALUE;
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    right = SetCurrentDirectoryA("C:\\W95T") && right;
    length = GetFullPathNameA("D:X", sizeof(full), full, &part);
    right = right && length == 4 && app_text_equal(full, "D:\\X");
    right = right && GetFileAttributesA("D:X") == INVALID_FILE_ATTRIBUTES &&
            GetFileAttributesA("D:\\SUB\\X") != INVALID_FILE_ATTRIBUTES;
    right = SetCurrentDirectoryA("D:") && GetCurrentDirectoryA(sizeof(full), full) == 3 &&
            app_text_equal(full, "D:\\") && right;
    right = DeleteFileA("D:\\SUB\\X") && right;
    ExitProcess(right ? 7 : 8);
}

/* Whether this is the child, its command line asking for /relative. */
static int is_child(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'r') {
            return 1;
        }
    }
    return 0;
}

/* The child's exit code, 7 when it found every name where Q72FLOP did. */
static int check_relative(void)
{
    char command[] = "APP.EXE /relative";
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    unsigned long code = 0;
    unsigned int i;
    int right;

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    CALL(right = CreateDirectoryA("D:\\SUB", 0) && SetCurrentDirectoryA("C:\\W95T") &&
                 CreateProcessA(0, command, 0, 0, 0, 0, 0, "D:\\SUB", &startup, &started));
    if (!right) {
        return 0;
    }
    CALL(WaitForSingleObject(started.hProcess, INFINITE));
    CALL(GetExitCodeProcess(started.hProcess, &code));
    CALL(CloseHandle(started.hThread));
    CALL(CloseHandle(started.hProcess));
    CALL(right = RemoveDirectoryA("D:\\SUB"));
    return right && code == 7;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (is_child()) {
        child_relative();
    }
    if (check_drives()) {
        checks |= APP_FS_D_DRIVES;
    }
    if (check_drive_strings()) {
        checks |= APP_FS_D_DRIVE_STRINGS;
    }
    if (check_volume()) {
        checks |= APP_FS_D_VOLUME;
    }
    if (check_files()) {
        checks |= APP_FS_D_FILES;
    }
    if (check_across()) {
        checks |= APP_FS_D_ACROSS;
    }
    if (check_current()) {
        checks |= APP_FS_D_CURRENT;
    }
    if (check_long()) {
        checks |= APP_FS_D_LONG;
    }
    if (check_full()) {
        checks |= APP_FS_D_FULL;
    }
    if (check_copy_full()) {
        checks |= APP_FS_D_COPY_FULL;
    }
    if (check_root()) {
        checks |= APP_FS_D_ROOT;
    }
    if (check_full_directory()) {
        checks |= APP_FS_D_FULL_DIRECTORY;
    }
    if (check_relative()) {
        checks |= APP_FS_D_RELATIVE;
    }
    if (stack_balanced) {
        checks |= APP_FS_D_STACK_BALANCE;
    }
    SetLastError(0);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
