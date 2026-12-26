/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The shell init starts in its restart tests (ADR-184), over a FAT server
 * that a request naming C:\DIE ends. It writes C:\KEEP.TXT, flushes it to the
 * RAM disk and keeps it open: its first open, which a new server's first
 * open is named as. It ends the server, waits until init has it running and
 * C: mounted again, then finds the file there with its bytes, its old handle
 * answering not ready, and a new open of it untouched by that handle's
 * close, which tells the new server nothing. An INI file written before the
 * end and never flushed is not there, the profile cache that held it let go
 * with the server it was read from (ADR-191). With /limit it ends the server
 * four times instead, and after the fourth nothing serves C: again. It ends
 * with exit code 0 when all held, or the checks that did not.
 */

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
__declspec(dllimport) int __stdcall FlushFileBuffers(void *hFile);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) unsigned long __stdcall GetPrivateProfileStringA(const char *, const char *,
                                                                       const char *, char *,
                                                                       unsigned long,
                                                                       const char *);
__declspec(dllimport) int __stdcall WritePrivateProfileStringA(const char *, const char *,
                                                               const char *, const char *);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x1UL
#define FILE_SHARE_WRITE 0x2UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FILE_BEGIN 0UL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define ERROR_NOT_READY 21UL

#define FAIL_WRITTEN 0x01UL
#define FAIL_ENDED 0x02UL
#define FAIL_BACK 0x04UL
#define FAIL_KEPT 0x08UL
#define FAIL_OLD_HANDLE 0x10UL
#define FAIL_OLD_CLOSE 0x20UL
#define FAIL_LIMIT 0x40UL
#define FAIL_STALE 0x80UL

#define STALE_NAME "C:\\STALE.INI"

#define KEPT_NAME "C:\\KEEP.TXT"
#define KEPT_TEXT "kept"
#define KEPT_LENGTH 4UL

/* How long init may take to have C: back: 5 s, in steps of 50 ms. */
#define BACK_TRIES 100
#define TRY_MS 50UL
/* How long C: is watched for staying away: 2 s. */
#define AWAY_TRIES 40

/*
 * Whether a server answers for C:'s files: the hand images' disk holds
 * README.TXT. Without one, a drive whose server ended is not ready until it
 * goes, and then is nobody's.
 */
static int served(void)
{
    return GetFileAttributesA("C:\\README.TXT") != INVALID_FILE_ATTRIBUTES;
}

/* A request naming C:\DIE ends the server, which never answers it. */
static int end_server(void)
{
    SetLastError(0);
    GetFileAttributesA("C:\\DIE");

    return GetLastError() == ERROR_NOT_READY;
}

/* Until C: is served again, or the time runs out. */
static int back(void)
{
    for (int tries = 0; tries < BACK_TRIES; tries++) {
        if (served()) {
            return 1;
        }
        Sleep(TRY_MS);
    }

    return 0;
}

static int reads_kept(void *file)
{
    char bytes[8];
    unsigned long done = 0;

    SetFilePointer(file, 0, 0, FILE_BEGIN);

    return ReadFile(file, bytes, sizeof(bytes), &done, 0) && done == KEPT_LENGTH &&
           bytes[0] == 'k' && bytes[1] == 'e' && bytes[2] == 'p' && bytes[3] == 't';
}

static unsigned long restart_once(void)
{
    unsigned long failures = 0;
    unsigned long done = 0;
    char byte;
    void *old = CreateFileA(KEPT_NAME, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, 0,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);

    if (old == INVALID_HANDLE_VALUE || !WriteFile(old, KEPT_TEXT, KEPT_LENGTH, &done, 0) ||
        done != KEPT_LENGTH || !FlushFileBuffers(old) ||
        !WritePrivateProfileStringA("s", "k", "good", STALE_NAME)) {
        return FAIL_WRITTEN;
    }
    (void) WritePrivateProfileStringA(0, 0, 0, STALE_NAME);
    if (!WritePrivateProfileStringA("s", "k", "lost", STALE_NAME)) {
        return FAIL_WRITTEN;
    }
    if (!end_server()) {
        failures |= FAIL_ENDED;
    }
    if (!back()) {
        return failures | FAIL_BACK;
    }
    if (GetFileAttributesA(KEPT_NAME) != FILE_ATTRIBUTE_ARCHIVE) {
        failures |= FAIL_KEPT;
    }
    {
        /* The first write was flushed; the second was only in the cache. */
        char value[8];

        if (GetPrivateProfileStringA("s", "k", "none", value, sizeof(value), STALE_NAME) != 4 ||
            value[0] != 'g') {
            failures |= FAIL_STALE;
        }
    }
    SetLastError(0);
    if (ReadFile(old, &byte, 1, &done, 0) || GetLastError() != ERROR_NOT_READY) {
        failures |= FAIL_OLD_HANDLE;
    }

    void *fresh = CreateFileA(KEPT_NAME, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);

    if (fresh == INVALID_HANDLE_VALUE || !reads_kept(fresh)) {
        return failures | FAIL_KEPT;
    }
    if (!CloseHandle(old) || !reads_kept(fresh)) {
        failures |= FAIL_OLD_CLOSE;
    }
    CloseHandle(fresh);

    return failures;
}

/* Three ends started again, and the fourth not. */
static unsigned long restart_limit(void)
{
    for (int round = 0; round < 3; round++) {
        if (!end_server() || !back()) {
            return FAIL_BACK;
        }
    }
    if (!end_server()) {
        return FAIL_ENDED;
    }
    for (int tries = 0; tries < AWAY_TRIES; tries++) {
        if (served()) {
            return FAIL_LIMIT;
        }
        Sleep(TRY_MS);
    }

    return 0;
}

static int limit_asked(void)
{
    const char *line = GetCommandLineA();
    unsigned long length = 0;

    while (line[length] != '\0') {
        length++;
    }

    return length >= 6 && line[length - 6] == '/' && line[length - 5] == 'l';
}

void mainCRTStartup(void)
{
    ExitProcess(limit_asked() ? restart_limit() : restart_once());
}
