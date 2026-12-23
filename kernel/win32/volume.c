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
#include "file_object.h"
#include "fs_drive_error.h"
#include "kernel32.h"
#include "libk.h"
#include "physmap.h"
#include "process.h"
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
    /* The threads whose requests a lock holds back, each with its slot, or none for a mapping. */
    WaitQueue held_back;
    /*
     * While a level 0 lock is decided, one more than the slot of the thread that asks for it, else
     * 0: no other request begins meanwhile (any_file_open).
     */
    uint32_t deciding;
} Volume;

/* A request told while its volume had no free slot. */
typedef struct
{
    uint32_t drive;
    uint32_t op;
    uint32_t argument;
} VolumeTold;

/* The slots another program's requests leave free while a lock may hold some of them back. */
#define SLOTS_FOR_OWNER 2U

/* CreateFileA's disposition that neither makes a file nor empties one. */
#define OPEN_EXISTING 3U
#define ERROR_WRITE_PROTECT 19U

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
/*
 * Each drive's lock, which is its program's whatever becomes of the drive's
 * server, and whether sectors of the volume were written past its files since
 * it was last mounted (ADR-602).
 */
static VolumeLock locks[VOLUME_DRIVES];
static bool raw_written[VOLUME_DRIVES];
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

static uint32_t busy_slots(const Volume *volume)
{
    uint32_t busy = 0;

    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        busy += volume->busy[i] ? 1U : 0U;
    }

    return busy;
}

static bool any_busy(const Volume *volume)
{
    return busy_slots(volume) != 0;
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
 * This moment as FAT stamps it: the CMOS clock's, which keeps local time
 * (kernel32_local_time), or DOS's first day for a clock that cannot be read
 * or is past FAT's years (PROVISIONAL).
 */
static CalendarDosStamp stamp_now(void)
{
    const CalendarDosStamp first_day = {DOS_FIRST_DATE, 0, 0};
    CalendarDosStamp stamp;
    RtcTime time;

    if (!rtc_read(&time)) {
        return first_day;
    }

    CalendarTime moment = {time.year, time.month,  0,           time.day,
                           time.hour, time.minute, time.second, time.millisecond};

    return calendar_to_dos(&moment, &stamp) ? stamp : first_day;
}

/*
 * The moment a request is asked, for those that carry one (fs_protocol.h). A
 * told one may be: closing a written file stamps it.
 */
static void stamp_slot(FsSlot *slot)
{
    CalendarDosStamp stamp = {0, 0, 0};

    if (fs_op_carries_moment(slot->op)) {
        stamp = stamp_now();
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

static VolumeLock *lock_of(const Volume *volume)
{
    return &locks[volume - volumes];
}

/* Whether another program's lock, at level 2 or 3, may hold back what the current one asks. */
static bool may_be_held_back(const Volume *volume)
{
    const VolumeLock *lock = lock_of(volume);

    return !lock->exclusive && lock->held >= 2 && lock->program != process_id(process_current());
}

/* A slot given back goes first to a request told while none was free. */
static void release_slot(Volume *volume, uint32_t index)
{
    VolumeTold next;

    volume->view->slot[index].state = FS_SLOT_FREE;
    volume->busy[index] = false;
    volume->abandoned[index] = false;
    if (volume->deciding == index + 1U) {
        /* Decided, or its thread is gone: every request that waited may begin. */
        volume->deciding = 0;
        wake_all(&volume->free_slots);
    }
    if (volume->ready && take_told((uint32_t) (volume - volumes), &next)) {
        ask_told(volume, index, next.op, next.argument);
        return;
    }
    if (lock_of(volume)->held >= 2 || volume->deciding != 0) {
        /*
         * The first to wait may be one that must leave the slot to the lock's
         * owner, or one a lock being decided keeps waiting.
         */
        wake_all(&volume->free_slots);
    } else {
        wake_one(&volume->free_slots);
    }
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
    wait_queue_init(&volume->held_back);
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
        wake_all(&volume->held_back);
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

        bool leaves_slots =
            volume->deciding != 0 ||
            (may_be_held_back(volume) && busy_slots(volume) >= FS_SLOTS - SLOTS_FOR_OWNER);

        for (uint32_t i = 0; i < FS_SLOTS; i++) {
            if (volume->busy[i] || leaves_slots) {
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

/*
 * What a request wants of a locked volume; false for one that no lock
 * stops: a close, and what mounts the volume or asks of its disk alone. An
 * open that may make or empty its file writes, whatever its access: one of
 * a file that is there waits for its writes (Q111LOCK openw, make;
 * PROVISIONAL for OPEN_ALWAYS on a file that is there).
 */
static bool lock_use_of(const FsSlot *slot, volume_lock_use_t *use_out)
{
    switch (slot->op) {
    case FS_OP_CLOSE:
    case FS_OP_FIND_CLOSE:
    case FS_OP_ACCESSED:
    case FS_OP_MOUNT:
    case FS_OP_UNMOUNT:
    case FS_OP_REMOUNT:
    case FS_OP_DISK:
        return false;
    case FS_OP_READ_SECTORS:
        *use_out = VolumeLockUseRawRead;
        return true;
    case FS_OP_WRITE_SECTORS:
        *use_out = VolumeLockUseRawWrite;
        return true;
    case FS_OP_OPEN:
        *use_out = slot->arguments[2] == OPEN_EXISTING ? VolumeLockUseRead : VolumeLockUseWrite;
        return true;
    case FS_OP_WRITE:
    case FS_OP_SET_END:
    case FS_OP_MAKE_DIRECTORY:
    case FS_OP_REMOVE_DIRECTORY:
    case FS_OP_DELETE:
    case FS_OP_MOVE:
    case FS_OP_SET_ATTRIBUTES:
    case FS_OP_SET_TIMES:
    case FS_OP_COPY:
        *use_out = VolumeLockUseWrite;
        return true;
    default:
        *use_out = VolumeLockUseRead;
        return true;
    }
}

/* The error of a request a lock refuses, in the shape its reason has. */
static uint32_t lock_error(const FsSlot *slot, volume_lock_verdict_t verdict)
{
    bool root = slot->name[0] == '\\' && slot->name[1] == '\0';

    switch (verdict) {
    case VolumeLockRefusesAll:
        return fs_drive_error(slot->op, root, FS_DRIVE_LOCKED);
    case VolumeLockRefusesFormatting:
        return fs_drive_error(slot->op, root, FS_DRIVE_FORMATTING);
    default:
        return ERROR_WRITE_PROTECT;
    }
}

/*
 * The verdict on a use of the volume by the current program, waited for while
 * a lock holds it back; false when the volume's server ended meanwhile.
 */
static bool judge_use(Volume *volume, volume_lock_use_t use, volume_lock_verdict_t *verdict_out)
{
    uint32_t generation = volume->generation;
    uint32_t program = process_id(process_current());

    for (;;) {
        if (!volume->in_use || volume->generation != generation || !volume->ready) {
            return false;
        }
        *verdict_out = volume_lock_judge(lock_of(volume), program, use);
        if (*verdict_out != VolumeLockHolds) {
            return true;
        }
        thread_wait_for_reply(&volume->held_back);
    }
}

volume_result_t volume_ask(FsSlot *slot)
{
    uint32_t index;
    Volume *volume = volume_of_slot(slot, &index);
    volume_lock_use_t use = VolumeLockUseRead;
    volume_lock_verdict_t verdict = VolumeLockAllows;

    if (volume == NULL || !volume->ready) {
        return VolumeNotReady;
    }

    bool judged = lock_use_of(slot, &use);

    if (judged && !judge_use(volume, use, &verdict)) {
        return VolumeNotReady;
    }
    if (verdict != VolumeLockAllows) {
        slot->error = lock_error(slot, verdict);
        slot->state = FS_SLOT_ANSWERED;
        return VolumeAnswered;
    }
    if (use == VolumeLockUseRawWrite) {
        raw_written[volume - volumes] = true;
    }

    stamp_slot(slot);
    slot->sequence = ++volume->sequence;
    cpu_compiler_barrier();
    slot->state = FS_SLOT_ASKED;
    component_notify_from_kernel(volume->server, volume->server_generation, volume->channel);
    while (slot->state != FS_SLOT_ANSWERED && volume->ready) {
        thread_wait_for_reply(&volume->answered[index]);
    }
    if (slot->state != FS_SLOT_ANSWERED) {
        return VolumeNotReady;
    }
    if (judged && slot->error == 0) {
        volume_lock_used(lock_of(volume), process_id(process_current()), use);
    }

    return VolumeAnswered;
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

const VolumeLock *volume_lock_of(uint32_t letter)
{
    return &locks[(letter & ~0x20U) - 'A'];
}

/* A request asked and not told, which may be opening a file, but for the one in slot @p but. */
static bool request_under_way(const Volume *volume, uint32_t but)
{
    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        if (i != but && volume->busy[i] && !volume->abandoned[i]) {
            return true;
        }
    }

    return false;
}

/*
 * Whether a file is open on a volume nobody has locked, as level 0 asks. A
 * request under way may be opening one, so those are answered first, and none
 * begins until this has looked: a program that only searches the drive at
 * that moment, as init does for the session's sounds, refuses nobody a lock.
 * The slot taken here marks the drive, and is given back like any other if
 * the thread is destroyed. Another program's lock ends the wait, as it has
 * the answer then: it may hold back the very requests waited for, and its own
 * must begin again (volume_take_lock wakes this thread).
 */
static bool any_file_open(Volume *volume, uint32_t letter)
{
    volume_result_t result;
    uint32_t index = FS_SLOTS;
    FsSlot *slot = volume_begin(letter, &result);

    if (slot == NULL) {
        return file_objects_on(letter & ~0x20U) || request_under_way(volume, FS_SLOTS);
    }
    (void) volume_of_slot(slot, &index);
    volume->deciding = index + 1U;
    while (volume->ready && lock_of(volume)->program == 0 && request_under_way(volume, index)) {
        thread_wait_for_reply(&volume->free_slots);
    }

    bool open = file_objects_on(letter & ~0x20U) || request_under_way(volume, index);

    volume_end(slot);

    return open;
}

bool volume_take_lock(uint32_t letter, uint32_t level, uint32_t permissions, bool watched)
{
    Volume *volume = volume_of_letter(letter);

    if (volume == NULL || !volume->in_use) {
        return false;
    }

    /* Only the first lock of level 0 minds: under another program's, requests may wait for long. */
    bool files_open =
        watched || (level == 0 && lock_of(volume)->program == 0 && any_file_open(volume, letter));

    bool taken = volume_lock_take(lock_of(volume), process_id(process_current()), level,
                                  permissions, files_open);

    if (taken && volume->deciding != 0) {
        wake_all(&volume->free_slots);
    }

    return taken;
}

/* What a lock held back or left no slot for looks again. */
static void wake_held_back(Volume *volume)
{
    wake_all(&volume->held_back);
    wake_all(&volume->free_slots);
}

bool volume_give_lock(uint32_t letter)
{
    Volume *volume = volume_of_letter(letter);
    uint32_t program = process_id(process_current());

    if (volume == NULL || lock_of(volume)->program != program) {
        return false;
    }

    VolumeLock *lock = lock_of(volume);
    uint32_t drive = (uint32_t) (volume - volumes);
    bool looks = lock->held == 1 || volume_lock_formatting(lock);

    if (looks && raw_written[drive] && !file_objects_on(letter & ~0x20U)) {
        /* Before the wait: another thread of the program may write sectors meanwhile. */
        raw_written[drive] = false;
        (void) ask_drive(letter, FS_OP_REMOUNT);
        epochs[drive]++;
    }
    if (!volume_lock_give(lock, program)) {
        return false;
    }
    wake_held_back(volume);

    return true;
}

bool volume_held_alone(uint32_t letter)
{
    const VolumeLock *lock = volume_lock_of(letter);

    return lock->exclusive && lock->program == process_id(process_current());
}

bool volume_ask_lock_flag(uint32_t letter, uint32_t *changed_out)
{
    Volume *volume = volume_of_letter(letter);

    return volume != NULL &&
           volume_lock_flag(lock_of(volume), process_id(process_current()), changed_out);
}

bool volume_map_allowed(uint32_t letter)
{
    Volume *volume = volume_of_letter(letter);
    volume_lock_verdict_t verdict;

    /* A drive that is gone says so itself, when the file is asked for its size. */
    if (volume == NULL || !judge_use(volume, VolumeLockUseMap, &verdict)) {
        return true;
    }
    if (verdict != VolumeLockAllows) {
        return false;
    }
    volume_lock_used(lock_of(volume), process_id(process_current()), VolumeLockUseMap);

    return true;
}

void volume_drop_locks(uint32_t program)
{
    for (uint32_t drive = 0; drive < VOLUME_DRIVES; drive++) {
        Volume *volume = &volumes[drive];

        if (locks[drive].program != program) {
            continue;
        }
        memset(&locks[drive], 0, sizeof(locks[drive]));
        if (raw_written[drive] && !file_objects_on('A' + drive)) {
            raw_written[drive] = false;
            epochs[drive]++;
            (void) volume_tell('A' + drive, FS_OP_REMOUNT, 0);
        }
        wake_held_back(volume);
    }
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
