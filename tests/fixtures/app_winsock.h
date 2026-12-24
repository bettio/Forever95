/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: test programs are Windows programs, not kernel code. They
 * are built by a different compiler for a different target and keep the Windows
 * spelling of the API they call.
 */

#ifndef APP_WINSOCK_H
#define APP_WINSOCK_H

/* Winsock 1.1 as a Windows program declares it, as much as the tests of WSOCK32.DLL call. */

typedef unsigned long SOCKET;

#define INVALID_SOCKET 0xFFFFFFFFUL
#define SOCKET_ERROR (-1)

#define AF_INET 2
#define SOCK_STREAM 1
#define SOCK_DGRAM 2

/* 127.0.0.1, as it lies in memory. */
#define LOOPBACK 0x0100007FUL

#define SOL_SOCKET 0xFFFF
#define SO_LINGER 0x0080
#define SO_DONTLINGER 0xFF7F
#define SO_RCVBUF 0x1002
#define SO_RCVTIMEO 0x1006
#define FIONBIO 0x8004667EL
#define FIONREAD 0x4004667FL

#define WSAEINTR 10004
#define WSAEFAULT 10014
#define WSAEMFILE 10024
#define WSAEWOULDBLOCK 10035
#define WSAENOTSOCK 10038
#define WSAECONNRESET 10054
#define WSAENETDOWN 10050
#define WSAENETUNREACH 10051
#define WSAETIMEDOUT 10060
#define WSAECONNREFUSED 10061
#define WSATRY_AGAIN 11002

typedef struct sockaddr_in
{
    short sin_family;
    unsigned short sin_port;
    unsigned long sin_addr;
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

typedef struct fd_set
{
    unsigned int fd_count;
    SOCKET fd_array[64];
} fd_set;

typedef struct timeval
{
    long tv_sec;
    long tv_usec;
} TIMEVAL;

typedef struct WSAData
{
    unsigned short wVersion;
    unsigned short wHighVersion;
    char szDescription[257];
    char szSystemStatus[129];
    unsigned short iMaxSockets;
    unsigned short iMaxUdpDg;
    char *lpVendorInfo;
} WSADATA;

typedef int(__stdcall *BlockingHook)(void);

__declspec(dllimport) SOCKET __stdcall accept(SOCKET s, SOCKADDR_IN *addr, int *addrlen);
__declspec(dllimport) int __stdcall bind(SOCKET s, const SOCKADDR_IN *addr, int namelen);
__declspec(dllimport) int __stdcall closesocket(SOCKET s);
__declspec(dllimport) int __stdcall connect(SOCKET s, const SOCKADDR_IN *name, int namelen);
__declspec(dllimport) HOSTENT *__stdcall gethostbyaddr(const char *addr, int len, int type);
__declspec(dllimport) HOSTENT *__stdcall gethostbyname(const char *name);
__declspec(dllimport) int __stdcall gethostname(char *name, int namelen);
__declspec(dllimport) int __stdcall getsockname(SOCKET s, SOCKADDR_IN *name, int *namelen);
__declspec(dllimport) int __stdcall getsockopt(SOCKET s, int level, int optname, char *optval,
                                               int *optlen);
__declspec(dllimport) int __stdcall ioctlsocket(SOCKET s, long cmd, unsigned long *argp);
__declspec(dllimport) int __stdcall listen(SOCKET s, int backlog);
__declspec(dllimport) int __stdcall recv(SOCKET s, char *buf, int len, int flags);
__declspec(dllimport) int __stdcall recvfrom(SOCKET s, char *buf, int len, int flags,
                                             SOCKADDR_IN *from, int *fromlen);
__declspec(dllimport) int __stdcall select(int nfds, fd_set *readfds, fd_set *writefds,
                                           fd_set *exceptfds, const TIMEVAL *timeout);
__declspec(dllimport) int __stdcall send(SOCKET s, const char *buf, int len, int flags);
__declspec(dllimport) int __stdcall sendto(SOCKET s, const char *buf, int len, int flags,
                                           const SOCKADDR_IN *to, int tolen);
__declspec(dllimport) int __stdcall setsockopt(SOCKET s, int level, int optname, const char *optval,
                                               int optlen);
__declspec(dllimport) SOCKET __stdcall socket(int af, int type, int protocol);
__declspec(dllimport) int __stdcall WSACancelBlockingCall(void);
__declspec(dllimport) int __stdcall WSACleanup(void);
__declspec(dllimport) int __stdcall WSAGetLastError(void);
__declspec(dllimport) BlockingHook __stdcall WSASetBlockingHook(BlockingHook lpBlockFunc);
__declspec(dllimport) int __stdcall WSAStartup(unsigned short wVersionRequired,
                                               WSADATA *lpWSAData);
__declspec(dllimport) int __stdcall WSAUnhookBlockingHook(void);

#endif /* APP_WINSOCK_H */
