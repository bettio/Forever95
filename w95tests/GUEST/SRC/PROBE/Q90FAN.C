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
 * A program Q90LOAD2 starts with eighteen DLLs to import, Q90D01 to Q90D18:
 * nineteen files in one start, and nineteen import descriptors in one image
 * with KERNEL32's. It writes how many of the eighteen answered a handle, how
 * many different ones, and the path of Q90D01 into the shared block Q90SHARE
 * (the DLLs write their own attaches and detaches there), and exits with
 * 0x90. It prints nothing.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#define Q90FAN_DLLS 18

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
__declspec(dllimport) HINSTANCE WINAPI Q90D02(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D03(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D04(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D05(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D06(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D07(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D08(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D09(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D10(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D11(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D12(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D13(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D14(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D15(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D16(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D17(void);
__declspec(dllimport) HINSTANCE WINAPI Q90D18(void);

void w95t_entry(void)
{
    HINSTANCE handles[Q90FAN_DLLS];
    HANDLE mapping = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, "Q90SHARE");
    Q90Share *share = NULL;
    DWORD loaded = 0;
    DWORD distinct = 0;
    DWORD index;
    DWORD other;

    handles[0] = Q90D01();
    handles[1] = Q90D02();
    handles[2] = Q90D03();
    handles[3] = Q90D04();
    handles[4] = Q90D05();
    handles[5] = Q90D06();
    handles[6] = Q90D07();
    handles[7] = Q90D08();
    handles[8] = Q90D09();
    handles[9] = Q90D10();
    handles[10] = Q90D11();
    handles[11] = Q90D12();
    handles[12] = Q90D13();
    handles[13] = Q90D14();
    handles[14] = Q90D15();
    handles[15] = Q90D16();
    handles[16] = Q90D17();
    handles[17] = Q90D18();
    for (index = 0; index < Q90FAN_DLLS; index++) {
        if (handles[index] == NULL) {
            continue;
        }
        loaded++;
        for (other = 0; other < index; other++) {
            if (handles[other] == handles[index]) {
                break;
            }
        }
        if (other == index) {
            distinct++;
        }
    }
    if (mapping != NULL) {
        share = (Q90Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
    if (share != NULL) {
        share->loaded = loaded;
        share->distinct = distinct;
        share->length = GetModuleFileNameA(handles[0], share->path, MAX_PATH);
        share->done = 1;
        UnmapViewOfFile(share);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    ExitProcess(0x90);
}
