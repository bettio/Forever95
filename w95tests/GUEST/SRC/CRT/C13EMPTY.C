/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links a normal C runtime.
 */

/* M14: the historically realistic empty CRT program. The explicit return 0
 * makes the exit status deterministic. Built through the CL driver so the
 * binary is untouched Visual C++ 2.0 output. */
int main(void)
{
    return 0;
}
