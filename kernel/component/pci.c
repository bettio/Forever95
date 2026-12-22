/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "pci.h"

#include <stddef.h>

/* A memory register's bits below its address: the space, the type, prefetchable. */
#define BAR_IO 0x1U
#define BAR_IO_FLAGS 0x3U
#define BAR_MEMORY_FLAGS 0xFU
#define BAR_MEMORY_TYPE 0x6U
#define BAR_MEMORY_64 0x4U

/* An I/O register decodes 16 address lines at most; its upper half may read as zeros. */
#define IO_SPACE_MASK 0xFFFFU

/* The 8259s' lines; firmware writes FFh where a pin is connected to none. */
#define INTERRUPT_LINES 16U

/* An IDE controller, and its interface's bits that say each channel is in native mode. */
#define CLASS_STORAGE 0x01U
#define SUBCLASS_IDE 0x01U
#define IDE_BOTH_NATIVE 0x05U

uint32_t pci_address(uint32_t bus, uint32_t device, uint32_t function, uint32_t offset)
{
    return ((bus & 0xFFU) << 16) | ((device & 0x1FU) << 11) | ((function & 0x7U) << 8) |
           (offset & 0xFCU);
}

static uint32_t read_register(const PciConfig *config, uint32_t bus, uint32_t device,
                              uint32_t function, uint32_t offset)
{
    return config->read(config->context, pci_address(bus, device, function, offset));
}

static uint32_t function_register(const PciConfig *config, const PciFunction *function,
                                  uint32_t offset)
{
    return read_register(config, function->bus, function->device, function->function, offset);
}

static void write_function_register(const PciConfig *config, const PciFunction *function,
                                    uint32_t offset, uint32_t value)
{
    config->write(config->context,
                  pci_address(function->bus, function->device, function->function, offset), value);
}

static void describe(const PciConfig *config, uint32_t bus, uint32_t device, uint32_t function,
                     uint32_t identity, PciFunction *out)
{
    uint32_t class_register = read_register(config, bus, device, function, PCI_CLASS);
    uint32_t header = (read_register(config, bus, device, function, PCI_HEADER) >> 16) & 0xFFU;
    uint32_t interrupt = read_register(config, bus, device, function, PCI_INTERRUPT);
    uint32_t bars = 0;

    out->bus = (uint8_t) bus;
    out->device = (uint8_t) device;
    out->function = (uint8_t) function;
    out->header = (uint8_t) (header & ~PCI_HEADER_MULTIFUNCTION);
    out->vendor = (uint16_t) identity;
    out->device_id = (uint16_t) (identity >> 16);
    out->revision = (uint8_t) class_register;
    out->prog_if = (uint8_t) (class_register >> 8);
    out->subclass = (uint8_t) (class_register >> 16);
    out->class_code = (uint8_t) (class_register >> 24);
    out->interrupt_line = (uint8_t) interrupt;
    out->interrupt_pin = (uint8_t) (interrupt >> 8);

    if (out->header == PCI_HEADER_GENERAL) {
        bars = PCI_BARS;
    } else if (out->header == PCI_HEADER_BRIDGE) {
        bars = PCI_BRIDGE_BARS;
    }
    for (uint32_t i = 0; i < PCI_BARS; i++) {
        out->bars[i] =
            i < bars ? read_register(config, bus, device, function, PCI_BAR0 + 4U * i) : 0;
    }
}

/*
 * The buses still to walk, a bit each, and those walked or queued, so that
 * a bridge naming a bus twice, or one already walked, adds nothing: PCI has
 * 256 buses, so these are its own sizes, not a limit of ours.
 */
typedef struct
{
    uint32_t queued[PCI_BUSES / 32U];
    uint32_t pending[PCI_BUSES / 32U];
} BusSet;

static void queue_bus(BusSet *buses, uint32_t bus)
{
    uint32_t bit = 1U << (bus % 32U);

    if ((buses->queued[bus / 32U] & bit) == 0) {
        buses->queued[bus / 32U] |= bit;
        buses->pending[bus / 32U] |= bit;
    }
}

static bool next_bus(BusSet *buses, uint32_t *bus_out)
{
    for (uint32_t bus = 0; bus < PCI_BUSES; bus++) {
        uint32_t bit = 1U << (bus % 32U);

        if ((buses->pending[bus / 32U] & bit) != 0) {
            buses->pending[bus / 32U] &= ~bit;
            *bus_out = bus;
            return true;
        }
    }

    return false;
}

static uint32_t walk_bus(const PciConfig *config, uint32_t bus, BusSet *buses, pci_visit_t visit,
                         void *context)
{
    uint32_t visited = 0;

    for (uint32_t device = 0; device < PCI_DEVICES; device++) {
        uint32_t identity = read_register(config, bus, device, 0, PCI_VENDOR);

        if ((identity & 0xFFFFU) == PCI_NO_VENDOR) {
            continue;
        }

        uint32_t header = (read_register(config, bus, device, 0, PCI_HEADER) >> 16) & 0xFFU;
        uint32_t functions = (header & PCI_HEADER_MULTIFUNCTION) != 0 ? PCI_FUNCTIONS : 1U;

        for (uint32_t function = 0; function < functions; function++) {
            PciFunction found;

            if (function != 0) {
                identity = read_register(config, bus, device, function, PCI_VENDOR);
                if ((identity & 0xFFFFU) == PCI_NO_VENDOR) {
                    continue;
                }
            }
            describe(config, bus, device, function, identity, &found);
            if (found.header == PCI_HEADER_BRIDGE) {
                uint32_t secondary =
                    (read_register(config, bus, device, function, PCI_BUSES_REGISTER) >> 8) & 0xFFU;

                /* An unconfigured bridge names bus 0, which is walked already. */
                if (secondary != 0) {
                    queue_bus(buses, secondary);
                }
            }
            visit(context, &found);
            visited++;
        }
    }

    return visited;
}

uint32_t pci_walk(const PciConfig *config, pci_visit_t visit, void *context)
{
    BusSet buses = {{0}, {0}};
    uint32_t visited = 0;
    uint32_t bus;

    queue_bus(&buses, 0);
    while (next_bus(&buses, &bus)) {
        visited += walk_bus(config, bus, &buses, visit, context);
    }

    return visited;
}

bool pci_matches(const PciFunction *function, const PciMatch *match)
{
    return (match->vendor == PCI_ANY_ID || match->vendor == function->vendor) &&
           (match->device_id == PCI_ANY_ID || match->device_id == function->device_id) &&
           match->class_code == function->class_code && match->subclass == function->subclass &&
           ((function->prog_if ^ match->prog_if) & match->prog_if_mask) == 0;
}

uint32_t pci_interrupt_line(const PciFunction *function, uint16_t refused)
{
    uint32_t line = function->interrupt_line;

    if (function->interrupt_pin == 0 || line >= INTERRUPT_LINES || (refused & (1U << line)) != 0) {
        return PCI_NO_LINE;
    }

    return line;
}

bool pci_raises_line(const PciFunction *function, uint32_t line)
{
    if (function->class_code == CLASS_STORAGE && function->subclass == SUBCLASS_IDE &&
        (function->prog_if & IDE_BOTH_NATIVE) != IDE_BOTH_NATIVE) {
        return false;
    }

    return function->interrupt_pin != 0 && function->interrupt_line == line;
}

void pci_command_change(const PciConfig *config, const PciFunction *function, uint16_t set,
                        uint16_t clear)
{
    uint32_t command = function_register(config, function, PCI_COMMAND) & 0xFFFFU;

    write_function_register(config, function, PCI_COMMAND, (command & ~(uint32_t) clear) | set);
}

/* Ones written and read back, with the function's decoding off meanwhile. */
static uint32_t size_mask(const PciConfig *config, const PciFunction *function, uint32_t offset,
                          uint32_t original)
{
    uint32_t command = function_register(config, function, PCI_COMMAND) & 0xFFFFU;
    uint32_t mask;

    write_function_register(config, function, PCI_COMMAND,
                            command & ~(uint32_t) (PCI_COMMAND_IO | PCI_COMMAND_MEMORY));
    write_function_register(config, function, offset, 0xFFFFFFFFU);
    mask = function_register(config, function, offset);
    write_function_register(config, function, offset, original);
    write_function_register(config, function, PCI_COMMAND, command);

    return mask;
}

/*
 * Whether register @p index is the upper half of a 64-bit memory register:
 * read from the first, since an upper half's own bits could look like a
 * register's.
 */
static bool upper_half(const PciFunction *function, uint32_t index)
{
    bool upper = false;

    for (uint32_t i = 0; i < index; i++) {
        if (upper) {
            upper = false;
            continue;
        }
        upper = (function->bars[i] & BAR_IO) == 0 &&
                (function->bars[i] & BAR_MEMORY_TYPE) == BAR_MEMORY_64;
    }

    return upper;
}

bool pci_bar_read(const PciConfig *config, const PciFunction *function, uint32_t index, PciBar *out)
{
    uint32_t bars = function->header == PCI_HEADER_GENERAL  ? PCI_BARS
                    : function->header == PCI_HEADER_BRIDGE ? PCI_BRIDGE_BARS
                                                            : 0;
    uint32_t offset = PCI_BAR0 + 4U * index;
    uint32_t original;
    uint32_t mask;

    out->present = false;
    out->io = false;
    out->base = 0;
    out->size = 0;
    if (index >= bars) {
        return false;
    }
    if (upper_half(function, index)) {
        return true;
    }

    original = function_register(config, function, offset);
    mask = size_mask(config, function, offset, original);
    if ((original & BAR_IO) != 0) {
        uint32_t decoded = (mask & ~BAR_IO_FLAGS) & IO_SPACE_MASK;

        out->io = true;
        out->base = original & ~BAR_IO_FLAGS & IO_SPACE_MASK;
        out->size = decoded != 0 ? ((~decoded + 1U) & IO_SPACE_MASK) : 0;
        out->present = decoded != 0;
        return true;
    }

    uint32_t decoded = mask & ~BAR_MEMORY_FLAGS;

    if ((original & BAR_MEMORY_TYPE) == BAR_MEMORY_64 && index + 1U < bars) {
        uint32_t high = function_register(config, function, offset + 4U);

        /* Memory above 4 GiB is out of this kernel's reach. */
        if (high != 0) {
            return true;
        }
    }
    out->base = original & ~BAR_MEMORY_FLAGS;
    out->size = decoded != 0 ? ~decoded + 1U : 0;
    out->present = decoded != 0;

    return true;
}
