/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "physmap.h"
#include "user_access.h"
#include "vm.h"

#define MIB (1024U * 1024U)
#define RAM_FRAMES 16U
#define RAM_SIZE (RAM_FRAMES * PHYS_FRAME_SIZE)

/* Four neighbouring pages, one of each kind a program can meet. */
#define RW_PAGE 0x00400000U
#define RO_PAGE (RW_PAGE + VM_PAGE_SIZE)
#define NOACCESS_PAGE (RW_PAGE + 2 * VM_PAGE_SIZE)
#define SUPERVISOR_PAGE (RW_PAGE + 3 * VM_PAGE_SIZE)

/* The frames behind them, chosen well clear of the ones the tables take. */
#define RW_FRAME 0x00108000U
#define RO_FRAME 0x00109000U
#define TOP_FRAME 0x0010A000U

#define TOP_PAGE (VM_USER_LIMIT - VM_PAGE_SIZE)
#define BELOW_FLOOR (VM_USER_BASE - VM_PAGE_SIZE)

static uint8_t ram[RAM_SIZE] __attribute__((aligned(4096)));
static PhysAllocator allocator;
static VmSpace space;

static uint8_t *frame(uint32_t pa)
{
    return phys_to_virt(pa);
}

static void with_pages(void)
{
    PhysRange usable = {1 * MIB, RAM_SIZE};

    memset(ram, 0, sizeof(ram));
    physmap_set_offset((uintptr_t) ram - 1 * MIB);
    phys_init(&allocator);
    phys_add_usable_range(&allocator, usable);

    host_expect("space created", vm_space_init(&space, &allocator) == VmOk);
    host_expect("rw", vm_map_page(&space, RW_PAGE, RW_FRAME, VmPageWritable | VmPageUser) == VmOk);
    host_expect("ro", vm_map_page(&space, RO_PAGE, RO_FRAME, VmPageUser) == VmOk);
    host_expect("noaccess",
                vm_map_page(&space, NOACCESS_PAGE, TOP_FRAME, VmPageNoAccess | VmPageUser) == VmOk);
    host_expect("supervisor",
                vm_map_page(&space, SUPERVISOR_PAGE, TOP_FRAME, VmPageWritable) == VmOk);

    /*
     * A space built by vm_space_init is not the kernel's, so these two are
     * mappable here. Their tables are what would let a check that forgot the
     * bounds accept them.
     */
    host_expect("top",
                vm_map_page(&space, TOP_PAGE, TOP_FRAME, VmPageWritable | VmPageUser) == VmOk);
}

static void test_ranges(void)
{
    with_pages();

    host_expect("a read-write page reads", user_range_readable(&space, RW_PAGE, VM_PAGE_SIZE));
    host_expect("and writes", user_range_writable(&space, RW_PAGE + 8, 4));
    host_expect("a read-only page reads", user_range_readable(&space, RO_PAGE + 100, 4));
    host_expect("but does not write", !user_range_writable(&space, RO_PAGE + 100, 4));
    host_expect("two pages, both readable", user_range_readable(&space, RO_PAGE - 2, 4));
    host_expect("two pages, one read-only", !user_range_writable(&space, RO_PAGE - 2, 4));
    host_expect("a no-access page does not read", !user_range_readable(&space, NOACCESS_PAGE, 1));
    host_expect("reaching into it does not either",
                !user_range_readable(&space, NOACCESS_PAGE - 1, 2));
    host_expect("a supervisor page is not the program's",
                !user_range_readable(&space, SUPERVISOR_PAGE, 1));
    host_expect("an unmapped page",
                !user_range_readable(&space, SUPERVISOR_PAGE + VM_PAGE_SIZE, 1));
    host_expect("the arena's last page", user_range_writable(&space, TOP_PAGE, VM_PAGE_SIZE));
    host_expect("one byte past it is the kernel's",
                !user_range_readable(&space, TOP_PAGE, VM_PAGE_SIZE + 1));
    host_expect("the direct map", !user_range_readable(&space, VM_USER_LIMIT, 1));
    host_expect("below the floor", !user_range_readable(&space, BELOW_FLOOR, 1));
    host_expect("null", !user_range_readable(&space, 0, 1));
    host_expect("a wrapped range", !user_range_readable(&space, RW_PAGE, 0xFFFFFFFFU));
    host_expect("an empty range touches nothing", user_range_readable(&space, 0, 0));

    physmap_set_offset(0);
}

static void test_copies(void)
{
    uint8_t buffer[8];

    with_pages();
    memcpy(frame(RW_FRAME) + VM_PAGE_SIZE - 4, "abcd", 4);
    memcpy(frame(RO_FRAME), "efgh", 4);

    host_expect("across two pages", user_copy_from(&space, buffer, RW_PAGE + VM_PAGE_SIZE - 4, 8) &&
                                        memcmp(buffer, "abcdefgh", 8) == 0);

    memset(buffer, 'x', sizeof(buffer));
    host_expect("a copy that cannot finish does not start",
                !user_copy_from(&space, buffer, NOACCESS_PAGE - 4, 8) && buffer[0] == 'x');

    host_expect("written through the frame", user_copy_to(&space, RW_PAGE + 16, "wxyz", 4) &&
                                                 memcmp(frame(RW_FRAME) + 16, "wxyz", 4) == 0);
    host_expect("a read-only page is left alone", !user_copy_to(&space, RO_PAGE, "!!!!", 4) &&
                                                      memcmp(frame(RO_FRAME), "efgh", 4) == 0);

    physmap_set_offset(0);
}

static void test_strings(void)
{
    char name[8];

    with_pages();
    memcpy(frame(RW_FRAME), "KERNEL32", 9);
    memcpy(frame(RW_FRAME) + VM_PAGE_SIZE - 2, "cd", 2);
    memcpy(frame(RO_FRAME), "ef", 3);
    memcpy(frame(RO_FRAME) + VM_PAGE_SIZE - 3, "ab", 3);

    host_expect("one that ends at an unreadable page is still whole",
                user_copy_string(&space, name, sizeof(name), NOACCESS_PAGE - 3) == UserAccessOk &&
                    strcmp(name, "ab") == 0);
    host_expect("one that runs across a page",
                user_copy_string(&space, name, sizeof(name), RW_PAGE + VM_PAGE_SIZE - 2) ==
                        UserAccessOk &&
                    strcmp(name, "cdef") == 0);
    host_expect("one too long for the buffer",
                user_copy_string(&space, name, sizeof(name), RW_PAGE) == UserAccessTooLong &&
                    name[sizeof(name) - 1] == '\0');
    host_expect("one that starts in the kernel",
                user_copy_string(&space, name, sizeof(name), VM_USER_LIMIT) == UserAccessFault);

    frame(RO_FRAME)[VM_PAGE_SIZE - 1] = 'c';
    host_expect("one that runs into an unreadable page",
                user_copy_string(&space, name, sizeof(name), NOACCESS_PAGE - 3) == UserAccessFault);

    physmap_set_offset(0);
}

/* IsBadStringPtrA's question, against the cases Q42SYS put to Windows 95 (bad). */
static void test_string_ranges(void)
{
    with_pages();
    memcpy(frame(RW_FRAME), "KERNEL32", 9);
    memcpy(frame(RO_FRAME) + VM_PAGE_SIZE - 3, "ab", 3);

    host_expect("a string that ends before an unreadable page",
                user_string_readable(&space, NOACCESS_PAGE - 3, 8));
    host_expect("a limit shorter than the string", user_string_readable(&space, RW_PAGE, 4));
    host_expect("the whole string", user_string_readable(&space, RW_PAGE, 0xFFFFFFFFU));
    host_expect("a limit of 0 touches nothing", user_string_readable(&space, 0, 0));
    host_expect("null", !user_string_readable(&space, 0, 4));
    host_expect("a no-access page", !user_string_readable(&space, NOACCESS_PAGE, 1));
    host_expect("the kernel", !user_string_readable(&space, VM_USER_LIMIT, 4));
    host_expect("a range that wraps", !user_string_readable(&space, 0xFFFFFFFFU, 2));

    uint32_t length = 0;

    host_expect("a string's length",
                user_string_length(&space, RW_PAGE, 100, &length) && length == 8);
    host_expect("its length when it is the most looked at",
                user_string_length(&space, RW_PAGE, 8, &length) && length == 8);
    host_expect("one past the most when longer",
                user_string_length(&space, RW_PAGE, 7, &length) && length == 8);
    host_expect("a length up to an unreadable page",
                user_string_length(&space, NOACCESS_PAGE - 3, 8, &length) && length == 2);
    host_expect("null has none", !user_string_length(&space, 0, 4, &length));
    frame(RO_FRAME)[VM_PAGE_SIZE - 1] = 'c';
    host_expect("none that runs into an unreadable page",
                !user_string_length(&space, NOACCESS_PAGE - 3, 8, &length));

    frame(RO_FRAME)[VM_PAGE_SIZE - 1] = 'c';
    host_expect("one that runs into an unreadable page",
                !user_string_readable(&space, NOACCESS_PAGE - 3, 8));
    host_expect("unless the limit stops it first",
                user_string_readable(&space, NOACCESS_PAGE - 3, 3));

    physmap_set_offset(0);
}

void test_user_access(void)
{
    test_ranges();
    test_copies();
    test_strings();
    test_string_ranges();
}
