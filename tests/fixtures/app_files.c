/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The files program: with no file system, opening anything is not found and
 * creating anything is refused, as Notepad's Open and Save meet them. The
 * 16-bit names still reach the handles that exist: _lwrite on the standard
 * output writes "FILES-LWRITE". It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall CreateFileA(const char *lpFileName,
                                                         unsigned long dwDesiredAccess,
                                                         unsigned long dwShareMode,
                                                         void *lpSecurityAttributes,
                                                         unsigned long dwCreationDisposition,
                                                         unsigned long dwFlagsAndAttributes,
                                                         unsigned long hTemplateFile);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall FindFirstFileA(const char *lpFileName,
                                                            void *lpFindFileData);
__declspec(dllimport) int __stdcall FindClose(unsigned long hFindFile);
__declspec(dllimport) long __stdcall _lopen(const char *lpPathName, int iReadWrite);
__declspec(dllimport) long __stdcall _lcreat(const char *lpPathName, int iAttribute);
__declspec(dllimport) unsigned int __stdcall _lread(long hFile, void *lpBuffer, unsigned int uBytes);
__declspec(dllimport) unsigned int __stdcall _lwrite(long hFile, const char *lpBuffer,
                                                     unsigned int uBytes);
__declspec(dllimport) long __stdcall _llseek(long hFile, long lOffset, int iOrigin);
__declspec(dllimport) long __stdcall _lclose(long hFile);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE 0xFFFFFFFFUL
#define HFILE_ERROR (-1L)
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define OPEN_ALWAYS 4UL
#define TRUNCATE_EXISTING 5UL
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_ACCESS_DENIED 5UL
#define ERROR_INVALID_HANDLE 6UL
#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_INVALID_FUNCTION 1UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The answer was the failure and the error the one expected. */
static int failed_with(int failed, unsigned long error)
{
    unsigned long got = GetLastError();

    SetLastError(0);
    return failed && got == error;
}

static int check_open(void)
{
    unsigned long handle[3];

    CALL(handle[0] = CreateFileA("C:\\README.TXT", GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0));
    int existing = failed_with(handle[0] == INVALID_HANDLE_VALUE, ERROR_FILE_NOT_FOUND);
    CALL(handle[1] = CreateFileA("C:\\README.TXT", GENERIC_WRITE, 0, 0, TRUNCATE_EXISTING, 0, 0));
    int truncating = failed_with(handle[1] == INVALID_HANDLE_VALUE, ERROR_FILE_NOT_FOUND);
    CALL(handle[2] = CreateFileA(0, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0));

    return existing && truncating &&
           failed_with(handle[2] == INVALID_HANDLE_VALUE, ERROR_INVALID_PARAMETER);
}

static int check_create(void)
{
    static const unsigned long ways[] = {CREATE_NEW, CREATE_ALWAYS, OPEN_ALWAYS};
    unsigned long handle;
    int refused = 1;
    unsigned int index;

    for (index = 0; index < sizeof(ways) / sizeof(ways[0]); index++) {
        CALL(handle = CreateFileA("C:\\NEW.TXT", GENERIC_WRITE, 0, 0, ways[index], 0, 0));
        refused = refused && failed_with(handle == INVALID_HANDLE_VALUE, ERROR_ACCESS_DENIED);
    }
    return refused;
}

static int check_names(void)
{
    char find_data[320];
    int deleted;
    unsigned long found;
    int closed;
    long opened;
    long created;

    CALL(deleted = DeleteFileA("C:\\README.TXT"));
    int delete_refused = failed_with(!deleted, ERROR_FILE_NOT_FOUND);
    CALL(found = FindFirstFileA("C:\\*.TXT", find_data));
    int nothing_found = failed_with(found == INVALID_HANDLE_VALUE, ERROR_FILE_NOT_FOUND);
    CALL(closed = FindClose(0x1234));
    int nothing_closed = failed_with(!closed, ERROR_INVALID_HANDLE);
    CALL(opened = _lopen("C:\\README.TXT", 0));
    int open_refused = failed_with(opened == HFILE_ERROR, ERROR_FILE_NOT_FOUND);
    CALL(created = _lcreat("C:\\NEW.TXT", 0));

    return delete_refused && nothing_found && nothing_closed && open_refused &&
           failed_with(created == HFILE_ERROR, ERROR_ACCESS_DENIED);
}

static int check_handles(void)
{
    long output = (long) GetStdHandle(STD_OUTPUT_HANDLE);
    char buffer[4];
    unsigned int count[3];
    long moved;
    long closed;

    CALL(count[0] = _lwrite(output, "FILES-LWRITE\r\n", 14));
    CALL(count[1] = _lread(output, buffer, sizeof(buffer)));
    int read_refused = failed_with(count[1] == (unsigned int) HFILE_ERROR, ERROR_ACCESS_DENIED);
    CALL(count[2] = _lread(0x1234, buffer, sizeof(buffer)));
    int bad_read = failed_with(count[2] == (unsigned int) HFILE_ERROR, ERROR_INVALID_HANDLE);
    CALL(moved = _llseek(output, 0, 0));
    int no_seek = failed_with(moved == HFILE_ERROR, ERROR_INVALID_FUNCTION);
    CALL(closed = _lclose(0x1234));

    return count[0] == 14 && read_refused && bad_read && no_seek &&
           failed_with(closed == HFILE_ERROR, ERROR_INVALID_HANDLE);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    SetLastError(0);

    if (check_open()) {
        checks |= APP_FILES_OPEN;
    }
    if (check_create()) {
        checks |= APP_FILES_CREATE;
    }
    if (check_names()) {
        checks |= APP_FILES_NAMES;
    }
    if (check_handles()) {
        checks |= APP_FILES_HANDLES;
    }
    if (stack_balanced) {
        checks |= APP_FILES_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
