/*
 * Copyright 2021, Breakaway Consulting Pty. Ltd.
 * Copyright 2025, UNSW
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * The interface is Microkit's (libmicrokit/include/microkit.h), changed for Forever95.
 *
 * STYLE EXCEPTION: the names below are Microkit's (microkit_notify,
 * microkit_msginfo, init, notified, protected, ...), so that a protection
 * domain written for seL4's Microkit builds against them unchanged.
 */

#ifndef _MICROKIT_H_
#define _MICROKIT_H_

/*
 * Microkit's programming interface as this kernel provides it (ADR-176). A
 * component is a protection domain: it supplies init and notified, and
 * protected if it answers calls, and the runtime runs its event loop. The
 * channels it was given, and its name, are written into it when it is loaded,
 * as Microkit's tool writes them; a call on a channel it was not given is
 * reported and goes no further, as libmicrokit does.
 */

#include <stdint.h>

#include "sel4/sel4.h"

typedef unsigned int microkit_channel;
typedef seL4_MessageInfo_t microkit_msginfo;

#define MICROKIT_MAX_CHANNELS COMPONENT_CHANNELS
#define MICROKIT_MAX_CHANNEL_ID (MICROKIT_MAX_CHANNELS - 1)
#define MICROKIT_PD_NAME_LENGTH COMPONENT_NAME_SIZE

/*
 * Microkit's capability slots, kept for code that does arithmetic with them,
 * as sDDF's Microkit OS layer does with microkit_signal_cap.
 */
#define BASE_OUTPUT_NOTIFICATION_CAP 10
#define BASE_IRQ_CAP 138

/* The protection domain's own entry points. */
void init(void);
void notified(microkit_channel ch);
microkit_msginfo protected(microkit_channel ch, microkit_msginfo msginfo);

extern char microkit_name[MICROKIT_PD_NAME_LENGTH];

/* The channels it was given, one bit each; Microkit's tool writes them, as does the start list. */
extern uint64_t microkit_irqs;
extern uint64_t microkit_notifications;
extern uint64_t microkit_pps;

/* The one deferred call, sent when the entry point returns. */
extern seL4_Bool microkit_have_signal;
extern seL4_CPtr microkit_signal_cap;
extern seL4_MessageInfo_t microkit_signal_msg;

void microkit_dbg_putc(int c);
void microkit_dbg_puts(const char *s);

void microkit_notify(microkit_channel ch);
void microkit_irq_ack(microkit_channel ch);
microkit_msginfo microkit_ppcall(microkit_channel ch, microkit_msginfo msginfo);
void microkit_deferred_notify(microkit_channel ch);
void microkit_deferred_irq_ack(microkit_channel ch);

static inline microkit_msginfo microkit_msginfo_new(seL4_Word label, seL4_Uint16 count)
{
    return seL4_MessageInfo_new(label, 0, 0, count);
}

static inline seL4_Word microkit_msginfo_get_label(microkit_msginfo msginfo)
{
    return seL4_MessageInfo_get_label(msginfo);
}

static inline seL4_Word microkit_msginfo_get_count(microkit_msginfo msginfo)
{
    return seL4_MessageInfo_get_length(msginfo);
}

static inline void microkit_mr_set(seL4_Uint8 mr, seL4_Word value)
{
    seL4_SetMR(mr, value);
}

static inline seL4_Word microkit_mr_get(seL4_Uint8 mr)
{
    return seL4_GetMR(mr);
}

#endif /* _MICROKIT_H_ */
