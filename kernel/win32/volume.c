/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The volumes file systems' servers offer (ADR-178). The kernel writes
 * requests into a server's region through the direct map and waits for its
 * notification; whatever the server writes back is trusted for nothing but
 * being an answer, so every reader of a slot checks what it takes from it.
 */

#include "volume.h"

#include "libk.h"
#include "physmap.h"
#include "scheduler.h"
#include "thread.h"
#include "wait_queue.h"

typedef struct
{
    bool in_use;
    /* Its server lives: requests can be asked. */
    bool ready;
    Component *server;
    uint32_t server_generation;
    uint32_t channel;
    ComponentRegion *region;
    FsRegion *view;
    /* Counts the volumes this letter has had, so a waiter can tell its own from a new one. */
    uint32_t generation;
    uint32_t sequence;
    bool busy[FS_SLOTS];
    /* A slot whose thread was destroyed while the server held its request. */
    bool abandoned[FS_SLOTS];
    /* The thread waiting for each slot's answer, and the threads waiting for a slot. */
    WaitQueue answered[FS_SLOTS];
    WaitQueue free_slots;
} Volume;

static Volume volumes[VOLUME_DRIVES];

static Volume *volume_of_letter(uint32_t letter)
{
    letter &= ~0x20U;
    if (letter < 'A' || letter > 'Z') {
        return NULL;
    }

    return &volumes[letter - 'A'];
}

/* The volume a slot belongs to, and its place there. */
static Volume *volume_of_slot(const FsSlot *slot, uint32_t *index)
{
    for (uint32_t drive = 0; drive < VOLUME_DRIVES; drive++) {
        Volume *volume = &volumes[drive];

        if (!volume->in_use) {
            continue;
        }
        for (uint32_t i = 0; i < FS_SLOTS; i++) {
            if (&volume->view->slot[i] == slot) {
                *index = i;
                return volume;
            }
        }
    }

    return NULL;
}

static bool any_busy(const Volume *volume)
{
    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        if (volume->busy[i]) {
            return true;
        }
    }

    return false;
}

/* A volume whose server has ended goes once no slot of it is in use. */
static void settle(Volume *volume)
{
    if (volume->ready || any_busy(volume)) {
        return;
    }

    component_region_unhold(volume->region);
    volume->in_use = false;
    volume->region = NULL;
    volume->view = NULL;
    volume->server = NULL;
}

static void wake_all(WaitQueue *queue)
{
    Thread *thread;

    while ((thread = wait_queue_pop(queue)) != NULL) {
        scheduler_wake(thread, 0);
    }
}

static void wake_one(WaitQueue *queue)
{
    Thread *thread = wait_queue_pop(queue);

    if (thread != NULL) {
        scheduler_wake(thread, 0);
    }
}

static void release_slot(Volume *volume, uint32_t index)
{
    volume->view->slot[index].state = FS_SLOT_FREE;
    volume->busy[index] = false;
    volume->abandoned[index] = false;
    wake_one(&volume->free_slots);
    settle(volume);
}

bool volume_offer(Component *server, uint32_t letter, ComponentRegion *region, uint32_t channel)
{
    Volume *volume = volume_of_letter(letter);

    if (volume == NULL || volume->in_use) {
        return false;
    }

    uint32_t generation = volume->generation + 1;

    memset(volume, 0, sizeof(*volume));
    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        wait_queue_init(&volume->answered[i]);
    }
    wait_queue_init(&volume->free_slots);
    volume->in_use = true;
    volume->ready = true;
    volume->generation = generation;
    volume->server = server;
    volume->server_generation = server->generation;
    volume->channel = channel;
    volume->region = region;
    volume->view = phys_to_virt(region->frames.base);
    component_region_hold(region);
    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        volume->view->slot[i].state = FS_SLOT_FREE;
    }

    return true;
}

void volume_notified(uint32_t drive)
{
    if (drive >= VOLUME_DRIVES || !volumes[drive].in_use) {
        return;
    }

    Volume *volume = &volumes[drive];

    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        if (!volume->busy[i] || volume->view->slot[i].state != FS_SLOT_ANSWERED) {
            continue;
        }
        if (volume->abandoned[i]) {
            release_slot(volume, i);
            continue;
        }
        wake_one(&volume->answered[i]);
    }
}

void volume_server_ended(const Component *server)
{
    for (uint32_t drive = 0; drive < VOLUME_DRIVES; drive++) {
        Volume *volume = &volumes[drive];

        if (!volume->in_use || volume->server != server) {
            continue;
        }
        volume->ready = false;
        for (uint32_t i = 0; i < FS_SLOTS; i++) {
            if (volume->abandoned[i]) {
                volume->busy[i] = false;
                volume->abandoned[i] = false;
            }
            wake_all(&volume->answered[i]);
        }
        wake_all(&volume->free_slots);
        settle(volume);
    }
}

FsSlot *volume_begin(uint32_t letter, volume_result_t *result)
{
    Volume *volume = volume_of_letter(letter);

    if (volume == NULL || !volume->in_use) {
        *result = VolumeNone;
        return NULL;
    }

    uint32_t generation = volume->generation;

    for (;;) {
        if (!volume->in_use || volume->generation != generation || !volume->ready) {
            *result = VolumeNotReady;
            return NULL;
        }
        for (uint32_t i = 0; i < FS_SLOTS; i++) {
            if (volume->busy[i]) {
                continue;
            }

            FsSlot *slot = &volume->view->slot[i];

            volume->busy[i] = true;
            memset(slot, 0, offsetof(FsSlot, data));
            thread_current()->wait.volume_slot = slot;

            return slot;
        }
        thread_wait_for_reply(&volume->free_slots);
    }
}

volume_result_t volume_ask(FsSlot *slot)
{
    uint32_t index;
    Volume *volume = volume_of_slot(slot, &index);

    if (volume == NULL || !volume->ready) {
        return VolumeNotReady;
    }

    slot->sequence = ++volume->sequence;
    slot->state = FS_SLOT_ASKED;
    component_notify_from_kernel(volume->server, volume->server_generation, volume->channel);
    while (slot->state != FS_SLOT_ANSWERED && volume->ready) {
        thread_wait_for_reply(&volume->answered[index]);
    }

    return slot->state == FS_SLOT_ANSWERED ? VolumeAnswered : VolumeNotReady;
}

void volume_end(FsSlot *slot)
{
    uint32_t index;
    Volume *volume = volume_of_slot(slot, &index);

    thread_current()->wait.volume_slot = NULL;
    if (volume != NULL) {
        release_slot(volume, index);
    }
}

void volume_slot_abandon(FsSlot *slot)
{
    uint32_t index;
    Volume *volume = volume_of_slot(slot, &index);

    if (volume == NULL) {
        return;
    }
    /* The server still holds the request: the slot is given back when it answers. */
    if (volume->ready && slot->state == FS_SLOT_ASKED) {
        volume->abandoned[index] = true;
        return;
    }
    release_slot(volume, index);
}

bool volume_ready(uint32_t letter)
{
    const Volume *volume = volume_of_letter(letter);

    return volume != NULL && volume->in_use && volume->ready;
}

bool volume_exists(uint32_t letter)
{
    const Volume *volume = volume_of_letter(letter);

    return volume != NULL && volume->in_use;
}

uint32_t volumes_live(void)
{
    uint32_t live = 0;

    for (uint32_t drive = 0; drive < VOLUME_DRIVES; drive++) {
        live += volumes[drive].in_use ? 1U : 0U;
    }

    return live;
}
