/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RUNTIME_H_
#define _RUNTIME_H_

#include <stdint.h>

/* What a wait brought: COMPONENT_EVENT_*, and its two words (component_abi.h). */
typedef struct
{
    uint32_t kind;
    uint32_t first;
    uint32_t second;
} RuntimeEvent;

RuntimeEvent runtime_wait(uint32_t signal, uint32_t reply_due, uint32_t reply);
void runtime_notify(uint32_t channel);
void runtime_irq_ack(uint32_t channel);
uint32_t runtime_ppcall(uint32_t channel, uint32_t msginfo);
void runtime_debug(const char *text, uint32_t length);
void runtime_timeout(uint32_t channel, uint32_t milliseconds);
uint64_t runtime_time(void);

#endif /* _RUNTIME_H_ */
