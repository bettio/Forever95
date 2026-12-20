/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "wave.h"

#include "execution_context.h"
#include "libk.h"
#include "physmap.h"
#include "process.h"
#include "scheduler.h"
#include "sound_buffers.h"
#include "sound_server.h"
#include "thread.h"
#include "user_startup.h"
#include "wait_queue.h"

/* The data region's slots, one piece of a buffer each: 128 KiB at sDDF's piece size. */
#define WAVE_SLOTS 32U
/* Buffers written and not yet told finished. WINMM keeps any more in its own queue. */
#define WAVE_BUFFERS 64U
#define WAVE_STREAM 0U
#define WAVE_NO_SLOT 0xFFFFFFFFU

typedef struct
{
    uint32_t id;
    /* Its pieces the driver has not answered yet. */
    uint32_t pieces;
    /* Every piece is queued: until then a buffer whose first pieces came back has not finished. */
    bool complete;
} WaveBuffer;

typedef struct
{
    /* A server offered it and lives. */
    bool in_use;
    /* Counts the offers, so that a waiter can tell its device from a later one. */
    uint32_t generation;
    Component *server;
    uint32_t server_generation;
    uint32_t channel;
    ComponentRegion *control;
    ComponentRegion *data;
    SoundServerHeader *header;
    uint8_t *samples;
    uint32_t slots;
    sound_queues_t queues;
    /* Stream 0 plays. */
    bool output;
    /* The stream's holder, a process id, 0 for none, and what it took. */
    uint32_t owner;
    sound_pcm_set_params_t params;
    bool started;
    /* Paused by its owner: a write starts nothing until a restart. */
    bool paused;
    /* The bytes of every piece answered since the open or the last reset. */
    uint32_t played;
    uint32_t next_cookie;
    /* The command a thread waits for, and its answer once it came. */
    uint32_t awaited;
    bool answered;
    sound_status_t status;
    bool slot_busy[WAVE_SLOTS];
    uint32_t slot_buffer[WAVE_SLOTS];
    /* Oldest first. */
    WaveBuffer buffers[WAVE_BUFFERS];
    uint32_t first_buffer;
    uint32_t buffer_count;
    uint32_t next_buffer;
    /* Moved by a reset and a close, which end the waits made before them. */
    uint32_t epoch;
    WaitQueue waiting;
} WaveDevice;

static WaveDevice device;

static void wake_all(void)
{
    Thread *thread;

    while ((thread = wait_queue_pop(&device.waiting)) != NULL) {
        scheduler_wake(thread, 0);
    }
}

static bool still(uint32_t generation)
{
    return device.in_use && device.generation == generation;
}

/* Queue a command for the server; its cookie, or 0 when the queue is full. */
static uint32_t send(sound_cmd_code_t code)
{
    sound_cmd_t command;

    memset(&command, 0, sizeof(command));
    command.code = code;
    command.cookie = ++device.next_cookie;
    command.stream_id = WAVE_STREAM;
    if (code == SOUND_CMD_TAKE) {
        command.set_params = device.params;
    }
    if (sound_enqueue_cmd(&device.queues.cmd_req, &command) != 0) {
        return 0;
    }
    component_notify_from_kernel(device.server, device.server_generation, device.channel);

    return command.cookie;
}

/* Send a command and wait for its answer: the driver's status, or SOUND_S_IO_ERR once the device
 * went. */
static sound_status_t ask(sound_cmd_code_t code)
{
    uint32_t generation = device.generation;
    uint32_t cookie = send(code);

    if (cookie == 0) {
        return SOUND_S_IO_ERR;
    }
    device.awaited = cookie;
    device.answered = false;
    while (!device.answered) {
        if (!still(generation)) {
            return SOUND_S_IO_ERR;
        }
        thread_wait_for_reply(&device.waiting);
    }
    device.awaited = 0;

    return device.status;
}

static uint32_t free_slot(void)
{
    for (uint32_t slot = 0; slot < device.slots; slot++) {
        if (!device.slot_busy[slot]) {
            return slot;
        }
    }

    return WAVE_NO_SLOT;
}

/* The buffer with @p id among those written, or NULL. */
static WaveBuffer *buffer_of(uint32_t id)
{
    for (uint32_t i = 0; i < device.buffer_count; i++) {
        WaveBuffer *buffer = &device.buffers[(device.first_buffer + i) % WAVE_BUFFERS];

        if (buffer->id == id) {
            return buffer;
        }
    }

    return NULL;
}

/* Until every piece is back from the driver; false once the device went. */
static bool wait_pieces_back(uint32_t generation)
{
    for (;;) {
        bool busy = false;

        for (uint32_t slot = 0; slot < device.slots; slot++) {
            busy = busy || device.slot_busy[slot];
        }
        if (!busy) {
            return true;
        }
        if (!still(generation)) {
            return false;
        }
        thread_wait_for_reply(&device.waiting);
    }
}

/* Stop the stream if it plays, release it, and wait for every piece: what a reset and a close
 * share. */
static sound_status_t stop_and_release(void)
{
    uint32_t generation = device.generation;
    sound_status_t status = SOUND_S_OK;

    if (device.started) {
        status = ask(SOUND_CMD_STOP);
        device.started = false;
    }
    if (status == SOUND_S_OK || status == SOUND_S_BAD_MSG) {
        status = ask(SOUND_CMD_RELEASE);
    }
    if (!wait_pieces_back(generation)) {
        return SOUND_S_IO_ERR;
    }

    return status;
}

static uint32_t result_of(sound_status_t status)
{
    switch (status) {
    case SOUND_S_OK:
        return WAVE_OK;
    case SOUND_S_BUSY:
        return WAVE_BUSY;
    case SOUND_S_NOT_SUPP:
    case SOUND_S_BAD_MSG:
        return WAVE_BAD_FORMAT;
    default:
        return WAVE_NO_DEVICE;
    }
}

bool wave_offer(Component *server, ComponentRegion *control, ComponentRegion *data,
                uint32_t channel)
{
    if (device.in_use) {
        return false;
    }

    uint32_t generation = device.generation + 1;

    memset(&device, 0, sizeof(device));
    wait_queue_init(&device.waiting);
    device.in_use = true;
    device.generation = generation;
    device.server = server;
    device.server_generation = server->generation;
    device.channel = channel;
    device.control = control;
    device.data = data;
    component_region_hold(control);
    component_region_hold(data);
    device.header = phys_to_virt(control->frames.base);
    device.samples = phys_to_virt(data->frames.base);

    /* The region bounds what the header says of it. */
    uint32_t size = device.header->data_size;

    if (size > data->frames.size) {
        size = data->frames.size;
    }
    device.slots = size / SOUND_PCM_BUFFER_SIZE;
    if (device.slots > WAVE_SLOTS) {
        device.slots = WAVE_SLOTS;
    }

    uint8_t *view = (uint8_t *) device.header;

    sound_queues_init(&device.queues, (sound_cmd_queue_t *) (view + SOUND_SERVER_CMD_REQ),
                      (sound_cmd_queue_t *) (view + SOUND_SERVER_CMD_RES),
                      (sound_pcm_queue_t *) (view + SOUND_SERVER_PCM_RES),
                      (sound_pcm_queue_t *) (view + SOUND_SERVER_PCM_REQ), SOUND_CMD_QUEUE_CAPACITY,
                      SOUND_PCM_QUEUE_CAPACITY);

    const sound_shared_state_t *state = &device.header->state;

    device.output = state->ready && state->streams != 0 && device.slots != 0 &&
                    state->stream_info[WAVE_STREAM].direction == SOUND_D_OUTPUT;

    return true;
}

void wave_notified(void)
{
    sound_cmd_t answer;
    sound_pcm_t piece;

    if (!device.in_use) {
        return;
    }
    while (sound_dequeue_cmd(&device.queues.cmd_res, &answer) == 0) {
        if (device.awaited != 0 && answer.cookie == device.awaited) {
            device.answered = true;
            device.status = answer.status;
        }
    }
    while (sound_dequeue_pcm(&device.queues.pcm_res, &piece) == 0) {
        uint32_t slot = piece.cookie;

        if (slot >= device.slots || !device.slot_busy[slot]) {
            continue;
        }
        device.slot_busy[slot] = false;
        device.played += piece.len;

        WaveBuffer *buffer = buffer_of(device.slot_buffer[slot]);

        if (buffer != NULL && buffer->pieces != 0) {
            buffer->pieces--;
        }
    }
    wake_all();
}

void wave_server_ended(const Component *server)
{
    if (!device.in_use || device.server != server) {
        return;
    }
    device.in_use = false;
    device.owner = 0;
    component_region_unhold(device.control);
    component_region_unhold(device.data);
    wake_all();
}

void wave_process_ended(const Win32Process *process)
{
    sound_buffers_process_ended(process);
    if (!device.in_use || device.owner == 0 || device.owner != process_id(process)) {
        return;
    }
    /* Nobody waits for these answers: the next open's are told apart by their cookies. */
    if (device.started) {
        send(SOUND_CMD_STOP);
    }
    send(SOUND_CMD_RELEASE);
    device.owner = 0;
    device.started = false;
    device.buffer_count = 0;
    device.epoch++;
    wake_all();
}

static uint32_t wave_open(uint32_t owner, uint32_t packed, uint32_t *value)
{
    if (!device.in_use || !device.output) {
        return WAVE_NO_DEVICE;
    }
    if (device.owner != 0) {
        return WAVE_BUSY;
    }
    device.params.channels = (uint8_t) (packed & 0xFFU);
    device.params.format = (uint8_t) ((packed >> 8) & 0xFFU);
    device.params.rate = (uint8_t) ((packed >> 16) & 0xFFU);
    /* Held before the first wait, so that an open meanwhile is busy. */
    device.owner = owner;

    uint32_t generation = device.generation;
    sound_status_t status = ask(SOUND_CMD_TAKE);

    if (status == SOUND_S_OK) {
        status = ask(SOUND_CMD_PREPARE);
        if (status != SOUND_S_OK && still(generation)) {
            ask(SOUND_CMD_RELEASE);
        }
    }
    if (status != SOUND_S_OK) {
        if (still(generation)) {
            device.owner = 0;
        }
        return result_of(status);
    }
    device.started = false;
    device.paused = false;
    device.played = 0;
    device.first_buffer = 0;
    device.buffer_count = 0;
    device.next_buffer = 0;
    *value = device.slots | (uint32_t) SOUND_PCM_BUFFER_SIZE << 16;

    return WAVE_OK;
}

static uint32_t wave_write(uint32_t owner, uint32_t pointer, uint32_t length, uint32_t *value)
{
    if (!device.in_use) {
        return WAVE_NO_DEVICE;
    }
    if (device.owner != owner) {
        return WAVE_NOT_OPEN;
    }
    if (device.buffer_count == WAVE_BUFFERS) {
        return WAVE_BUSY;
    }

    uint32_t generation = device.generation;
    uint32_t epoch = device.epoch;
    uint32_t id = ++device.next_buffer;
    WaveBuffer *buffer =
        &device.buffers[(device.first_buffer + device.buffer_count) % WAVE_BUFFERS];
    uint32_t done = 0;

    buffer->id = id;
    buffer->pieces = 0;
    buffer->complete = false;
    device.buffer_count++;
    while (done < length) {
        uint32_t slot = free_slot();

        while (slot == WAVE_NO_SLOT) {
            /*
             * Every slot is queued: the stream must play for one to come back,
             * so a buffer larger than them all starts it here. A paused stream
             * waits for its restart.
             */
            if (!device.started && !device.paused) {
                send(SOUND_CMD_START);
                device.started = true;
            }
            thread_wait_for_reply(&device.waiting);
            if (!still(generation) || device.epoch != epoch || device.owner != owner) {
                buffer->complete = true;
                return WAVE_NOT_OPEN;
            }
            slot = free_slot();
        }

        uint32_t piece =
            length - done < SOUND_PCM_BUFFER_SIZE ? length - done : SOUND_PCM_BUFFER_SIZE;
        uint8_t *to = device.samples + slot * SOUND_PCM_BUFFER_SIZE;

        if (!process_copy_in(to, (const void *) (uintptr_t) (pointer + done), piece)) {
            break;
        }

        sound_pcm_t request;

        memset(&request, 0, sizeof(request));
        request.cookie = slot;
        request.stream_id = WAVE_STREAM;
        request.io_or_offset = slot * SOUND_PCM_BUFFER_SIZE;
        request.len = piece;
        if (sound_enqueue_pcm(&device.queues.pcm_req, &request) != 0) {
            break;
        }
        device.slot_busy[slot] = true;
        device.slot_buffer[slot] = id;
        buffer->pieces++;
        done += piece;
        component_notify_from_kernel(device.server, device.server_generation, device.channel);
    }
    buffer->complete = true;
    if (!device.started && !device.paused && buffer->pieces != 0) {
        send(SOUND_CMD_START);
        device.started = true;
    }
    /* A buffer of nothing has finished already. */
    wake_all();
    *value = id;

    return done == length ? WAVE_OK : WAVE_BAD_POINTER;
}

static uint32_t wave_wait(uint32_t owner, uint32_t pointer, uint32_t room, uint32_t *value)
{
    uint32_t ids[WAVE_BUFFERS];
    uint32_t count = 0;
    uint32_t generation = device.generation;
    uint32_t epoch = device.epoch;

    if (room > WAVE_BUFFERS) {
        room = WAVE_BUFFERS;
    }
    for (;;) {
        if (!still(generation)) {
            return WAVE_NO_DEVICE;
        }
        if (device.owner != owner) {
            return WAVE_NOT_OPEN;
        }
        while (count < room && device.buffer_count != 0 &&
               device.buffers[device.first_buffer].complete &&
               device.buffers[device.first_buffer].pieces == 0) {
            ids[count++] = device.buffers[device.first_buffer].id;
            device.first_buffer = (device.first_buffer + 1) % WAVE_BUFFERS;
            device.buffer_count--;
        }
        if (count != 0 || device.epoch != epoch || room == 0) {
            break;
        }
        thread_wait_for_reply(&device.waiting);
    }
    *value = count;
    if (count != 0 &&
        !process_copy_out((void *) (uintptr_t) pointer, ids, count * sizeof(ids[0]))) {
        return WAVE_BAD_POINTER;
    }

    return WAVE_OK;
}

static uint32_t wave_reset(uint32_t owner)
{
    if (!device.in_use) {
        return WAVE_NO_DEVICE;
    }
    if (device.owner != owner) {
        return WAVE_NOT_OPEN;
    }

    uint32_t generation = device.generation;
    sound_status_t status = stop_and_release();

    if (status == SOUND_S_OK) {
        status = ask(SOUND_CMD_TAKE);
    }
    if (status == SOUND_S_OK) {
        status = ask(SOUND_CMD_PREPARE);
    }
    if (still(generation)) {
        device.played = 0;
        device.epoch++;
        wake_all();
    }

    return result_of(status);
}

/* STOP keeps the driver's buffers, and START from a stop plays on where it stopped (ADR-384). */
static uint32_t wave_pause(uint32_t owner)
{
    if (!device.in_use) {
        return WAVE_NO_DEVICE;
    }
    if (device.owner != owner) {
        return WAVE_NOT_OPEN;
    }
    if (device.paused) {
        return WAVE_OK;
    }
    device.paused = true;
    if (!device.started) {
        return WAVE_OK;
    }
    device.started = false;

    return result_of(ask(SOUND_CMD_STOP));
}

static uint32_t wave_restart(uint32_t owner)
{
    if (!device.in_use) {
        return WAVE_NO_DEVICE;
    }
    if (device.owner != owner) {
        return WAVE_NOT_OPEN;
    }
    if (!device.paused) {
        return WAVE_OK;
    }
    device.paused = false;

    bool queued = false;

    for (uint32_t slot = 0; slot < device.slots; slot++) {
        queued = queued || device.slot_busy[slot];
    }
    if (!queued) {
        return WAVE_OK;
    }
    device.started = true;

    return result_of(ask(SOUND_CMD_START));
}

static uint32_t wave_close(uint32_t owner)
{
    if (!device.in_use) {
        return WAVE_NO_DEVICE;
    }
    if (device.owner != owner) {
        return WAVE_NOT_OPEN;
    }

    uint32_t generation = device.generation;
    sound_status_t status = stop_and_release();

    if (still(generation)) {
        device.owner = 0;
        device.buffer_count = 0;
        device.epoch++;
        wake_all();
    }

    return status == SOUND_S_IO_ERR ? WAVE_NO_DEVICE : WAVE_OK;
}

bool wave_is_server(const Component *component)
{
    return device.in_use && device.server == component;
}

void wave_kick(void)
{
    if (device.in_use) {
        component_notify_from_kernel(device.server, device.server_generation, device.channel);
    }
}

bool wave_ready(void)
{
    return device.in_use && device.output;
}

bool wave_held(void)
{
    return device.in_use && device.owner != 0;
}

bool wave_live(void)
{
    return device.in_use;
}

/* What stream 0 takes, as the server found it: WINMM's queries and caps, without the device. */
static uint32_t wave_caps(uint32_t pointer)
{
    if (!device.in_use || !device.output) {
        return WAVE_NO_DEVICE;
    }

    const sound_pcm_info_t *info = &device.header->state.stream_info[WAVE_STREAM];
    uint32_t caps[3] = {(uint32_t) info->rates, (uint32_t) info->formats,
                        (uint32_t) info->channels_min | (uint32_t) info->channels_max << 8};

    return process_copy_out((void *) (uintptr_t) pointer, caps, sizeof(caps)) ? WAVE_OK
                                                                              : WAVE_BAD_POINTER;
}

uint32_t wave_serve(uint32_t operation, uint32_t first, uint32_t second, uint32_t *value)
{
    uint32_t owner = process_id(process_current());

    *value = 0;
    switch (operation) {
    case WAVE_OP_DEVICES:
        *value = device.in_use && device.output ? 1U : 0U;
        return WAVE_OK;
    case WAVE_OP_OPEN:
        return wave_open(owner, first, value);
    case WAVE_OP_WRITE:
        return wave_write(owner, first, second, value);
    case WAVE_OP_WAIT:
        return wave_wait(owner, first, second, value);
    case WAVE_OP_RESET:
        return wave_reset(owner);
    case WAVE_OP_CLOSE:
        return wave_close(owner);
    case WAVE_OP_CAPS:
        return wave_caps(first);
    case WAVE_OP_PAUSE:
        return wave_pause(owner);
    case WAVE_OP_RESTART:
        return wave_restart(owner);
    case WAVE_OP_POSITION:
        if (!device.in_use) {
            return WAVE_NO_DEVICE;
        }
        if (device.owner != owner) {
            return WAVE_NOT_OPEN;
        }
        *value = device.played;
        return WAVE_OK;
    default:
        return WAVE_BAD_CALL;
    }
}
