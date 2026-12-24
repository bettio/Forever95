/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "component.h"
#include "component_irq.h"
#include "component_pci.h"
#include "component_time.h"

#include "tss.h"

#include "abi.h"
#include "address_space.h"
#include "execution_context.h"
#include "fm.h"
#include "libk.h"
#include "net_client.h"
#include "panic.h"
#include "physmap.h"
#include "regions.h"
#include "scheduler.h"
#include "thread.h"
#include "user_access.h"
#include "volume.h"
#include "wave.h"

#ifdef CONFIG_GUI
#include "served.h"
#endif

static Component *components;
static ComponentRegion *regions;

/*
 * The components that ended after they were ready, by name, in the order
 * they ended, until init takes them (ADR-184): neither those a restart ended
 * nor any once the machine shuts down.
 */
static char ended_names[COMPONENT_CAPACITY][COMPONENT_NAME_SIZE];
static uint32_t ended_count;
static WaitQueue end_waiters;
static bool end_waiters_ready;
static bool ends_silenced;

/* Frames taken at boot hold whatever was there before. */
static void *take_zeroed(PhysAllocator *allocator, uint32_t size)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return NULL;
    }

    void *frames = phys_to_virt(range.base);

    memset(frames, 0, size);

    return frames;
}

bool components_boot(PhysAllocator *allocator)
{
    components = take_zeroed(allocator, COMPONENT_CAPACITY * sizeof(Component));
    regions = take_zeroed(allocator, COMPONENT_REGIONS_CAPACITY * sizeof(ComponentRegion));
    if (components == NULL || regions == NULL) {
        return false;
    }
    for (uint32_t i = 0; i < COMPONENT_CAPACITY; i++) {
        wait_queue_init(&components[i].waiting);
        wait_queue_init(&components[i].callers);
    }

    /* Before any start list, which may name a function a driver is given (ADR-570). */
    return component_irqs_boot(allocator) && component_pci_boot(allocator);
}

bool components_awaiting(void)
{
    for (uint32_t i = 0; components != NULL && i < COMPONENT_CAPACITY; i++) {
        if (components[i].in_use && !components[i].ended &&
            components[i].awaiting != COMPONENT_NO_CHANNEL) {
            return true;
        }
    }

    return false;
}

uint32_t component_regions_live(void)
{
    uint32_t live = 0;

    if (regions == NULL) {
        return 0;
    }
    for (uint32_t i = 0; i < COMPONENT_REGIONS_CAPACITY; i++) {
        live += regions[i].in_use ? 1U : 0U;
    }

    return live;
}

/* What an ISA device's DMA reaches: 24 address lines (ADR-381). */
#define PHYSICAL_LIMIT 0x01000000U

static uint32_t power_of_two_holding(uint32_t size)
{
    uint32_t power = PHYS_FRAME_SIZE;

    while (power < size) {
        power <<= 1;
    }

    return power;
}

ComponentRegion *component_region_take(PhysAllocator *allocator, uint32_t pages, bool physical)
{
    if (regions == NULL) {
        return NULL;
    }
    for (uint32_t i = 0; i < COMPONENT_REGIONS_CAPACITY; i++) {
        ComponentRegion *region = &regions[i];

        if (region->in_use) {
            continue;
        }
        uint32_t size = pages * PHYS_FRAME_SIZE;
        phys_error_t taken =
            physical
                ? phys_allocate_aligned_range_below(allocator, size, power_of_two_holding(size),
                                                    PHYSICAL_LIMIT, &region->frames)
                : phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &region->frames);

        if (taken != PhysOk) {
            return NULL;
        }
        /* What the components see first is zero, as a committed page is. */
        memset(phys_to_virt(region->frames.base), 0, region->frames.size);
        region->in_use = true;
        region->allocator = allocator;
        region->references = 0;
        region->starting = false;

        return region;
    }

    return NULL;
}

void component_region_hold(ComponentRegion *region)
{
    region->references++;
}

void component_region_unhold(ComponentRegion *region)
{
    region->references--;
    component_region_settle(region);
}

void component_region_settle(ComponentRegion *region)
{
    if (!region->in_use || region->references != 0 || region->starting) {
        return;
    }

    phys_release_range(region->allocator, region->frames);
    region->in_use = false;
}

uint32_t components_live(void)
{
    uint32_t live = 0;

    if (components == NULL) {
        return 0;
    }
    for (uint32_t i = 0; i < COMPONENT_CAPACITY; i++) {
        live += components[i].in_use ? 1U : 0U;
    }

    return live;
}

static void name_entry(Component *component, const char *name)
{
    size_t length = strlen(name);

    if (length >= sizeof(component->name)) {
        length = sizeof(component->name) - 1;
    }
    memcpy(component->name, name, length);
    component->name[length] = '\0';
}

Component *component_reserve(const char *name)
{
    if (components == NULL) {
        return NULL;
    }
    for (uint32_t i = 0; i < COMPONENT_CAPACITY; i++) {
        Component *component = &components[i];

        if (component->in_use) {
            continue;
        }

        uint32_t generation = component->generation + 1;

        memset(component, 0, sizeof(*component));
        wait_queue_init(&component->waiting);
        wait_queue_init(&component->callers);
        component->in_use = true;
        component->generation = generation;
        component->timeout_channel = COMPONENT_NO_CHANNEL;
        name_entry(component, name);

        return component;
    }

    return NULL;
}

void component_unreserve(Component *component)
{
    if (component->process != NULL) {
        panic("a started component's entry was given back before its process");
    }

    component->in_use = false;
}

void component_connect(Component *first, uint32_t first_id, Component *second, uint32_t second_id,
                       uint32_t flags)
{
    first->links[first_id] = (ComponentLink) {second, second->generation, second_id};
    second->links[second_id] = (ComponentLink) {first, first->generation, first_id};
    if ((flags & START_LIST_FIRST_NOTIFIES) != 0) {
        first->notifies |= (uint64_t) 1 << first_id;
    }
    if ((flags & START_LIST_SECOND_NOTIFIES) != 0) {
        second->notifies |= (uint64_t) 1 << second_id;
    }
    if ((flags & START_LIST_FIRST_CALLS) != 0) {
        first->calls |= (uint64_t) 1 << first_id;
    }
    if ((flags & START_LIST_SECOND_CALLS) != 0) {
        second->calls |= (uint64_t) 1 << second_id;
    }
}

static uint32_t round_up(uint32_t value, uint32_t to)
{
    return (value + to - 1) & ~(to - 1);
}

/*
 * One region for the whole image, as a PE image has, since every reservation
 * starts on the 64 KiB granularity and the segments lie closer than that.
 * Each segment is committed writable and filled through the space's tables;
 * its own protection comes once nothing is left to write into it.
 */
static bool load_image(AddressSpace *space, PhysRange file, const ComponentElf *elf)
{
    uint32_t base;
    const uint8_t *bytes = phys_to_virt(file.base);

    if (address_space_reserve(space, elf->base, elf->end - elf->base, RegionImage, PAGE_READWRITE,
                              &base) != RegionsOk) {
        return false;
    }

    for (size_t i = 0; i < elf->segments_len; i++) {
        const ComponentSegment *segment = &elf->segments[i];

        if (address_space_commit(space, segment->address,
                                 round_up(segment->memory_size, PHYS_FRAME_SIZE), PAGE_READWRITE,
                                 VmPageWritable | VmPageUser) != RegionsOk ||
            !user_copy_to(&space->vm, segment->address, bytes + segment->file_offset,
                          segment->file_size)) {
            address_space_release(space, base);
            return false;
        }
    }

    return true;
}

static bool protect_image(AddressSpace *space, const ComponentElf *elf)
{
    for (size_t i = 0; i < elf->segments_len; i++) {
        const ComponentSegment *segment = &elf->segments[i];
        uint32_t protection = PAGE_READONLY;
        uint32_t flags = VmPageUser;
        uint32_t old;

        if (segment->writable) {
            protection = PAGE_READWRITE;
            flags |= VmPageWritable;
        } else if (segment->executable) {
            protection = PAGE_EXECUTE_READ;
        }
        if (address_space_protect(space, segment->address,
                                  round_up(segment->memory_size, PHYS_FRAME_SIZE), protection,
                                  flags, &old) != RegionsOk) {
            return false;
        }
    }

    return true;
}

/*
 * Written while every segment is still writable, so that a patch may land in
 * constants too; one that lands anywhere else finds nothing mapped and fails.
 */
static bool apply_patches(AddressSpace *space, const ComponentSetup *setup)
{
    if (setup == NULL || setup->list == NULL) {
        return true;
    }

    for (uint32_t i = 0; i < setup->patches; i++) {
        StartListPatch patch;

        start_list_patch(setup->list, setup->first_patch + i, &patch);
        if (!user_copy_to(&space->vm, patch.address, start_list_patch_data(setup->list, &patch),
                          patch.length)) {
            return false;
        }
    }

    return true;
}

/*
 * The physical addresses of the regions it is told of (ADR-381), as a device
 * would be given them: four bytes or eight, the high ones 0.
 */
static bool apply_addresses(AddressSpace *space, const ComponentSetup *setup)
{
    for (uint32_t i = 0; setup != NULL && setup->list != NULL && i < setup->list->paddrs; i++) {
        StartListPaddr paddr;

        start_list_paddr(setup->list, i, &paddr);
        if (paddr.component != setup->index) {
            continue;
        }

        const ComponentRegion *region = setup->regions[paddr.region];
        uint64_t address = region != NULL ? region->frames.base : 0;

        if (region == NULL || !user_copy_to(&space->vm, paddr.address, &address, paddr.length)) {
            return false;
        }
    }

    return true;
}

/*
 * Its regions, each where the list puts it, before its stack takes the
 * lowest free range: every one counts it from here on.
 */
static bool map_regions(AddressSpace *space, Component *component, const ComponentSetup *setup)
{
    if (setup == NULL || setup->list == NULL) {
        return true;
    }

    for (uint32_t i = 0; i < setup->list->maps; i++) {
        StartListMap map;

        start_list_map(setup->list, i, &map);
        if (map.component != setup->index) {
            continue;
        }

        ComponentRegion *region = setup->regions[map.region];

        if (component->mapped_len == COMPONENT_MAPS_MAX ||
            address_space_share(space, map.address, region->frames.size, region->frames.base,
                                map.writable ? PAGE_READWRITE : PAGE_READONLY,
                                map.writable ? VmPageWritable | VmPageUser : VmPageUser) !=
                RegionsOk) {
            return false;
        }
        component->mapped[component->mapped_len++] = region;
        region->references++;
    }

    return true;
}

/*
 * The ports its list gives it (ADR-193), which its process reaches from
 * ring 3 while it runs, and in virtual-8086 mode too; a component given none
 * keeps every port refused. With the BIOS's megabyte comes what its list
 * says of it (ADR-401): the unowned ports below 0x400, for the video BIOS,
 * and never one above. A PCI port grant's ports, above 0x400, are those its
 * list's start found (ADR-571).
 */
_Static_assert(START_LIST_IO_MAP_BYTES == TSS_LOW_MAP_BYTES,
               "the list's fixed ports are the TSS's");
_Static_assert(START_LIST_PCI_IOPORTS_MAX <= TSS_HIGH_RANGES_MAX,
               "every PCI port grant of a component fits the TSS's ranges");

static bool grant_pci_ports(Component *component, const ComponentSetup *setup)
{
    for (uint32_t i = 0; setup->pci_ports != NULL && i < setup->list->pci_ioports; i++) {
        StartListPciIoport grant;

        start_list_pci_ioport(setup->list, i, &grant);
        if (grant.component != setup->index || setup->pci_ports[i].base == 0) {
            continue;
        }
        component->ports.high[component->ports.high_count].base =
            (uint16_t) setup->pci_ports[i].base;
        component->ports.high[component->ports.high_count].size = (uint16_t) grant.size;
        component->ports.high_count++;
    }

    return component->ports.high_count != 0;
}

static void grant_ports(Win32Process *process, Component *component, const ComponentSetup *setup)
{
    bool any = false;

    memset(component->ports.low, 0xFF, sizeof(component->ports.low));
    component->ports.high_count = 0;
    component->bios = false;
    component->framebuffer = false;
    if (setup != NULL && setup->list != NULL) {
        StartListComponent entry;

        start_list_component(setup->list, setup->index, &entry);
        component->bios = (entry.flags & START_LIST_BIOS) != 0;
        component->framebuffer = (entry.flags & START_LIST_FRAMEBUFFER) != 0;
        any = start_list_port_map(setup->list, setup->index, component->ports.low);
        any = grant_pci_ports(component, setup) || any;
    }
    process_set_io_ports(process, any ? &component->ports : NULL);
}

/*
 * Where each of its PCI port grants found its ports, written at the symbol
 * its list names, four bytes or eight: 0 for a grant that found none, so a
 * driver knows to do without (ADR-571).
 */
static bool apply_pci_ports(AddressSpace *space, const ComponentSetup *setup)
{
    for (uint32_t i = 0; setup != NULL && setup->list != NULL && i < setup->list->pci_ioports;
         i++) {
        StartListPciIoport grant;

        start_list_pci_ioport(setup->list, i, &grant);
        if (grant.component != setup->index || grant.address == 0) {
            continue;
        }

        uint64_t base = setup->pci_ports != NULL ? setup->pci_ports[i].base : 0;
        uint32_t length = (grant.flags & START_LIST_PCI_WIDE_SYMBOL) != 0 ? 8U : 4U;

        if (!user_copy_to(&space->vm, grant.address, &base, length)) {
            return false;
        }
    }

    return true;
}

/* The line of each of its PCI interrupts, written the same way: 0 for one it cannot have. */
static bool apply_pci_lines(AddressSpace *space, const ComponentSetup *setup)
{
    for (uint32_t i = 0; setup != NULL && setup->list != NULL && i < setup->list->pci_irqs; i++) {
        StartListPciIrq grant;

        start_list_pci_irq(setup->list, i, &grant);
        if (grant.component != setup->index || grant.address == 0) {
            continue;
        }

        uint64_t line = setup->pci_lines != NULL ? setup->pci_lines[i] : PCI_NO_LINE;
        uint32_t length = (grant.flags & START_LIST_PCI_IRQ_WIDE_SYMBOL) != 0 ? 8U : 4U;

        if (!user_copy_to(&space->vm, grant.address, &line, length)) {
            return false;
        }
    }

    return true;
}

/* The functions its grants have master the bus, held while it runs (ADR-571). */
static void take_masters(Component *component, const ComponentSetup *setup)
{
    component->masters_len = 0;
    for (uint32_t i = 0; setup != NULL && setup->list != NULL && setup->pci_ports != NULL &&
                         i < setup->list->pci_ioports;
         i++) {
        StartListPciIoport grant;

        start_list_pci_ioport(setup->list, i, &grant);
        if (grant.component != setup->index || setup->pci_ports[i].base == 0 ||
            (grant.flags & START_LIST_PCI_BUS_MASTER) == 0) {
            continue;
        }
        component_pci_master(setup->pci_ports[i].function, true);
        component->masters[component->masters_len++] = setup->pci_ports[i].function;
    }
}

static void give_masters(Component *component)
{
    for (uint32_t i = 0; i < component->masters_len; i++) {
        component_pci_master(component->masters[i], false);
    }
    component->masters_len = 0;
}

/* What a component that never started counted, and what a released one did. */
static void drop_regions(Component *component)
{
    for (uint32_t i = 0; i < component->mapped_len; i++) {
        component->mapped[i]->references--;
        component_region_settle(component->mapped[i]);
    }
    component->mapped_len = 0;
}

/* The page that holds its message registers, where a Win32 process keeps its parameters. */
static bool place_page(AddressSpace *space)
{
    uint32_t base;

    return address_space_reserve(space, COMPONENT_PAGE_ADDRESS, PHYS_FRAME_SIZE, RegionReservation,
                                 PAGE_READWRITE, &base) == RegionsOk &&
           address_space_commit(space, COMPONENT_PAGE_ADDRESS, PHYS_FRAME_SIZE, PAGE_READWRITE,
                                VmPageWritable | VmPageUser) == RegionsOk;
}

component_start_error_t component_start(PhysAllocator *allocator, const BootObjectCatalog *catalog,
                                        Component *component, PhysRange image, uint32_t stack_size,
                                        const ComponentSetup *setup, Win32Process **process_out,
                                        component_elf_error_t *image_error_out)
{
    ComponentElf elf;
    Win32Process *process;

    *image_error_out = component_elf_read(phys_to_virt(image.base), image.size, &elf);
    if (*image_error_out != ComponentElfOk) {
        return ComponentStartBadImage;
    }

    Win32Process *loaded = execution_context_loaded();

    switch (process_create_component(allocator, component->name, &process)) {
    case ProcessCreateOk:
        break;
    case ProcessCreatePoolFull:
        return ComponentStartNoRoom;
    default:
        execution_context_load_space(loaded);
        return ComponentStartNoMemory;
    }

    AddressSpace *space = process_address_space_of(process);
    component_start_error_t error = ComponentStartNoMemory;

    if (!load_image(space, image, &elf)) {
        goto cleanup;
    }
    if (!apply_patches(space, setup) || !apply_addresses(space, setup) ||
        !apply_pci_ports(space, setup) || !apply_pci_lines(space, setup)) {
        error = ComponentStartBadPatch;
        goto cleanup;
    }
    if (!map_regions(space, component, setup)) {
        error = ComponentStartBadMap;
        goto cleanup;
    }
    grant_ports(process, component, setup);
    component->awaiting = COMPONENT_NO_CHANNEL;
    if (!place_page(space) || !protect_image(space, &elf) ||
        process_create_component_thread(process, round_up(stack_size, REGIONS_GRANULARITY)) !=
            ThreadOk) {
        goto cleanup;
    }
    /* Last, as nothing after it can fail: the lines stay masked until it first waits. */
    if (!component_irqs_grant(component, setup)) {
        error = ComponentStartIrqTaken;
        goto cleanup;
    }
    take_masters(component, setup);

    component->process = process;
    component->catalog = catalog;
    process_set_component(process, component);
    process_set_program_made(process);
    process_queue_component(process, elf.entry);

    execution_context_load_space(loaded);
    *process_out = process;

    return ComponentStartOk;

cleanup:
    process_reap(process);
    drop_regions(component);
    execution_context_load_space(loaded);

    return error;
}

Component *component_of(const Win32Process *process)
{
    return process != NULL ? process_component(process) : NULL;
}

bool component_waiting(const Component *component)
{
    return wait_queue_count(&component->waiting) != 0;
}

Component *component_next(const Component *after)
{
    for (uint32_t i = after != NULL ? (uint32_t) (after - components) + 1 : 0;
         components != NULL && i < COMPONENT_CAPACITY; i++) {
        if (components[i].in_use) {
            return &components[i];
        }
    }

    return NULL;
}

WaitQueue *component_end_waiters(void)
{
    if (!end_waiters_ready) {
        wait_queue_init(&end_waiters);
        end_waiters_ready = true;
    }

    return &end_waiters;
}

static void wake_end_waiters(void)
{
    Thread *waiter;

    while ((waiter = wait_queue_pop(component_end_waiters())) != NULL) {
        scheduler_wake(waiter, 0);
    }
}

bool component_end_take(char name[COMPONENT_NAME_SIZE])
{
    if (ended_count == 0) {
        return false;
    }
    memcpy(name, ended_names[0], COMPONENT_NAME_SIZE);
    memmove(ended_names[0], ended_names[1], (ended_count - 1) * sizeof(ended_names[0]));
    ended_count--;

    return true;
}

bool component_ends_silenced(void)
{
    return ends_silenced;
}

void component_ends_silence(void)
{
    ends_silenced = true;
    ended_count = 0;
    wake_end_waiters();
}

/*
 * An end init is to hear of: one after the component was ready, which no
 * restart caused, nor the component itself by leaving.
 */
static void tell_end(const Component *component)
{
    if (!component->ready || component->ending || component->left || ends_silenced ||
        ended_count == COMPONENT_CAPACITY) {
        return;
    }
    memcpy(ended_names[ended_count], component->name, COMPONENT_NAME_SIZE);
    ended_count++;
    wake_end_waiters();
}

void component_process_ended(Win32Process *process)
{
    Component *component = component_of(process);

    if (component == NULL) {
        return;
    }

    /*
     * Its thread may still be on the queue: one ended from outside it, by the
     * controller, is taken off nothing else. Nothing may wake it now.
     */
    while (wait_queue_pop(&component->waiting) != NULL) {
    }

    /*
     * Its callers stay blocked, as on seL4, where an endpoint outlives its
     * server, but on no queue of an entry about to be given back.
     */
    while (wait_queue_pop(&component->callers) != NULL) {
    }
    component->serving = NULL;
    component->ended = true;
    component->pending = 0;
    component_timeout_drop(component);
    component_irqs_release(component);
    give_masters(component);

    /*
     * The drives it served fail what it had not answered (ADR-178), and so
     * do its sound device (ADR-386) and its network (ADR-702).
     */
    volume_server_ended(component);
    wave_server_ended(component);
    net_client_server_ended(component);
    fm_driver_ended(component);
#ifdef CONFIG_GUI
    display_served_server_ended(component);
#endif
    tell_end(component);
}

void component_process_released(Win32Process *process)
{
    Component *component = component_of(process);

    if (component == NULL) {
        return;
    }

    /* Its space is gone, so its regions are mapped nowhere of its any more. */
    drop_regions(component);
    component->in_use = false;
    component->process = NULL;
    process_set_component(process, NULL);
}
