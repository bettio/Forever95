/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Memory that a call keeps while it sends a program messages: whole pages,
 * where it needs more than its thread's kernel stack has to give. The program
 * may end inside a message, or leave the call by an exception, and never come
 * back to have them freed. So a room goes with its call, as a region does that
 * a call holds (ADR-674, ADR-831).
 */

#include "user32_internal.h"

#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "syscall.h"
#include "thread.h"
#include "vm.h"

/* At the start of a room's own memory, before what the call was given. */
typedef struct CallRoom
{
    struct CallRoom *next;
    PhysAllocator *allocator;
    PhysRange range;
    /* A place in the call's part of its thread's kernel stack, and the thread. */
    uint32_t local;
    uint32_t tid;
} CallRoom;

static CallRoom *rooms;

void *user32_room_take(uint32_t size)
{
    VmSpace *space = process_space();
    const TrapFrame *frame = syscall_frame();
    PhysRange range;

    if (space == NULL || frame == NULL ||
        phys_allocate_aligned_range(space->allocator, (uint32_t) sizeof(CallRoom) + size,
                                    PHYS_FRAME_SIZE, &range) != PhysOk) {
        return NULL;
    }

    CallRoom *room = phys_to_virt(range.base);

    /* The place noted is just under the call's trap frame, where no local is. */
    *room = (CallRoom) {.next = rooms,
                        .allocator = space->allocator,
                        .range = range,
                        .local = (uint32_t) (uintptr_t) frame - (uint32_t) sizeof(uint32_t),
                        .tid = thread_current()->tid};
    rooms = room;

    return room + 1;
}

/* Takes a room off the list and frees it; the link that led to it leads past it. */
static void free_at(CallRoom **link)
{
    CallRoom *room = *link;

    *link = room->next;
    phys_release_range(room->allocator, room->range);
}

void user32_room_give(void *given)
{
    for (CallRoom **link = &rooms; *link != NULL; link = &(*link)->next) {
        if (*link + 1 == (CallRoom *) given) {
            free_at(link);
            return;
        }
    }
}

void user32_rooms_left(uint32_t tid, uint32_t address)
{
    CallRoom **link = &rooms;

    while (*link != NULL) {
        if ((*link)->tid == tid && (*link)->local < address) {
            free_at(link);
        } else {
            link = &(*link)->next;
        }
    }
}
