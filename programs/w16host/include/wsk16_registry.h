/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WINSOCK's built entries, as KERNEL's are listed (k16_registry.h), each with
 * the bytes its arguments take (ADR-717). The rest, Microsoft's own calls
 * behind them, end the task as any entry not built does.
 */
#ifndef _W16HOST_WSK16_REGISTRY_H_
#define _W16HOST_WSK16_REGISTRY_H_

#define W16_WINSOCK_ENTRIES(X)                                                                     \
    X(1, ACCEPT, W16Pascal, 10, wsk16_accept)                                                      \
    X(2, BIND, W16Pascal, 8, wsk16_bind)                                                           \
    X(3, CLOSESOCKET, W16Pascal, 2, wsk16_closesocket)                                             \
    X(4, CONNECT, W16Pascal, 8, wsk16_connect)                                                     \
    X(5, GETPEERNAME, W16Pascal, 10, wsk16_getpeername)                                            \
    X(6, GETSOCKNAME, W16Pascal, 10, wsk16_getsockname)                                            \
    X(7, GETSOCKOPT, W16Pascal, 14, wsk16_getsockopt)                                              \
    X(8, HTONL, W16Pascal, 4, wsk16_swap_long)                                                     \
    X(9, HTONS, W16Pascal, 2, wsk16_swap_word)                                                     \
    X(10, INET_ADDR, W16Pascal, 4, wsk16_inet_addr)                                                \
    X(11, INET_NTOA, W16Pascal, 4, wsk16_inet_ntoa)                                                \
    X(12, IOCTLSOCKET, W16Pascal, 10, wsk16_ioctlsocket)                                           \
    X(13, LISTEN, W16Pascal, 4, wsk16_listen)                                                      \
    X(14, NTOHL, W16Pascal, 4, wsk16_swap_long)                                                    \
    X(15, NTOHS, W16Pascal, 2, wsk16_swap_word)                                                    \
    X(16, RECV, W16Pascal, 10, wsk16_recv)                                                         \
    X(17, RECVFROM, W16Pascal, 18, wsk16_recvfrom)                                                 \
    X(18, SELECT, W16Pascal, 18, wsk16_select)                                                     \
    X(19, SEND, W16Pascal, 10, wsk16_send)                                                         \
    X(20, SENDTO, W16Pascal, 16, wsk16_sendto)                                                     \
    X(21, SETSOCKOPT, W16Pascal, 12, wsk16_setsockopt)                                             \
    X(22, SHUTDOWN, W16Pascal, 4, wsk16_shutdown)                                                  \
    X(23, SOCKET, W16Pascal, 6, wsk16_socket)                                                      \
    X(51, GETHOSTBYADDR, W16Pascal, 8, wsk16_gethostbyaddr)                                        \
    X(52, GETHOSTBYNAME, W16Pascal, 4, wsk16_gethostbyname)                                        \
    X(53, GETPROTOBYNAME, W16Pascal, 4, wsk16_getprotobyname)                                      \
    X(54, GETPROTOBYNUMBER, W16Pascal, 2, wsk16_getprotobynumber)                                  \
    X(55, GETSERVBYNAME, W16Pascal, 8, wsk16_getservbyname)                                        \
    X(56, GETSERVBYPORT, W16Pascal, 6, wsk16_getservbyport)                                        \
    X(57, GETHOSTNAME, W16Pascal, 6, wsk16_gethostname)                                            \
    X(101, WSAASYNCSELECT, W16Pascal, 10, wsk16_WSAAsyncSelect)                                    \
    X(102, WSAASYNCGETHOSTBYADDR, W16Pascal, 18, wsk16_WSAAsyncGetHostByAddr)                      \
    X(103, WSAASYNCGETHOSTBYNAME, W16Pascal, 14, wsk16_WSAAsyncGetHostByName)                      \
    X(104, WSAASYNCGETPROTOBYNUMBER, W16Pascal, 12, wsk16_WSAAsyncGetProtoByNumber)                \
    X(105, WSAASYNCGETPROTOBYNAME, W16Pascal, 14, wsk16_WSAAsyncGetProtoByName)                    \
    X(106, WSAASYNCGETSERVBYPORT, W16Pascal, 16, wsk16_WSAAsyncGetServByPort)                      \
    X(107, WSAASYNCGETSERVBYNAME, W16Pascal, 18, wsk16_WSAAsyncGetServByName)                      \
    X(108, WSACANCELASYNCREQUEST, W16Pascal, 2, wsk16_WSACancelAsyncRequest)                       \
    X(109, WSASETBLOCKINGHOOK, W16Pascal, 4, wsk16_WSASetBlockingHook)                             \
    X(110, WSAUNHOOKBLOCKINGHOOK, W16Pascal, 0, wsk16_WSAUnhookBlockingHook)                       \
    X(111, WSAGETLASTERROR, W16Pascal, 0, wsk16_WSAGetLastError)                                   \
    X(112, WSASETLASTERROR, W16Pascal, 2, wsk16_WSASetLastError)                                   \
    X(113, WSACANCELBLOCKINGCALL, W16Pascal, 0, wsk16_WSACancelBlockingCall)                       \
    X(114, WSAISBLOCKING, W16Pascal, 0, wsk16_WSAIsBlocking)                                       \
    X(115, WSASTARTUP, W16Pascal, 6, wsk16_WSAStartup)                                             \
    X(116, WSACLEANUP, W16Pascal, 0, wsk16_WSACleanup)                                             \
    X(151, __WSAFDISSET, W16Pascal, 6, wsk16___WSAFDIsSet)

#endif /* _W16HOST_WSK16_REGISTRY_H_ */
