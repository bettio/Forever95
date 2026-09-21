/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

#include "RAWTEST.H"

void w95t_entry(void)
{
    DWORD *committed;
    DWORD *reserved;
    MEMORY_BASIC_INFORMATION info;
    DWORD returned;

    rawtest_begin("M04VQRY");
    committed = (DWORD *) VirtualAlloc(NULL, 0x3000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    rawtest_check(committed != NULL, "commit");
    returned = (DWORD) VirtualQuery(committed, &info, sizeof(info));
    rawtest_check_u32(returned, sizeof(info), "query_size");
    rawtest_check_u32(info.State, MEM_COMMIT, "state_commit");
    rawtest_check_u32(info.Protect, PAGE_READWRITE, "protect_rw");
    rawtest_check(info.BaseAddress == (PVOID) committed, "base");
    VirtualFree(committed, 0, MEM_RELEASE);

    reserved = (DWORD *) VirtualAlloc(NULL, 0x10000, MEM_RESERVE, PAGE_NOACCESS);
    rawtest_check(reserved != NULL, "reserve");
    VirtualQuery(reserved, &info, sizeof(info));
    rawtest_check_u32(info.State, MEM_RESERVE, "state_reserve");
    VirtualFree(reserved, 0, MEM_RELEASE);
    rawtest_finish();
}
