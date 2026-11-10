/*
 * Copyright 2025, UNSW
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * The interface is sDDF's (include/microkit/os/sddf.h).
 *
 * STYLE EXCEPTION: the names below are sDDF's operating system layer
 * (sddf_notify, sddf_channel, ...), so that sDDF code builds against them
 * unchanged.
 */

#ifndef _OS_SDDF_H_
#define _OS_SDDF_H_

/*
 * The nine calls sDDF asks of the system it runs on (ADR-176), provided here
 * by the components' runtime, over the same calls Microkit's interface makes.
 * Message registers pass through whole, 64 bits each.
 */

#include <stdint.h>

#include "sel4/sel4.h"

typedef unsigned int sddf_channel;

#define SDDF_NAME_LENGTH COMPONENT_NAME_SIZE

char *sddf_get_pd_name(void);
void sddf_irq_ack(sddf_channel id);
void sddf_notify(sddf_channel id);
void sddf_deferred_notify(sddf_channel id);
void sddf_deferred_irq_ack(sddf_channel id);
seL4_MessageInfo_t sddf_ppcall(sddf_channel id, seL4_MessageInfo_t msginfo);
uint64_t sddf_get_mr(sddf_channel n);
void sddf_set_mr(sddf_channel n, uint64_t val);
sddf_channel sddf_deferred_notify_curr(void);

#endif /* _OS_SDDF_H_ */
