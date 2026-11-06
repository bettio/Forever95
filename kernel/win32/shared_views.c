/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "shared_views.h"

#include "libk.h"

static SharedViews machine;

void shared_views_init(SharedViews *views, uint32_t base, uint32_t size)
{
    memset(views, 0, sizeof(*views));
    views->base = base;
    views->granules = size / SHARED_VIEWS_GRANULE;
}

SharedViews *shared_views_machine(void)
{
    return &machine;
}

static bool granule_used(const SharedViews *views, uint32_t granule)
{
    return (views->used[granule / 8U] & (1U << (granule % 8U))) != 0;
}

static void mark(SharedViews *views, uint32_t first, uint32_t count, bool used)
{
    for (uint32_t granule = first; granule < first + count; granule++) {
        if (used) {
            views->used[granule / 8U] |= (uint8_t) (1U << (granule % 8U));
        } else {
            views->used[granule / 8U] &= (uint8_t) ~(1U << (granule % 8U));
        }
    }
}

static uint32_t granules_for(uint32_t size)
{
    return size / SHARED_VIEWS_GRANULE + (size % SHARED_VIEWS_GRANULE != 0 ? 1U : 0U);
}

bool shared_views_reserve(SharedViews *views, uint32_t size, uint32_t *base_out)
{
    uint32_t needed = granules_for(size);
    uint32_t run = 0;

    if (needed == 0 || needed > views->granules) {
        return false;
    }

    for (uint32_t granule = 0; granule < views->granules; granule++) {
        run = granule_used(views, granule) ? 0 : run + 1;

        if (run == needed) {
            uint32_t first = granule + 1 - needed;

            mark(views, first, needed, true);
            *base_out = views->base + first * SHARED_VIEWS_GRANULE;

            return true;
        }
    }

    return false;
}

void shared_views_unreserve(SharedViews *views, uint32_t base, uint32_t size)
{
    mark(views, (base - views->base) / SHARED_VIEWS_GRANULE, granules_for(size), false);
}

static SharedView *find(SharedViews *views, uint32_t pid, uint32_t address)
{
    for (uint32_t i = 0; i < SHARED_VIEWS_RECORDS; i++) {
        SharedView *view = &views->views[i];

        if (view->count != 0 && view->pid == pid && view->address == address) {
            return view;
        }
    }

    return NULL;
}

bool shared_views_add(SharedViews *views, uint32_t pid, uint32_t address, SharedObject *mapping)
{
    SharedView *view = find(views, pid, address);

    if (view != NULL) {
        view->count++;
        return true;
    }

    for (uint32_t i = 0; i < SHARED_VIEWS_RECORDS; i++) {
        view = &views->views[i];

        if (view->count == 0) {
            view->pid = pid;
            view->address = address;
            view->count = 1;
            view->mapping = mapping;

            return true;
        }
    }

    return false;
}

SharedObject *shared_views_remove(SharedViews *views, uint32_t pid, uint32_t address)
{
    SharedView *view = find(views, pid, address);

    if (view == NULL) {
        return NULL;
    }

    view->count--;

    return view->mapping;
}

/* A view runs from its address to its mapping's end. */
const SharedView *shared_views_holding(const SharedViews *views, uint32_t pid, uint32_t address)
{
    for (uint32_t i = 0; i < SHARED_VIEWS_RECORDS; i++) {
        const SharedView *view = &views->views[i];

        if (view->count == 0 || view->pid != pid || address < view->address) {
            continue;
        }

        const SharedMapping *mapping = &view->mapping->as.mapping;

        if (address - mapping->base < mapping->size) {
            return view;
        }
    }

    return NULL;
}

void shared_views_release_process(SharedViews *views, SharedObjects *objects, uint32_t pid)
{
    for (uint32_t i = 0; i < SHARED_VIEWS_RECORDS; i++) {
        SharedView *view = &views->views[i];

        if (view->pid != pid) {
            continue;
        }

        while (view->count != 0) {
            view->count--;
            shared_objects_release(objects, view->mapping);
        }
    }
}

uint32_t shared_views_live(const SharedViews *views)
{
    uint32_t live = 0;

    for (uint32_t i = 0; i < SHARED_VIEWS_RECORDS; i++) {
        live += views->views[i].count;
    }

    return live;
}
