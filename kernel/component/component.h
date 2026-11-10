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

#include "component_abi.h"
#include "component_elf.h"
#include "phys.h"
#include "process.h"
#include "process_pool.h"
#include "start_list.h"
#include "trap_frame.h"
#include "wait_queue.h"

/*
 * A native component (ADR-176): a process of the pool that is no Win32
 * program, built from a static ELF image, with one thread entered at the
 * image's entry and a page of its own for its message registers. It reaches
 * the kernel only through the component calls (component_calls.c). What it
 * is beyond its process lives here, in a table taken at boot, one entry for
 * every slot the pool has.
 */

#define COMPONENT_CAPACITY PROCESS_POOL_SIZE

/* Microkit's default stack is 8 KiB; a stack here is a whole reservation. */
#define COMPONENT_STACK_SIZE_DEFAULT 0x10000U

typedef struct Component
{
    bool in_use;
    char name[COMPONENT_NAME_SIZE];
    Win32Process *process;
    /* Its thread waits here for its next event. */
    WaitQueue waiting;
    /* It has waited at least once: its init() is done, and it is ready. */
    bool ready;
} Component;

typedef enum
{
    ComponentStartOk,
    ComponentStartBadImage,
    ComponentStartBadPatch,
    ComponentStartNoRoom,
    ComponentStartNoMemory
} component_start_error_t;

/* The start list's patches for one component (ADR-177), or none with list NULL. */
typedef struct
{
    const StartList *list;
    uint32_t first;
    uint32_t count;
} ComponentPatches;

/**
 * @brief Take the components' table from frames, once, at boot
 */
bool components_boot(PhysAllocator *allocator);

/**
 * @brief How many components exist, ended or not, until their processes are reaped
 */
uint32_t components_live(void);

/**
 * @brief Build a component from its image and queue its thread
 *
 * The process is built beside whatever runs: its thread is never made the
 * current one, and the space loaded before is loaded again. It is marked as
 * started by a program, so the run's end collects it once it has ended.
 *
 * @param name What it is called, cut to COMPONENT_NAME_SIZE - 1
 * @param image Its ELF file, a boot object
 * @param stack_size Its stack, rounded up to a whole reservation
 * @param patches What to write into its image once it is loaded, as Microkit's
 *        tool writes into its images; each must land in a segment
 * @param[out] process_out Receives its process
 * @param[out] image_error_out Receives why its image was refused
 */
component_start_error_t component_start(PhysAllocator *allocator, const char *name, PhysRange image,
                                        uint32_t stack_size, const ComponentPatches *patches,
                                        Win32Process **process_out,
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
 * @brief Serve a component's call into the kernel, whatever its ID
 *
 * Anything but the component calls is refused, and the component ends.
 */
void component_calls_serve(TrapFrame *frame);

/**
 * @brief Give the entry back as its process is released; the process code calls it
 */
void component_process_released(Win32Process *process);

#ifdef __cplusplus
}
#endif

#endif /* _COMPONENT_H_ */
