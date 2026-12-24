/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An AT's clock chip, an MC146818's kind, and the CMOS memory beside it
 * (ADR-371): the index at port 70h, the byte it names at 71h. The time is
 * DOS's own and cannot be set here; the rest is what the PC's BIOS found when
 * it started, and one DOS box's writes to it are that box's alone. Portable
 * C. Only DOSHOST links it.
 */

#ifndef _VMHOST_CMOS_H_
#define _VMHOST_CMOS_H_

#include <stdbool.h>
#include <stdint.h>

#include "dos.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CMOS_BYTES 0x80U

typedef struct
{
    const DosOs *os;
    void *os_context;
    uint8_t index;
    uint8_t bytes[CMOS_BYTES];
} Cmos;

/**
 * @brief The chip as a PC's BIOS leaves it, on one whose memory above 1 MB is @p extended_kilobytes
 *
 * The memory a PC has is whole megabytes, though its system is given less:
 * the amount is rounded up to one. @p os tells the time.
 */
void cmos_start(Cmos *cmos, const DosOs *os, void *os_context, uint32_t extended_kilobytes);

/** @brief A read of @p port: false for one that is not the chip's */
bool cmos_port_in(const Cmos *cmos, uint16_t port, uint8_t *value_out);

/** @brief A write to @p port: false for one that is not the chip's */
bool cmos_port_out(Cmos *cmos, uint16_t port, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif
