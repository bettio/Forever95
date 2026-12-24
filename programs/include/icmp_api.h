/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _ICMP_API_H_
#define _ICMP_API_H_

/* ICMP.DLL's calls, as Windows 95's PING and TRACERT make them. */

#include "win32.h"

typedef struct ip_option_information
{
    BYTE Ttl;
    BYTE Tos;
    BYTE Flags;
    BYTE OptionsSize;
    BYTE *OptionsData;
} IP_OPTION_INFORMATION;

/* No router cuts the packet into pieces. */
#define IP_FLAG_DF 0x02

typedef struct icmp_echo_reply
{
    /* In the network's order of bytes. */
    DWORD Address;
    DWORD Status;
    /* In milliseconds. */
    DWORD RoundTripTime;
    WORD DataSize;
    WORD Reserved;
    void *Data;
    IP_OPTION_INFORMATION Options;
} ICMP_ECHO_REPLY;

#define IP_SUCCESS 0UL
#define IP_BUF_TOO_SMALL 11001UL
#define IP_DEST_NET_UNREACHABLE 11002UL
#define IP_DEST_HOST_UNREACHABLE 11003UL
#define IP_DEST_PROT_UNREACHABLE 11004UL
#define IP_DEST_PORT_UNREACHABLE 11005UL
#define IP_NO_RESOURCES 11006UL
#define IP_BAD_OPTION 11007UL
#define IP_HW_ERROR 11008UL
#define IP_PACKET_TOO_BIG 11009UL
#define IP_REQ_TIMED_OUT 11010UL
#define IP_BAD_REQ 11011UL
#define IP_BAD_ROUTE 11012UL
#define IP_TTL_EXPIRED_TRANSIT 11013UL
#define IP_TTL_EXPIRED_REASSEM 11014UL
#define IP_PARAM_PROBLEM 11015UL
#define IP_SOURCE_QUENCH 11016UL
#define IP_OPTION_TOO_BIG 11017UL
#define IP_BAD_DESTINATION 11018UL
#define IP_GENERAL_FAILURE 11050UL

HANDLE WINAPI IcmpCreateFile(void);
BOOL WINAPI IcmpCloseHandle(HANDLE IcmpHandle);

/**
 * @brief Ask a computer to send some bytes back, and wait for that
 *
 * @param ReplyBuffer An ICMP_ECHO_REPLY, and behind it room for the bytes
 * @return How many answers there are, or 0 with the last error one of IP_*
 */
DWORD WINAPI IcmpSendEcho(HANDLE IcmpHandle, DWORD DestinationAddress, const void *RequestData,
                          WORD RequestSize, const IP_OPTION_INFORMATION *RequestOptions,
                          void *ReplyBuffer, DWORD ReplySize, DWORD Timeout);

#endif /* _ICMP_API_H_ */
