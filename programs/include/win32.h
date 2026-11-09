/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _WIN32_H_
#define _WIN32_H_

/*
 * The part of the Windows 95 API our own programs call, declared here as
 * windows.h would, since they are built with no SDK. Every name is one
 * Windows 95 exports; each program's .def files list what it imports.
 */

typedef unsigned long DWORD;
typedef int BOOL;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef unsigned int UINT;
typedef long LONG;
typedef void *HANDLE;

#define WINAPI __stdcall
#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE) -1)

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x00000001UL
#define FILE_SHARE_WRITE 0x00000002UL
#define OPEN_EXISTING 3UL

__declspec(dllimport) HANDLE WINAPI CreateFileA(const char *lpFileName, DWORD dwDesiredAccess,
                                                DWORD dwShareMode, void *lpSecurityAttributes,
                                                DWORD dwCreationDisposition,
                                                DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE hObject);
__declspec(dllimport) void WINAPI ExitProcess(UINT uExitCode);

#endif /* _WIN32_H_ */
