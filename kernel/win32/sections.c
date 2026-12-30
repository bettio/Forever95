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
#include "user_startup.h"
#include "wait_queue.h"

/*
 * A critical section, whose state Windows 95 keeps out of the program's
 * structure: the structure only names the object (ADR-160). The object also
 * remembers where the structure was, so initializing a structure that names a
 * live section deletes that section only if it is this structure's own.
 *
 * Who has the section is in the program's own table (USER_SECTIONS), and the
 * object has who waits for it (ADR-1000). A section past that table, or one
 * that came when there was no memory for more of it, has both here, and every
 * Enter and Leave of it comes to the kernel.
 */
typedef struct
{
    bool in_table;
    /*
     * It was handed on when nobody waited yet: whoever wanted it was still on
     * the way here, and has it without waiting.
     */
    bool handed;
    /* Of one that is not in the table. */
    uint32_t owner_tid;
    uint32_t recursion;
    uint32_t address;
    WaitQueue waiters;
} Section;

/* A section's entry in the program's table, as KERNEL32's own code has it. */
typedef struct
{
    uint32_t name;
    uint32_t wanted;
    uint32_t owner;
    uint32_t again;
} SectionEntry;

_Static_assert(sizeof(SectionEntry) == 1U << USER_SECTION_SIZE_SHIFT &&
                   offsetof(SectionEntry, name) == USER_SECTION_NAME &&
                   offsetof(SectionEntry, wanted) == USER_SECTION_WANTED &&
                   offsetof(SectionEntry, owner) == USER_SECTION_OWNER &&
                   offsetof(SectionEntry, again) == USER_SECTION_AGAIN,
               "both sides have the same entry");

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
_Static_assert(SECTION_NAME_SLOT_MASK == USER_SECTION_INDEX_MASK,
               "a name's low bits are its entry's place");
_Static_assert((SECTION_NAME_FLAG & USER_SECTION_NOBODYS) == 0, "entry 0 has no section's name");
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

static bool set_entry(uint32_t name, const SectionEntry *entry)
{
    uint32_t index = name & SECTION_NAME_SLOT_MASK;

    return process_copy_out(
        (void *) (uintptr_t) (USER_SECTIONS + (index << USER_SECTION_SIZE_SHIFT)), entry,
        sizeof(*entry));
}

static bool enter_into_table(uint32_t name)
{
    const SectionEntry entry = {name, USER_SECTION_UNWANTED, 0, 0};

    return process_reach_section(name & SECTION_NAME_SLOT_MASK) && set_entry(name, &entry);
}

uint32_t section_create(uint32_t address)
{
    ObjectPoolRef ref;
    Section *section = object_pool_alloc(&sections, SECTION_TYPE, current_pid(), &ref);

    if (section == NULL) {
        return 0;
    }

    uint32_t name = section_name(ref);

    section->in_table = enter_into_table(name);
    section->handed = false;
    section->owner_tid = 0;
    section->recursion = 0;
    section->address = address;
    wait_queue_init(&section->waiters);

    return name;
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
        if (section->in_table) {
            /* An old name finds nothing there from now on, and asks the kernel. */
            (void) set_entry(name, &(SectionEntry) {0, 0, 0, 0});
        }
        object_pool_free(&sections, ref);
    }

    return true;
}

/*
 * A thread that has to wait is handed the section by the leave that frees
 * it, so the order is fair and a woken waiter never has to try again.
 */
static void wait_for(Section *section, uint32_t name)
{
    Thread *current = thread_current();

    wait_queue_push(&section->waiters, current);
    current->wait.kind = ThreadWaitSection;
    current->wait.target = name;
    current->wait.has_deadline = false;
    scheduler_block();
}

/*
 * Between a program's count and its call here others may have run, and the
 * leave that this thread waits for may have been one of them. Then nobody was
 * waiting, and the section is kept for it.
 */
bool section_wait(uint32_t name)
{
    ObjectPoolRef ref;
    Section *section = find_section(name, &ref);

    if (section == NULL || !section->in_table) {
        return false;
    }

    if (section->handed) {
        section->handed = false;
    } else {
        wait_for(section, name);
    }

    return true;
}

/*
 * A thread that was ended while it waited is out of the queue, but the program
 * goes on counting it, and nothing could take it off the count without a
 * moment at which two threads believe that they have the section. So from then
 * on each leave of it comes here and finds nobody, and each enter after it has
 * what was kept.
 */
void section_next(uint32_t name)
{
    ObjectPoolRef ref;
    Section *section = find_section(name, &ref);

    if (section == NULL || !section->in_table) {
        return;
    }

    Thread *next = wait_queue_pop(&section->waiters);

    if (next != NULL) {
        scheduler_wake(next, 0);
    } else {
        section->handed = true;
    }
}

bool section_enter(uint32_t name)
{
    ObjectPoolRef ref;
    Section *section = find_section(name, &ref);
    Thread *current = thread_current();

    if (section == NULL || section->in_table) {
        return false;
    }

    if (section->owner_tid == 0) {
        section->owner_tid = current->tid;
        section->recursion = 1;
    } else if (section->owner_tid == current->tid) {
        section->recursion++;
    } else {
        wait_for(section, name);
    }

    return true;
}

/* A thread that does not own the section changes nothing. */
void section_leave(uint32_t name)
{
    ObjectPoolRef ref;
    Section *section = find_section(name, &ref);

    if (section == NULL || section->in_table || section->owner_tid != thread_current()->tid ||
        section->recursion == 0) {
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
