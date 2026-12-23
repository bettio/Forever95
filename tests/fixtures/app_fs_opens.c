/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The opens program: how a file is found and opened on C:, served from the
 * disk tests/disks/mount.txt makes, as Q70FIO had Windows 95 answer. It finds
 * files with SearchPathA, in the current directory, in a path given, and in
 * the system and Windows directories it makes for the purpose, and opens,
 * tests, makes, deletes and names them with OpenFile. It writes through
 * FILE_FLAG_NO_BUFFERING, through a duplicate given less access than its
 * open, and with an OVERLAPPED no handle here takes, and names templates to
 * CreateFileA. It reports what it found in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) int __stdcall DuplicateHandle(void *hSourceProcessHandle,
                                                    void *hSourceHandle,
                                                    void *hTargetProcessHandle,
                                                    void **lpTargetHandle,
                                                    unsigned long dwDesiredAccess,
                                                    int bInheritHandle, unsigned long dwOptions);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) unsigned long __stdcall GetFileSize(void *hFile,
                                                          unsigned long *lpFileSizeHigh);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) int __stdcall RemoveDirectoryA(const char *lpPathName);
__declspec(dllimport) unsigned int __stdcall _lwrite(long hFile, const char *lpBuffer,
                                                     unsigned int uBytes);
__declspec(dllimport) long __stdcall _lclose(long hFile);
__declspec(dllimport) unsigned long __stdcall SearchPathA(const char *lpPath,
                                                          const char *lpFileName,
                                                          const char *lpExtension,
                                                          unsigned long nBufferLength,
                                                          char *lpBuffer, char **lpFilePart);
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

__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName,
                                                     WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindClose(void *hFindFile);
__declspec(dllimport) int __stdcall FileTimeToLocalFileTime(const FILETIME *lpFileTime,
                                                            FILETIME *lpLocalFileTime);
__declspec(dllimport) int __stdcall FileTimeToDosDateTime(const FILETIME *lpFileTime,
                                                          unsigned short *lpFatDate,
                                                          unsigned short *lpFatTime);
__declspec(dllimport) long __stdcall OpenFile(const char *lpFileName, void *lpReOpenBuff,
                                              unsigned int uStyle);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 1UL
#define FILE_SHARE_WRITE 2UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FILE_FLAG_NO_BUFFERING 0x20000000UL
#define FILE_CURRENT 1UL
#define DUPLICATE_CLOSE_SOURCE 1UL
#define DUPLICATE_SAME_ACCESS 2UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define HFILE_ERROR (-1L)

#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define ERROR_ACCESS_DENIED 5UL
#define ERROR_INVALID_HANDLE 6UL
#define ERROR_NOT_SUPPORTED 50UL
#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_BUFFER_OVERFLOW 111UL

/* OpenFile's styles. */
#define OF_READ 0x0000U
#define OF_READWRITE 0x0002U
#define OF_PARSE 0x0100U
#define OF_DELETE 0x0200U
#define OF_CREATE 0x1000U
#define OF_EXIST 0x4000U
#define OF_REOPEN 0x8000U

/* A last error no call here sets, to see it kept. */
#define KEPT 0x1234UL

#define SEARCHED "C:\\W95T\\SP.TXT"
#define OF_FILE "C:\\W95T\\OF.DAT"
#define OF_NEW "C:\\W95T\\OFNEW.DAT"
#define NOBUF_FILE "C:\\W95T\\NOBUF.DAT"
#define DUP_FILE "C:\\W95T\\DUP.DAT"
#define DOC_FILE "C:\\W95T\\DOC.DAT"
#define FILE_FLAG_DELETE_ON_CLOSE 0x04000000UL

/* OpenFile's OFSTRUCT, as Windows lays it out. */
typedef struct
{
    unsigned char cBytes;
    unsigned char fFixedDisk;
    unsigned short nErrCode;
    unsigned short Reserved1;
    unsigned short Reserved2;
    char szPathName[128];
} OFSTRUCT;

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* A file made anew with these bytes, the last error put back to 0. */
static int made_with(const char *name, const char *bytes, unsigned long count)
{
    void *file;
    unsigned long written = 0;
    int right;

    CALL(file = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = WriteFile(file, bytes, count, &written, 0) && written == count);
    CALL(CloseHandle(file));
    SetLastError(0);
    return right;
}

static unsigned long attributes_of(const char *name)
{
    unsigned long attributes;

    CALL(attributes = GetFileAttributesA(name));
    return attributes;
}

static unsigned long size_of(long file)
{
    unsigned long size;

    CALL(size = GetFileSize((void *) file, 0));
    return size;
}

/*
 * Q70FIO sp: found in the current directory with a file part after its last
 * '\', an extension added only to a name without one and refused without its
 * dot, a short buffer answered with the size it needs and 111 and left alone,
 * a path given searched alone, and a name with a directory resolved where it
 * says, the program's directory (C:\, where APP.EXE is) before the current
 * one. Q70FIO system and windows: the system directory before the Windows
 * one, each made here and taken away again.
 */
static int check_search(void)
{
    char buffer[64];
    char *part = 0;
    unsigned long got;
    int right = made_with(SEARCHED, "abc", 3);

    CALL(right = SetCurrentDirectoryA("C:\\W95T") && right);
    CALL(got = SearchPathA(0, "SP.TXT", 0, sizeof(buffer), buffer, &part));
    right = right && got == 14 && app_text_equal(buffer, SEARCHED) && part == buffer + 8;
    CALL(got = SearchPathA(0, "SP", ".TXT", sizeof(buffer), buffer, &part));
    right = right && got == 14 && app_text_equal(buffer, SEARCHED);
    CALL(got = SearchPathA(0, "SP.TXT", ".DAT", sizeof(buffer), buffer, &part));
    right = right && got == 14 && app_text_equal(buffer, SEARCHED);
    SetLastError(KEPT);
    CALL(got = SearchPathA(0, "SP", "TXT", sizeof(buffer), buffer, &part));
    right = right && got == 0 && GetLastError() == ERROR_INVALID_PARAMETER;
    CALL(got = SearchPathA(0, "SP", 0, sizeof(buffer), buffer, &part));
    right = right && got == 0 && GetLastError() == ERROR_FILE_NOT_FOUND;
    app_fill(buffer, 'x', sizeof(buffer));
    part = 0;
    CALL(got = SearchPathA(0, "SP.TXT", 0, 5, buffer, &part));
    right = right && got == 15 && GetLastError() == ERROR_BUFFER_OVERFLOW && part == 0 &&
            app_all_bytes_are(buffer, 'x', sizeof(buffer));
    CALL(got = SearchPathA("C:\\W95T", "SP.TXT", 0, sizeof(buffer), buffer, &part));
    right = right && got == 14 && app_text_equal(buffer, SEARCHED);
    CALL(got = SearchPathA("C:\\", "SP.TXT", 0, sizeof(buffer), buffer, &part));
    right = right && got == 0 && GetLastError() == ERROR_FILE_NOT_FOUND;
    CALL(got = SearchPathA(0, ".\\SP.TXT", 0, sizeof(buffer), buffer, &part));
    right = right && got == 14 && app_text_equal(buffer, SEARCHED);
    right = right && made_with("C:\\ORDER.DAT", "p", 1) &&
            made_with("C:\\W95T\\ORDER.DAT", "c", 1);
    CALL(got = SearchPathA(0, "ORDER.DAT", 0, sizeof(buffer), buffer, &part));
    right = right && got == 12 && app_text_equal(buffer, "C:\\ORDER.DAT") && part == buffer + 3;
    CALL(right = DeleteFileA("C:\\ORDER.DAT") && DeleteFileA("C:\\W95T\\ORDER.DAT") && right);
    CALL(right = SetCurrentDirectoryA("C:\\") && DeleteFileA(SEARCHED) && right);

    CALL(right = CreateDirectoryA("C:\\WINDOWS", 0) && CreateDirectoryA("C:\\WINDOWS\\SYSTEM", 0) &&
                 right);
    right = right && made_with("C:\\WINDOWS\\BOTH.DAT", "w", 1) &&
            made_with("C:\\WINDOWS\\SYSTEM\\BOTH.DAT", "s", 1) &&
            made_with("C:\\WINDOWS\\WIN.DAT", "w", 1);
    CALL(got = SearchPathA(0, "BOTH.DAT", 0, sizeof(buffer), buffer, &part));
    right = right && got == 26 && app_text_equal(buffer, "C:\\WINDOWS\\SYSTEM\\BOTH.DAT") &&
            part == buffer + 18;
    CALL(got = SearchPathA(0, "WIN", ".DAT", sizeof(buffer), buffer, &part));
    right = right && got == 18 && app_text_equal(buffer, "C:\\WINDOWS\\WIN.DAT") &&
            part == buffer + 11;
    CALL(right = DeleteFileA("C:\\WINDOWS\\BOTH.DAT") &&
                 DeleteFileA("C:\\WINDOWS\\SYSTEM\\BOTH.DAT") && DeleteFileA("C:\\WINDOWS\\WIN.DAT") &&
                 RemoveDirectoryA("C:\\WINDOWS\\SYSTEM") && RemoveDirectoryA("C:\\WINDOWS") &&
                 right);
    SetLastError(0);
    return right;
}

/* The struct a success fills, the last error left at KEPT. */
static int of_filled(const OFSTRUCT *info, const char *path)
{
    return info->cBytes == 136 && info->fFixedDisk == 1 && info->nErrCode == 0 &&
           app_text_equal(info->szPathName, path) && GetLastError() == KEPT;
}

/*
 * Q75FIO2 ofr: Reserved1 and Reserved2 hold the file's write time as
 * FileTimeToDosDateTime gives it, local, the date in the first.
 */
static int of_stamped(const OFSTRUCT *info, const char *path)
{
    WIN32_FIND_DATAA found;
    FILETIME local;
    unsigned short date = 0xFFFF;
    unsigned short time = 0xFFFF;
    unsigned long kept = GetLastError();
    void *search;
    int right;

    CALL(search = FindFirstFileA(path, &found));
    right = search != INVALID_HANDLE_VALUE;
    if (right) {
        CALL(FindClose(search));
    }
    CALL(right = right && FileTimeToLocalFileTime(&found.ftLastWriteTime, &local) &&
                 FileTimeToDosDateTime(&local, &date, &time));
    SetLastError(kept);
    return right && info->Reserved1 == date && info->Reserved2 == time;
}

/* What a failure leaves in a struct that was zeroed: the error alone. */
static int of_refused(const OFSTRUCT *info, unsigned long error)
{
    return info->cBytes == 0 && info->fFixedDisk == 0 && info->nErrCode == error &&
           info->szPathName[0] == '\0' && GetLastError() == error;
}

/* OpenFile with a zeroed struct and the last error at KEPT. */
static long of_open(const char *name, OFSTRUCT *info, unsigned int style)
{
    long answer;

    app_fill(info, 0, sizeof(*info));
    SetLastError(KEPT);
    CALL(answer = OpenFile(name, info, style));
    return answer;
}

/*
 * Q70FIO of: the struct a success fills and the last error it keeps;
 * OF_EXIST, OF_PARSE (no disk, the case kept), OF_READ's handle refusing
 * writes, OF_CREATE writable and then emptying, OF_DELETE, OF_REOPEN from
 * the struct's path, a bare name found in the current directory, and a
 * failure leaving only nErrCode.
 */
static int check_openfile(void)
{
    OFSTRUCT info;
    long file;
    unsigned int got;
    int right = made_with(OF_FILE, "0123456789", 10);

    file = of_open(OF_FILE, &info, OF_EXIST);
    right = right && file != HFILE_ERROR && file != 0 && of_filled(&info, OF_FILE) &&
            of_stamped(&info, OF_FILE);
    file = of_open("C:\\W95T\\NONE.DAT", &info, OF_EXIST);
    right = right && file == HFILE_ERROR && of_refused(&info, ERROR_FILE_NOT_FOUND);
    file = of_open("C:\\W95T\\NODIR\\NONE.DAT", &info, OF_EXIST);
    right = right && file == HFILE_ERROR && of_refused(&info, ERROR_PATH_NOT_FOUND);
    CALL(right = SetCurrentDirectoryA("C:\\W95T") && right);
    file = of_open("of.dat", &info, OF_PARSE);
    right = right && file == 0 && of_filled(&info, "C:\\W95T\\of.dat");
    file = of_open("..\\x.dat", &info, OF_PARSE);
    right = right && file == 0 && of_filled(&info, "C:\\x.dat");
    file = of_open("OF.DAT", &info, OF_EXIST);
    right = right && file != HFILE_ERROR && of_filled(&info, OF_FILE);
    file = of_open(OF_FILE, &info, OF_READ);
    right = right && file != HFILE_ERROR && of_filled(&info, OF_FILE) &&
            of_stamped(&info, OF_FILE);
    if (file != HFILE_ERROR) {
        CALL(got = _lwrite(file, "zz", 2));
        right = right && got == (unsigned int) HFILE_ERROR && GetLastError() == ERROR_ACCESS_DENIED;
        CALL(_lclose(file));
    }
    file = of_open(OF_NEW, &info, OF_CREATE);
    right = right && file != HFILE_ERROR && of_filled(&info, OF_NEW);
    if (file != HFILE_ERROR) {
        CALL(got = _lwrite(file, "abc", 3));
        right = right && got == 3 && size_of(file) == 3;
        CALL(_lclose(file));
    }
    file = of_open(OF_NEW, &info, OF_CREATE | OF_READWRITE);
    right = right && file != HFILE_ERROR && of_filled(&info, OF_NEW);
    if (file != HFILE_ERROR) {
        right = right && size_of(file) == 0;
        CALL(_lclose(file));
    }
    file = of_open(OF_NEW, &info, OF_DELETE);
    right = right && file == 1 && of_filled(&info, OF_NEW) &&
            attributes_of(OF_NEW) == INVALID_FILE_ATTRIBUTES;
    file = of_open(OF_NEW, &info, OF_DELETE);
    right = right && file == HFILE_ERROR && of_refused(&info, ERROR_FILE_NOT_FOUND);
    file = of_open(OF_FILE, &info, OF_EXIST);
    SetLastError(KEPT);
    CALL(file = OpenFile("nothing.dat", &info, OF_REOPEN | OF_READ));
    right = right && file != HFILE_ERROR && of_filled(&info, OF_FILE);
    if (file != HFILE_ERROR) {
        CALL(_lclose(file));
    }
    CALL(right = SetCurrentDirectoryA("C:\\") && DeleteFileA(OF_FILE) && right);
    SetLastError(0);
    return right;
}

/*
 * Q70FIO nobuf3, nobuf512 and nobuf_read2: a file opened with
 * FILE_FLAG_NO_BUFFERING refuses a write that is not whole sectors, 5,
 * writing nothing, and takes one that is; a read of two bytes at 3 is not
 * refused. Q75FIO2 w512at100: whole sectors at a place that is not a
 * sector's start are refused too, the position kept.
 */
static int check_nobuffer(void)
{
    static char sector[512];
    char buffer[4];
    unsigned long done = 0xFFFFUL;
    void *file;
    int right;

    CALL(file = CreateFileA(NOBUF_FILE, GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_NO_BUFFERING, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    SetLastError(KEPT);
    CALL(right = !WriteFile(file, "abc", 3, &done, 0) && done == 0 &&
                 GetLastError() == ERROR_ACCESS_DENIED);
    right = right && size_of((long) file) == 0;
    CALL(right = WriteFile(file, sector, sizeof(sector), &done, 0) && done == sizeof(sector) &&
                 right);
    CALL(right = SetFilePointer(file, 100, 0, 0) == 100 && right);
    SetLastError(KEPT);
    CALL(right = !WriteFile(file, sector, sizeof(sector), &done, 0) && done == 0 &&
                 GetLastError() == ERROR_ACCESS_DENIED && right);
    CALL(right = SetFilePointer(file, 0, 0, FILE_CURRENT) == 100 && right);
    right = right && size_of((long) file) == 512;
    CALL(right = SetFilePointer(file, 3, 0, 0) == 3 && right);
    CALL(right = ReadFile(file, buffer, 2, &done, 0) && done == 2 && right);
    CALL(CloseHandle(file));
    CALL(right = DeleteFileA(NOBUF_FILE) && right);
    SetLastError(0);
    return right;
}

/*
 * Q70FIO dup_read, dup_read_w and dup_close_src: a duplicate asking only to
 * read is refused a write, 5, though its open may write, and the file keeps
 * its size, and so is a duplicate of it with the same access; one with the
 * same access that closes its source answers TRUE with error 0, and the
 * source is gone.
 */
static int check_narrowed(void)
{
    char buffer[4];
    unsigned long done = 0xFFFFUL;
    void *reader = 0;
    void *again = 0;
    void *copy = 0;
    void *file;
    int right = made_with(DUP_FILE, "0123456789", 10);

    CALL(file = CreateFileA(DUP_FILE, GENERIC_READ | GENERIC_WRITE,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = DuplicateHandle(GetCurrentProcess(), file, GetCurrentProcess(), &reader,
                                 GENERIC_READ, 0, 0) &&
                 right);
    SetLastError(KEPT);
    CALL(right = !WriteFile(reader, "zz", 2, &done, 0) && done == 0 &&
                 GetLastError() == ERROR_ACCESS_DENIED && right);
    right = right && size_of((long) reader) == 10;
    CALL(right = ReadFile(reader, buffer, 4, &done, 0) && done == 4 && right);
    CALL(right = DuplicateHandle(GetCurrentProcess(), reader, GetCurrentProcess(), &again, 0, 0,
                                 DUPLICATE_SAME_ACCESS) &&
                 right);
    SetLastError(KEPT);
    CALL(right = !WriteFile(again, "zz", 2, &done, 0) && GetLastError() == ERROR_ACCESS_DENIED &&
                 right);
    CALL(CloseHandle(again));
    CALL(CloseHandle(reader));
    SetLastError(KEPT);
    CALL(right = DuplicateHandle(GetCurrentProcess(), file, GetCurrentProcess(), &copy, 0, 0,
                                 DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE) &&
                 GetLastError() == 0 && right);
    SetLastError(KEPT);
    CALL(right = !CloseHandle(file) && GetLastError() == ERROR_INVALID_HANDLE && right);
    CALL(right = WriteFile(copy, "zz", 2, &done, 0) && done == 2 && right);
    CALL(CloseHandle(copy));
    CALL(right = DeleteFileA(DUP_FILE) && right);
    SetLastError(0);
    return right;
}

/*
 * Q70FIO ovread and ovwrite (plain_handle): an OVERLAPPED given to a handle
 * is refused, 87, with a count of 0 and nothing moved.
 */
static int check_overlapped(void)
{
    /* Internal, InternalHigh, Offset, OffsetHigh and hEvent. */
    unsigned long overlapped[5] = {0, 0, 5, 0, 0};
    unsigned long done = 0xFFFFUL;
    char buffer[4];
    void *file;
    int right = made_with(DUP_FILE, "0123456789", 10);

    CALL(file = CreateFileA(DUP_FILE, GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    SetLastError(KEPT);
    CALL(right = !ReadFile(file, buffer, 3, &done, overlapped) && done == 0 &&
                 GetLastError() == ERROR_INVALID_PARAMETER && right);
    done = 0xFFFFUL;
    SetLastError(KEPT);
    CALL(right = !WriteFile(file, "xy", 2, &done, overlapped) && done == 0 &&
                 GetLastError() == ERROR_INVALID_PARAMETER && right);
    right = right && size_of((long) file) == 10;
    CALL(CloseHandle(file));
    CALL(right = DeleteFileA(DUP_FILE) && right);
    SetLastError(0);
    return right;
}

/* The file opened with a handle given as its template: whether it opens, and the error left. */
static int with_template(unsigned long disposition, void *template_file, int opens,
                         unsigned long error)
{
    void *file;
    unsigned long left;

    SetLastError(KEPT);
    CALL(file = CreateFileA(DUP_FILE, GENERIC_READ, 0, 0, disposition, FILE_ATTRIBUTE_NORMAL,
                            template_file));
    left = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        CALL(CloseHandle(file));
    }

    return (file != INVALID_HANDLE_VALUE) == opens && left == error;
}

/* Q113KRN tpl: no template is 0, and INVALID_HANDLE_VALUE too; any other is refused. */
static int check_template(void)
{
    void *own = 0;
    int right = made_with(DUP_FILE, "0123456789", 10);

    right = with_template(OPEN_EXISTING, INVALID_HANDLE_VALUE, 1, KEPT) && right;
    right = with_template(OPEN_EXISTING, (void *) 0xFFFFFFFEUL, 0, ERROR_NOT_SUPPORTED) && right;
    CALL(own = CreateFileA(DUP_FILE, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, 0));
    right = with_template(OPEN_EXISTING, own, 0, ERROR_NOT_SUPPORTED) && right;
    CALL(right = CloseHandle(own) && right);
    CALL(right = DeleteFileA(DUP_FILE) && right);
    SetLastError(0);
    return right;
}

/* The file opened to read, with every other open allowed. */
static void *reader_of(const char *name)
{
    void *file;

    CALL(file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0));
    return file;
}

/*
 * Q70FIO doc and doc2: a file asked to be deleted on close goes when the
 * open that asked closes last, though another open came and went meanwhile
 * (Q70FIO's size read opened it); the asking open closing while another is
 * still open loses the delete, and the file stays after both.
 */
static int check_delete_on_close(void)
{
    unsigned long done = 0;
    void *asking;
    void *other;
    int right;

    CALL(asking = CreateFileA(DOC_FILE, GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, 0, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, 0));
    if (asking == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = WriteFile(asking, "abc", 3, &done, 0) && done == 3);
    other = reader_of(DOC_FILE);
    right = right && other != INVALID_HANDLE_VALUE;
    CALL(CloseHandle(other));
    right = right && attributes_of(DOC_FILE) != INVALID_FILE_ATTRIBUTES;
    CALL(CloseHandle(asking));
    right = right && attributes_of(DOC_FILE) == INVALID_FILE_ATTRIBUTES;

    CALL(asking = CreateFileA(DOC_FILE, GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, 0, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, 0));
    other = reader_of(DOC_FILE);
    right = right && asking != INVALID_HANDLE_VALUE && other != INVALID_HANDLE_VALUE;
    CALL(CloseHandle(asking));
    right = right && attributes_of(DOC_FILE) != INVALID_FILE_ATTRIBUTES;
    CALL(CloseHandle(other));
    right = right && attributes_of(DOC_FILE) != INVALID_FILE_ATTRIBUTES;
    CALL(right = DeleteFileA(DOC_FILE) && right);
    SetLastError(0);
    return right;
}

/*
 * A program may keep many files open at once (a game held 56 on one drive
 * before its first cursor, beside its modules, where the FAT server once
 * kept 64): a hundred made in a folder, all held together, then closed and
 * deleted.
 */
#define MANY_FILES 100

static void name_many(char *name, int i)
{
    name[9] = (char) ('0' + i / 100);
    name[10] = (char) ('0' + i / 10 % 10);
    name[11] = (char) ('0' + i % 10);
}

static int check_many_held(void)
{
    static void *held[MANY_FILES];
    char name[] = "C:\\MANY\\F000.TMP";
    int right;
    int i;

    CALL(right = CreateDirectoryA("C:\\MANY", 0) != 0);
    for (i = 0; i < MANY_FILES; i++) {
        name_many(name, i);
        CALL(held[i] = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL, 0));
        right = right && held[i] != INVALID_HANDLE_VALUE;
    }
    for (i = 0; i < MANY_FILES; i++) {
        name_many(name, i);
        if (held[i] != INVALID_HANDLE_VALUE) {
            CALL(CloseHandle(held[i]));
            CALL(DeleteFileA(name));
        }
    }
    CALL(right = RemoveDirectoryA("C:\\MANY") && right);
    SetLastError(0);
    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    SetLastError(0);
    if (check_search()) {
        checks |= APP_FS_OPENS_SEARCH;
    }
    if (check_openfile()) {
        checks |= APP_FS_OPENS_OPENFILE;
    }
    if (check_nobuffer()) {
        checks |= APP_FS_OPENS_NOBUFFER;
    }
    if (check_narrowed()) {
        checks |= APP_FS_OPENS_NARROWED;
    }
    if (check_overlapped()) {
        checks |= APP_FS_OPENS_OVERLAPPED;
    }
    if (check_template()) {
        checks |= APP_FS_OPENS_TEMPLATE;
    }
    if (check_delete_on_close()) {
        checks |= APP_FS_OPENS_DELETE;
    }
    if (check_many_held()) {
        checks |= APP_FS_OPENS_MANY;
    }
    if (stack_balanced) {
        checks |= APP_FS_OPENS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
