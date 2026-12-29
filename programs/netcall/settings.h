/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _NETCALL_SETTINGS_H_
#define _NETCALL_SETTINGS_H_

/*
 * What somebody typed in for the network (ADR-714), in the registry: the address
 * and the gateways with the protocol, in Class\NetTrans\0000, where Windows 95
 * keeps them (seen in its second run); the PC's name and who knows the others'
 * with TCP/IP's own settings, in VxD\MSTCP, where Windows 95 reads the name
 * (Q114NAM; the rest PROVISIONAL). Init has the network follow it at every start,
 * and whoever changes it does at once.
 */

#include "netcall.h"

/* An address as text, with a 0 behind it. */
#define NETWORK_ADDRESS_SIZE 16U
/* As many as are kept; the first is the one that is used. */
#define NETWORK_GATEWAYS 5U
#define NETWORK_HOST_SIZE 64U

/* 10.0.0.1 is 0x0A000001 here, and 0 is none; a list ends with its first 0. */
typedef struct NetworkSettings
{
    /* Without an address typed in, the network is asked for one, and for what is empty here. */
    DWORD address;
    DWORD mask;
    DWORD gateways[NETWORK_GATEWAYS];
    /* Whether the rest is used. It is kept all the same. */
    BOOL names;
    char host[NETWORK_HOST_SIZE];
    char domain[NET_NAME_SIZE];
    DWORD name_servers[NET_NAME_SERVERS];
} NetworkSettings;

void network_settings_read(NetworkSettings *settings);

/** @brief Keep them for the next starts; the network goes on as it is */
void network_settings_write(const NetworkSettings *settings);

/** @brief Whether nothing at all was typed in, and the network finds everything by itself */
BOOL network_settings_plain(const NetworkSettings *settings);

/**
 * @brief Have the network follow them from now on; asked for again, a lease is renewed
 *
 * @return 0, NET_ERROR_DOWN on a PC without a network card, or NET_ERROR_INVALID for what no
 * network can have
 */
DWORD network_settings_apply(const NetworkSettings *settings);

/**
 * @brief The name typed in for this PC, for its network
 *
 * @return FALSE when it goes by the computer's own
 */
BOOL network_host_name(char name[NETWORK_HOST_SIZE]);

void network_address_text(DWORD address, char text[NETWORK_ADDRESS_SIZE]);

/** @brief The address *text begins with, which moves behind it; FALSE for none */
BOOL network_address_read(const char **text, DWORD *address);

/** @brief How many of its first bits a mask has, or 0 for what is no mask */
DWORD network_mask_bits(DWORD mask);

#endif /* _NETCALL_SETTINGS_H_ */
