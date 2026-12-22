/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMPONENT_PCI_H_
#define _COMPONENT_PCI_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "pci.h"
#include "phys.h"
#include "start_list.h"

/*
 * The machine's PCI functions, found once at boot, before any component
 * starts (ADR-570): the table the start lists' PCI grants are resolved
 * against (ADR-571). It is taken in frames at boot, sized from what the walk
 * found, so no run grows the kernel's memory and no machine is too big for
 * it.
 */

/**
 * @brief Walk the machine's PCI buses and keep what was found
 *
 * A machine that does not answer mechanism #1 has no functions.
 *
 * @return false when the table's frames could not be taken
 */
bool component_pci_boot(PhysAllocator *allocator);

/**
 * @brief How many functions the boot found
 */
uint32_t component_pci_count(void);

/**
 * @brief The index-th function found, in the walk's order, or NULL past the last
 */
const PciFunction *component_pci_function(uint32_t index);

/**
 * @brief The first function, in the walk's order, that a match names, or NULL
 */
const PciFunction *component_pci_find(const PciMatch *match);

/* Where a start list's PCI port grant found its ports (ADR-571). */
typedef struct
{
    /* Its first port, or 0 when it found none. */
    uint32_t base;
    /* The function's place in the table, when it found one. */
    uint32_t function;
} ComponentPciPorts;

/**
 * @brief Find the ports of each of a start list's PCI port grants, once, before it starts
 *
 * A grant's ports are its offset into the named I/O register of the first
 * function its match names, in the walk's order. It finds none, 0, when no
 * function matches, the register decodes no I/O or too few ports, or its
 * ports would lie below 0x400, where the fixed grants are, or take one of
 * the kernel's or an earlier grant's. A register is sized the first time a
 * grant names its function, before any component reaches it.
 */
void component_pci_resolve(const StartList *list,
                           ComponentPciPorts found[START_LIST_PCI_IOPORTS_MAX]);

/**
 * @brief One more holder, or one fewer, of a function's bus mastering (ADR-571)
 *
 * The first holder turns the function's I/O decoding and bus mastering on;
 * the last to go turns bus mastering off, so a device a driver left behind
 * reaches no memory once nobody drives it.
 */
void component_pci_master(uint32_t function, bool take);

/**
 * @brief Find the line of each of a start list's PCI interrupts, once, before it starts (ADR-690)
 *
 * The line the firmware gave the function that the interrupt's port grant
 * found, or PCI_NO_LINE: when that grant found no ports, when the function
 * raises no line, and when the line is the kernel's, an ISA device's the
 * list names, or edge-triggered on every machine.
 *
 * @param ports What component_pci_resolve found for the same list
 */
void component_pci_resolve_irqs(const StartList *list,
                                const ComponentPciPorts ports[START_LIST_PCI_IOPORTS_MAX],
                                uint32_t lines[START_LIST_PCI_IRQS_MAX]);

/**
 * @brief One more holder, or one fewer, of a function's interrupt (ADR-690)
 *
 * The first holder makes the function's line level-triggered, as PCI raises
 * it, stops every function nobody drives from raising that line, and lets
 * this one raise it; the last to go stops this one too, so a card its driver
 * left behind does not hold a line others share.
 */
void component_pci_interrupt(uint32_t function, bool take);

#ifdef __cplusplus
}
#endif

#endif /* _COMPONENT_PCI_H_ */
