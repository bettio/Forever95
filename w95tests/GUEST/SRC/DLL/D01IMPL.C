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

int WINAPI D01Add(int left, int right);

void w95t_entry(void)
{
    rawtest_begin("D01IMPL");
    rawtest_check_u32((DWORD) D01Add(40, 2), 42, "add");
    rawtest_check_u32((DWORD) D01Add(-1, 1), 0, "add_zero");
    rawtest_finish();
}
