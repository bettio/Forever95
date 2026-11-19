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
 * Q90LOAD2's DLLs. This one object makes twenty of them, Q90D01.DLL to
 * Q90D20.DLL: each one's .DEF exports only the function of its own number,
 * which answers the handle the DLL was given, so whoever loaded it can ask
 * GetModuleFileNameA which file that was.
 *
 * DllMain writes each attach and each detach into the shared block Q90SHARE,
 * as the number its file's name carries (Q90Dnn.DLL is nn, any other name 0),
 * with 0x80 added for a detach. The DLL whose number the environment variable
 * Q90NEST names ("NN:<file>") loads <file> with LoadLibraryA while it
 * attaches, writes what that answered (the path in the block's directory
 * field, which the programs leave alone), and frees it while it detaches.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#define Q90DLL_SENTINEL 0xDEADUL
#define Q90DLL_DETACH 0x80
#define Q90DLL_EVENTS 64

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
    BYTE order[Q90DLL_EVENTS];
    char tail[16];
    char path[MAX_PATH];
    char directory[MAX_PATH];
    char command[600];
} Q90Share;

static HINSTANCE q90dll_self;
static HMODULE q90dll_nested;

static char q90dll_upper(char value)
{
    return value >= 'a' && value <= 'z' ? (char) (value - 'a' + 'A') : value;
}

/* The number in the file's name: Q90Dnn.DLL gives nn, any other name 0. */
static DWORD q90dll_number(HINSTANCE instance)
{
    char path[MAX_PATH];
    DWORD length = GetModuleFileNameA(instance, path, MAX_PATH);
    DWORD start = 0;
    DWORD index;

    if (length == 0 || length >= MAX_PATH) {
        return 0;
    }
    for (index = 0; index < length; index++) {
        if (path[index] == '\\') {
            start = index + 1;
        }
    }
    if (length - start != 10 || q90dll_upper(path[start]) != 'Q' || path[start + 1] != '9' ||
        path[start + 2] != '0' || q90dll_upper(path[start + 3]) != 'D' ||
        path[start + 4] < '0' || path[start + 4] > '9' || path[start + 5] < '0' ||
        path[start + 5] > '9' || path[start + 6] != '.') {
        return 0;
    }
    return (DWORD) ((path[start + 4] - '0') * 10 + (path[start + 5] - '0'));
}

/* The DLL named by Q90NEST when it names this one, loaded while it attaches. */
static void q90dll_nest(Q90Share *share, DWORD number)
{
    char value[MAX_PATH + 8];
    DWORD got = GetEnvironmentVariableA("Q90NEST", value, sizeof(value));
    DWORD wanted;

    if (got < 4 || got >= sizeof(value) || value[2] != ':' || value[0] < '0' || value[0] > '9' ||
        value[1] < '0' || value[1] > '9') {
        return;
    }
    wanted = (DWORD) ((value[0] - '0') * 10 + (value[1] - '0'));
    if (wanted != number || number == 0) {
        return;
    }
    SetLastError(Q90DLL_SENTINEL);
    q90dll_nested = LoadLibraryA(value + 3);
    share->nest_error = GetLastError();
    share->nest_answer = q90dll_nested != NULL;
    share->directory[0] = '\0';
    share->nest_length = 0;
    if (q90dll_nested != NULL) {
        share->nest_length = GetModuleFileNameA(q90dll_nested, share->directory, MAX_PATH);
    }
    share->nest_done = 1;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    HANDLE mapping;
    Q90Share *share = NULL;
    DWORD number;

    (void) reserved;
    if (reason != DLL_PROCESS_ATTACH && reason != DLL_PROCESS_DETACH) {
        return TRUE;
    }
    if (reason == DLL_PROCESS_ATTACH) {
        q90dll_self = instance;
    }
    number = q90dll_number(instance);
    mapping = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, "Q90SHARE");
    if (mapping != NULL) {
        share = (Q90Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
    if (share != NULL && share->count < Q90DLL_EVENTS) {
        share->order[share->count] =
            (BYTE) (number | (reason == DLL_PROCESS_DETACH ? Q90DLL_DETACH : 0));
        share->count++;
    }
    if (reason == DLL_PROCESS_ATTACH && share != NULL) {
        q90dll_nest(share, number);
    }
    if (reason == DLL_PROCESS_DETACH && q90dll_nested != NULL) {
        FreeLibrary(q90dll_nested);
        q90dll_nested = NULL;
    }
    if (share != NULL) {
        UnmapViewOfFile(share);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    return TRUE;
}

/* One function a DLL: its .DEF exports only its own. */
#define Q90DLL_EXPORT(name)                                                                       \
    HINSTANCE WINAPI name(void)                                                                   \
    {                                                                                             \
        return q90dll_self;                                                                       \
    }

Q90DLL_EXPORT(Q90D01)
Q90DLL_EXPORT(Q90D02)
Q90DLL_EXPORT(Q90D03)
Q90DLL_EXPORT(Q90D04)
Q90DLL_EXPORT(Q90D05)
Q90DLL_EXPORT(Q90D06)
Q90DLL_EXPORT(Q90D07)
Q90DLL_EXPORT(Q90D08)
Q90DLL_EXPORT(Q90D09)
Q90DLL_EXPORT(Q90D10)
Q90DLL_EXPORT(Q90D11)
Q90DLL_EXPORT(Q90D12)
Q90DLL_EXPORT(Q90D13)
Q90DLL_EXPORT(Q90D14)
Q90DLL_EXPORT(Q90D15)
Q90DLL_EXPORT(Q90D16)
Q90DLL_EXPORT(Q90D17)
Q90DLL_EXPORT(Q90D18)
Q90DLL_EXPORT(Q90D19)
Q90DLL_EXPORT(Q90D20)
