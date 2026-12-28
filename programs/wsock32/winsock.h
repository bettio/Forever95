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

#define IPPROTO_IP 0
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17

#define MSG_OOB 0x1
#define MSG_PEEK 0x2
#define MSG_DONTROUTE 0x4

#define SHUT_RECEIVE 0
#define SHUT_BOTH 2

#define WSAEINTR 10004UL
#define WSAEFAULT 10014UL
#define WSAEINVAL 10022UL
#define WSAEWOULDBLOCK 10035UL
#define WSAEINPROGRESS 10036UL
#define WSAENOTSOCK 10038UL
#define WSAEDESTADDRREQ 10039UL
#define WSAEMSGSIZE 10040UL
#define WSAEPROTOTYPE 10041UL
#define WSAENOPROTOOPT 10042UL
#define WSAEPROTONOSUPPORT 10043UL
#define WSAESOCKTNOSUPPORT 10044UL
#define WSAEOPNOTSUPP 10045UL
#define WSAEAFNOSUPPORT 10047UL
#define WSAEADDRNOTAVAIL 10049UL
#define WSAENETDOWN 10050UL
#define WSAENOBUFS 10055UL
#define WSAEISCONN 10056UL
#define WSAENOTCONN 10057UL
#define WSAESHUTDOWN 10058UL
#define WSAETIMEDOUT 10060UL
#define WSASYSNOTREADY 10091
#define WSAVERNOTSUPPORTED 10092
#define WSANOTINITIALISED 10093UL
#define WSATRY_AGAIN 11002UL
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

/* Both in the network's order of bytes. */
typedef struct sockaddr_in
{
    short sin_family;
    WORD sin_port;
    DWORD sin_addr;
    char sin_zero[8];
} SOCKADDR_IN;

typedef struct timeval
{
    LONG tv_sec;
    LONG tv_usec;
} TIMEVAL;

/* A program may have compiled its own with room for more sockets, or for fewer. */
#define FD_SETSIZE 64

typedef struct fd_set
{
    UINT fd_count;
    SOCKET fd_array[FD_SETSIZE];
} fd_set;

typedef int(WINAPI *BlockingHook)(void);

/* Windows 95's own hook, which looks for no message either (PROVISIONAL). */
int WINAPI winsock_default_hook(void);

/* "255.255.255.255" and its NUL. */
#define ADDRESS_TEXT_SIZE 16

typedef struct HostAnswer HostAnswer;
typedef struct ServiceAnswer ServiceAnswer;

/* What Winsock keeps for each thread, made at the thread's first call. */
typedef struct WinsockThread
{
    BlockingHook blocking_hook;
    /* The hook runs, inside a call that waits: no other call is made then. */
    BOOL blocking;
    /* The call that waits is to end, or the next one that would. */
    BOOL cancelled;
    /* SO_OPENTYPE, which is a thread's, and which nothing here goes by. */
    DWORD open_type;
    char address_text[ADDRESS_TEXT_SIZE];
    /* What it was told of a host last, made at its first question (names.h). */
    HostAnswer *host;
    /* The same of a service, or a protocol (services.h). */
    ServiceAnswer *service;
} WinsockThread;

/* The calling thread's own, or NULL with WSAENOBUFS; the last error is 0 otherwise. */
WinsockThread *winsock_thread(void);

/*
 * What every call about sockets, names and services begins with: the calling
 * thread's own when WSAStartup has been called and no call of the thread's
 * waits, else NULL with WSANOTINITIALISED or WSAEINPROGRESS.
 */
WinsockThread *winsock_enter(void);

/* That a socket was asked for, which the last WSACleanup shows (wsock32.c). */
void winsock_handle_made(void);

/* memory.c. */
void *memset(void *to, int value, unsigned int length);
void *memcpy(void *to, const void *from, unsigned int length);

/* Of the DLL's own exports, those its other files call. */
WORD WINAPI htons(WORD hostshort);
DWORD WINAPI inet_addr(const char *cp);
DWORD WINAPI inet_network(const char *cp);
WORD WINAPI ntohs(WORD netshort);

#endif /* _WINSOCK_H_ */
