/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "sound_buffers.h"
#include "address_space.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "sound_server.h"
#include "user_access.h"
#include "user_startup.h"
#include "wave.h"

#define FRAME PHYS_FRAME_SIZE

/* Where a program keeps a buffer (SOUND_BUFFER_OP_MAKE's, user_startup.h). */
typedef struct
{
    uint32_t samples;
    uint32_t bytes;
    uint32_t status;
} SoundBufferPlace;

/* What a program's SOUND_BUFFER_OP_SET gives (user_startup.h). */
typedef struct
{
    uint32_t rate;
    uint32_t channels;
    uint32_t bits;
    uint32_t play;
    uint32_t position;
    int32_t volume;
    int32_t pan;
    uint32_t frequency;
} SoundBufferSettings;

/* A buffer's record, in a frame of its own: a list through them, no table. */
typedef struct
{
    /* The next record's frame, 0 at the list's end. */
    uint32_t next;
    uint32_t frame;
    uint32_t owner;
    /* Gone with the record at its end, so never stale while the record lives. */
    Win32Process *process;
    /* Its name to the server, in the order buffers are made. */
    uint32_t name;
    SoundBufferPlace place;
    SoundBufferSettings settings;
    /* Moved by every setting, so that the server takes the buffer's settings again. */
    uint32_t generation;
    /*
     * The generation that last put the read position somewhere: what the
     * server mixed before it is not where the program now wants to play.
     */
    uint32_t placed;
    /* Where the mixer reads next, in bytes into the samples. */
    uint32_t read;
    /* The status area's sequence as the kernel last wrote it: never read back from the program. */
    uint32_t sequence;
    /* The server's state for the buffer, kept as it gives it: its first word the generation. */
    uint8_t server_state[SOUND_SERVER_BUFFER_STATE];
} SoundBufferRecord;

_Static_assert(sizeof(SoundBufferRecord) <= FRAME, "a record fits its frame");

static uint32_t first_record;
static uint32_t live;
static uint32_t last_name;

static SoundBufferRecord *record_at(uint32_t frame)
{
    return (SoundBufferRecord *) phys_to_virt(frame);
}

/*
 * The status area, in the program's own memory: its sequence made odd first,
 * then the rest, then even again, so that a program's thread reading it while
 * the kernel is switched away within a call reads again until both agree.
 */
static bool write_status(const VmSpace *space, SoundBufferRecord *record)
{
    uint32_t odd = record->sequence + 1U;
    uint32_t even = record->sequence + 2U;
    uint32_t rest[3] = {record->read, record->settings.play, record->generation};

    if (!user_copy_to(space, record->place.status, &odd, sizeof(odd)) ||
        !user_copy_to(space, record->place.status + sizeof(odd), rest, sizeof(rest)) ||
        !user_copy_to(space, record->place.status, &even, sizeof(even))) {
        return false;
    }
    record->sequence = even;
    return true;
}

static SoundBufferRecord *find(uint32_t owner, uint32_t status, uint32_t *before)
{
    uint32_t previous = 0;

    for (uint32_t at = first_record; at != 0;) {
        SoundBufferRecord *record = record_at(at);

        if (record->owner == owner && record->place.status == status) {
            *before = previous;
            return record;
        }
        previous = at;
        at = record->next;
    }
    return NULL;
}

static void drop(AddressSpace *space, const SoundBufferRecord *record, uint32_t before)
{
    PhysRange frame = {record->frame, FRAME};

    if (before == 0) {
        first_record = record->next;
    } else {
        record_at(before)->next = record->next;
    }
    live--;
    (void) phys_release_range(space->allocator, frame);
}

/* The mixer's range (components/audio/mixer.h), PCM as DirectSound takes it. */
static bool settings_taken(const SoundBufferSettings *settings, uint32_t bytes)
{
    if (settings->rate < SOUND_BUFFER_RATE_MIN || settings->rate > SOUND_BUFFER_RATE_MAX ||
        (settings->channels != 1U && settings->channels != 2U) ||
        (settings->bits != 8U && settings->bits != 16U) ||
        (settings->play > SOUND_BUFFER_LOOP && settings->play != SOUND_BUFFER_PLAY_KEPT) ||
        (settings->frequency != 0 && (settings->frequency < SOUND_BUFFER_RATE_MIN ||
                                      settings->frequency > SOUND_BUFFER_RATE_MAX)) ||
        settings->volume > 0 || settings->volume < SOUND_BUFFER_VOLUME_MIN ||
        settings->pan < -SOUND_BUFFER_PAN_MAX || settings->pan > SOUND_BUFFER_PAN_MAX) {
        return false;
    }
    return settings->position == SOUND_BUFFER_POSITION_KEPT || settings->position < bytes;
}

static uint32_t make(uint32_t place_at)
{
    Win32Process *process = process_current();
    AddressSpace *space = process_address_space_of(process);
    SoundBufferPlace place;
    SoundBufferRecord *record;
    PhysRange frame;
    uint32_t before;

    if (!wave_ready()) {
        return SOUND_BUFFER_NO_DEVICE;
    }
    if (!process_copy_in(&place, (const void *) (uintptr_t) place_at, sizeof(place)) ||
        place.bytes == 0 || place.bytes > SOUND_BUFFER_BYTES_MAX ||
        place.samples + place.bytes < place.samples ||
        !user_range_writable(&space->vm, place.samples, place.bytes) ||
        !user_range_writable(&space->vm, place.status, SOUND_BUFFER_STATUS_BYTES) ||
        find(process_id(process), place.status, &before) != NULL) {
        return SOUND_BUFFER_BAD_POINTER;
    }
    if (phys_allocate_aligned_range(space->allocator, FRAME, FRAME, &frame) != PhysOk) {
        return SOUND_BUFFER_NO_MEMORY;
    }
    record = record_at(frame.base);
    memset(record, 0, sizeof(*record));
    record->frame = frame.base;
    record->owner = process_id(process);
    record->process = process;
    record->name = ++last_name;
    record->place = place;
    record->settings.play = SOUND_BUFFER_STOP;
    record->settings.position = SOUND_BUFFER_POSITION_KEPT;
    record->next = first_record;
    first_record = frame.base;
    live++;
    if (!write_status(&space->vm, record)) {
        drop(space, record, 0);
        return SOUND_BUFFER_BAD_POINTER;
    }
    return SOUND_BUFFER_OK;
}

static uint32_t set(uint32_t status, uint32_t settings_at)
{
    Win32Process *process = process_current();
    SoundBufferSettings settings;
    SoundBufferRecord *record;
    uint32_t before;

    record = find(process_id(process), status, &before);
    if (record == NULL) {
        return SOUND_BUFFER_NOT_FOUND;
    }
    if (!process_copy_in(&settings, (const void *) (uintptr_t) settings_at, sizeof(settings))) {
        return SOUND_BUFFER_BAD_POINTER;
    }
    if (!settings_taken(&settings, record->place.bytes)) {
        return SOUND_BUFFER_BAD_FORMAT;
    }
    if (settings.play == SOUND_BUFFER_PLAY_KEPT) {
        settings.play = record->settings.play;
    }
    record->settings = settings;
    record->generation++;
    if (settings.position != SOUND_BUFFER_POSITION_KEPT) {
        uint32_t frame_bytes = settings.channels * settings.bits / 8U;

        record->read = settings.position - settings.position % frame_bytes;
        record->placed = record->generation;
    }
    if (!write_status(&process_address_space_of(process)->vm, record)) {
        return SOUND_BUFFER_BAD_POINTER;
    }
    if (settings.play != SOUND_BUFFER_STOP) {
        wave_kick();
    }
    return SOUND_BUFFER_OK;
}

static uint32_t give(uint32_t status)
{
    Win32Process *process = process_current();
    SoundBufferRecord *record;
    uint32_t before;

    record = find(process_id(process), status, &before);
    if (record == NULL) {
        return SOUND_BUFFER_NOT_FOUND;
    }
    drop(process_address_space_of(process), record, before);
    return SOUND_BUFFER_OK;
}

uint32_t sound_buffers_serve(uint32_t operation, uint32_t first, uint32_t second, uint32_t *value)
{
    *value = 0;
    switch (operation) {
    case SOUND_BUFFER_OP_MAKE:
        return make(first);
    case SOUND_BUFFER_OP_SET:
        return set(first, second);
    case SOUND_BUFFER_OP_GIVE:
        return give(first);
    default:
        return SOUND_BUFFER_BAD_CALL;
    }
}

/* Its records go; the samples and the status areas are its own memory, gone with it. */
void sound_buffers_process_ended(const Win32Process *process)
{
    AddressSpace *space = process_address_space_of((Win32Process *) process);
    uint32_t owner = process_id(process);
    uint32_t previous = 0;
    uint32_t at = first_record;

    while (at != 0) {
        SoundBufferRecord *record = record_at(at);
        uint32_t next = record->next;

        if (record->owner == owner) {
            drop(space, record, previous);
        } else {
            previous = at;
        }
        at = next;
    }
}

/* The playing buffer with the least name past @p after: names only grow, so one given back drops
 * out. */
static SoundBufferRecord *next_playing(uint32_t after)
{
    SoundBufferRecord *best = NULL;

    for (uint32_t at = first_record; at != 0;) {
        SoundBufferRecord *record = record_at(at);

        if (record->settings.play != SOUND_BUFFER_STOP && record->name > after &&
            (best == NULL || record->name < best->name)) {
            best = record;
        }
        at = record->next;
    }
    return best;
}

static SoundBufferRecord *named(uint32_t name)
{
    for (uint32_t at = first_record; at != 0;) {
        SoundBufferRecord *record = record_at(at);

        if (record->name == name) {
            return record;
        }
        at = record->next;
    }
    return NULL;
}

/* From the program's memory into the server's, a chunk at a time: no buffer of the piece's size. */
static bool copy_samples(const VmSpace *from, uint32_t at, uint32_t to, uint32_t bytes)
{
    uint8_t chunk[256];

    while (bytes != 0) {
        uint32_t piece = bytes < sizeof(chunk) ? bytes : sizeof(chunk);

        if (!user_copy_from(from, chunk, at, piece) ||
            !process_copy_out((void *) (uintptr_t) to, chunk, piece)) {
            return false;
        }
        at += piece;
        to += piece;
        bytes -= piece;
    }
    return true;
}

/*
 * The read position and the end are read once a call: the program writes the
 * same memory meanwhile, as DirectSound's contract has it. A buffer whose
 * memory has gone from its program stops.
 */
void sound_buffers_serve_next(TrapFrame *frame)
{
    uint32_t room = frame->ebx < SOUND_SERVER_READ_MAX ? frame->ebx : SOUND_SERVER_READ_MAX;
    uint32_t after = frame->ecx;
    uint32_t into = frame->edx;
    SoundBufferRecord *record;

    while ((record = next_playing(after)) != NULL) {
        SoundServerBuffer head;
        uint32_t read = record->read;
        uint32_t bytes = record->place.bytes - read < room ? record->place.bytes - read : room;

        memset(&head, 0, sizeof(head));
        head.name = record->name;
        head.rate =
            record->settings.frequency != 0 ? record->settings.frequency : record->settings.rate;
        head.channels = record->settings.channels;
        head.bits = record->settings.bits;
        head.play = record->settings.play;
        head.volume = record->settings.volume;
        head.pan = record->settings.pan;
        head.generation = record->generation;
        head.bytes = bytes;
        memcpy(head.state, record->server_state, sizeof(head.state));
        if (copy_samples(&process_address_space_of(record->process)->vm,
                         record->place.samples + read, into + sizeof(head), bytes) &&
            process_copy_out((void *) (uintptr_t) into, &head, sizeof(head))) {
            frame->eax = record->name;
            return;
        }
        record->settings.play = SOUND_BUFFER_STOP;
        after = record->name;
    }
    frame->eax = 0;
}

/*
 * Played once, a buffer stops at its end with its position back at 0, so that
 * Play starts it again (PROVISIONAL: no probe ran a buffer to its end).
 */
void sound_buffers_serve_done(TrapFrame *frame)
{
    SoundBufferRecord *record = named(frame->ecx);
    uint32_t frame_bytes;
    uint32_t used = frame->ebx;
    uint32_t mixed;

    if (record == NULL ||
        !process_copy_in(record->server_state, (const void *) (uintptr_t) frame->edx,
                         sizeof(record->server_state))) {
        frame->eax = 1;
        return;
    }
    frame->eax = 0;
    /*
     * A volume, a pan, a frequency or a stop changed nothing the server read,
     * so what it mixed moves the position on: only a position set since makes
     * it stale. Its frames are already on their way to the card either way.
     */
    memcpy(&mixed, record->server_state, sizeof(mixed));
    if ((int32_t) (mixed - record->placed) < 0) {
        return;
    }
    frame_bytes = record->settings.channels * record->settings.bits / 8U;
    if (used > record->place.bytes - record->read) {
        used = record->place.bytes - record->read;
    }
    record->read += used;
    if (record->place.bytes - record->read < frame_bytes) {
        record->read = 0;
        if (record->settings.play == SOUND_BUFFER_ONCE) {
            record->settings.play = SOUND_BUFFER_STOP;
        }
    }
    (void) write_status(&process_address_space_of(record->process)->vm, record);
}

uint32_t sound_buffers_live(void)
{
    return live;
}
