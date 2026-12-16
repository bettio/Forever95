/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "component_irq.h"

#include <stddef.h>

#include "cpu.h"
#include "irq.h"

/*
 * A line's top half only masks it and says it fired: top halves count and
 * queue, and wake no one (ADR-351). The notification goes out where the
 * kernel serves what was left for later, scheduler_serve_pending.
 */

typedef struct
{
    /* The component given the line, or NULL; its reservation then, and its channel for it. */
    Component *owner;
    uint32_t generation;
    uint32_t channel;
} ComponentIrqLine;

static ComponentIrqLine lines[IRQ_LINES];

/* The lines that fired and are not delivered yet, a bit each; changed only with interrupts off. */
static uint16_t fired;

static void top_half(uint32_t line, void *context, const TrapFrame *frame)
{
    (void) context;
    (void) frame;

    irq_mask(line);
    fired |= (uint16_t) (1U << line);
}

bool component_irqs_grant(Component *component, const ComponentSetup *setup)
{
    for (uint32_t i = 0; setup != NULL && setup->list != NULL && i < setup->list->irqs; i++) {
        StartListIrq grant;

        start_list_irq(setup->list, i, &grant);
        if (grant.component != setup->index) {
            continue;
        }
        if (lines[grant.line].owner != NULL || irq_register(grant.line, top_half, NULL) != IrqOk) {
            component_irqs_release(component);
            return false;
        }
        lines[grant.line].owner = component;
        lines[grant.line].generation = component->generation;
        lines[grant.line].channel = grant.id;
    }

    return true;
}

void component_irqs_open(const Component *component)
{
    for (uint32_t line = 0; line < IRQ_LINES; line++) {
        if (lines[line].owner == component) {
            irq_unmask(line);
        }
    }
}

bool component_irq_ack(const Component *component, uint32_t channel)
{
    for (uint32_t line = 0; line < IRQ_LINES; line++) {
        if (lines[line].owner == component && lines[line].channel == channel) {
            irq_unmask(line);
            return true;
        }
    }

    return false;
}

void component_irqs_release(const Component *component)
{
    for (uint32_t line = 0; line < IRQ_LINES; line++) {
        if (lines[line].owner != component) {
            continue;
        }

        uint32_t flags = cpu_interrupts_save();

        irq_unregister(line);
        fired &= (uint16_t) ~(1U << line);

        cpu_interrupts_restore(flags);

        lines[line].owner = NULL;
    }
}

void component_irqs_serve(void)
{
    uint32_t flags = cpu_interrupts_save();
    uint16_t now = fired;

    fired = 0;
    cpu_interrupts_restore(flags);

    for (uint32_t line = 0; now != 0; line++, now >>= 1) {
        if ((now & 1U) != 0 && lines[line].owner != NULL) {
            component_notify_from_kernel(lines[line].owner, lines[line].generation,
                                         lines[line].channel);
        }
    }
}
