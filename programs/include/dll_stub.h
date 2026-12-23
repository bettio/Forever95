/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _DLL_STUB_H_
#define _DLL_STUB_H_

/*
 * What a stub in one of our own ring-3 system DLLs does before it answers its
 * failure (ADR-251): it says so once per process, through the private call
 * 0xF024, which logs `DLL_STUB: DLL!name`. The flag is the DLL's own, in its
 * data, which each process has a copy of.
 */

#define DLL_STUB_CALL 0xF024UL

static inline void dll_stub_said(const char *dll_and_name, unsigned char *said)
{
    unsigned long id = DLL_STUB_CALL;

    if (*said) {
        return;
    }
    *said = 1;
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(dll_and_name) : : "edx", "memory");
}

/* A stub's parameters by their count of DWORDs, so its decorated name is right. */
#define DLL_STUB_PARAMETERS_0 void
#define DLL_STUB_PARAMETERS_1 DWORD a1
#define DLL_STUB_PARAMETERS_2 DWORD a1, DWORD a2
#define DLL_STUB_PARAMETERS_3 DWORD a1, DWORD a2, DWORD a3
#define DLL_STUB_PARAMETERS_4 DWORD a1, DWORD a2, DWORD a3, DWORD a4
#define DLL_STUB_PARAMETERS_5 DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5
#define DLL_STUB_PARAMETERS_6 DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6
#define DLL_STUB_PARAMETERS_7 DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7
#define DLL_STUB_PARAMETERS_8                                                                      \
    DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8
#define DLL_STUB_PARAMETERS_9                                                                      \
    DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8, DWORD a9
#define DLL_STUB_PARAMETERS_10                                                                     \
    DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8, DWORD a9,      \
        DWORD a10

#endif /* _DLL_STUB_H_ */
