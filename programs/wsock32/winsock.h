/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _WINSOCK_H_
#define _WINSOCK_H_

/* Winsock 1.1's own types and errors, and what WSOCK32.DLL's files share. */

#include "win32.h"

typedef DWORD SOCKET;

#define INVALID_SOCKET ((SOCKET) 0xFFFFFFFFUL)
#define SOCKET_ERROR (-1)
#define INADDR_NONE 0xFFFFFFFFUL

#define AF_UNSPEC 0
#define AF_INET 2

#define SOCK_STREAM 1
#define SOCK_DGRAM 2

#define WSAEINVAL 10022UL
#define WSAEFAULT 10014UL
#define WSAENOTSOCK 10038UL
#define WSAEPROTONOSUPPORT 10043UL
#define WSAESOCKTNOSUPPORT 10044UL
#define WSAEOPNOTSUPP 10045UL
#define WSAEAFNOSUPPORT 10047UL
#define WSAENETDOWN 10050UL
#define WSAENOBUFS 10055UL
#define WSASYSNOTREADY 10091
#define WSAVERNOTSUPPORTED 10092
#define WSANOTINITIALISED 10093UL
#define WSANO_RECOVERY 11003UL
#define WSANO_DATA 11004UL

#define WSADESCRIPTION_LEN 256
#define WSASYS_STATUS_LEN 128

typedef struct WSAData
{
    WORD wVersion;
    WORD wHighVersion;
    char szDescription[WSADESCRIPTION_LEN + 1];
    char szSystemStatus[WSASYS_STATUS_LEN + 1];
    WORD iMaxSockets;
    WORD iMaxUdpDg;
    char *lpVendorInfo;
} WSADATA;

#define FD_SETSIZE 64

typedef struct fd_set
{
    UINT fd_count;
    SOCKET fd_array[FD_SETSIZE];
} fd_set;

typedef int(WINAPI *BlockingHook)(void);

/* "255.255.255.255" and its NUL. */
#define ADDRESS_TEXT_SIZE 16

/* What Winsock keeps for each thread, made at the thread's first call. */
typedef struct WinsockThread
{
    BlockingHook blocking_hook;
    char address_text[ADDRESS_TEXT_SIZE];
} WinsockThread;

/* The calling thread's own, or NULL with WSAENOBUFS; the last error is 0 otherwise. */
WinsockThread *winsock_thread(void);

/*
 * What every call about sockets, names and services begins with: the calling
 * thread's own when WSAStartup has been called, else NULL with
 * WSANOTINITIALISED.
 */
WinsockThread *winsock_enter(void);

/* That socket() has made a handle, which the last WSACleanup shows (wsock32.c). */
void winsock_handle_made(void);

#endif /* _WINSOCK_H_ */
