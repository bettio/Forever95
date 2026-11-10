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

/*
 * Q62SVC's DLL: it registers a CS_GLOBALCLASS class of its own in
 * DLL_PROCESS_ATTACH, as COMCTL32 does, and never unregisters it, so that
 * Q62SVC can see what Windows 95 does with the class when the DLL is freed
 * and loaded again. It records what RegisterClassA answered; Q62SVC asks for
 * that through Q62DllState.
 *
 * It imports only KERNEL32, so it links as Q59DLL does; USER32's calls are
 * taken by name (USER32 is already loaded in any process that loads this).
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#define Q62DLL_CLASS "W95T_Q62G"
#define Q62DLL_ATOM 0
#define Q62DLL_ERROR 1
#define Q62DLL_PROC 2
#define Q62DLL_ATTACHES 3
#define Q62DLL_DETACHES 4

typedef ATOM(WINAPI *Q62DllRegister)(CONST WNDCLASSA *window_class);
typedef LRESULT(WINAPI *Q62DllDefault)(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static DWORD q62dll_atom;
static DWORD q62dll_error;
static DWORD q62dll_attaches;
static DWORD q62dll_detaches;
static Q62DllDefault q62dll_default;

/* Q62SVC never makes a window of the class; this is only its procedure. */
static LRESULT CALLBACK q62dll_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (q62dll_default == NULL) {
        return 0;
    }
    return q62dll_default(window, message, wparam, lparam);
}

static void q62dll_register(HINSTANCE instance)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    Q62DllRegister register_class = NULL;
    WNDCLASSA window_class;
    BYTE *bytes = (BYTE *) &window_class;
    DWORD index;

    if (user != NULL) {
        register_class = (Q62DllRegister) GetProcAddress(user, "RegisterClassA");
        q62dll_default = (Q62DllDefault) GetProcAddress(user, "DefWindowProcA");
    }
    for (index = 0; index < sizeof(window_class); index++) {
        bytes[index] = 0;
    }
    window_class.style = CS_GLOBALCLASS;
    window_class.lpfnWndProc = q62dll_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = Q62DLL_CLASS;
    SetLastError(0);
    q62dll_atom = register_class != NULL ? register_class(&window_class) : 0;
    q62dll_error = q62dll_atom != 0 ? 0 : GetLastError();
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        q62dll_attaches++;
        q62dll_register(instance);
    } else if (reason == DLL_PROCESS_DETACH) {
        q62dll_detaches++;
    }
    return TRUE;
}

DWORD WINAPI Q62DllState(DWORD which)
{
    switch (which) {
    case Q62DLL_ATOM:
        return q62dll_atom;
    case Q62DLL_ERROR:
        return q62dll_error;
    case Q62DLL_PROC:
        return (DWORD) q62dll_proc;
    case Q62DLL_ATTACHES:
        return q62dll_attaches;
    case Q62DLL_DETACHES:
        return q62dll_detaches;
    default:
        return 0xFFFFFFFF;
    }
}
