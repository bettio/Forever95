/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMPONENT_H_
#define _COMPONENT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "boot_objects.h"
#include "component_abi.h"
#include "component_elf.h"
#include "component_pci.h"
#include "phys.h"
#include "process.h"
#include "start_list.h"
#include "trap_frame.h"
#include "tss.h"
#include "wait_queue.h"

/*
 * A native component (ADR-176): a process of the pool that is no Win32
 * program, built from a static ELF image, with one thread entered at the
 * image's entry and a page of its own for its message registers. It reaches
 * the kernel only through the component calls (component_calls.c). What it
 * is beyond its process lives here, in a table taken at boot, one entry for
 * every component a start list may name: a restart takes a new one only once
 * the old process has gone.
 */

#define COMPONENT_CAPACITY START_LIST_COMPONENTS_MAX

/* Microkit's default stack is 8 KiB; a stack here is a whole reservation. */
#define COMPONENT_STACK_SIZE_DEFAULT 0x10000U

#define COMPONENT_REGIONS_CAPACITY START_LIST_REGIONS_MAX
#define COMPONENT_MAPS_MAX 16U

/*
 * A memory region components share (ADR-177): frames taken, zeroed, when the
 * list starts, mapped into each component that names it, and given back with
 * the last of those to go.
 */
typedef struct ComponentRegion
{
    bool in_use;
    /* Its list is still being started: it stays without a mapper, for one that starts later. */
    bool starting;
    PhysAllocator *allocator;
    PhysRange frames;
    /* The started components that map it. */
    uint32_t references;
} ComponentRegion;

struct Component;

/*
 * One end of a channel, as the component holding it sees it: the component at
 * the other end, as it was when the channel was made, and the id the channel
 * has there.
 */
typedef struct
{
    struct Component *peer;
    uint32_t peer_generation;
    uint32_t peer_id;
} ComponentLink;

typedef struct Component
{
    bool in_use;
    /*
     * Counts the entry's reservations, so that a channel to a component that
     * has gone, whose entry another has taken since, reaches nobody.
     */
    uint32_t generation;
    char name[COMPONENT_NAME_SIZE];
    /* NULL until it starts; a start list reserves its components first. */
    Win32Process *process;
    /* Its thread waits here for its next event. */
    WaitQueue waiting;
    /* It has waited at least once: its init() is done, and it is ready. */
    bool ready;
    /* Its process has ended: nothing reaches it any more. */
    bool ended;
    /* A restart is ending it, which init asked for and is not told of (ADR-184). */
    bool ending;
    /* It had nothing to do here and left by itself, which is no failure (ADR-694). */
    bool left;
    ComponentLink links[COMPONENT_CHANNELS];
    /* The channels it may notify on, and those it may call on, one bit each. */
    uint64_t notifies;
    uint64_t calls;
    /* The channels notified while it did not wait, which its next wait takes. */
    uint64_t pending;
    /* The channel a timed wait inside an entry point is for, or COMPONENT_NO_CHANNEL (ADR-572). */
    uint32_t awaiting;
    /* The timeout it asked for (ADR-694): its channel, or COMPONENT_NO_CHANNEL, and its tick. */
    uint32_t timeout_channel;
    uint32_t timeout_at;
    /* The threads of the components calling it, in the order they called. */
    WaitQueue callers;
    /* The call it took and has not answered yet, and that caller's reservation then. */
    struct Component *serving;
    uint32_t serving_generation;
    /* Its own call, while it waits for the answer: the callee's id for the channel, and the message
     * info. */
    uint32_t call_id;
    uint32_t call_msginfo;
    /* The regions it maps, each counting it until it goes. */
    ComponentRegion *mapped[COMPONENT_MAPS_MAX];
    uint32_t mapped_len;
    /* The catalog it was started from, which the modules it reads come from. */
    const BootObjectCatalog *catalog;
    /* The ports its list gave it, as the TSS's map takes them (ADR-193, ADR-571). */
    TssPorts ports;
    /* The PCI functions it has master the bus, by their place in the kernel's table (ADR-571). */
    uint32_t masters[START_LIST_PCI_IOPORTS_MAX];
    uint32_t masters_len;
    /* Whether its list gave it the BIOS's megabyte (ADR-401). */
    bool bios;
    /* Whether its list lets it map a framebuffer (ADR-402). */
    bool framebuffer;
} Component;

typedef enum
{
    ComponentStartOk,
    ComponentStartBadImage,
    ComponentStartBadPatch,
    ComponentStartBadMap,
    ComponentStartNoRoom,
    ComponentStartNoMemory,
    ComponentStartIrqTaken
} component_start_error_t;

/*
 * What the start list says of one component beyond its image (ADR-177): its
 * patches, and the maps of its regions; with list NULL, nothing.
 */
typedef struct
{
    const StartList *list;
    /* Its place in the list, which its maps name it by. */
    uint32_t index;
    uint32_t first_patch;
    uint32_t patches;
    /* The list's regions, by their place in it. */
    ComponentRegion *const *regions;
    /* Where the list's PCI port grants found their ports, by their place in it, or NULL. */
    const ComponentPciPorts *pci_ports;
    /* The line each of its PCI interrupts found, or PCI_NO_LINE, by their place in it, or NULL. */
    const uint32_t *pci_lines;
} ComponentSetup;

/**
 * @brief Take the components' table from frames, once, at boot
 */
bool components_boot(PhysAllocator *allocator);

/**
 * @brief How many components exist, ended or not, until their processes are reaped
 */
uint32_t components_live(void);

/**
 * @brief Whether a component waits for a channel inside an entry point (ADR-572): a device's
 *        transfer under way, which no user is waited for while it lasts
 */
bool components_awaiting(void);

/**
 * @brief How many shared regions hold frames
 */
uint32_t component_regions_live(void);

/**
 * @brief Take a region of pages, zeroed, or NULL when there is no room
 *
 * @param physical Whether a component is told its physical address (ADR-381):
 *        then one range an ISA device reaches, below 16 MiB, aligned to the
 *        power of two that holds it, so that it crosses no boundary a DMA
 *        controller counts within
 */
ComponentRegion *component_region_take(PhysAllocator *allocator, uint32_t pages, bool physical);

/**
 * @brief Give a region's frames back if no started component maps it
 */
void component_region_settle(ComponentRegion *region);

/**
 * @brief Count the kernel as one more holder of a region, for as long as it reads it
 */
void component_region_hold(ComponentRegion *region);

/**
 * @brief Drop the kernel's hold on a region, giving its frames back if nothing else holds it
 */
void component_region_unhold(ComponentRegion *region);

/**
 * @brief Notify a component from the kernel's end of one of its channels (ADR-178)
 *
 * @param generation The component's reservation when the channel was made: a
 *        component ended since, or whose entry another has taken, hears nothing
 */
void component_notify_from_kernel(Component *component, uint32_t generation, uint32_t channel);

/**
 * @brief Take an entry for a component about to start, or NULL if none is free
 *
 * Its channels can be made, and notifications reach it, before it starts.
 */
Component *component_reserve(const char *name);

/**
 * @brief Take the name of the first component that ended after it was ready
 *        and that init has not been told of yet (ADR-184)
 *
 * @return false when there is none
 */
bool component_end_take(char name[COMPONENT_NAME_SIZE]);

/**
 * @brief The queue init waits on until a component ends
 */
WaitQueue *component_end_waiters(void);

/**
 * @brief Whether the machine shuts down: no end is told any more
 */
bool component_ends_silenced(void);

/**
 * @brief Tell no end any more, and let every waiter go: the machine shuts down
 */
void component_ends_silence(void);

/**
 * @brief Give back an entry whose component never started
 */
void component_unreserve(Component *component);

/**
 * @brief Make a channel between two reserved components (ADR-177)
 *
 * @param flags START_LIST_FIRST_NOTIFIES, START_LIST_SECOND_NOTIFIES,
 *        START_LIST_FIRST_CALLS, START_LIST_SECOND_CALLS: which end may
 *        notify the other, and which may call it
 */
void component_connect(Component *first, uint32_t first_id, Component *second, uint32_t second_id,
                       uint32_t flags);

/**
 * @brief Build a component from its image and queue its thread
 *
 * The process is built beside whatever runs: its thread is never made the
 * current one, and the space loaded before is loaded again. It is marked as
 * started by a program, so the run's end collects it once it has ended.
 *
 * @param catalog The boot's objects: the modules it may read (0xE004)
 * @param component Its entry, reserved, which keeps it on failure
 * @param image Its ELF file, a boot object
 * @param stack_size Its stack, rounded up to a whole reservation
 * @param setup What to write into its image once it is loaded, as Microkit's
 *        tool writes into its images, each patch landing in a segment; and
 *        which regions it maps where; or NULL
 * @param[out] process_out Receives its process
 * @param[out] image_error_out Receives why its image was refused
 */
component_start_error_t component_start(PhysAllocator *allocator, const BootObjectCatalog *catalog,
                                        Component *component, PhysRange image, uint32_t stack_size,
                                        const ComponentSetup *setup, Win32Process **process_out,
                                        component_elf_error_t *image_error_out);

/**
 * @brief The component a process is, or NULL for a Win32 program
 */
Component *component_of(const Win32Process *process);

/**
 * @brief Whether its thread waits for an event now
 */
bool component_waiting(const Component *component);

/**
 * @brief Every entry in use, one after another
 *
 * @param after The entry before, or NULL for the first
 * @return The next one, or NULL after the last
 */
Component *component_next(const Component *after);

/**
 * @brief Serve a component's call into the kernel, whatever its ID
 *
 * Anything but the component calls is refused, and the component ends.
 */
void component_calls_serve(TrapFrame *frame);

/**
 * @brief Say that a component's process has ended; the process code calls it
 *
 * Its thread leaves its wait for good, and nothing reaches it any more.
 */
void component_process_ended(Win32Process *process);

/**
 * @brief Give the entry back as its process is released; the process code calls it
 */
void component_process_released(Win32Process *process);

#ifdef __cplusplus
}
#endif

#endif /* _COMPONENT_H_ */
