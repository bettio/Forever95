/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Toolhelp's process snapshot (ADR-232): CreateToolhelp32Snapshot keeps the
 * running programs as they are at the call, and Process32First and
 * Process32Next hand them out in turn, oldest first, as Windows 95's
 * KERNEL32 does (#179, #557, #558). A snapshot keeps no threads, modules or
 * heaps: Thread32First and its kin, which would read them, are not exported.
 */

#include "toolhelp.h"

#include "abi.h"
#include "handle_table.h"
#include "kernel32.h"
#include "libk.h"
#include "physmap.h"
#include "process.h"
#include "thread.h"

#define SNAPSHOTS_MAX 8U
#define TH32CS_SNAPPROCESS 0x00000002UL
/* What Windows 95 also takes alone: the entry without its file's name (PROVISIONAL). */
#define PROCESS_ENTRY_FIXED 36U
/* Each priority class's base priority, as the entry gives it. */
#define BASE_IDLE 4
#define BASE_NORMAL 8
#define BASE_HIGH 13
#define BASE_REALTIME 24

typedef struct
{
    DWORD dwSize;
    DWORD cntUsage;
    DWORD th32ProcessID;
    DWORD th32DefaultHeapID;
    DWORD th32ModuleID;
    DWORD cntThreads;
    DWORD th32ParentProcessID;
    LONG pcPriClassBase;
    DWORD dwFlags;
    char szExeFile[FILE_PATH_MAX];
} PROCESSENTRY32;

_Static_assert(sizeof(PROCESSENTRY32) == 296, "PROCESSENTRY32 is the SDK's 296 bytes");

/*
 * The programs are in frames of the snapshot's own, given back with it:
 * NULL when it was not asked for them.
 */
typedef struct
{
    bool taken;
    uint32_t count;
    uint32_t next;
    ProcessFacts *programs;
    PhysAllocator *allocator;
    PhysRange frames;
} Snapshot;

static Snapshot snapshots[SNAPSHOTS_MAX];

/* Room for every process there is now, a component among them left empty; false for no memory. */
static bool take_programs(Snapshot *snapshot)
{
    PhysAllocator *allocator = process_address_space()->allocator;
    size_t capacity = process_count();
    uint32_t size = (uint32_t) (capacity * sizeof(ProcessFacts) + PHYS_FRAME_SIZE - 1U) &
                    ~(PHYS_FRAME_SIZE - 1U);

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &snapshot->frames) !=
        PhysOk) {
        return false;
    }
    snapshot->allocator = allocator;
    snapshot->programs = phys_to_virt(snapshot->frames.base);
    /* An entry's name goes to the program whole, what follows it included. */
    memset(snapshot->programs, 0, size);
    snapshot->count = (uint32_t) process_list_programs(snapshot->programs, capacity);

    return true;
}

void toolhelp_release(void *context)
{
    Snapshot *snapshot = context;

    if (snapshot->programs != NULL) {
        phys_release_range(snapshot->allocator, snapshot->frames);
        snapshot->programs = NULL;
    }
    snapshot->taken = false;
}

/* Oldest first: PIDs only grow, where pool slots are reused. */
static void sort_by_pid(ProcessFacts *programs, uint32_t count)
{
    for (uint32_t i = 1; i < count; i++) {
        for (uint32_t j = i; j > 0 && programs[j - 1].pid > programs[j].pid; j--) {
            ProcessFacts swapped;

            memcpy(&swapped, &programs[j], sizeof(swapped));
            memcpy(&programs[j], &programs[j - 1], sizeof(swapped));
            memcpy(&programs[j - 1], &swapped, sizeof(swapped));
        }
    }
}

/*
 * Windows 95 makes a snapshot of whatever its flags name; only the processes
 * can be read here, so a snapshot without TH32CS_SNAPPROCESS holds none, as
 * one of Windows 95's holds none when it was not asked for them.
 * th32ProcessID names a process only for modules and heaps. With every slot
 * taken, or no memory for the programs, the answer is ERROR_NOT_ENOUGH_MEMORY
 * (PROVISIONAL: Windows 95's snapshots are as many as its heap holds).
 */
DWORD WINAPI k32_CreateToolhelp32Snapshot(DWORD dwFlags, DWORD th32ProcessID)
{
    Snapshot *snapshot = NULL;

    (void) th32ProcessID;
    for (uint32_t i = 0; i < SNAPSHOTS_MAX && snapshot == NULL; i++) {
        if (!snapshots[i].taken) {
            snapshot = &snapshots[i];
        }
    }
    if (snapshot == NULL) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);

        return INVALID_HANDLE_VALUE;
    }
    snapshot->taken = true;
    snapshot->next = 0;
    snapshot->count = 0;
    if ((dwFlags & TH32CS_SNAPPROCESS) != 0) {
        if (!take_programs(snapshot)) {
            snapshot->taken = false;
            thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);

            return INVALID_HANDLE_VALUE;
        }
        sort_by_pid(snapshot->programs, snapshot->count);
    }

    uint32_t handle = handle_table_add(process_handles(), Win32HandleSnapshot, snapshot);

    if (handle == WIN32_HANDLE_NONE) {
        toolhelp_release(snapshot);
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);

        return INVALID_HANDLE_VALUE;
    }

    return handle;
}

static LONG base_priority(uint32_t priority_class)
{
    switch (priority_class) {
    case IDLE_PRIORITY_CLASS:
        return BASE_IDLE;
    case HIGH_PRIORITY_CLASS:
        return BASE_HIGH;
    case REALTIME_PRIORITY_CLASS:
        return BASE_REALTIME;
    default:
        return BASE_NORMAL;
    }
}

/*
 * Process32First (PROVISIONAL): the snapshot is looked up first; then the
 * entry's dwSize must be the whole entry or more, or exactly its fixed part,
 * else ERROR_INVALID_PARAMETER; past the last program the entry after dwSize
 * is cleared and the answer is ERROR_NO_MORE_FILES; otherwise as much of the
 * entry as dwSize asks, at most all of it, is copied, and dwSize says how
 * much. Process32Next does the same from where the last call left off
 * (PROVISIONAL). cntUsage is 1 and the heap's and module's ids 0: Windows 95
 * gives its own handles there, which no call here takes back (PROVISIONAL).
 */
static BOOL walk(DWORD hSnapshot, PROCESSENTRY32 *lppe, bool first)
{
    const Win32HandleEntry *named = handle_table_find(process_handles(), hSnapshot);
    Snapshot *snapshot = named != NULL && named->type == Win32HandleSnapshot ? named->object : NULL;
    DWORD size = 0;

    if (snapshot == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }
    if (lppe == NULL || !process_copy_in(&size, &lppe->dwSize, sizeof(size)) ||
        (size < sizeof(PROCESSENTRY32) && size != PROCESS_ENTRY_FIXED)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }
    if (size > sizeof(PROCESSENTRY32)) {
        size = sizeof(PROCESSENTRY32);
    }
    if (first) {
        snapshot->next = 0;
    }

    PROCESSENTRY32 entry;

    memset(&entry, 0, sizeof(entry));
    if (snapshot->next >= snapshot->count) {
        (void) process_copy_out(&lppe->cntUsage, &entry.cntUsage, size - sizeof(DWORD));
        thread_set_last_error(ERROR_NO_MORE_FILES);

        return FALSE;
    }

    const ProcessFacts *program = &snapshot->programs[snapshot->next++];

    entry.dwSize = size;
    entry.cntUsage = 1;
    entry.th32ProcessID = program->pid;
    entry.cntThreads = program->threads;
    entry.th32ParentProcessID = program->parent_pid;
    entry.pcPriClassBase = base_priority(program->priority_class);
    memcpy(entry.szExeFile, program->path, sizeof(entry.szExeFile));
    if (!process_copy_out(lppe, &entry, size)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI k32_Process32First(DWORD hSnapshot, void *lppe)
{
    return walk(hSnapshot, lppe, true);
}

BOOL WINAPI k32_Process32Next(DWORD hSnapshot, void *lppe)
{
    return walk(hSnapshot, lppe, false);
}
