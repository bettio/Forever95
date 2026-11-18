/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * A program Q73LOAD copies into a directory of its own and starts, with
 * copies of Q73DLL in the places Windows 95 may look for an imported DLL.
 * It imports Q73DLL, writes the path of the copy it was given into the
 * shared block Q73SHARE, and exits with 0x73. It prints nothing.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/* Q73LOAD.C's block, word for word. */
typedef struct Q73Share
{
    DWORD done;
    DWORD answer;
    DWORD error;
    DWORD length;
    char path[MAX_PATH + 4];
} Q73Share;

__declspec(dllimport) HINSTANCE WINAPI Q73DllSelf(void);

void w95t_entry(void)
{
    HANDLE mapping = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, "Q73SHARE");
    Q73Share *share = NULL;
    HINSTANCE dll = Q73DllSelf();

    if (mapping != NULL) {
        share = (Q73Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
    if (share != NULL) {
        share->length = GetModuleFileNameA(dll, share->path, MAX_PATH);
        share->done = 1;
        UnmapViewOfFile(share);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    ExitProcess(0x73);
}
