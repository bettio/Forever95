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

static int round_trip(DWORD value)
{
    SetLastError(value);
    return GetLastError() == value;
}

void w95t_entry(void)
{
    rawtest_begin("P12LERR");
    rawtest_check(round_trip(0), "zero");
    rawtest_check(round_trip(2), "two");
    rawtest_check(round_trip(0x12345678), "large");
    rawtest_check(round_trip(0xFFFFFFFF), "all_ones");
    rawtest_finish();
}
