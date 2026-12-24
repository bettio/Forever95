/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VM86_LOW_H_
#define _VM86_LOW_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "phys.h"
#include "vm.h"

/** What real-mode code addresses, the HMA aside. */
#define VM86_LOW_SIZE 0x00100000U
/** The video memory in it that can be other pages than its own. */
#define VM86_VIDEO_START 0x000A0000U
#define VM86_VIDEO_PAGES 16U

struct SharedObject;

/**
 * A process's own low megabyte (ADR-271): a first page table of its own,
 * whose first 256 entries are user pages over one zeroed megabyte and whose
 * others are the kernel's. All zero is none. Physical, it is the machine's
 * own first megabyte instead (ADR-401), which is never given back.
 */
typedef struct Vm86Low
{
    PhysRange table;
    PhysRange memory;
    bool physical;
    /** The mapping whose pages its video memory is, held for that long, or NULL (ADR-358). */
    struct SharedObject *video;
} Vm86Low;

/**
 * @brief Serve SYSCALL_LOW_MEGABYTE for a space: its own low megabyte, once
 *
 * @return 0, also for a space that has one already, or ERROR_NOT_ENOUGH_MEMORY
 */
uint32_t vm86_low_give(VmSpace *space, Vm86Low *low);

typedef enum
{
    Vm86PhysicalGiven,
    /* Another space holds it. */
    Vm86PhysicalBusy,
    Vm86PhysicalNoMemory,
    /* The space has a megabyte of its own. */
    Vm86PhysicalOwnCopy
} vm86_physical_t;

/**
 * @brief The machine's own first megabyte for a space, linear 0 to 1 MiB over
 *        physical 0 to 1 MiB: the real interrupt table, the BIOS's data, the
 *        video memory and the ROMs (ADR-401)
 *
 * One space holds it at a time, as they would all share the one interrupt
 * table and BIOS. A space that holds it already is given it again.
 */
vm86_physical_t vm86_low_give_physical(VmSpace *space, Vm86Low *low);

/**
 * @brief Whether a space holds the machine's own first megabyte
 */
bool vm86_low_physical_held(void);

/**
 * @brief Make the video memory of a space's own low megabyte other pages (ADR-358)
 *
 * The monitor itself reads a program's instructions and stack in the
 * megabyte's own memory: code there that it has to emulate is not found.
 *
 * @param frames The frame of each page, 0 for none there, or NULL for the megabyte's own
 * @param video The mapping they belong to, whose reference is given to @p low, or NULL
 */
void vm86_low_show(VmSpace *space, Vm86Low *low, const uint32_t *frames,
                   struct SharedObject *video);

/**
 * @brief Put the kernel's first table back in the directory and give the frames back
 *
 * Stops the machine if the private table's upper entries are no longer the
 * kernel's: nothing may have changed them.
 */
void vm86_low_release(VmSpace *space, Vm86Low *low);

#ifdef __cplusplus
}
#endif

#endif /* _VM86_LOW_H_ */
