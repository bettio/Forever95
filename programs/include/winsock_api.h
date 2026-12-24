/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _WINSOCK_API_H_
#define _WINSOCK_API_H_

/* Winsock 1.1, WSOCK32.DLL's, as much of it as our own programs call. */

#include "win32.h"

typedef DWORD SOCKET;

#define INVALID_SOCKET 0xFFFFFFFFUL
#define SOCKET_ERROR (-1)

#define AF_INET 2
#define SOCK_STREAM 1

/* In the network's order of bytes, as every address in a structure. */
#define INADDR_ANY 0UL
#define INADDR_NONE 0xFFFFFFFFUL

#define SOL_SOCKET 0xFFFF
#define SO_SNDTIMEO 0x1005

#define WSAEAFNOSUPPORT 10047
#define WSAENETDOWN 10050
#define WSAENETUNREACH 10051
#define WSAECONNRESET 10054
#define WSAETIMEDOUT 10060
#define WSAECONNREFUSED 10061
#define WSAEHOSTUNREACH 10065
#define WSATRY_AGAIN 11002
#define WSANO_DATA 11004

typedef struct sockaddr_in
{
    short sin_family;
    WORD sin_port;
    DWORD sin_addr;
    char sin_zero[8];
} SOCKADDR_IN;

typedef struct hostent
{
    char *h_name;
    char **h_aliases;
    short h_addrtype;
    short h_length;
    char **h_addr_list;
} HOSTENT;

typedef struct WSAData
{
    WORD wVersion;
    WORD wHighVersion;
    char szDescription[257];
    char szSystemStatus[129];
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

typedef struct timeval
{
    LONG tv_sec;
    LONG tv_usec;
} TIMEVAL;

__declspec(dllimport) SOCKET WINAPI accept(SOCKET s, SOCKADDR_IN *addr, int *addrlen);
__declspec(dllimport) int WINAPI bind(SOCKET s, const SOCKADDR_IN *addr, int namelen);
__declspec(dllimport) int WINAPI closesocket(SOCKET s);
__declspec(dllimport) int WINAPI connect(SOCKET s, const SOCKADDR_IN *name, int namelen);
__declspec(dllimport) HOSTENT *WINAPI gethostbyaddr(const char *addr, int len, int type);
__declspec(dllimport) HOSTENT *WINAPI gethostbyname(const char *name);
__declspec(dllimport) int WINAPI gethostname(char *name, int namelen);
__declspec(dllimport) WORD WINAPI htons(WORD hostshort);
__declspec(dllimport) DWORD WINAPI inet_addr(const char *cp);
__declspec(dllimport) int WINAPI listen(SOCKET s, int backlog);
__declspec(dllimport) WORD WINAPI ntohs(WORD netshort);
__declspec(dllimport) int WINAPI recv(SOCKET s, char *buf, int len, int flags);
__declspec(dllimport) int WINAPI select(int nfds, fd_set *readfds, fd_set *writefds,
                                        fd_set *exceptfds, const TIMEVAL *timeout);
__declspec(dllimport) int WINAPI send(SOCKET s, const char *buf, int len, int flags);
__declspec(dllimport) int WINAPI setsockopt(SOCKET s, int level, int optname, const char *optval,
                                            int optlen);
__declspec(dllimport) SOCKET WINAPI socket(int af, int type, int protocol);
__declspec(dllimport) int WINAPI WSACleanup(void);
__declspec(dllimport) int WINAPI WSAGetLastError(void);
__declspec(dllimport) int WINAPI WSAStartup(WORD wVersionRequired, WSADATA *lpWSAData);

#endif /* _WINSOCK_API_H_ */
