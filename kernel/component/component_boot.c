/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "component_boot.h"

#include "component.h"
#include "libk.h"
#include "scheduler.h"
#include "serial.h"

static void say_failed(const char *name, const char *reason, const char *detail)
{
    serial_write("COMPONENT: ");
    serial_write(name);
    serial_write(" failed ");
    serial_write(reason);
    serial_write_line(detail);
}

static const char *start_error_text(component_start_error_t error)
{
    switch (error) {
    case ComponentStartOk:
        return "ok";
    case ComponentStartBadImage:
        return "image ";
    case ComponentStartBadPatch:
        return "a patch outside its image";
    case ComponentStartBadMap:
        return "a map it cannot have";
    case ComponentStartNoRoom:
        return "no room";
    case ComponentStartNoMemory:
        return "no memory";
    }

    return "unknown";
}

/*
 * One component, started and run until nothing can run, which is when its
 * init() has returned and it waits, or it has ended, or its init() waits for
 * something that never comes. No component can wait for a time yet, so the
 * round always comes back.
 */
static bool start_one(const BootObjectCatalog *catalog, PhysAllocator *allocator,
                      const StartList *list, uint32_t index, ComponentRegion *const *regions,
                      const StartListComponent *entry, Component *reserved,
                      ComponentBootReport *report)
{
    const BootObject *image = boot_objects_find(catalog, entry->image);

    if (image == NULL) {
        say_failed(entry->name, "no module ", entry->image);
        return false;
    }

    ComponentSetup setup = {list, index, entry->first_patch, entry->patches, regions};
    Win32Process *process;
    component_elf_error_t image_error = ComponentElfOk;
    component_start_error_t started =
        component_start(allocator, catalog, reserved, image->bytes, entry->stack_size, &setup,
                        &process, &image_error);

    if (started != ComponentStartOk) {
        say_failed(entry->name, start_error_text(started),
                   started == ComponentStartBadImage ? component_elf_error_text(image_error) : "");
        return false;
    }

    scheduler_run();

    const Component *component = process_running(process) ? component_of(process) : NULL;

    if (component == NULL) {
        say_failed(entry->name, "ended before it was ready", "");
        return false;
    }

    /* Running, and waiting for something other than its next event, which never comes. */
    if (!component->ready) {
        say_failed(entry->name, "stuck before it was ready", "");
        return false;
    }

    serial_write("COMPONENT: ");
    serial_write(entry->name);
    serial_write_line(" ready");
    report->ready[report->ready_len++] = process;

    return true;
}

/* A component that never started has no process to give its entry back with. */
static void unreserve_unstarted(Component *const *reserved, uint32_t reserved_len)
{
    for (uint32_t i = 0; i < reserved_len; i++) {
        if (reserved[i]->process == NULL) {
            component_unreserve(reserved[i]);
        }
    }
}

/*
 * Every component has its entry, and every channel its two ends, before any
 * starts: a component may notify one that has not started yet.
 */
static component_boot_result_t start_components(const BootObjectCatalog *catalog,
                                                PhysAllocator *allocator, const StartList *list,
                                                ComponentRegion *const *regions,
                                                ComponentBootReport *report)
{
    Component *reserved[START_LIST_COMPONENTS_MAX];
    uint32_t reserved_len = 0;
    StartListComponent entry;

    for (; reserved_len < list->components; reserved_len++) {
        start_list_component(list, reserved_len, &entry);
        reserved[reserved_len] = component_reserve(entry.name);
        if (reserved[reserved_len] == NULL) {
            say_failed(entry.name, "no room", "");
            unreserve_unstarted(reserved, reserved_len);
            return ComponentBootStopped;
        }
    }
    for (uint32_t i = 0; i < list->channels; i++) {
        StartListChannel channel;

        start_list_channel(list, i, &channel);
        component_connect(reserved[channel.first], channel.first_id, reserved[channel.second],
                          channel.second_id, channel.flags);
    }

    for (uint32_t i = 0; i < list->components; i++) {
        start_list_component(list, i, &entry);
        if (!start_one(catalog, allocator, list, i, regions, &entry, reserved[i], report)) {
            unreserve_unstarted(reserved, reserved_len);
            return ComponentBootStopped;
        }
    }

    return ComponentBootStarted;
}

/* Each region's frames, taken before any component starts, zeroed. */
static bool take_regions(PhysAllocator *allocator, const StartList *list, ComponentRegion **regions,
                         uint32_t *regions_len)
{
    for (; *regions_len < list->regions; (*regions_len)++) {
        StartListRegion region;

        start_list_region(list, *regions_len, &region);
        regions[*regions_len] = component_region_take(allocator, region.pages);
        if (regions[*regions_len] == NULL) {
            serial_write_line("COMPONENT: start list has no room for its regions");
            return false;
        }
    }

    return true;
}

component_boot_result_t component_boot_start(const BootObjectCatalog *catalog,
                                             PhysAllocator *allocator, ComponentBootReport *report)
{
    ComponentBootReport unused;
    const BootObject *module = boot_objects_find(catalog, START_LIST_MODULE_NAME);
    StartList list;

    if (report == NULL) {
        report = &unused;
    }
    memset(report, 0, sizeof(*report));

    if (module == NULL) {
        return ComponentBootNoList;
    }

    start_list_error_t error = start_list_read(boot_object_data(module), module->bytes.size, &list);

    if (error != StartListOk) {
        serial_write("COMPONENT: start list ");
        serial_write_line(start_list_error_text(error));
        return ComponentBootBadList;
    }

    ComponentRegion *regions[START_LIST_REGIONS_MAX];
    uint32_t regions_len = 0;
    component_boot_result_t result = ComponentBootStopped;

    if (take_regions(allocator, &list, regions, &regions_len)) {
        result = start_components(catalog, allocator, &list, regions, report);
    }

    /* A region no started component maps has nobody to give it back later. */
    for (uint32_t i = 0; i < regions_len; i++) {
        component_region_settle(regions[i]);
    }

    return result;
}
