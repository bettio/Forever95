/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * One named mapping shared by two processes, both of them this program. The
 * first finds no mapping by the name, makes one, writes its word and where
 * its view is, and parks; the second opens the name, maps it, finds both,
 * and writes its own word and where its view is, and parks; the first,
 * resumed, finds those. Each sees the other's words at its own address, and
 * reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateFileMappingA(void *hFile, void *lpAttributes,
                                                         unsigned long flProtect,
                                                         unsigned long dwMaximumSizeHigh,
                                                         unsigned long dwMaximumSizeLow,
                                                         const char *lpName);
__declspec(dllimport) void *__stdcall OpenFileMappingA(unsigned long dwDesiredAccess,
                                                       int bInheritHandle, const char *lpName);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *hFileMappingObject,
                                                    unsigned long dwDesiredAccess,
                                                    unsigned long dwFileOffsetHigh,
                                                    unsigned long dwFileOffsetLow,
                                                    unsigned long dwNumberOfBytesToMap);
__declspec(dllimport) int __stdcall UnmapViewOfFile(const void *lpBaseAddress);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_ALL_ACCESS 0x000F001FUL
#define FIRST_WORD 0xA11CE000UL
#define SECOND_WORD 0x0B0B0B0BUL

/* The private call that parks the thread until the controller resumes it. */
#define CONTROLLER_YIELD 0xF004UL

static void park(void)
{
    unsigned long id = CONTROLLER_YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *mapping = OpenFileMappingA(FILE_MAP_ALL_ACCESS, 0, "W95T_SHARE");
    int second = mapping != 0;
    volatile unsigned long *words;

    if (!second) {
        mapping =
            CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 4096, "W95T_SHARE");
    }
    words = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    if (mapping != 0 && words != 0) {
        checks |= APP_MAPSHARE_MAPPED;
    }

    if (words != 0 && !second) {
        words[0] = FIRST_WORD;
        words[2] = (unsigned long) words;
        park();
        if (words[1] == SECOND_WORD) {
            checks |= APP_MAPSHARE_SEEN;
        }
        if (words[3] == (unsigned long) words) {
            checks |= APP_MAPSHARE_SAME_PLACE;
        }
    } else if (words != 0) {
        if (words[0] == FIRST_WORD) {
            checks |= APP_MAPSHARE_SEEN;
        }
        if (words[2] == (unsigned long) words) {
            checks |= APP_MAPSHARE_SAME_PLACE;
        }
        words[1] = SECOND_WORD;
        words[3] = (unsigned long) words;
        park();
    }

    if (words != 0 && UnmapViewOfFile((void *) words) && CloseHandle(mapping)) {
        checks |= APP_MAPSHARE_RELEASED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
