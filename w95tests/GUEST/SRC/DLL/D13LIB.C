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

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/* One source, built twice with /DD13LIB_A or /DD13LIB_B into two DLLs that
 * share the preferred base 0x10000000, so one must relocate. The export names
 * differ but keep the same length, so the two images have the same layout and
 * only the load base differs. d13_tag_ptr is a .data pointer and therefore a
 * base-relocation site: if a relocation is missed it reads the wrong tag. */

#ifdef D13LIB_A
#define D13_TAG "D13A"
#define D13_FN(name) D13A##name
#else
#define D13_TAG "D13B"
#define D13_FN(name) D13B##name
#endif

static HINSTANCE d13_instance;
static const char d13_tag[] = D13_TAG;
static const char *d13_tag_ptr = d13_tag;
static DWORD d13_global;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        d13_instance = instance;
    }
    return TRUE;
}

const char *WINAPI D13_FN(Tag)(void)
{
    return d13_tag_ptr;
}

DWORD *WINAPI D13_FN(Counter)(void)
{
    return &d13_global;
}

HINSTANCE WINAPI D13_FN(Base)(void)
{
    return d13_instance;
}
