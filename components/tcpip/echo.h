/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ECHO_H_
#define _ECHO_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Echo requests (ADR-710), as PING makes them: each is one packet, sent by a
 * raw socket of its own, and has one answer. Such a socket is given every ICMP
 * message that comes to this machine, whomever it is for, so what comes is
 * looked through for the one that belongs to the request. It runs in the
 * stack's main function.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_protocol.h"

typedef struct Echo Echo;

/* How a request goes: the arguments of NET_OP_ECHO. */
typedef struct
{
    /* How many routers may pass it on, or 0 for as many as other packets. */
    uint8_t steps;
    uint8_t service;
    /* No router is to cut it into pieces. */
    bool whole;
} EchoWay;

/**
 * @brief Send a request
 *
 * @param owner What the stack's changed() is told when something has come
 * @return 0 or a NET_ERROR_*, with which there is no request
 */
uint32_t echo_start(const NetAddress *to, const EchoWay *way, const uint8_t *bytes, uint32_t length,
                    void *owner, Echo **out);

/**
 * @brief Whether its answer has come, among all that has
 */
bool echo_answered(Echo *echo);

/**
 * @brief Take the answer
 *
 * @param[out] bytes Those that came back, as many as there is room for
 * @param[out] results How many, and NET_ECHO_TYPE() and what is with it
 * @return NET_ERROR_WOULD_BLOCK while there is none
 */
uint32_t echo_take(Echo *echo, uint8_t *bytes, uint32_t size, NetAddress *from,
                   uint32_t results[NET_RESULTS]);

/**
 * @brief Be done with a request, answered or not
 */
void echo_end(Echo *echo);

#ifdef __cplusplus
}
#endif

#endif /* _ECHO_H_ */
