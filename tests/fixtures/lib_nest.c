/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows DLL, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Four DLLs from one source, for a load made inside a DllMain. NESTM.DLL
 * imports NESTN.DLL and then NESTP.DLL, and NESTN's DllMain loads NESTP
 * itself, before its turn has come. Each writes its letter when it attaches
 * and when it detaches, upper case when lpReserved is non-NULL, and NESTN
 * brackets its own load, so the program's output shows who was started inside
 * whom, and how often. A fourth, NESTF.DLL, frees itself from its own DllMain.
 */

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);

#define STD_OUTPUT_HANDLE ((unsigned long) -11)
#define DLL_PROCESS_DETACH 0
#define DLL_PROCESS_ATTACH 1

static void write_letter(char letter)
{
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), &letter, 1, &written, 0);
}

#if defined(NEST_M)

#define LETTER 'M'

__declspec(dllimport) int __stdcall NestN(void);
__declspec(dllimport) int __stdcall NestP(void);

int __stdcall NestM(void)
{
    return NestN() + NestP();
}

static int started(void *instance)
{
    (void) instance;

    return 1;
}

#elif defined(NEST_N)

#define LETTER 'N'

__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);

int __stdcall NestN(void)
{
    return 1;
}

static int started(void *instance)
{
    void *library;

    (void) instance;
    write_letter('(');
    library = LoadLibraryA("NESTP.DLL");
    write_letter(')');

    return library != 0;
}

#elif defined(NEST_P)

#define LETTER 'P'

int __stdcall NestP(void)
{
    return 1;
}

static int started(void *instance)
{
    (void) instance;

    return 1;
}

#else

#define LETTER 'F'

__declspec(dllimport) int __stdcall FreeLibrary(void *hLibModule);

int __stdcall NestF(void)
{
    return 1;
}

static int started(void *instance)
{
    int freed = FreeLibrary(instance);

    write_letter('.');

    return freed;
}

#endif

int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    if (reason != DLL_PROCESS_ATTACH && reason != DLL_PROCESS_DETACH) {
        return 1;
    }

    write_letter((char) (reserved != 0 ? LETTER : LETTER + ('a' - 'A')));

    return reason == DLL_PROCESS_ATTACH ? started(instance) : 1;
}
