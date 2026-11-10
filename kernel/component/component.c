/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "component.h"

#include "abi.h"
#include "address_space.h"
#include "execution_context.h"
#include "libk.h"
#include "panic.h"
#include "physmap.h"
#include "regions.h"
#include "thread.h"
#include "user_access.h"

static Component *components;

bool components_boot(PhysAllocator *allocator)
{
    PhysRange range;
    uint32_t size = COMPONENT_CAPACITY * sizeof(Component);

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }

    /* Frames taken at boot hold whatever was there before. */
    components = phys_to_virt(range.base);
    memset(components, 0, size);
    for (uint32_t i = 0; i < COMPONENT_CAPACITY; i++) {
        wait_queue_init(&components[i].waiting);
    }

    return true;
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
static bool apply_patches(AddressSpace *space, const ComponentPatches *patches)
{
    if (patches == NULL || patches->list == NULL) {
        return true;
    }

    for (uint32_t i = 0; i < patches->count; i++) {
        StartListPatch patch;

        start_list_patch(patches->list, patches->first + i, &patch);
        if (!user_copy_to(&space->vm, patch.address, start_list_patch_data(patches->list, &patch),
                          patch.length)) {
            return false;
        }
    }

    return true;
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

component_start_error_t component_start(PhysAllocator *allocator, Component *component,
                                        PhysRange image, uint32_t stack_size,
                                        const ComponentPatches *patches, Win32Process **process_out,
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
    if (!apply_patches(space, patches)) {
        error = ComponentStartBadPatch;
        goto cleanup;
    }
    if (!place_page(space) || !protect_image(space, &elf) ||
        process_create_component_thread(process, round_up(stack_size, REGIONS_GRANULARITY)) !=
            ThreadOk) {
        goto cleanup;
    }

    component->process = process;
    process_set_component(process, component);
    process_set_program_made(process);
    process_queue_component(process, elf.entry);

    execution_context_load_space(loaded);
    *process_out = process;

    return ComponentStartOk;

cleanup:
    process_reap(process);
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
}

void component_process_released(Win32Process *process)
{
    Component *component = component_of(process);

    if (component == NULL) {
        return;
    }

    component->in_use = false;
    component->process = NULL;
    process_set_component(process, NULL);
}
