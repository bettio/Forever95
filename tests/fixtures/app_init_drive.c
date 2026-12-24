/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The shell init starts in its mount tests (ADR-183): it reads the start of
 * C:\README.TXT, which the hand images' disk holds, and ends with exit code 0
 * when it read something, or with the error it met, which init then says. With
 * SECOND_CD it reads a disc in the second CD-ROM drive, E:, instead.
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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x1UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
/* A file with nothing in it. */
#define ERROR_HANDLE_EOF 38UL

#ifdef SECOND_CD
#define DRIVE_FILE "E:\\OTHER.TXT"
#else
#define DRIVE_FILE "C:\\README.TXT"
#endif

void mainCRTStartup(void)
{
    char bytes[16];
    unsigned long done = 0;
    void *file = CreateFileA(DRIVE_FILE, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, 0);

    if (file == INVALID_HANDLE_VALUE) {
        ExitProcess(GetLastError());
    }
    if (!ReadFile(file, bytes, sizeof(bytes), &done, 0)) {
        ExitProcess(GetLastError());
    }
    CloseHandle(file);
    ExitProcess(done != 0 ? 0 : ERROR_HANDLE_EOF);
}
