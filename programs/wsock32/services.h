/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _WSOCK32_SERVICES_H_
#define _WSOCK32_SERVICES_H_

/*
 * Services and protocols by their names and numbers (ADR-707), and networks by
 * their names: one answer of each thread's for all, which the next question
 * writes over. Windows 95 lays the structures out without a gap: the protocol
 * of a service is at 10 (Q113WNAM, Q114ASH), and so is a network's number
 * (Q114ENU).
 */

#include "tables.h"

#pragma pack(push, 2)
typedef struct servent
{
    char *s_name;
    char **s_aliases;
    /* In the network's order of bytes. */
    WORD s_port;
    char *s_proto;
} SERVENT;

typedef struct protoent
{
    char *p_name;
    char **p_aliases;
    short p_proto;
} PROTOENT;

typedef struct netent
{
    char *n_name;
    char **n_aliases;
    short n_addrtype;
    /* As inet_addr() has it: the last of its bytes is the network's, of a number alone. */
    DWORD n_net;
} NETENT;
#pragma pack(pop)

#define SERVICE_ALIASES_MAX 34U
/* As long as a line may be: longer words are cut off. */
#define SERVICE_NAMES_SIZE 512U

struct ServiceAnswer
{
    union
    {
        SERVENT service;
        PROTOENT protocol;
        NETENT network;
    } told;
    char *aliases[SERVICE_ALIASES_MAX + 1U];
    char names[SERVICE_NAMES_SIZE];
    UINT used;
};

/* What is asked: a name, or without one a number. */
typedef struct ServiceQuestion
{
    const char *name;
    /* A port, in the order of the machine's bytes, or a protocol's number. */
    DWORD number;
    /* The protocol a service is to be of, NULL for any. */
    const char *protocol;
} ServiceQuestion;

/**
 * @brief Look a service up in SERVICES, a protocol in PROTOCOL, or a network in NETWORKS
 *
 * @return 0; WSANO_DATA for one that is not there, WSANO_RECOVERY without the file
 */
DWORD service_find(const ServiceQuestion *question, ServiceAnswer *answer);
DWORD protocol_find(const ServiceQuestion *question, ServiceAnswer *answer);
DWORD network_find(const ServiceQuestion *question, ServiceAnswer *answer);

#endif /* _WSOCK32_SERVICES_H_ */
