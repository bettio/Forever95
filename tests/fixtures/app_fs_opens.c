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
 * tests, makes, deletes and names them with OpenFile. It reports what it
 * found in its exit status (ADR-029).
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
__declspec(dllimport) long __stdcall OpenFile(const char *lpFileName, void *lpReOpenBuff,
                                              unsigned int uStyle);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define HFILE_ERROR (-1L)

#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define ERROR_ACCESS_DENIED 5UL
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
 * says. Q70FIO system and windows: the system directory before the Windows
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
    right = right && file != HFILE_ERROR && file != 0 && of_filled(&info, OF_FILE);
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
    right = right && file != HFILE_ERROR && of_filled(&info, OF_FILE);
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
    if (stack_balanced) {
        checks |= APP_FS_OPENS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
