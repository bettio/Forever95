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
 * none (Q124USR). So none is found, and a handle names none (PROVISIONAL: no
 * probe has called the others). MCI's window for a video is not built, and
 * says so (ADR-251).
 */

#include "win32.h"

#include "dll_stub.h"

typedef HANDLE HIC;

#define ICERR_BADHANDLE (-8)

/* Two cdecl calls, as their headers have them: the caller takes its arguments back. */
DWORD __cdecl ICCompress(HIC hic, DWORD dwFlags, void *lpbiOutput, void *lpData, void *lpbiInput,
                         void *lpBits, DWORD *lpckid, DWORD *lpdwFlags, LONG lFrameNum,
                         DWORD dwFrameSize, DWORD dwQuality, void *lpbiPrev, void *lpPrev);
DWORD __cdecl ICDecompress(HIC hic, DWORD dwFlags, void *lpbiFormat, void *lpData, void *lpbi,
                           void *lpBits);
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

HIC WINAPI ICLocate(DWORD fccType, DWORD fccHandler, void *lpbiIn, void *lpbiOut, WORD wFlags)
{
    (void) fccType;
    (void) fccHandler;
    (void) lpbiIn;
    (void) lpbiOut;
    (void) wFlags;

    return 0;
}

LONG WINAPI ICGetInfo(HIC hic, void *picinfo, DWORD cb)
{
    (void) hic;
    (void) picinfo;
    (void) cb;

    return 0;
}

LONG WINAPI ICSendMessage(HIC hic, UINT msg, DWORD dw1, DWORD dw2)
{
    (void) hic;
    (void) msg;
    (void) dw1;
    (void) dw2;

    return ICERR_BADHANDLE;
}

DWORD __cdecl ICCompress(HIC hic, DWORD dwFlags, void *lpbiOutput, void *lpData, void *lpbiInput,
                         void *lpBits, DWORD *lpckid, DWORD *lpdwFlags, LONG lFrameNum,
                         DWORD dwFrameSize, DWORD dwQuality, void *lpbiPrev, void *lpPrev)
{
    (void) hic;
    (void) dwFlags;
    (void) lpbiOutput;
    (void) lpData;
    (void) lpbiInput;
    (void) lpBits;
    (void) lpckid;
    (void) lpdwFlags;
    (void) lFrameNum;
    (void) dwFrameSize;
    (void) dwQuality;
    (void) lpbiPrev;
    (void) lpPrev;

    return (DWORD) ICERR_BADHANDLE;
}

DWORD __cdecl ICDecompress(HIC hic, DWORD dwFlags, void *lpbiFormat, void *lpData, void *lpbi,
                           void *lpBits)
{
    (void) hic;
    (void) dwFlags;
    (void) lpbiFormat;
    (void) lpData;
    (void) lpbi;
    (void) lpBits;

    return (DWORD) ICERR_BADHANDLE;
}

/* A cdecl call too. */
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
