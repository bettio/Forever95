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
 * WSOCK32.DLL, our own, in ring 3 (ADR-673, ADR-704): Winsock 1.1 as Windows
 * 95 has it, at Windows 95's ordinals. A program starts Winsock, and on a PC
 * without a network it learns so where it asks for a socket or a name.
 *
 * Here are the start and the end, the error, which is the thread's last one,
 * and the blocking hook. What was measured is probe Q113SOCK's without TCP/IP
 * and Q114SOCK's with it; what neither asked is PROVISIONAL.
 */

#include "network.h"
#include "requests.h"

#define VERSION_1_1 0x0101U
#define SOCKETS_MAX 32767U
#define DATAGRAM_MAX 65467U
#define ERROR_INVALID_HANDLE 6

__declspec(dllimport) LONG WINAPI InterlockedIncrement(LONG *lpAddend);
__declspec(dllimport) LONG WINAPI InterlockedDecrement(LONG *lpAddend);

static DWORD thread_slot = TLS_OUT_OF_INDEXES;
/* The WSAStartup calls no WSACleanup has undone yet, counted for the process, not a thread. */
static LONG starts;
/* How many sockets were asked for since the first of them. */
static LONG handles_made;

int WINAPI winsock_default_hook(void)
{
    return FALSE;
}

static void thread_forget(void)
{
    WinsockThread *thread = TlsGetValue(thread_slot);

    if (thread != 0) {
        TlsSetValue(thread_slot, 0);
        if (thread->host != 0) {
            HeapFree(GetProcessHeap(), 0, thread->host);
        }
        if (thread->service != 0) {
            HeapFree(GetProcessHeap(), 0, thread->service);
        }
        HeapFree(GetProcessHeap(), 0, thread);
    }
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reserved;

    if (reason == DLL_PROCESS_ATTACH) {
        requests_start();
        thread_slot = TlsAlloc();
        return thread_slot != TLS_OUT_OF_INDEXES;
    }
    /* Nothing tells a DLL of a thread's end yet, so until then its memory stays (ADR-673). */
    if (reason == DLL_THREAD_DETACH) {
        thread_forget();
    } else if (reason == DLL_PROCESS_DETACH) {
        thread_forget();
        TlsFree(thread_slot);
        requests_end();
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
    thread->blocking_hook = winsock_default_hook;
    TlsSetValue(thread_slot, thread);

    return thread;
}

static WinsockThread *started_thread(void)
{
    WinsockThread *thread = winsock_thread();

    if (thread != 0 && starts == 0) {
        SetLastError(WSANOTINITIALISED);
        return 0;
    }

    return thread;
}

WinsockThread *winsock_enter(void)
{
    WinsockThread *thread = started_thread();

    if (thread != 0 && thread->blocking) {
        SetLastError(WSAEINPROGRESS);
        return 0;
    }

    return thread;
}

void winsock_handle_made(void)
{
    InterlockedIncrement(&handles_made);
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
 * The last one closes the sockets still open, and tells of a name asked for with
 * a message to try again (Q114ASV). It can leave error 6 behind: here when a
 * number has named a socket since the first start and names none any more, as
 * after the sockets of Q114TWO. That is our reading (PROVISIONAL): in Q114OVE
 * Windows 95 left none though some had been closed.
 */
int WINAPI WSACleanup(void)
{
    if (winsock_enter() == 0) {
        return SOCKET_ERROR;
    }

    if (InterlockedDecrement(&starts) != 0) {
        return 0;
    }
    requests_cancel();
    if (handles_made != 0) {
        NetAsk close_all = {.op = NET_OP_CLOSE};
        LONG made = handles_made;

        handles_made = 0;
        (void) network_ask(&close_all);
        SetLastError((LONG) close_all.results[0] < made ? ERROR_INVALID_HANDLE : 0);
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

/* The hook each thread's blocking calls call while they wait. */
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
    thread->blocking_hook = winsock_default_hook;

    return 0;
}

/* Answered before WSAStartup too (Q113WSA). */
BOOL WINAPI WSAIsBlocking(void)
{
    const WinsockThread *thread = winsock_thread();

    return thread != 0 && thread->blocking;
}

/* Called by the hook. With no call to cancel it succeeds, and is kept for the next (Q114HOK). */
int WINAPI WSACancelBlockingCall(void)
{
    WinsockThread *thread = started_thread();

    if (thread == 0) {
        return SOCKET_ERROR;
    }
    thread->cancelled = TRUE;

    return 0;
}
