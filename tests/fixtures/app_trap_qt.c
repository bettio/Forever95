/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Calls into 16-bit code through a thunk's stub: THUNKLS's DllMain connected
 * its thunk, and ThunkConnect32 wrote the stub that leads to QT_Thunk, which
 * ends the program, as there is no 16-bit code to call (ADR-165).
 */

__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

typedef unsigned char *(__stdcall *ThunkDataProc)(void);
typedef void (*StubProc)(void);

#define QT_STUB_OFFSET 0x24

void mainCRTStartup(void)
{
    void *library = LoadLibraryA("THUNKLS.DLL");
    ThunkDataProc thunk_data = (ThunkDataProc) GetProcAddress(library, "ThunkData");

    if (library != 0 && thunk_data != 0) {
        ((StubProc) (thunk_data() + QT_STUB_OFFSET))();
    }
    ExitProcess(1);
}
