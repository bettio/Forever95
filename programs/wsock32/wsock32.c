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
 * WSOCK32.DLL, our own, in ring 3 (ADR-673): Winsock 1.1 as Windows 95 has it
 * on a PC without TCP/IP, at Windows 95's ordinals. A program starts Winsock,
 * and learns that there is no network where it asks for a socket or a name.
 *
 * Here are the start and the end, the error, which is the thread's last one,
 * and the blocking hook. What was measured is probe Q113SOCK's; what it did
 * not ask is PROVISIONAL.
 */

#include "winsock.h"

#define VERSION_1_1 0x0101U
#define SOCKETS_MAX 32767U
#define DATAGRAM_MAX 65467U
#define ERROR_INVALID_HANDLE 6

__declspec(dllimport) LONG WINAPI InterlockedIncrement(LONG *lpAddend);
__declspec(dllimport) LONG WINAPI InterlockedDecrement(LONG *lpAddend);

static DWORD thread_slot = TLS_OUT_OF_INDEXES;
/* The WSAStartup calls no WSACleanup has undone yet, counted for the process, not a thread. */
static LONG starts;
static BOOL handle_made;

/* The hook looks for no message either (PROVISIONAL). */
static int WINAPI default_blocking_hook(void)
{
    return FALSE;
}

static void thread_forget(void)
{
    WinsockThread *thread = TlsGetValue(thread_slot);

    if (thread != 0) {
        TlsSetValue(thread_slot, 0);
        HeapFree(GetProcessHeap(), 0, thread);
    }
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reserved;

    if (reason == DLL_PROCESS_ATTACH) {
        thread_slot = TlsAlloc();
        return thread_slot != TLS_OUT_OF_INDEXES;
    }
    /* Nothing tells a DLL of a thread's end yet, so until then its memory stays (ADR-673). */
    if (reason == DLL_THREAD_DETACH) {
        thread_forget();
    } else if (reason == DLL_PROCESS_DETACH) {
        thread_forget();
        TlsFree(thread_slot);
    }

    return TRUE;
}

WinsockThread *winsock_thread(void)
{
    WinsockThread *thread = TlsGetValue(thread_slot);

    if (thread != 0) {
        return thread;
    }

    thread = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*thread));
    if (thread == 0) {
        SetLastError(WSAENOBUFS);
        return 0;
    }
    thread->blocking_hook = default_blocking_hook;
    TlsSetValue(thread_slot, thread);

    return thread;
}

WinsockThread *winsock_enter(void)
{
    WinsockThread *thread = winsock_thread();

    if (thread != 0 && starts == 0) {
        SetLastError(WSANOTINITIALISED);
        return 0;
    }

    return thread;
}

void winsock_handle_made(void)
{
    handle_made = TRUE;
}

/*
 * The first start takes any version from 1.1 on, a later one 1.1 alone; both
 * are told 1.1. lpVendorInfo is left as it was (Q113WSA).
 */
int WINAPI WSAStartup(WORD wVersionRequired, WSADATA *lpWSAData)
{
    BYTE major = (BYTE) wVersionRequired;
    BYTE minor = (BYTE) (wVersionRequired >> 8);

    if (winsock_thread() == 0) {
        return WSASYSNOTREADY;
    }
    if (starts != 0 ? wVersionRequired != VERSION_1_1 : major == 0 || (major == 1 && minor == 0)) {
        SetLastError(WSAVERNOTSUPPORTED);
        return WSAVERNOTSUPPORTED;
    }

    InterlockedIncrement(&starts);
    lpWSAData->wVersion = VERSION_1_1;
    lpWSAData->wHighVersion = VERSION_1_1;
    lstrcpyA(lpWSAData->szDescription, "Microsoft Windows Sockets Version 1.1.");
    lstrcpyA(lpWSAData->szSystemStatus, "Running on Windows 95.");
    lpWSAData->iMaxSockets = SOCKETS_MAX;
    lpWSAData->iMaxUdpDg = DATAGRAM_MAX;

    return 0;
}

/*
 * The last one closes the sockets still open. Every number that has named one
 * since the first start is looked at, so that a number that is no socket any
 * more leaves its error behind (Q113WSA, Q113WTHR; the rest PROVISIONAL).
 */
int WINAPI WSACleanup(void)
{
    if (winsock_enter() == 0) {
        return SOCKET_ERROR;
    }

    if (InterlockedDecrement(&starts) == 0 && handle_made) {
        handle_made = FALSE;
        SetLastError(ERROR_INVALID_HANDLE);
    }

    return 0;
}

int WINAPI WSAGetLastError(void)
{
    return (int) GetLastError();
}

void WINAPI WSASetLastError(int iError)
{
    SetLastError((DWORD) iError);
}

/* The hook each thread's blocking calls are to call while they wait; none of ours waits yet. */
BlockingHook WINAPI WSASetBlockingHook(BlockingHook lpBlockFunc)
{
    WinsockThread *thread = winsock_enter();

    if (thread == 0) {
        return 0;
    }

    BlockingHook before = thread->blocking_hook;

    thread->blocking_hook = lpBlockFunc;

    return before;
}

int WINAPI WSAUnhookBlockingHook(void)
{
    WinsockThread *thread = winsock_enter();

    if (thread == 0) {
        return SOCKET_ERROR;
    }
    thread->blocking_hook = default_blocking_hook;

    return 0;
}

/* Answered before WSAStartup too (Q113WSA). */
BOOL WINAPI WSAIsBlocking(void)
{
    (void) winsock_thread();

    return FALSE;
}

/* With no call to cancel it succeeds all the same (Q113WBLK). */
int WINAPI WSACancelBlockingCall(void)
{
    return winsock_enter() != 0 ? 0 : SOCKET_ERROR;
}
