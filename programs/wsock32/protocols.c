/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/* What a socket can speak here, as Microsoft's own call lists it (Q114EXM). */

#include "names.h"

#define ERROR_INSUFFICIENT_BUFFER 122UL

typedef struct ProtocolInfo
{
    DWORD service_flags;
    int family;
    int address_max;
    int address_min;
    int type;
    int protocol;
    /* 0 for a stream, which has no messages. */
    DWORD message_max;
    const char *name;
} ProtocolInfo;

#define PROTOCOLS 2U

static const ProtocolInfo protocols[PROTOCOLS] = {
    {0x1066UL, AF_INET, 16, 16, SOCK_STREAM, IPPROTO_TCP, 0, "TCP/IP"},
    {0x1609UL, AF_INET, 16, 16, SOCK_DGRAM, IPPROTO_UDP, 0xFFBBUL, "UDP/IP"},
};

/* The program names those it wants by their numbers, 0 behind the last; without a list, all. */
static BOOL is_wanted(const int *numbers, int number)
{
    if (numbers == 0) {
        return TRUE;
    }
    while (*numbers != 0 && *numbers != number) {
        numbers++;
    }

    return *numbers != 0;
}

/*
 * The structures, and their names behind them. It needs no WSAStartup. Where
 * the names are and what a list does is PROVISIONAL.
 */
int WINAPI EnumProtocolsA(const int *lpiProtocols, void *lpProtocolBuffer,
                          DWORD *lpdwBufferLength)
{
    ProtocolInfo *info = lpProtocolBuffer;
    DWORD needed = 0;
    int count = 0;
    char *name;

    for (UINT i = 0; i < PROTOCOLS; i++) {
        if (is_wanted(lpiProtocols, protocols[i].protocol)) {
            needed += sizeof(*info) + text_length(protocols[i].name) + 1U;
            count++;
        }
    }
    if (*lpdwBufferLength < needed) {
        *lpdwBufferLength = needed;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return SOCKET_ERROR;
    }

    name = (char *) (info + count);
    for (UINT i = 0; i < PROTOCOLS; i++) {
        if (is_wanted(lpiProtocols, protocols[i].protocol)) {
            UINT size = text_length(protocols[i].name) + 1U;

            *info = protocols[i];
            info->name = memcpy(name, protocols[i].name, size);
            info++;
            name += size;
        }
    }

    return count;
}
