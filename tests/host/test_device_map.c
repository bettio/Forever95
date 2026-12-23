/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "device_map.h"
#include "frames.h"
#include "physmap.h"
#include "vm.h"

#define MIB (1024U * 1024U)
#define RAM_FRAMES 32U
#define RAM_SIZE (RAM_FRAMES * PHYS_FRAME_SIZE)

/* Where QEMU's standard VGA puts its framebuffer, well away from RAM. */
#define DEVICE 0xFD000000U
#define FRAMEBUFFER_SIZE (640U * 480U * 4U)

static uint8_t ram[RAM_SIZE] __attribute__((aligned(4096)));
static PhysAllocator allocator;
static VmSpace kernel;
static DeviceMap map;
static uint32_t page_flags;

static void reset(void)
{
    PhysRange usable = {1 * MIB, RAM_SIZE};

    memset(ram, 0, sizeof(ram));
    physmap_set_offset((uintptr_t) ram - 1 * MIB);
    phys_init(&allocator);
    phys_add_usable_range(&allocator, usable);

    host_expect("kernel space created", vm_space_init(&kernel, &allocator) == VmOk);
    host_expect("window created",
                device_map_init(&map, &kernel, &allocator, page_flags) == DeviceMapOk);
}

static bool maps_linearly(uint32_t va, uint32_t pa, uint32_t size)
{
    for (uint32_t offset = 0; offset < size; offset += VM_PAGE_SIZE) {
        uint32_t found;
        uint32_t flags;

        if (!vm_lookup(&kernel, va + offset, &found, &flags) || found != pa + offset ||
            flags != (VmPagePresent | VmPageWritable | page_flags)) {
            return false;
        }
    }

    return true;
}

static void test_tables_made_up_front(void)
{
    reset();

    bool present = true;
    for (uint32_t va = DEVICE_MAP_BASE; va - DEVICE_MAP_BASE < DEVICE_MAP_SIZE; va += 0x400000U) {
        uint32_t flags = vm_directory_flags(&kernel, va);
        present = present && (flags & VmPagePresent) != 0 && (flags & VmPageUser) == 0;
    }
    host_expect("every table present and supervisor", present);
    host_expect("nothing mapped yet", !vm_lookup(&kernel, DEVICE_MAP_BASE, NULL, NULL));

    VmSpace process;
    host_expect("process space created", vm_space_create(&process, &allocator, &kernel) == VmOk);

    uint32_t va;
    host_expect("mapped after the process space",
                device_map_map(&map, DEVICE, VM_PAGE_SIZE, &va) == DeviceMapOk);

    uint32_t pa;
    host_expect("seen from the process space", vm_lookup(&process, va, &pa, NULL) && pa == DEVICE);
    vm_space_destroy(&process);
}

static void test_map_framebuffer(void)
{
    reset();
    uint32_t frames = (uint32_t) frame_free_count(&allocator);
    uint32_t va;

    host_expect("framebuffer mapped",
                device_map_map(&map, DEVICE, FRAMEBUFFER_SIZE, &va) == DeviceMapOk);
    host_expect_u32("at the bottom of the window", va, DEVICE_MAP_BASE);
    host_expect("every page, supervisor read-write", maps_linearly(va, DEVICE, FRAMEBUFFER_SIZE));
    host_expect("the page after it is not mapped",
                !vm_lookup(&kernel, va + FRAMEBUFFER_SIZE, NULL, NULL));
    host_expect_u32("no RAM spent", (uint32_t) frame_free_count(&allocator), frames);

    uint32_t second;
    host_expect("a second range",
                device_map_map(&map, DEVICE + 0x01000000U, VM_PAGE_SIZE, &second) == DeviceMapOk);
    host_expect_u32("right after the first", second, DEVICE_MAP_BASE + FRAMEBUFFER_SIZE);

    host_expect("first unmapped", device_map_unmap(&map, va) == DeviceMapOk);
    host_expect("its pages gone", !vm_lookup(&kernel, va, NULL, NULL) &&
                                      !vm_lookup(&kernel, va + FRAMEBUFFER_SIZE - 1, NULL, NULL));
    host_expect("the second kept", vm_lookup(&kernel, second, NULL, NULL));
    host_expect("tables kept", (vm_directory_flags(&kernel, va) & VmPagePresent) != 0);
    host_expect("unmapped twice", device_map_unmap(&map, va) == DeviceMapNotMapped);

    uint32_t again;
    host_expect("lowest fit again",
                device_map_map(&map, DEVICE, VM_PAGE_SIZE, &again) == DeviceMapOk &&
                    again == DEVICE_MAP_BASE);
}

static void test_unaligned(void)
{
    reset();
    uint32_t va;

    host_expect("unaligned range mapped",
                device_map_map(&map, DEVICE + 0x0FF0U, 0x20U, &va) == DeviceMapOk);
    host_expect_u32("offset kept", va, DEVICE_MAP_BASE + 0x0FF0U);
    host_expect("both pages it touches", maps_linearly(DEVICE_MAP_BASE, DEVICE, 2 * VM_PAGE_SIZE));
    host_expect("not a third", !vm_lookup(&kernel, DEVICE_MAP_BASE + 2 * VM_PAGE_SIZE, NULL, NULL));
    host_expect("unmapped by what was returned", device_map_unmap(&map, va) == DeviceMapOk);
    host_expect("gone", !vm_lookup(&kernel, DEVICE_MAP_BASE, NULL, NULL));
}

static void test_refusals(void)
{
    reset();
    uint32_t va = 0x12345678U;

    host_expect("nothing", device_map_map(&map, DEVICE, 0, &va) == DeviceMapEmpty);
    host_expect("above 4 GiB", device_map_map(&map, 0x100000000ULL, VM_PAGE_SIZE, &va) ==
                                   DeviceMapBeyondAddressSpace);
    host_expect("wrapping past 4 GiB",
                device_map_map(&map, 0xFFFFF000U, 0x2000U, &va) == DeviceMapBeyondAddressSpace);
    host_expect("the last page is fine",
                device_map_map(&map, 0xFFFFF000U, 0x1000U, &va) == DeviceMapOk);
    host_expect("RAM refused",
                device_map_map(&map, 1 * MIB + 0x3000U, VM_PAGE_SIZE, &va) == DeviceMapIsRam);
    host_expect("a range ending in RAM refused",
                device_map_map(&map, 1 * MIB - 0x10U, 0x20U, &va) == DeviceMapIsRam);
    host_expect("a range just below RAM accepted",
                device_map_map(&map, 1 * MIB - 0x10U, 0x10U, &va) == DeviceMapOk);
    host_expect("larger than the window",
                device_map_map(&map, DEVICE, DEVICE_MAP_SIZE + 1, &va) == DeviceMapNoRoom);
    host_expect("not mapped",
                device_map_unmap(&map, DEVICE_MAP_BASE + 0x100000U) == DeviceMapNotMapped);

    reset();
    host_expect("the whole window",
                device_map_map(&map, DEVICE, DEVICE_MAP_SIZE, &va) == DeviceMapOk);
    host_expect("then no room", device_map_map(&map, DEVICE, VM_PAGE_SIZE, &va) == DeviceMapNoRoom);

    reset();
    bool all = true;
    for (uint32_t i = 0; i < DEVICE_MAP_SLOTS; i++) {
        all = all &&
              device_map_map(&map, DEVICE + i * VM_PAGE_SIZE, VM_PAGE_SIZE, &va) == DeviceMapOk;
    }
    host_expect("every slot", all);
    host_expect("one more has no slot",
                device_map_map(&map, DEVICE, VM_PAGE_SIZE, &va) == DeviceMapNoRoom);
    host_expect_string("reason named", device_map_error_name(DeviceMapIsRam), "is_ram");
}

void test_device_map(void)
{
    test_tables_made_up_front();
    test_map_framebuffer();
    page_flags = VmPageWriteCombined;
    test_map_framebuffer();
    page_flags = 0;
    test_unaligned();
    test_refusals();
}
