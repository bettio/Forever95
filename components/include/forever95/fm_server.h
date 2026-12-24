/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_FM_SERVER_H_
#define _FOREVER95_FM_SERVER_H_

/*
 * The FM chip's driver towards the kernel (ADR-729). One region of the
 * driver's own, which nobody else maps, holds a header and a ring of register
 * writes: the kernel adds the writes of the one program that holds the chip,
 * and the driver gives them to the chip in order. What the registers mean is
 * the program's business, a DLL's that plays notes or a DOS program's that
 * knows the chip. Both sides build from this header.
 */

#include <stdint.h>

#define FM_SERVER_MAGIC 0x4D465346U /* "FSFM" */
#define FM_SERVER_VERSION 1U

/* A write in the ring: registers 000h to 1FFh, an OPL3's second bank from 100h on. */
#define FM_REGISTER_WRITE(number, value) ((uint32_t) (number) << 8 | (uint32_t) (value))
#define FM_REGISTER_WRITE_MASK 0x1FFFFU

/* How many voices each chip has; the YM3812 has no second bank. */
#define FM_VOICES_OPL2 9U
#define FM_VOICES_OPL3 18U

/* A power of two, so that the counters may wrap. */
#define FM_SERVER_RING 1024U

typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint32_t voices;
    /* Writes the kernel added, and those the driver has given to the chip, ever growing. */
    volatile uint32_t added;
    volatile uint32_t taken;
    /*
     * Moved when the chip is to be silent, as a holder opens it or ends: the
     * driver drops the writes before @p silent_from and resets the chip.
     */
    volatile uint32_t silent_from;
    volatile uint32_t silenced;
    uint32_t reserved;
    uint32_t writes[FM_SERVER_RING];
} FmServer;

#define FM_SERVER_REGION_SIZE 0x2000U

_Static_assert(sizeof(FmServer) <= FM_SERVER_REGION_SIZE, "the ring fits its region");

/*
 * Offer the chip to the kernel: @p region is one of the driver's maps, which
 * nobody else maps, its header written; @p channel is one the start list left
 * unused, on which the kernel then tells the driver of new writes. 1 when the
 * kernel took it, 0 when it has an FM chip already.
 */
uint32_t forever95_offer_fm(FmServer *region, uint32_t channel);

#endif /* _FOREVER95_FM_SERVER_H_ */
