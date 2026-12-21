/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "tss.h"

#include <stddef.h>

#include "gdt.h"
#include "libk.h"

/* The 32-bit TSS as the CPU reads it. Only SS0, ESP0 and the map base are used. */
typedef struct
{
    uint32_t previous_task;
    uint32_t esp0;
    uint32_t ss0;
    uint32_t esp1;
    uint32_t ss1;
    uint32_t esp2;
    uint32_t ss2;
    uint32_t cr3;
    uint32_t eip;
    uint32_t eflags;
    uint32_t eax;
    uint32_t ecx;
    uint32_t edx;
    uint32_t ebx;
    uint32_t esp;
    uint32_t ebp;
    uint32_t esi;
    uint32_t edi;
    uint32_t es;
    uint32_t cs;
    uint32_t ss;
    uint32_t ds;
    uint32_t fs;
    uint32_t gs;
    uint32_t ldt;
    uint16_t trap;
    uint16_t io_map_base;
} TaskState;

_Static_assert(sizeof(TaskState) == 104, "the 32-bit TSS is 104 bytes");
_Static_assert(offsetof(TaskState, esp0) == 4 && offsetof(TaskState, ss0) == 8,
               "the CPU reads SS0:ESP0 at offsets 4 and 8");
_Static_assert(offsetof(TaskState, io_map_base) == 102, "the I/O map base is the last word");

/*
 * The task state, and the I/O map the CPU reads past it for a port asked of
 * ring 3 (ADR-193): a port past the map, or the map's base past the limit,
 * is refused, and the byte after the map must refuse every port, as the CPU
 * reads two bytes for one port.
 */
typedef struct
{
    TaskState state;
    uint8_t io_map[TSS_IO_MAP_BYTES];
    uint8_t io_map_end;
} TaskSegment;

_Static_assert(offsetof(TaskSegment, io_map) == sizeof(TaskState),
               "the I/O map follows the task state");

static TaskSegment task_segment;
/* The process whose ports are in io_map; 0 is no process's. Its ranges above the low ports. */
static uint32_t io_map_owner;
static TssPortRange opened[TSS_HIGH_RANGES_MAX];
static uint32_t opened_count;

/* A base at the limit has no bits after it, so every port is refused. */
#define IO_MAP_NONE ((uint16_t) sizeof(TaskSegment))

void tss_init(void)
{
    memset(&task_segment, 0, sizeof(task_segment));
    task_segment.state.ss0 = GDT_SELECTOR_KERNEL_DATA;
    task_segment.state.io_map_base = IO_MAP_NONE;
    memset(task_segment.io_map, 0xFF, sizeof(task_segment.io_map));
    task_segment.io_map_end = 0xFF;

    gdt_install_task_state((uint32_t) (uintptr_t) &task_segment, sizeof(task_segment));
}

static void set_range(const TssPortRange *range, bool open)
{
    for (uint32_t port = range->base; port < (uint32_t) range->base + range->size; port++) {
        uint8_t bit = (uint8_t) (1U << (port % 8U));

        if (open) {
            task_segment.io_map[port / 8U] &= (uint8_t) ~bit;
        } else {
            task_segment.io_map[port / 8U] |= bit;
        }
    }
}

void tss_set_io_ports(uint32_t owner, const TssPorts *ports)
{
    if (ports == NULL) {
        task_segment.state.io_map_base = IO_MAP_NONE;
        return;
    }
    if (owner != io_map_owner) {
        for (uint32_t i = 0; i < opened_count; i++) {
            set_range(&opened[i], false);
        }
        memcpy(task_segment.io_map, ports->low, sizeof(ports->low));
        opened_count = ports->high_count <= TSS_HIGH_RANGES_MAX ? ports->high_count : 0;
        for (uint32_t i = 0; i < opened_count; i++) {
            opened[i] = ports->high[i];
            set_range(&opened[i], true);
        }
        io_map_owner = owner;
    }
    task_segment.state.io_map_base = (uint16_t) offsetof(TaskSegment, io_map);
}

bool tss_port_open(uint32_t port)
{
    return task_segment.state.io_map_base != IO_MAP_NONE && port < TSS_IO_PORTS &&
           (task_segment.io_map[port / 8U] & (1U << (port % 8U))) == 0;
}

void tss_set_kernel_stack(uint32_t top)
{
    task_segment.state.esp0 = top;
}

uint32_t tss_kernel_stack(void)
{
    return task_segment.state.esp0;
}
