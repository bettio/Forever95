/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "component_irq.h"

#include <stddef.h>

#include "component_pci.h"
#include "cpu.h"
#include "irq.h"
#include "libk.h"
#include "physmap.h"
#include "scheduler.h"

/*
 * A line's top half only masks it and says it fired: top halves count and
 * queue, and wake no one (ADR-351). The notification goes out where the
 * kernel serves what was left for later, scheduler_serve_pending.
 *
 * PCI cards share lines (ADR-690), and only a card's own driver can say
 * whether it raised one: so every component given the line is told, and the
 * line stays masked until each has acknowledged.
 */

/* The function of an interrupt the list gives by its line, an ISA device's. */
#define NO_FUNCTION 0xFFFFFFFFU

typedef struct
{
    /* The component given it, or NULL while the entry is free; its reservation then. */
    Component *owner;
    uint32_t generation;
    uint32_t line;
    /* Its channel for it. */
    uint32_t channel;
    /* The PCI function that raises it, by its place in the kernel's table, or NO_FUNCTION. */
    uint32_t function;
    /* Its owner was told of an interrupt and has not acknowledged it yet. */
    bool told;
    /*
     * Its owner waits for it inside an entry point (ADR-572): each interrupt
     * answers a request the owner made and waits on with a deadline of its
     * own, so neither it nor its acknowledgement is a device heard lately,
     * which would keep a run going a second past the last request (ADR-385).
     */
    bool awaited;
} ComponentIrq;

/*
 * Room for every interrupt a start list can give, in frames taken at boot: a
 * component restarted takes again only what its end gave back.
 */
#define GRANTS_CAPACITY (START_LIST_IRQS_MAX + START_LIST_PCI_IRQS_MAX)

static ComponentIrq *grants;

/* The lines that fired and are not delivered yet, a bit each; changed only with interrupts off. */
static uint16_t fired;

/*
 * A device's interrupts come a tenth of a second or so apart while it works,
 * and nothing else says a run has more to come: so a run waits a second past
 * the last one a component took or acknowledged (ADR-385). A driver that
 * starts its device acknowledges its line again, which Microkit allows, so
 * the wait covers the first.
 */
#define QUIET_TICKS 100U

static uint32_t last_heard;
static bool heard;

static void note_heard(void)
{
    last_heard = scheduler_ticks();
    heard = true;
}

static void top_half(uint32_t line, void *context, const TrapFrame *frame)
{
    (void) context;
    (void) frame;

    irq_mask(line);
    fired |= (uint16_t) (1U << line);
}

bool component_irqs_boot(PhysAllocator *allocator)
{
    uint32_t size = GRANTS_CAPACITY * (uint32_t) sizeof(ComponentIrq);
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }
    grants = phys_to_virt(range.base);
    /* Frames taken at boot hold whatever was there before. */
    memset(grants, 0, size);

    return true;
}

static bool line_given(uint32_t line)
{
    for (uint32_t i = 0; i < GRANTS_CAPACITY; i++) {
        if (grants[i].owner != NULL && grants[i].line == line) {
            return true;
        }
    }

    return false;
}

static ComponentIrq *free_entry(void)
{
    for (uint32_t i = 0; i < GRANTS_CAPACITY; i++) {
        if (grants[i].owner == NULL) {
            return &grants[i];
        }
    }

    return NULL;
}

static ComponentIrq *grant_of(const Component *component, uint32_t channel)
{
    for (uint32_t i = 0; i < GRANTS_CAPACITY; i++) {
        if (grants[i].owner == component && grants[i].channel == channel) {
            return &grants[i];
        }
    }

    return NULL;
}

/*
 * A card holds its line until its own driver quiets it, so a line let
 * through while one of its owners has an interrupt to acknowledge would only
 * fire again.
 */
static void let_through(uint32_t line)
{
    for (uint32_t i = 0; i < GRANTS_CAPACITY; i++) {
        if (grants[i].owner != NULL && grants[i].line == line && grants[i].told) {
            return;
        }
    }
    irq_unmask(line);
}

/* Only PCI functions share a line: an ISA device's, given again, already has a top half. */
static bool give(Component *component, uint32_t line, uint32_t channel, uint32_t function)
{
    ComponentIrq *grant = free_entry();
    bool shared = function != NO_FUNCTION && line_given(line);

    if (grant == NULL || (!shared && irq_register(line, top_half, NULL) != IrqOk)) {
        return false;
    }
    *grant =
        (ComponentIrq) {component, component->generation, line, channel, function, false, false};
    if (function != NO_FUNCTION) {
        component_pci_interrupt(function, true);
    }

    return true;
}

bool component_irqs_grant(Component *component, const ComponentSetup *setup)
{
    if (setup == NULL || setup->list == NULL) {
        return true;
    }

    bool given = true;

    for (uint32_t i = 0; given && i < setup->list->irqs; i++) {
        StartListIrq grant;

        start_list_irq(setup->list, i, &grant);
        given =
            grant.component != setup->index || give(component, grant.line, grant.id, NO_FUNCTION);
    }
    for (uint32_t i = 0; given && setup->pci_lines != NULL && i < setup->list->pci_irqs; i++) {
        StartListPciIrq grant;

        start_list_pci_irq(setup->list, i, &grant);
        given = grant.component != setup->index || setup->pci_lines[i] == PCI_NO_LINE ||
                give(component, setup->pci_lines[i], grant.id,
                     setup->pci_ports[grant.pci_ioport].function);
    }
    if (!given) {
        component_irqs_release(component);
    }

    return given;
}

void component_irqs_open(const Component *component)
{
    for (uint32_t i = 0; i < GRANTS_CAPACITY; i++) {
        if (grants[i].owner == component) {
            let_through(grants[i].line);
        }
    }
}

bool component_irq_ack(const Component *component, uint32_t channel)
{
    ComponentIrq *grant = grant_of(component, channel);

    if (grant == NULL) {
        return false;
    }
    grant->told = false;
    let_through(grant->line);
    if (!grant->awaited) {
        note_heard();
    }

    return true;
}

void component_irq_awaited(const Component *component, uint32_t channel)
{
    ComponentIrq *grant = grant_of(component, channel);

    if (grant != NULL) {
        grant->awaited = true;
    }
}

bool component_irq_channel(const Component *component, uint32_t channel)
{
    return grant_of(component, channel) != NULL;
}

void component_irqs_release(const Component *component)
{
    uint16_t given = 0;

    for (uint32_t i = 0; i < GRANTS_CAPACITY; i++) {
        if (grants[i].owner != component) {
            continue;
        }
        /* Before the line goes to its other owners: nobody quiets this card any more. */
        if (grants[i].function != NO_FUNCTION) {
            component_pci_interrupt(grants[i].function, false);
        }
        given |= (uint16_t) (1U << grants[i].line);
        grants[i].owner = NULL;
    }

    for (uint32_t line = 0; given != 0; line++, given >>= 1) {
        if ((given & 1U) == 0) {
            continue;
        }
        if (line_given(line)) {
            let_through(line);
            continue;
        }

        uint32_t flags = cpu_interrupts_save();

        irq_unregister(line);
        fired &= (uint16_t) ~(1U << line);

        cpu_interrupts_restore(flags);
    }
}

static void tell_owners(uint32_t line)
{
    for (uint32_t i = 0; i < GRANTS_CAPACITY; i++) {
        if (grants[i].owner == NULL || grants[i].line != line) {
            continue;
        }
        grants[i].told = true;
        component_notify_from_kernel(grants[i].owner, grants[i].generation, grants[i].channel);
        if (!grants[i].awaited) {
            note_heard();
        }
    }
}

void component_irqs_serve(void)
{
    uint32_t flags = cpu_interrupts_save();
    uint16_t now = fired;

    fired = 0;
    cpu_interrupts_restore(flags);

    for (uint32_t line = 0; now != 0; line++, now >>= 1) {
        if ((now & 1U) != 0) {
            tell_owners(line);
        }
    }
}

bool component_irqs_recent(void)
{
    if (!heard || scheduler_ticks() - last_heard >= QUIET_TICKS) {
        return false;
    }
    for (uint32_t i = 0; i < GRANTS_CAPACITY; i++) {
        if (grants[i].owner != NULL) {
            return true;
        }
    }

    return false;
}
