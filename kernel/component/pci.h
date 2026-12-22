/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PCI_H_
#define _PCI_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The machine's PCI functions as the kernel finds them (ADR-570): bus 0 and
 * every bus behind a PCI-to-PCI bridge, each function's identity, class,
 * interrupt and base address registers. Pure: configuration space is reached
 * through PciConfig, the x86 mechanism in the kernel and a table in the host
 * tests. A driver is a component, given what its start list asks of a
 * function the kernel matched (ADR-571); nothing here drives a device.
 */

/* What PCI addresses: 256 buses, 32 devices on each, 8 functions in each device. */
#define PCI_BUSES 256U
#define PCI_DEVICES 32U
#define PCI_FUNCTIONS 8U

/* A general device's base address registers; a PCI-to-PCI bridge has the first two. */
#define PCI_BARS 6U
#define PCI_BRIDGE_BARS 2U

/* The vendor a missing function reads as: the bus's pull-ups. */
#define PCI_NO_VENDOR 0xFFFFU

/* Any vendor or device, in a match. */
#define PCI_ANY_ID 0xFFFFU

/* Configuration space's registers, by their byte offset. */
#define PCI_VENDOR 0x00U
#define PCI_COMMAND 0x04U
#define PCI_CLASS 0x08U
#define PCI_HEADER 0x0CU
#define PCI_BAR0 0x10U
#define PCI_BUSES_REGISTER 0x18U
#define PCI_INTERRUPT 0x3CU

/* No 8259 line, in pci_interrupt_line's answer: line 0 is the timer's. */
#define PCI_NO_LINE 0U

/* The command register's bits for decoding I/O and memory, and for a bus master. */
#define PCI_COMMAND_IO 0x0001U
#define PCI_COMMAND_MEMORY 0x0002U
#define PCI_COMMAND_BUS_MASTER 0x0004U
/* PCI 2.3's: the function never raises its interrupt pin. Older functions ignore it. */
#define PCI_COMMAND_INTERRUPT_OFF 0x0400U

#define PCI_HEADER_GENERAL 0x00U
#define PCI_HEADER_BRIDGE 0x01U
#define PCI_HEADER_MULTIFUNCTION 0x80U

/*
 * Configuration space, a 32-bit register at a time: an address is
 * pci_address's, the bus, device, function and register as mechanism #1
 * names them, without its enable bit. A read of a function that is missing
 * answers all ones.
 */
typedef struct
{
    uint32_t (*read)(void *context, uint32_t address);
    void (*write)(void *context, uint32_t address, uint32_t value);
    void *context;
} PciConfig;

typedef struct
{
    uint8_t bus;
    uint8_t device;
    uint8_t function;
    /* The layout of the rest of its header, without the multi-function bit. */
    uint8_t header;
    uint16_t vendor;
    uint16_t device_id;
    uint8_t class_code;
    uint8_t subclass;
    uint8_t prog_if;
    uint8_t revision;
    /* The 8259 line the firmware routed its interrupt to, and its pin (0 for none, 1 for INTA). */
    uint8_t interrupt_line;
    uint8_t interrupt_pin;
    /* The base address registers as read, a bridge's two followed by zeros. */
    uint32_t bars[PCI_BARS];
} PciFunction;

/* A base address register decoded: whether it decodes anything, which space, where and how much.
 */
typedef struct
{
    bool present;
    bool io;
    uint32_t base;
    uint32_t size;
} PciBar;

/*
 * Which functions a start list's grant names: a vendor and device, each
 * PCI_ANY_ID for any, a class and subclass, and the programming interface's
 * bits that mask selects.
 */
typedef struct
{
    uint16_t vendor;
    uint16_t device_id;
    uint8_t class_code;
    uint8_t subclass;
    uint8_t prog_if;
    uint8_t prog_if_mask;
} PciMatch;

typedef void (*pci_visit_t)(void *context, const PciFunction *function);

/**
 * @brief The address mechanism #1 gives a register: bus, device, function and its dword
 */
uint32_t pci_address(uint32_t bus, uint32_t device, uint32_t function, uint32_t offset);

/**
 * @brief Visit every function on bus 0 and on every bus behind a PCI-to-PCI bridge
 *
 * Each bus is walked once, however many bridges name it, in the order the
 * bridges are found; a device's functions past 0 only when function 0 says
 * it has more.
 *
 * @return How many functions were visited
 */
uint32_t pci_walk(const PciConfig *config, pci_visit_t visit, void *context);

/**
 * @brief Whether a function is one a match names
 */
bool pci_matches(const PciFunction *function, const PciMatch *match);

/**
 * @brief Decode a base address register, its size found by writing ones to it
 *
 * The function's decoding is turned off for that moment, so no device sees
 * the ones as an address, and its register and command are written back as
 * they were. The second half of a 64-bit memory register, a register past
 * the header's, and memory above 4 GiB, which this kernel cannot reach, are
 * not present.
 *
 * @return false for a register past the header's
 */
bool pci_bar_read(const PciConfig *config, const PciFunction *function, uint32_t index,
                  PciBar *out);

/**
 * @brief Set and clear bits of a function's command register
 *
 * Its status register shares the dword and is written with zeros, which
 * leave its write-one-to-clear bits as they are.
 */
void pci_command_change(const PciConfig *config, const PciFunction *function, uint16_t set,
                        uint16_t clear);

/**
 * @brief The 8259 line the firmware gave a function's interrupt, if a driver may have it
 *
 * @param refused The lines it may not have, one bit per IRQ, the timer's among them
 * @return PCI_NO_LINE for a function with no interrupt pin, one the firmware
 *         connected to no line, and one on a refused line
 */
uint32_t pci_interrupt_line(const PciFunction *function, uint16_t refused);

/**
 * @brief Whether a function would raise a line through its interrupt pin
 *
 * An IDE controller with a channel in compatibility mode is said to raise
 * none: that channel raises 14 or 15 as an ISA device does, and some
 * controllers stop those too on PCI_COMMAND_INTERRUPT_OFF.
 */
bool pci_raises_line(const PciFunction *function, uint32_t line);

#ifdef __cplusplus
}
#endif

#endif /* _PCI_H_ */
