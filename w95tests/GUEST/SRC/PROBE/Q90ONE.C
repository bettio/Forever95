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
 * A program that imports Q90D01, whose name in the import table Q90LOAD2
 * rewrites in a copy of this program: as a path, or as a DLL no directory
 * holds. It writes the path of the copy it was given into the shared block
 * Q90SHARE and exits with 0x91. It prints nothing.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/* Q90LOAD2.C's block, word for word. */
typedef struct Q90Share
{
    DWORD done;
    DWORD seq;
    DWORD answer;
    DWORD error;
    DWORD length;
    DWORD sum;
    DWORD count;
    DWORD nest_done;
    DWORD nest_answer;
    DWORD nest_error;
    DWORD nest_length;
    DWORD loaded;
    DWORD distinct;
    BYTE order[64];
    char tail[16];
    char path[MAX_PATH];
    char directory[MAX_PATH];
    char command[600];
} Q90Share;

__declspec(dllimport) HINSTANCE WINAPI Q90D01(void);

void w95t_entry(void)
{
    HANDLE mapping = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, "Q90SHARE");
    Q90Share *share = NULL;
    HINSTANCE dll = Q90D01();

    if (mapping != NULL) {
        share = (Q90Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
    if (share != NULL) {
        share->length = GetModuleFileNameA(dll, share->path, MAX_PATH);
        share->done = 1;
        UnmapViewOfFile(share);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    ExitProcess(0x91);
}
