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

#include "abi.h"
#include "calendar.h"
#include "cpu.h"
#include "kernel32.h"
#include "libk.h"
#include "physmap.h"
#include "rtc.h"
#include "scheduler.h"
#include "serial.h"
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
    /* Offered as a CD-ROM drive: read once, as the server may write its region after. */
    bool cd_rom;
    uint32_t sequence;
    bool busy[FS_SLOTS];
    /* A slot whose thread was destroyed while the server held its request. */
    bool abandoned[FS_SLOTS];
    /* The thread waiting for each slot's answer, and the threads waiting for a slot. */
    WaitQueue answered[FS_SLOTS];
    WaitQueue free_slots;
} Volume;

/* A request told while its volume had no free slot. */
typedef struct
{
    uint32_t drive;
    uint32_t op;
    uint32_t argument;
} VolumeTold;

/* DOS's first day, 1980-01-01, as FAT stamps it. */
#define DOS_FIRST_DATE 0x0021U

static Volume volumes[VOLUME_DRIVES];
/* Whether a drive is mounted as its server offers it: in every boot but one with init (ADR-183). */
static bool automount = true;
/*
 * Each drive's offers and unmounts, counted for good: an open made before the
 * last of them was closed by it, and the server's name for it may name
 * another open since (ADR-183).
 */
static uint32_t epochs[VOLUME_DRIVES];
/* Every volume's told requests, in the order they were told. */
static VolumeTold told[VOLUME_TOLD_MAX];
static uint32_t told_count;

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

/*
 * The moment a request is asked, as FAT stamps it (fs_protocol.h): the CMOS
 * clock, which keeps local time (kernel32_local_time), or DOS's first day for
 * a clock that cannot be read or is past FAT's years (PROVISIONAL). Every
 * request carries one, a told one too: closing a written file stamps it.
 */
static void stamp_slot(FsSlot *slot)
{
    RtcTime time;
    CalendarDosStamp stamp = {DOS_FIRST_DATE, 0, 0};

    if (rtc_read(&time)) {
        CalendarTime moment = {time.year, time.month,  0,           time.day,
                               time.hour, time.minute, time.second, 0};

        if (!calendar_to_dos(&moment, &stamp)) {
            stamp.date = DOS_FIRST_DATE;
            stamp.time = 0;
            stamp.hundredths = 0;
        }
    }
    slot->dos_date = stamp.date;
    slot->dos_time = stamp.time;
    slot->hundredths = stamp.hundredths;
}

/* A told request into a slot: nobody waits for it, so its answer gives the slot back. */
static void ask_told(Volume *volume, uint32_t index, uint32_t op, uint32_t argument)
{
    FsSlot *slot = &volume->view->slot[index];

    volume->busy[index] = true;
    volume->abandoned[index] = true;
    memset(slot, 0, offsetof(FsSlot, data));
    slot->op = op;
    slot->arguments[0] = argument;
    stamp_slot(slot);
    slot->sequence = ++volume->sequence;
    /* The request whole before the server, which may run at any moment, can see it asked. */
    cpu_compiler_barrier();
    slot->state = FS_SLOT_ASKED;
    component_notify_from_kernel(volume->server, volume->server_generation, volume->channel);
}

/* The first request told for the drive and still waiting, taken off the list; false for none. */
static bool take_told(uint32_t drive, VolumeTold *out)
{
    for (uint32_t i = 0; i < told_count; i++) {
        if (told[i].drive != drive) {
            continue;
        }
        *out = told[i];
        memmove(&told[i], &told[i + 1], (told_count - i - 1) * sizeof(told[0]));
        told_count--;
        return true;
    }

    return false;
}

static void drop_told(uint32_t drive)
{
    VolumeTold dropped;

    while (take_told(drive, &dropped)) {
    }
}

/* A slot given back goes first to a request told while none was free. */
static void release_slot(Volume *volume, uint32_t index)
{
    VolumeTold next;

    volume->view->slot[index].state = FS_SLOT_FREE;
    volume->busy[index] = false;
    volume->abandoned[index] = false;
    if (volume->ready && take_told((uint32_t) (volume - volumes), &next)) {
        ask_told(volume, index, next.op, next.argument);
        return;
    }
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

    epochs[volume - volumes]++;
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
    volume->cd_rom = volume->view->kind == FS_DRIVE_CD_ROM;
    component_region_hold(region);
    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        volume->view->slot[i].state = FS_SLOT_FREE;
    }
    /*
     * Told before anything can be asked, so the server, which takes requests
     * in the order they were asked, mounts before it answers any other.
     */
    if (automount) {
        serial_write("VOLUME: mounting ");
        serial_putc((char) (letter & ~0x20U));
        serial_write_line(":");
        ask_told(volume, 0, FS_OP_MOUNT, 0);
    }

    return true;
}

void volume_set_automount(bool mount)
{
    automount = mount;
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
        drop_told(drive);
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
    k32_profile_catch_up(letter);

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

    stamp_slot(slot);
    slot->sequence = ++volume->sequence;
    cpu_compiler_barrier();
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

bool volume_tell(uint32_t letter, uint32_t op, uint32_t argument)
{
    Volume *volume = volume_of_letter(letter);

    if (volume == NULL || !volume->in_use || !volume->ready) {
        return false;
    }
    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        if (!volume->busy[i]) {
            ask_told(volume, i, op, argument);
            return true;
        }
    }
    if (told_count == VOLUME_TOLD_MAX) {
        return false;
    }
    told[told_count].drive = (uint32_t) (volume - volumes);
    told[told_count].op = op;
    told[told_count].argument = argument;
    told_count++;

    return true;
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

uint32_t volume_epoch(uint32_t letter)
{
    const Volume *volume = volume_of_letter(letter);

    return volume != NULL ? epochs[volume - volumes] : 0;
}

/* One request with nothing in it but its op, asked on the current thread. */
static uint32_t ask_drive(uint32_t letter, uint32_t op)
{
    volume_result_t result;
    FsSlot *slot = volume_begin(letter, &result);

    if (slot == NULL) {
        return result == VolumeNone ? ERROR_INVALID_DRIVE : ERROR_NOT_READY;
    }
    slot->op = op;

    uint32_t error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;

    volume_end(slot);

    return error;
}

uint32_t volume_mount(uint32_t letter)
{
    return ask_drive(letter, FS_OP_MOUNT);
}

/*
 * The epoch moves once the answer is in, whatever it was: every open made
 * before, asked before the unmount or answered before it, is closed now.
 */
uint32_t volume_unmount(uint32_t letter)
{
    uint32_t error = ask_drive(letter, FS_OP_UNMOUNT);
    const Volume *volume = volume_of_letter(letter);

    if (volume != NULL) {
        epochs[volume - volumes]++;
    }

    return error;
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

bool volume_is_cd_rom(uint32_t letter)
{
    const Volume *volume = volume_of_letter(letter);

    return volume != NULL && volume->in_use && volume->cd_rom;
}

bool volume_served_by(const Component *server, uint32_t generation)
{
    for (uint32_t drive = 0; drive < VOLUME_DRIVES; drive++) {
        const Volume *volume = &volumes[drive];

        if (volume->in_use && volume->server == server && volume->server_generation == generation) {
            return true;
        }
    }

    return false;
}

uint32_t volumes_live(void)
{
    uint32_t live = 0;

    for (uint32_t drive = 0; drive < VOLUME_DRIVES; drive++) {
        live += volumes[drive].in_use ? 1U : 0U;
    }

    return live;
}
