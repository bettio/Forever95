/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 *
 * The shape matters as much as the behaviour. Each section the loader tests
 * care about has to exist and has to be distinguishable, which is why there
 * are markers in .text and .data and a deliberately large .bss.
 */

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

/* Initialized and writable, so it lands in .data with the raw size rounded
 * up past the virtual size, which is the case ADR-009 is about. */
unsigned char data_marker[32] = "FOREVER95-DATA-MARKER";

/* Uninitialized, so .bss carries a virtual size and no raw bytes at all and
 * the loader has to produce it out of nothing. */
unsigned char bss_marker[4096];

/* Grouped into .text so there are known bytes inside an executable section. */
__attribute__((used, section(".text$z"))) const unsigned char text_marker[32] =
    "FOREVER95-TEXT-MARKER";

#define STD_OUTPUT_HANDLE ((unsigned long) -11)

void mainCRTStartup(void)
{
    unsigned long written = 0;
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);

    bss_marker[0] = 1;
    WriteFile(out, data_marker, 21, &written, 0);
    ExitProcess(42);
}
