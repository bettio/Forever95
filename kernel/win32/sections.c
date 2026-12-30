/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "sections.h"

#include "frames.h"
#include "object_pool.h"
#include "process.h"
#include "scheduler.h"
#include "thread.h"
#include "wait_queue.h"

/*
 * A critical section's state, which Windows 95 keeps out of the program's
 * structure: the structure only names the object (ADR-160). The object also
 * remembers where the structure was, so initializing a structure that names a
 * live section deletes that section only if it is this structure's own.
 */
typedef struct
{
    uint32_t owner_tid;
    uint32_t recursion;
    uint32_t address;
    WaitQueue waiters;
} Section;

#define SECTION_TYPE 1U

/*
 * The sections every process has made and not deleted, the C runtime's
 * locks among them: LIBCMT makes three at start and more as it needs them,
 * MSVCRT40 four, COMCTL32 one. A large program may hold hundreds, so past
 * those the boot has memory for, more is taken a part at a time and given
 * back (ADR-810), as far as a name can say.
 */
#define SECTIONS_AT_BOOT 512U
#define SECTIONS_PART 256U
#define SECTIONS_PARTS 125U
#define SECTIONS_MOST (SECTIONS_AT_BOOT + SECTIONS_PARTS * SECTIONS_PART)

/* A name's low bits are the slot plus one, so no name is 0; bit 31 makes it no TID. */
#define SECTION_NAME_SLOT_BITS 15U
#define SECTION_NAME_SLOT_MASK ((1U << SECTION_NAME_SLOT_BITS) - 1U)
#define SECTION_NAME_FLAG 0x80000000U

_Static_assert(SECTIONS_MOST < SECTION_NAME_SLOT_MASK, "every slot fits a name's low bits");
_Static_assert((OBJECT_POOL_GENERATION_MAX << SECTION_NAME_SLOT_BITS) < SECTION_NAME_FLAG,
               "a generation never reaches the flag");

static ObjectPool sections;
static ObjectPoolPart section_parts[SECTIONS_PARTS];

bool sections_boot(PhysAllocator *allocator)
{
    if (!object_pool_boot(&sections, sizeof(Section), SECTIONS_AT_BOOT, frame_table_room,
                          allocator)) {
        return false;
    }
    object_pool_grow_by(&sections, section_parts, SECTIONS_PART, SECTIONS_MOST, frame_table_room,
                        allocator);

    return true;
}

static uint32_t current_pid(void)
{
    return process_id(thread_current()->process);
}

static uint32_t section_name(ObjectPoolRef ref)
{
    return SECTION_NAME_FLAG | (ref.generation << SECTION_NAME_SLOT_BITS) | (ref.index + 1);
}

/*
 * The name comes back from the program's memory, so it is trusted for
 * nothing: the pool proves the slot, the generation, the type and that the
 * section is this process's before it is used.
 */
static Section *find_section(uint32_t name, ObjectPoolRef *ref_out)
{
    uint32_t slot = name & SECTION_NAME_SLOT_MASK;

    if ((name & SECTION_NAME_FLAG) == 0 || slot == 0) {
        return NULL;
    }

    ref_out->index = slot - 1;
    ref_out->generation = (name & ~SECTION_NAME_FLAG) >> SECTION_NAME_SLOT_BITS;

    return object_pool_find(&sections, *ref_out, SECTION_TYPE, current_pid());
}

uint32_t section_create(uint32_t address)
{
    ObjectPoolRef ref;
    Section *section = object_pool_alloc(&sections, SECTION_TYPE, current_pid(), &ref);

    if (section == NULL) {
        return 0;
    }

    section->owner_tid = 0;
    section->recursion = 0;
    section->address = address;
    wait_queue_init(&section->waiters);

    return section_name(ref);
}

bool section_is(uint32_t name, uint32_t address)
{
    ObjectPoolRef ref;
    const Section *section = find_section(name, &ref);

    return section != NULL && section->address == address;
}

/*
 * A section threads still wait on is left as it is: they are handed it as
 * before, since deleting it under them is the program's error and a stranded
 * waiter would never run again. The reap gives it back.
 */
bool section_delete(uint32_t name)
{
    ObjectPoolRef ref;
    Section *section = find_section(name, &ref);

    if (section == NULL) {
        return false;
    }

    if (wait_queue_count(&section->waiters) == 0) {
        object_pool_free(&sections, ref);
    }

    return true;
}

/*
 * A thread that has to wait is handed the section by the leave that frees
 * it, and finds itself the owner when it runs again, so the order is fair
 * and a woken waiter never has to try again.
 */
bool section_enter(uint32_t name)
{
    ObjectPoolRef ref;
    Section *section = find_section(name, &ref);
    Thread *current = thread_current();

    if (section == NULL) {
        return false;
    }

    if (section->owner_tid == 0) {
        section->owner_tid = current->tid;
        section->recursion = 1;
    } else if (section->owner_tid == current->tid) {
        section->recursion++;
    } else {
        ThreadWait *wait = &current->wait;

        wait_queue_push(&section->waiters, current);
        wait->kind = ThreadWaitSection;
        wait->target = name;
        wait->has_deadline = false;
        scheduler_block();
    }

    return true;
}

/* A thread that does not own the section changes nothing. */
void section_leave(uint32_t name)
{
    ObjectPoolRef ref;
    Section *section = find_section(name, &ref);

    if (section == NULL || section->owner_tid != thread_current()->tid || section->recursion == 0) {
        return;
    }

    if (--section->recursion != 0) {
        return;
    }

    Thread *next = wait_queue_pop(&section->waiters);

    section->owner_tid = next != NULL ? next->tid : 0;
    section->recursion = next != NULL ? 1 : 0;

    if (next != NULL) {
        scheduler_wake(next, 0);
    }
}

uint32_t sections_live(void)
{
    return object_pool_live(&sections);
}

void sections_release(const Win32Process *process)
{
    (void) object_pool_release_owner(&sections, process_id(process), NULL, NULL);
}
