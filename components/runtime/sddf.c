/*
 * Copyright 2025, UNSW
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * The calls are mapped as sDDF maps them (include/microkit/os/sddf.h).
 *
 * STYLE EXCEPTION: the public names here are sDDF's (os/sddf.h).
 */

/*
 * sDDF's operating system layer over Microkit's interface, as sDDF's own
 * Microkit layer maps it, but for the message registers: sDDF passes uint64_t
 * through them, and here they are 64 bits wide, so its values arrive whole.
 */

#include <stdint.h>

#include "microkit.h"
#include "os/sddf.h"

char *sddf_get_pd_name(void)
{
    return microkit_name;
}

void sddf_irq_ack(sddf_channel id)
{
    microkit_irq_ack(id);
}

void sddf_notify(sddf_channel id)
{
    microkit_notify(id);
}

void sddf_deferred_notify(sddf_channel id)
{
    microkit_deferred_notify(id);
}

void sddf_deferred_irq_ack(sddf_channel id)
{
    microkit_deferred_irq_ack(id);
}

seL4_MessageInfo_t sddf_ppcall(sddf_channel id, seL4_MessageInfo_t msginfo)
{
    return microkit_ppcall(id, msginfo);
}

uint64_t sddf_get_mr(sddf_channel n)
{
    return ((const uint64_t *) COMPONENT_PAGE_ADDRESS)[n];
}

void sddf_set_mr(sddf_channel n, uint64_t val)
{
    ((uint64_t *) COMPONENT_PAGE_ADDRESS)[n] = val;
}

sddf_channel sddf_deferred_notify_curr(void)
{
    if (!microkit_have_signal) {
        return (sddf_channel) -1;
    }

    return microkit_signal_cap - BASE_OUTPUT_NOTIFICATION_CAP;
}
