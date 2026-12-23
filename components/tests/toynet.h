/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _TOYNET_H_
#define _TOYNET_H_

/*
 * What the toy network process (toynet.c) does with a NET_OP_STATUS, by its
 * first argument; the second is the request's tag, which it tells of those it
 * kept, and the third how many a TOYNET_HOLD waits for.
 */

/* Answered at once, with as many bytes as there is room for, each toynet_byte(). */
#define TOYNET_ANSWER 0U
/* Kept until so many are kept at once, which are then answered in the order they were asked. */
#define TOYNET_HOLD 1U
/* Kept for TOYNET_LATE_MS. */
#define TOYNET_LATE 2U
/* TOYNET_LATE_MS from then the process ends, with this and whatever else unanswered. */
#define TOYNET_DIE 3U
/* Answered with numbers that cannot be, and events nobody can have written. */
#define TOYNET_LIE 4U

#define TOYNET_LATE_MS 300U

/* A NET_OP_OPEN of this kind is late too. The sockets it makes have numbers from TOYNET_FIRST on,
 * and it tells of each one it closes. */
#define TOYNET_KIND_LATE 100U
#define TOYNET_FIRST 4701U

/* The error a lie is told with, which is none of the protocol's. */
#define TOYNET_LIE_ERROR 0xDEADU

static inline unsigned char toynet_byte(unsigned int place, unsigned int tag)
{
    return (unsigned char) (place * 7U + (place >> 8) + tag);
}

#endif /* _TOYNET_H_ */
