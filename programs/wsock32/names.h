/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _WSOCK32_NAMES_H_
#define _WSOCK32_NAMES_H_

/*
 * What a program is told of a host (ADR-705): one answer for each thread, which
 * the next question writes over, laid out as Windows 95's is (Q114NAD).
 */

#include "winsock.h"

typedef struct hostent
{
    char *h_name;
    char **h_aliases;
    short h_addrtype;
    short h_length;
    char **h_addr_list;
} HOSTENT;

/* MAXGETHOSTSTRUCT, the room a program has for an answer that is sent to it. */
#define HOST_ANSWER_SIZE 1024U
#define HOST_ADDRESSES_MAX 35U
#define HOST_ALIASES_MAX 34U
#define HOST_LISTS_SIZE 300U

struct HostAnswer
{
    HOSTENT host;
    char *addresses[HOST_ADDRESSES_MAX + 1U];
    char *aliases[HOST_ALIASES_MAX + 1U];
    /* The addresses, and right behind them the names. */
    char room[HOST_ANSWER_SIZE - HOST_LISTS_SIZE];
    UINT used;
    UINT addresses_count;
    UINT aliases_count;
};

/** @brief Begin one of nobody, whose addresses are said to be so long */
void answer_begin(HostAnswer *answer, int address_length);

/** @brief One address more; all of them come before the first name */
void answer_add_address(HostAnswer *answer, DWORD address);

/** @brief A name: the host's own, and after that the others it goes by */
void answer_add_name(HostAnswer *answer, const char *name, UINT length);

UINT text_length(const char *text);

/** @brief Whether two names of the same length are one: capitals are as good as small letters */
BOOL same_letters(const char *one, const char *other, UINT length);

/**
 * @brief Look a host up in the file HOSTS, by a name or, without one, by its address
 *
 * @return Whether it is there, and in the answer then
 */
BOOL hosts_find(const char *name, DWORD address, HostAnswer *answer);

/**
 * @brief What gethostbyname and gethostbyaddr answer, for whoever asks
 *
 * @param thread Who waits meanwhile, with its hook
 * @return 0, or the error
 */
DWORD host_by_name(WinsockThread *thread, const char *name, HostAnswer *answer);
DWORD host_by_address(WinsockThread *thread, const char *address, int length, int type,
                      HostAnswer *answer);

#endif /* _WSOCK32_NAMES_H_ */
