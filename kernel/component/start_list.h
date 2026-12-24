/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _START_LIST_H_
#define _START_LIST_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "component_abi.h"

/*
 * The boot image's start list (ADR-177): the components to start, in the
 * order to start them, the channels between them, the memory regions they
 * share and where each maps them, the ports and interrupts each is given, the
 * regions whose physical addresses each is told, and the patches written into
 * each once its image is loaded. tools/start_list.py makes it from a Microkit
 * system description. Pure: it checks the module's structure and hands out
 * its entries.
 *
 * The layout, little-endian: a header ("F95S", version, components, channels,
 * regions, maps, ports, interrupts, addresses, PCI port grants, PCI
 * interrupts, patches, data bytes), then each of those in that order, and the
 * patches' data.
 */

#define START_LIST_MODULE_NAME "START.LST"
#define START_LIST_VERSION 7U
#define START_LIST_COMPONENTS_MAX 16U
#define START_LIST_PRIORITY_MAX 254U
#define START_LIST_STACK_MIN 0x1000U
#define START_LIST_STACK_MAX 0x1000000U
#define START_LIST_PATCHES_MAX 1024U
#define START_LIST_PATCH_MAX 0x1000U
#define START_LIST_CHANNELS_MAX (START_LIST_COMPONENTS_MAX * COMPONENT_CHANNELS / 2U)

#define START_LIST_REGIONS_MAX 32U
#define START_LIST_REGION_PAGES_MAX 0x1000U
#define START_LIST_MAPS_MAX 64U
/* Where a map may start: a reservation's boundary. */
#define START_LIST_MAP_GRANULARITY 0x10000U

/*
 * The ports a component may be given (ADR-193): those of the two ATA
 * channels, and since ADR-380 the Sound Blaster 16's, since ADR-384 the DMA
 * controller's channel 5 and since ADR-729 an FM chip's; the first 0x400 are
 * all the TSS's map covers.
 * T3b widens it with each device it brings.
 */
#define START_LIST_IOPORTS_MAX 16U
#define START_LIST_IO_PORTS 0x400U
#define START_LIST_IO_MAP_BYTES (START_LIST_IO_PORTS / 8U)

/*
 * A component's grants beyond Microkit's (ADR-401), one component of a list
 * at most: the BIOS's megabyte, where the machine's own real-mode code runs
 * in virtual-8086 mode, and with it every port below 0x400 that neither the
 * kernel nor another component of the list owns, which a video BIOS may use.
 */
#define START_LIST_BIOS 0x1U
#define START_LIST_UNOWNED_PORTS 0x2U
/* A framebuffer the component may map (ADR-402): physical memory with no RAM in it. */
#define START_LIST_FRAMEBUFFER 0x4U

/*
 * The interrupts a component may be given (ADR-380): lines of the 8259s, each
 * to one component, a channel of its own; the lines no kernel driver uses
 * and a device T3b brings needs (the Sound Blaster 16's 5). Only an
 * edge-triggered line, as an ISA device raises it.
 */
#define START_LIST_IRQS_MAX 16U
#define START_LIST_IRQ_LINES 16U
#define START_LIST_IRQ_EDGE 0x1U

/*
 * A region whose physical address a component is told (ADR-381): the kernel
 * takes it as one range a device can reach, and writes its address, four
 * bytes or eight, at a symbol of the component's.
 */
#define START_LIST_PADDRS_MAX 32U
#define START_LIST_PHYSICAL_PAGES_MAX 0x100U

/*
 * A PCI port grant (ADR-571): a slice of one I/O register of the first
 * function a match names, found when the kernel starts the list, its first
 * port written at a symbol of the component's. A register holds 256 ports
 * at most, and the I/O space has 65,536.
 */
#define START_LIST_PCI_IOPORTS_MAX 16U
#define START_LIST_PCI_BARS 6U
#define START_LIST_PCI_PORTS_MAX 0x100U
#define START_LIST_PCI_IO_SPACE 0x10000U
/* The function masters the bus while its component runs; its symbol is eight bytes, not four. */
#define START_LIST_PCI_BUS_MASTER 0x1U
#define START_LIST_PCI_WIDE_SYMBOL 0x2U

/*
 * A PCI interrupt (ADR-690): that of the function one of the component's PCI
 * port grants found, on whichever 8259 line the firmware gave it, which the
 * kernel writes at a symbol of the component's. A port grant has one at most.
 */
#define START_LIST_PCI_IRQS_MAX START_LIST_PCI_IOPORTS_MAX
/* Its line's symbol is eight bytes, not four. */
#define START_LIST_PCI_IRQ_WIDE_SYMBOL 0x1U

/* Which end of a channel may notify the other, and which may call it. */
#define START_LIST_FIRST_NOTIFIES 0x1U
#define START_LIST_SECOND_NOTIFIES 0x2U
#define START_LIST_FIRST_CALLS 0x4U
#define START_LIST_SECOND_CALLS 0x8U

typedef enum
{
    StartListOk,
    StartListTruncated,
    StartListBadMagic,
    StartListBadVersion,
    StartListBadCounts,
    StartListBadName,
    StartListBadComponent,
    StartListBadOrder,
    StartListBadChannel,
    StartListBadRegion,
    StartListBadMap,
    StartListBadIoport,
    StartListBadIrq,
    StartListBadPaddr,
    StartListBadPatch,
    StartListBadPciIoport,
    StartListBadPciIrq
} start_list_error_t;

typedef struct
{
    char name[COMPONENT_NAME_SIZE];
    char image[COMPONENT_NAME_SIZE];
    uint32_t priority;
    uint32_t stack_size;
    uint32_t first_patch;
    uint32_t patches;
    uint32_t flags;
} StartListComponent;

/* A channel's two ends, each a component's place in the list and its id for the channel. */
typedef struct
{
    uint32_t first;
    uint32_t first_id;
    uint32_t second;
    uint32_t second_id;
    uint32_t flags;
} StartListChannel;

/* A memory region, frames taken when the list starts. */
typedef struct
{
    uint32_t pages;
} StartListRegion;

/* A region in a component, at an address, read-only or read-write. */
typedef struct
{
    uint32_t component;
    uint32_t region;
    uint32_t address;
    bool writable;
} StartListMap;

/* Ports a component is given: its place in the list, its id for them, the first and how many. */
typedef struct
{
    uint32_t component;
    uint32_t id;
    uint32_t base;
    uint32_t size;
} StartListIoport;

/* An interrupt a component is given: its place in the list, its channel for it, the line, flags. */
typedef struct
{
    uint32_t component;
    uint32_t id;
    uint32_t line;
    uint32_t flags;
} StartListIrq;

/* A region's physical address, written into a component: its place, the region, where, how long. */
typedef struct
{
    uint32_t component;
    uint32_t region;
    uint32_t address;
    uint32_t length;
} StartListPaddr;

/*
 * A PCI port grant: its component's place, its I/O port id, the register,
 * the slice's offset and size, flags, the match (vendor and device
 * 0xFFFF for any, class, subclass, the programming interface under its
 * mask), and where its first port is written, 0 for nowhere.
 */
typedef struct
{
    uint32_t component;
    uint32_t id;
    uint32_t bar;
    uint32_t flags;
    uint32_t class_code;
    uint32_t subclass;
    uint32_t prog_if;
    uint32_t prog_if_mask;
    uint32_t vendor;
    uint32_t device_id;
    uint32_t offset;
    uint32_t size;
    uint32_t address;
} StartListPciIoport;

/*
 * A PCI interrupt: its component's place, its channel for it, the port
 * grant's place in the list, flags, and where its line is written, 0 for
 * nowhere.
 */
typedef struct
{
    uint32_t component;
    uint32_t id;
    uint32_t pci_ioport;
    uint32_t flags;
    uint32_t address;
} StartListPciIrq;

typedef struct
{
    uint32_t address;
    uint32_t data_offset;
    uint32_t length;
} StartListPatch;

typedef struct
{
    const uint8_t *bytes;
    uint32_t components;
    uint32_t channels;
    uint32_t regions;
    uint32_t maps;
    uint32_t ioports;
    uint32_t irqs;
    uint32_t paddrs;
    uint32_t pci_ioports;
    uint32_t pci_irqs;
    uint32_t patches;
    uint32_t data_size;
    size_t components_at;
    size_t channels_at;
    size_t regions_at;
    size_t maps_at;
    size_t ioports_at;
    size_t irqs_at;
    size_t paddrs_at;
    size_t pci_ioports_at;
    size_t pci_irqs_at;
    size_t patches_at;
    size_t data_at;
} StartList;

/**
 * @brief Check a start list's structure and open it
 *
 * @param bytes The module, which the list keeps pointing into
 * @param size Its size in bytes
 * @param[out] out Receives the list when it is well formed
 * @return StartListOk, or the first rule it breaks
 */
start_list_error_t start_list_read(const uint8_t *bytes, size_t size, StartList *out);

/**
 * @brief The component to start index-th, as start_list_read checked it
 */
void start_list_component(const StartList *list, uint32_t index, StartListComponent *out);

/**
 * @brief The index-th channel, as start_list_read checked it
 */
void start_list_channel(const StartList *list, uint32_t index, StartListChannel *out);

/**
 * @brief The index-th memory region, as start_list_read checked it
 */
void start_list_region(const StartList *list, uint32_t index, StartListRegion *out);

/**
 * @brief The index-th map, as start_list_read checked it
 */
void start_list_map(const StartList *list, uint32_t index, StartListMap *out);

/**
 * @brief The index-th grant of ports, as start_list_read checked it
 */
void start_list_ioport(const StartList *list, uint32_t index, StartListIoport *out);

/**
 * @brief Whether ports may be given at all: each of them one of the two ATA
 *        channels' (ADR-193) or the Sound Blaster 16's (ADR-380)
 */
bool start_list_ports_allowed(uint32_t base, uint32_t size);

/**
 * @brief The ports a component reaches: a TSS map, a bit clear for each
 *
 * Its own grants; with START_LIST_UNOWNED_PORTS, every port below 0x400 but
 * the kernel's and those the list gives another component (ADR-401).
 *
 * @return Whether any port is open
 */
bool start_list_port_map(const StartList *list, uint32_t index,
                         uint8_t map[START_LIST_IO_MAP_BYTES]);

/**
 * @brief Whether the kernel keeps a port for itself, which no component reaches
 */
bool start_list_port_kernels(uint32_t port);

/**
 * @brief The index-th interrupt given, as start_list_read checked it
 */
void start_list_irq(const StartList *list, uint32_t index, StartListIrq *out);

/**
 * @brief Whether a line may be given to a component at all (ADR-380)
 */
bool start_list_irq_allowed(uint32_t line);

/**
 * @brief The lines the list gives by number, one bit each: an ISA device's, which gives an edge
 *        and shares its line with no PCI card (ADR-690)
 */
uint16_t start_list_irq_lines(const StartList *list);

/**
 * @brief The index-th physical address written into a component, as start_list_read checked it
 */
void start_list_paddr(const StartList *list, uint32_t index, StartListPaddr *out);

/**
 * @brief The index-th PCI port grant, as start_list_read checked it
 */
void start_list_pci_ioport(const StartList *list, uint32_t index, StartListPciIoport *out);

/**
 * @brief The index-th PCI interrupt, as start_list_read checked it
 */
void start_list_pci_irq(const StartList *list, uint32_t index, StartListPciIrq *out);

/**
 * @brief Whether any component is told the region's physical address, so that the kernel
 *        takes it where a device reaches (ADR-381)
 */
bool start_list_region_physical(const StartList *list, uint32_t region);

/**
 * @brief The index-th patch, as start_list_read checked it
 */
void start_list_patch(const StartList *list, uint32_t index, StartListPatch *out);

/**
 * @brief A patch's bytes
 */
const uint8_t *start_list_patch_data(const StartList *list, const StartListPatch *patch);

/**
 * @brief The words a refused list is reported with
 */
/**
 * @brief The components a restart of one starts again: it, and every component
 *        that calls it, or calls one that does (ADR-184)
 *
 * @param index The component's place in the list
 * @param[out] members One flag for each place, set for those in
 */
void start_list_callers(const StartList *list, uint32_t index,
                        bool members[START_LIST_COMPONENTS_MAX]);

const char *start_list_error_text(start_list_error_t error);

#ifdef __cplusplus
}
#endif

#endif /* _START_LIST_H_ */
