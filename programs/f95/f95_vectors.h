/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The BIOS's own interrupt handlers, which DOS and its resident programs
 * stand in front of. MS-DOS and FreeDOS keep five of them as they found them,
 * at 0070:0100, and put them back before INT 19h restarts the machine. F95 ends
 * DOS too: Forever95's display driver calls the video BIOS (ADR-401), and a
 * mouse driver or ANSI.SYS in between would run with no DOS under it, in memory
 * the driver writes over.
 */

#ifndef _F95_VECTORS_H_
#define _F95_VECTORS_H_

#include <stdbool.h>
#include <stdint.h>

/* The table's linear address, and its size: five times a number and a far pointer. */
#define F95_VECTORS_AT 0x800U
#define F95_VECTORS_SIZE 25U
#define F95_VECTORS_COUNT 5U

typedef struct F95Vector
{
    uint32_t number;
    /* Segment and offset, as the interrupt table has them. */
    uint32_t handler;
} F95Vector;

/**
 * @brief The BIOS's handlers among those DOS kept: each that leads into the
 *        machine's ROMs, as one a boot loader stood in front of does not
 *
 * @param table What is at 0070:0100
 * @return How many @p out got; none for a DOS that keeps something else there
 */
uint32_t f95_vectors_read(const uint8_t table[F95_VECTORS_SIZE], F95Vector out[F95_VECTORS_COUNT]);

#endif
