/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "paging.h"

#include "cpu.h"
#include "kernel_stacks.h"
#include "physmap.h"

#ifdef CONFIG_GUI
#include "card_memory.h"
#endif

static VmSpace kernel_space;
static uint32_t shared_views_size;

#ifdef CONFIG_GUI
static DeviceMap device_map;
#endif

/* Whatever CR3 holds, which the hardware makes a single thing. */
static VmSpace *active_space = &kernel_space;

static uint32_t page_down(uint32_t address)
{
    return address & ~(VM_PAGE_SIZE - 1);
}

static uint32_t page_up(uint64_t address)
{
    return (uint32_t) ((address + VM_PAGE_SIZE - 1) & ~(uint64_t) (VM_PAGE_SIZE - 1));
}

static uint32_t top_of_ram(const PhysAllocator *allocator)
{
    uint64_t top = 0;

    for (size_t i = 0; i < allocator->usable_len; i++) {
        uint64_t end = range_end(allocator->usable[i]);

        if (end > top) {
            top = end;
        }
    }

    return top > PHYSMAP_SIZE ? PHYSMAP_SIZE : page_up(top);
}

uint32_t paging_shared_views_size(void)
{
    return shared_views_size;
}

bool paging_shared_views_has_table(uint32_t va)
{
    uint32_t offset = va - VM_SHARED_VIEWS_BASE;

    return offset < shared_views_size ||
           (offset >= VM_SHARED_VIEWS_SIZE - VM_TABLE_SPAN && offset < VM_SHARED_VIEWS_SIZE);
}

bool paging_build_kernel_space(PhysAllocator *allocator, PhysRange kernel_image)
{
    if (vm_space_init(&kernel_space, allocator) != VmOk) {
        return false;
    }

    uint32_t start = page_down(kernel_image.base);
    uint32_t end = page_up(range_end(kernel_image));

    if (vm_map_range(&kernel_space, start, start, end - start, VmPageWritable) != VmOk) {
        return false;
    }

    /*
     * Everything below the top of RAM, the legacy holes under 1 MiB included:
     * the map is supervisor only, and a hole the kernel never reads through
     * costs a few page entries and no frame.
     */
    if (vm_map_range(&kernel_space, PHYSMAP_BASE, 0, top_of_ram(allocator), VmPageWritable) !=
        VmOk) {
        return false;
    }

    if (!kernel_stacks_init(&kernel_space)) {
        return false;
    }

    /*
     * Made now, before any process directory copies the kernel's, because a
     * table added later would be missing from every directory made before it.
     */
    uint32_t ram = top_of_ram(allocator);

    shared_views_size = ram >= VM_SHARED_VIEWS_SIZE
                            ? VM_SHARED_VIEWS_SIZE
                            : (ram + VM_TABLE_SPAN - 1U) / VM_TABLE_SPAN * VM_TABLE_SPAN;
    for (uint32_t va = VM_SHARED_VIEWS_BASE; va - VM_SHARED_VIEWS_BASE < VM_SHARED_VIEWS_SIZE;
         va += VM_TABLE_SPAN) {
        if (paging_shared_views_has_table(va) && vm_add_table(&kernel_space, va) != VmOk) {
            return false;
        }
    }

#ifdef CONFIG_GUI
    if (device_map_init(&device_map, &kernel_space, allocator, card_memory_page_flags()) !=
        DeviceMapOk) {
        return false;
    }
#endif

    return true;
}

static void flush_tlb(void)
{
    cpu_flush_tlb();
}

/*
 * The kernel keeps running across the switch because it is mapped where it
 * already is, and page faults are reported by the IDT set up before this.
 */
void paging_enable(void)
{
    cpu_write_cr3(kernel_space.directory);
    cpu_write_cr0(cpu_read_cr0() | CPU_CR0_PAGING);
    physmap_set_offset(PHYSMAP_BASE);
    kernel_space.invalidate = flush_tlb;
}

VmSpace *paging_kernel_space(void)
{
    return &kernel_space;
}

void paging_activate(VmSpace *space)
{
    cpu_write_cr3(space->directory);
    active_space = space;
}

VmSpace *paging_active_space(void)
{
    return active_space;
}

#ifdef CONFIG_GUI
DeviceMap *paging_device_map(void)
{
    return &device_map;
}
#endif
