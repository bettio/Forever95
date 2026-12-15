/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The generic thunks (ADR-297), on W16THK32.DLL: LoadLibraryEx32W loads it
 * into the host's process, and GetProcAddress32W finds its two calls by name
 * and answers 0 for a name it lacks. CallProc32W takes its arguments in the
 * Pascal order, its mask's bit 0 the last, and calls stdcall; _CallProcEx32W,
 * cdecl, its mask's bit 0 the first, calls either way; GetVDMPointer32W makes
 * a far pointer flat. The DLL writes through each pointer into the program's
 * buffer, and answers a number that shows the arguments' order.
 * FreeLibrary32W frees it.
 */
#include "kit.h"

const char w16_name[] = "W16THUNK";

#define CPEX_DEST_STDCALL 0x00000000L
#define CPEX_DEST_CDECL 0x80000000L

DWORD WINAPI LoadLibraryEx32W(LPCSTR name, DWORD file, DWORD flags);
BOOL WINAPI FreeLibrary32W(DWORD module);
DWORD WINAPI GetProcAddress32W(DWORD module, LPCSTR name);
DWORD WINAPI GetVDMPointer32W(LPVOID address, UINT mode);
/* CallProc32W with three arguments: it drops them and its own three. */
DWORD WINAPI CallProc32W(DWORD first, DWORD second, DWORD third, DWORD proc, DWORD convert,
                         DWORD count);
/* _CallProcEx32W, named so that Watcom's cdecl prefix makes KERNEL's name. */
DWORD FAR __cdecl CALLPROCEX32W(DWORD count, DWORD convert, DWORD proc, ...);

static BYTE buffer[4];

/* The two bytes the DLL wrote, as one number, and the buffer cleared for the next call. */
static WORD written(void)
{
    WORD both = (WORD) ((buffer[0] << 8) | buffer[1]);

    buffer[0] = 0;
    buffer[1] = 0;
    return both;
}

int w16_main(void)
{
    BYTE FAR *far_buffer = (BYTE FAR *) buffer;
    DWORD module = LoadLibraryEx32W("W16THK32.DLL", 0, 0);
    DWORD std_proc = GetProcAddress32W(module, "ThunkStd");
    DWORD c_proc = GetProcAddress32W(module, "ThunkC");
    DWORD missing = GetProcAddress32W(module, "NoSuchCall");
    DWORD answer;

    w16_line("load");
    w16_dec("loaded", module != 0);
    w16_dec("found", std_proc != 0 && c_proc != 0);
    w16_dec("missing", missing == 0);
    w16_flush();
    if (std_proc == 0 || c_proc == 0) {
        return 1;
    }
    answer = CallProc32W(3, 4, (DWORD) far_buffer, std_proc, 1, 3);
    w16_line("calls");
    w16_dec("std", answer);
    w16_hex("std_wrote", written(), 4);
    answer = CALLPROCEX32W(3 | CPEX_DEST_STDCALL, 4, std_proc, (DWORD) 5, (DWORD) 6, far_buffer);
    w16_dec("ex_std", answer);
    w16_hex("ex_std_wrote", written(), 4);
    answer = CALLPROCEX32W(3 | CPEX_DEST_CDECL, 0, c_proc, (DWORD) 7, (DWORD) 8,
                           GetVDMPointer32W(far_buffer, 1));
    w16_dec("ex_c", answer);
    w16_hex("ex_c_wrote", written(), 4);
    w16_flush();
    w16_line("free");
    w16_dec("freed", FreeLibrary32W(module));
    w16_flush();

    return 27;
}
