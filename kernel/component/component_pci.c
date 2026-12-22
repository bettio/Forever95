/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "component_pci.h"

#include <stddef.h>

#include "irq.h"
#include "libk.h"
#include "pci_config.h"
#include "physmap.h"
#include "pic.h"

typedef struct
{
    PciFunction function;
    /* Its registers, decoded the first time a grant names it. */
    bool sized;
    PciBar bars[PCI_BARS];
    /* The running components holding a grant that has it master the bus. */
    uint32_t masters;
    /* The running components given its interrupt. */
    uint32_t interrupts;
} PciEntry;

static PciEntry *entries;
static uint32_t entries_len;

typedef struct
{
    uint32_t taken;
    uint32_t capacity;
} Filling;

static void count_function(void *context, const PciFunction *function)
{
    (void) context;
    (void) function;
}

/* A second walk finding more than the first, a device appearing between them, is cut short. */
static void keep_function(void *context, const PciFunction *function)
{
    Filling *filling = context;

    if (filling->taken < filling->capacity) {
        entries[filling->taken++].function = *function;
    }
}

bool component_pci_boot(PhysAllocator *allocator)
{
    entries = NULL;
    entries_len = 0;
    if (!pci_config_present()) {
        return true;
    }

    const PciConfig *config = pci_config_machine();
    uint32_t found = pci_walk(config, count_function, NULL);

    if (found == 0) {
        return true;
    }

    uint32_t size = found * (uint32_t) sizeof(PciEntry);
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }
    entries = phys_to_virt(range.base);
    /* Frames taken at boot hold whatever was there before. */
    memset(entries, 0, size);

    Filling filling = {0, found};

    (void) pci_walk(config, keep_function, &filling);
    entries_len = filling.taken;

    return true;
}

uint32_t component_pci_count(void)
{
    return entries_len;
}

const PciFunction *component_pci_function(uint32_t index)
{
    return index < entries_len ? &entries[index].function : NULL;
}

const PciFunction *component_pci_find(const PciMatch *match)
{
    for (uint32_t i = 0; i < entries_len; i++) {
        if (pci_matches(&entries[i].function, match)) {
            return &entries[i].function;
        }
    }

    return NULL;
}

static const PciBar *bar_of(uint32_t function, uint32_t index)
{
    PciEntry *entry = &entries[function];

    if (!entry->sized) {
        for (uint32_t i = 0; i < PCI_BARS; i++) {
            (void) pci_bar_read(pci_config_machine(), &entry->function, i, &entry->bars[i]);
        }
        entry->sized = true;
    }

    return &entry->bars[index];
}

static bool overlaps(uint32_t base, uint32_t size, uint32_t other_base, uint32_t other_size)
{
    return base < other_base + other_size && other_base < base + size;
}

/* Clear of the kernel's ports, the list's fixed grants and the grants found before it. */
static bool ports_free(const StartList *list, uint32_t base, uint32_t size,
                       const ComponentPciPorts *found, uint32_t index)
{
    for (uint32_t port = base; port < base + size; port++) {
        if (start_list_port_kernels(port)) {
            return false;
        }
    }
    for (uint32_t i = 0; i < list->ioports; i++) {
        StartListIoport fixed;

        start_list_ioport(list, i, &fixed);
        if (overlaps(base, size, fixed.base, fixed.size)) {
            return false;
        }
    }
    for (uint32_t i = 0; i < index; i++) {
        StartListPciIoport earlier;

        start_list_pci_ioport(list, i, &earlier);
        if (found[i].base != 0 && overlaps(base, size, found[i].base, earlier.size)) {
            return false;
        }
    }

    return true;
}

static ComponentPciPorts resolve_one(const StartList *list, const ComponentPciPorts *found,
                                     uint32_t index)
{
    ComponentPciPorts none = {0, 0};
    StartListPciIoport grant;

    start_list_pci_ioport(list, index, &grant);

    PciMatch match = {(uint16_t) grant.vendor,    (uint16_t) grant.device_id,
                      (uint8_t) grant.class_code, (uint8_t) grant.subclass,
                      (uint8_t) grant.prog_if,    (uint8_t) grant.prog_if_mask};
    uint32_t function = 0;

    while (function < entries_len && !pci_matches(&entries[function].function, &match)) {
        function++;
    }
    if (function == entries_len) {
        return none;
    }

    const PciBar *bar = bar_of(function, grant.bar);
    uint32_t base = bar->base + grant.offset;

    if (!bar->present || !bar->io || grant.offset + grant.size > bar->size ||
        base < START_LIST_IO_PORTS || base + grant.size > START_LIST_PCI_IO_SPACE ||
        !ports_free(list, base, grant.size, found, index)) {
        return none;
    }

    ComponentPciPorts ports = {base, function};

    return ports;
}

void component_pci_resolve(const StartList *list,
                           ComponentPciPorts found[START_LIST_PCI_IOPORTS_MAX])
{
    for (uint32_t i = 0; i < START_LIST_PCI_IOPORTS_MAX; i++) {
        found[i].base = 0;
        found[i].function = 0;
    }
    for (uint32_t i = 0; i < list->pci_ioports; i++) {
        found[i] = resolve_one(list, found, i);
    }
}

void component_pci_master(uint32_t function, bool take)
{
    if (function >= entries_len) {
        return;
    }

    PciEntry *entry = &entries[function];

    if (take) {
        if (entry->masters++ == 0) {
            pci_command_change(pci_config_machine(), &entry->function,
                               PCI_COMMAND_IO | PCI_COMMAND_BUS_MASTER, 0);
        }
        return;
    }
    if (entry->masters != 0 && --entry->masters == 0) {
        pci_command_change(pci_config_machine(), &entry->function, 0, PCI_COMMAND_BUS_MASTER);
    }
}

void component_pci_resolve_irqs(const StartList *list,
                                const ComponentPciPorts ports[START_LIST_PCI_IOPORTS_MAX],
                                uint32_t lines[START_LIST_PCI_IRQS_MAX])
{
    uint16_t refused =
        (uint16_t) (PIC_EDGE_ONLY_LINES | irq_lines_taken() | start_list_irq_lines(list));

    for (uint32_t i = 0; i < START_LIST_PCI_IRQS_MAX; i++) {
        lines[i] = PCI_NO_LINE;
    }
    for (uint32_t i = 0; i < list->pci_irqs; i++) {
        StartListPciIrq grant;

        start_list_pci_irq(list, i, &grant);
        if (ports[grant.pci_ioport].base != 0) {
            lines[i] =
                pci_interrupt_line(&entries[ports[grant.pci_ioport].function].function, refused);
        }
    }
}

/*
 * The firmware may have left a card with its interrupt raised, one it tried
 * to start the machine from: nobody would ever quiet it.
 */
static void silence_undriven(uint32_t line)
{
    for (uint32_t i = 0; i < entries_len; i++) {
        if (entries[i].interrupts == 0 && pci_raises_line(&entries[i].function, line)) {
            pci_command_change(pci_config_machine(), &entries[i].function,
                               PCI_COMMAND_INTERRUPT_OFF, 0);
        }
    }
}

void component_pci_interrupt(uint32_t function, bool take)
{
    if (function >= entries_len) {
        return;
    }

    PciEntry *entry = &entries[function];

    if (take) {
        if (entry->interrupts++ == 0) {
            pic_set_level(entry->function.interrupt_line, true);
            silence_undriven(entry->function.interrupt_line);
            pci_command_change(pci_config_machine(), &entry->function, 0,
                               PCI_COMMAND_INTERRUPT_OFF);
        }
        return;
    }
    if (entry->interrupts != 0 && --entry->interrupts == 0) {
        pci_command_change(pci_config_machine(), &entry->function, PCI_COMMAND_INTERRUPT_OFF, 0);
    }
}
