/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMPONENT_IRQ_H_
#define _COMPONENT_IRQ_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "component.h"
#include "phys.h"

/*
 * The interrupts start lists give components (ADR-380), as Microkit delivers
 * them: a line that fires is masked until its component acknowledges it, and
 * reaches the component as a notification on the channel it was given as.
 * PCI cards share lines (ADR-690): one that fires reaches every component
 * given it, and is masked until all of them have acknowledged.
 */

/**
 * @brief Take the room every start list's interrupts need, once, at boot
 */
bool component_irqs_boot(PhysAllocator *allocator);

/**
 * @brief Give a component the lines its start list grants it, each still masked unless a card it
 *        shares with has it open
 *
 * @return false when one of them already has a top half that is no PCI
 *         card's: then none is given
 */
bool component_irqs_grant(Component *component, const ComponentSetup *setup);

/**
 * @brief Let a component's lines through for the first time
 *
 * Done when it first waits, as libmicrokit acknowledges every interrupt once
 * init() has returned.
 */
void component_irqs_open(const Component *component);

/**
 * @brief Let the line of one of a component's interrupts through again, once every component
 *        told of the last one has acknowledged it
 *
 * @return false when the channel is none of its interrupts
 */
bool component_irq_ack(const Component *component, uint32_t channel);

/**
 * @brief Mark one of a component's interrupts as one it waits for inside an entry point (ADR-572)
 *
 * From then on, for as long as it holds the line, its interrupts do not
 * keep a run going (ADR-385): each answers a request with a deadline of its
 * own.
 */
void component_irq_awaited(const Component *component, uint32_t channel);

/**
 * @brief Whether a channel is one of a component's interrupts
 */
bool component_irq_channel(const Component *component, uint32_t channel);

/**
 * @brief Take back the lines of a component that has ended: masked, their top halves gone
 *
 * A line another component has stays, as if this one had acknowledged it,
 * and its card raises it no more.
 */
void component_irqs_release(const Component *component);

/**
 * @brief Deliver every line that fired since the last call, as a notification on its channel
 *
 * Where the kernel serves what it left for later: a top half wakes no one.
 */
void component_irqs_serve(void);

/**
 * @brief Whether a component's device may interrupt soon: a component that has a line took an
 *        interrupt, or acknowledged one, within the last second (ADR-385)
 */
bool component_irqs_recent(void);

#ifdef __cplusplus
}
#endif

#endif /* _COMPONENT_IRQ_H_ */
