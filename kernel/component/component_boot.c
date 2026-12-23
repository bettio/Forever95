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
#include "thread.h"
#include "volume.h"

/*
 * How long a restart waits for what it ended to go, and for each component
 * it starts to be ready: 5 s (PROVISIONAL).
 */
#define RESTART_TICKS 500U

/*
 * The list the boot started, kept for restarts (ADR-184). It points into the
 * catalog, which is never written, so it stays as it was read. Its regions
 * by their place in it, and each component's entry, the latest it was
 * started in, with that reservation's generation.
 */
typedef struct
{
    bool kept;
    const BootObjectCatalog *catalog;
    PhysAllocator *allocator;
    StartList list;
    ComponentRegion *regions[START_LIST_REGIONS_MAX];
    /* Where its PCI port grants found their ports, once, before it started (ADR-571). */
    ComponentPciPorts pci_ports[START_LIST_PCI_IOPORTS_MAX];
    /* The line each of its PCI interrupts found, then too (ADR-690). */
    uint32_t pci_lines[START_LIST_PCI_IRQS_MAX];
    Component *entries[START_LIST_COMPONENTS_MAX];
    uint32_t generations[START_LIST_COMPONENTS_MAX];
} StartedList;

static StartedList started;

static void say_failed(const char *name, const char *reason, const char *detail)
{
    serial_write("COMPONENT: ");
    serial_write(name);
    serial_write(" failed ");
    serial_write(reason);
    serial_write_line(detail);
}

/* One with nothing to do on this machine (ADR-694): the others go on without it. */
static void say_left(const char *name)
{
    serial_write("COMPONENT: ");
    serial_write(name);
    serial_write_line(" left");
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
    case ComponentStartIrqTaken:
        return "an interrupt already taken";
    }

    return "unknown";
}

/* Whether a component's start is over: it waits for its first event, or it is gone. */
static bool start_over(const void *context)
{
    const Component *component = context;

    return component->ready || component->left || component->process == NULL || component->ended;
}

/*
 * One component, started and run until nothing can run, which is when its
 * init() has returned and it waits, or it has ended, or its init() waits for
 * something that never comes. What the devices of those before it do does
 * not keep the round going: a network card's interrupts never stop.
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

    ComponentSetup setup = {list,
                            index,
                            entry->first_patch,
                            entry->patches,
                            regions,
                            started.pci_ports,
                            started.pci_lines};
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

    scheduler_run_until(start_over, reserved);

    if (reserved->left) {
        say_left(entry->name);
        return true;
    }

    /* Its entry stays; a process that ended may be gone already, and its memory another's. */
    if (reserved->process == NULL || reserved->ended) {
        say_failed(entry->name, "ended before it was ready", "");
        return false;
    }

    /* Running, and waiting for something other than its next event, which never comes. */
    if (!reserved->ready) {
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
                                                Component **reserved, ComponentBootReport *report)
{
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
        regions[*regions_len] = component_region_take(
            allocator, region.pages, start_list_region_physical(list, *regions_len));
        if (regions[*regions_len] == NULL) {
            serial_write_line("COMPONENT: start list has no room for its regions");
            return false;
        }
        /* One that leaves, or fails, is not to take it away from those after it. */
        regions[*regions_len]->starting = true;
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

    memset(&started, 0, sizeof(started));
    if (module == NULL) {
        return ComponentBootNoList;
    }

    start_list_error_t error = start_list_read(boot_object_data(module), module->bytes.size, &list);

    if (error != StartListOk) {
        serial_write("COMPONENT: start list ");
        serial_write_line(start_list_error_text(error));
        return ComponentBootBadList;
    }

    uint32_t regions_len = 0;
    component_boot_result_t result = ComponentBootStopped;

    component_pci_resolve(&list, started.pci_ports);
    component_pci_resolve_irqs(&list, started.pci_ports, started.pci_lines);

    if (take_regions(allocator, &list, started.regions, &regions_len)) {
        result =
            start_components(catalog, allocator, &list, started.regions, started.entries, report);
    }

    /* A region no started component maps has nobody to give it back later. */
    for (uint32_t i = 0; i < regions_len; i++) {
        started.regions[i]->starting = false;
        component_region_settle(started.regions[i]);
    }

    started.kept = true;
    started.catalog = catalog;
    started.allocator = allocator;
    started.list = list;
    for (uint32_t i = 0; i < list.components; i++) {
        started.generations[i] = started.entries[i] != NULL ? started.entries[i]->generation : 0;
    }

    return result;
}

/* A component's entry as the list last started it, or NULL once that reservation has gone. */
static Component *entry_now(uint32_t index)
{
    Component *entry = started.entries[index];

    if (entry == NULL || !entry->in_use || entry->generation != started.generations[index]) {
        return NULL;
    }

    return entry;
}

/*
 * Every member still running ended, as TerminateProcess ends a process: a
 * caller of one that ended waits in its call for good (ADR-176).
 */
static void end_members(const bool *members)
{
    for (uint32_t i = 0; i < started.list.components; i++) {
        Component *entry = members[i] ? entry_now(i) : NULL;

        if (entry != NULL && entry->process != NULL && !entry->ended) {
            entry->ending = true;
            process_terminate(entry->process, 0);
        }
    }
}

/*
 * Until every member's old process has been collected, its maps dropped
 * with it, and every drive it served has gone: a request region a volume
 * still holds, or an old map still counts, is not the new server's alone.
 */
static bool wait_gone(const bool *members)
{
    for (uint32_t tick = 0; tick < RESTART_TICKS; tick++) {
        bool gone = true;

        process_collect();
        for (uint32_t i = 0; i < started.list.components; i++) {
            if (members[i] && (entry_now(i) != NULL ||
                               volume_served_by(started.entries[i], started.generations[i]))) {
                gone = false;
            }
        }
        if (gone) {
            return true;
        }
        thread_sleep(1);
    }

    return false;
}

/*
 * The regions the members map: one a component that lives still maps is
 * theirs as it is, and one nobody holds any more is taken again, zeroed.
 */
static bool take_member_regions(const bool *members)
{
    for (uint32_t i = 0; i < started.list.regions; i++) {
        if (started.regions[i] != NULL && !started.regions[i]->in_use) {
            started.regions[i] = NULL;
        }
    }
    for (uint32_t i = 0; i < started.list.maps; i++) {
        StartListMap map;
        StartListRegion region;

        start_list_map(&started.list, i, &map);
        if (!members[map.component] || started.regions[map.region] != NULL) {
            continue;
        }
        start_list_region(&started.list, map.region, &region);
        started.regions[map.region] = component_region_take(
            started.allocator, region.pages, start_list_region_physical(&started.list, map.region));
        if (started.regions[map.region] == NULL) {
            serial_write_line("COMPONENT: start list has no room for its regions");
            return false;
        }
    }

    return true;
}

/*
 * A new entry for each member, and every channel with an end among them
 * connected again: a peer that lives on has its end pointed at the new entry.
 */
static bool reserve_members(const bool *members)
{
    StartListComponent entry;

    for (uint32_t i = 0; i < started.list.components; i++) {
        if (!members[i]) {
            continue;
        }
        start_list_component(&started.list, i, &entry);
        started.entries[i] = component_reserve(entry.name);
        if (started.entries[i] == NULL) {
            say_failed(entry.name, "no room", "");
            return false;
        }
        started.generations[i] = started.entries[i]->generation;
    }
    for (uint32_t i = 0; i < started.list.channels; i++) {
        StartListChannel channel;

        start_list_channel(&started.list, i, &channel);

        Component *first = entry_now(channel.first);
        Component *second = entry_now(channel.second);

        if ((members[channel.first] || members[channel.second]) && first != NULL &&
            second != NULL) {
            component_connect(first, channel.first_id, second, channel.second_id, channel.flags);
        }
    }

    return true;
}

/* A member started again from inside a program's call, and waited for. */
static component_restart_t restart_one(uint32_t index)
{
    StartListComponent entry;

    start_list_component(&started.list, index, &entry);

    const BootObject *image = boot_objects_find(started.catalog, entry.image);

    if (image == NULL) {
        say_failed(entry.name, "no module ", entry.image);
        return ComponentRestartFailed;
    }

    ComponentSetup setup = {&started.list,    index,           entry.first_patch,
                            entry.patches,    started.regions, started.pci_ports,
                            started.pci_lines};
    Win32Process *process;
    component_elf_error_t image_error = ComponentElfOk;
    component_start_error_t result =
        component_start(started.allocator, started.catalog, started.entries[index], image->bytes,
                        entry.stack_size, &setup, &process, &image_error);

    if (result != ComponentStartOk) {
        say_failed(entry.name, start_error_text(result),
                   result == ComponentStartBadImage ? component_elf_error_text(image_error) : "");
        return ComponentRestartFailed;
    }
    for (uint32_t tick = 0; tick < RESTART_TICKS; tick++) {
        const Component *now = entry_now(index);

        if (started.entries[index]->left) {
            say_left(entry.name);
            return ComponentRestartOk;
        }
        if (now == NULL || now->ended) {
            say_failed(entry.name, "ended before it was ready", "");
            return ComponentRestartFailed;
        }
        if (now->ready) {
            serial_write("COMPONENT: ");
            serial_write(entry.name);
            serial_write_line(" ready");
            return ComponentRestartOk;
        }
        thread_sleep(1);
    }
    say_failed(entry.name, "stuck before it was ready", "");

    return ComponentRestartStuck;
}

component_restart_t component_boot_restart(const char *name)
{
    bool members[START_LIST_COMPONENTS_MAX];
    StartListComponent entry;
    uint32_t index = 0;

    while (started.kept && index < started.list.components) {
        start_list_component(&started.list, index, &entry);
        if (strcmp(entry.name, name) == 0) {
            break;
        }
        index++;
    }
    if (!started.kept || index == started.list.components) {
        return ComponentRestartUnknown;
    }

    start_list_callers(&started.list, index, members);
    end_members(members);
    if (!wait_gone(members)) {
        return ComponentRestartStuck;
    }

    component_restart_t result = ComponentRestartFailed;

    if (take_member_regions(members) && reserve_members(members)) {
        result = ComponentRestartOk;
        for (uint32_t i = 0; i < started.list.components && result == ComponentRestartOk; i++) {
            if (members[i]) {
                result = restart_one(i);
            }
        }
    }

    /* Members never started give their entries back, and regions nobody maps go. */
    for (uint32_t i = 0; i < started.list.components; i++) {
        Component *now = members[i] ? entry_now(i) : NULL;

        if (now != NULL && now->process == NULL) {
            component_unreserve(now);
        }
    }
    for (uint32_t i = 0; i < started.list.regions; i++) {
        if (started.regions[i] != NULL) {
            component_region_settle(started.regions[i]);
        }
    }

    return result;
}
