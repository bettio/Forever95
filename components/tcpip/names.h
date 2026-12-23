/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NAMES_H_
#define _NAMES_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The names being looked up (ADR-701), by the network's name servers: each a
 * lookup.h's question with a socket of its own, so that it goes out from a port
 * that nobody can foresee, as its number is one. It runs in the stack's main
 * function.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_protocol.h"

typedef struct NameLookup NameLookup;

/**
 * @param changed Told of a lookup that is over, with its owner
 */
void names_start(void (*changed)(void *owner));

/**
 * @brief Begin to look for a name's addresses
 *
 * @return 0 or a NET_ERROR_*, with which there is no lookup
 */
uint32_t names_look_up(const char *name, uint32_t length, void *owner, NameLookup **out);

/**
 * @brief Begin to look for an address's name
 */
uint32_t names_look_up_address(const NetAddress *address, void *owner, NameLookup **out);

/**
 * @brief Whether a lookup is over
 *
 * @param[out] error What came of it: 0 when something was found, which names_found() has
 */
bool names_over(const NameLookup *lookup, uint32_t *error);
const NetFound *names_found(const NameLookup *lookup);

/**
 * @brief Be done with a lookup, over or not
 */
void names_end(NameLookup *lookup);

/**
 * @brief Take what has come, and ask what is due
 *
 * @return When to call it again, by host_time()'s clock, or UINT64_MAX for when something comes
 */
uint64_t names_serve(void);

#ifdef __cplusplus
}
#endif

#endif /* _NAMES_H_ */
