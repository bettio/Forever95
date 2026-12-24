/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "fm.h"

#include "execution_context.h"
#include "fm_server.h"
#include "libk.h"
#include "physmap.h"
#include "process.h"
#include "user_startup.h"

/* Writes copied in from the program at a time. */
#define FM_COPIED 64U

typedef struct
{
    /* A driver offered it and lives. */
    bool in_use;
    Component *driver;
    uint32_t driver_generation;
    uint32_t channel;
    ComponentRegion *region;
    FmServer *server;
    uint32_t voices;
    /* Its own count of what it added: the page is the driver's to write too. */
    uint32_t added;
    /* The holder, a process id, 0 for none. */
    uint32_t owner;
} FmDevice;

static FmDevice device;

bool fm_ready(void)
{
    return device.in_use;
}

bool fm_held(void)
{
    return device.in_use && device.owner != 0;
}

static void tell_driver(void)
{
    component_notify_from_kernel(device.driver, device.driver_generation, device.channel);
}

bool fm_offer(Component *driver, ComponentRegion *region, uint32_t channel)
{
    if (device.in_use) {
        return false;
    }
    memset(&device, 0, sizeof(device));
    device.in_use = true;
    device.driver = driver;
    device.driver_generation = driver->generation;
    device.channel = channel;
    device.region = region;
    component_region_hold(region);
    device.server = phys_to_virt(region->frames.base);
    device.voices = device.server->voices == FM_VOICES_OPL3 ? FM_VOICES_OPL3 : FM_VOICES_OPL2;
    device.added = device.server->added;

    return true;
}

void fm_driver_ended(const Component *driver)
{
    if (!device.in_use || device.driver != driver) {
        return;
    }
    device.in_use = false;
    device.owner = 0;
    component_region_unhold(device.region);
}

/* What is still in the ring is not played, and the chip is reset. */
static void silence(void)
{
    device.server->silent_from = device.added;
    device.server->silenced++;
    tell_driver();
}

void fm_process_ended(const Win32Process *process)
{
    if (device.in_use && device.owner != 0 && device.owner == process_id(process)) {
        device.owner = 0;
        silence();
    }
}

/* As many of the program's writes as the ring has room for; the rest is the program's to give
 * again. */
static uint32_t add_writes(uint32_t pointer, uint32_t count, uint32_t *value)
{
    uint32_t waiting = device.added - device.server->taken;
    uint32_t room = waiting < FM_SERVER_RING ? FM_SERVER_RING - waiting : 0;
    uint32_t left = count < room ? count : room;

    while (left != 0) {
        uint32_t writes[FM_COPIED];
        uint32_t part = left < FM_COPIED ? left : FM_COPIED;

        if (!process_copy_in(writes, (const void *) (uintptr_t) (pointer + *value * 4U),
                             part * sizeof(writes[0]))) {
            break;
        }
        for (uint32_t i = 0; i < part; i++) {
            device.server->writes[device.added++ % FM_SERVER_RING] =
                writes[i] & FM_REGISTER_WRITE_MASK;
        }
        device.server->added = device.added;
        *value += part;
        left -= part;
    }
    if (*value != 0) {
        tell_driver();
    }

    return left == 0 ? FM_OK : FM_BAD_POINTER;
}

uint32_t fm_serve(uint32_t operation, uint32_t first, uint32_t second, uint32_t *value)
{
    uint32_t caller = process_id(process_current());

    *value = 0;
    if (!device.in_use) {
        return FM_NO_DEVICE;
    }
    if (operation == FM_OP_VOICES) {
        *value = device.voices;
        return FM_OK;
    }
    if (operation == FM_OP_OPEN) {
        if (device.owner != 0) {
            return FM_BUSY;
        }
        device.owner = caller;
        silence();
        return FM_OK;
    }
    if (device.owner != caller) {
        return FM_NOT_OPEN;
    }
    switch (operation) {
    case FM_OP_WRITE:
        return add_writes(first, second, value);
    case FM_OP_CLOSE:
        device.owner = 0;
        return FM_OK;
    default:
        return FM_BAD_CALL;
    }
}
