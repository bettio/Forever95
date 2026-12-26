/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * MSVFW32.DLL, ours: whether a video can be shown, at Windows 95's ordinals.
 * No codec is installed here, which ICInfo answers as Windows 95 does with
 * none (Q124USR). MCI's window for a video is not built, and says so
 * (ADR-251).
 */

#include "win32.h"

#include "dll_stub.h"

HWND __cdecl MCIWndCreateA(HWND hwndParent, HINSTANCE hInstance, DWORD dwStyle, const char *szFile);

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reason;
    (void) reserved;

    return TRUE;
}

BOOL WINAPI ICInfo(DWORD fccType, DWORD fccHandler, void *lpicinfo)
{
    (void) fccType;
    (void) fccHandler;
    (void) lpicinfo;

    return 0;
}

/* A cdecl call, as its headers have it: the caller takes its arguments back. */
HWND __cdecl MCIWndCreateA(HWND hwndParent, HINSTANCE hInstance, DWORD dwStyle, const char *szFile)
{
    static unsigned char said;

    (void) hwndParent;
    (void) hInstance;
    (void) dwStyle;
    (void) szFile;
    dll_stub_said("MSVFW32!MCIWndCreateA", &said);

    return 0;
}
