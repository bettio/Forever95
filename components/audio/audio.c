/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The audio server (ADR-386): between the kernel and a sound driver, in the
 * place sDDF gives a virtualiser. Towards the driver it is a client of sDDF's
 * sound queues, as the start list wires them; towards the kernel it serves
 * the same queues in a region of its own, which it offers to the kernel
 * (forever95/sound_server.h). It passes commands both ways as they are, and
 * buffers with their addresses turned: the kernel names a buffer by its
 * offset in the data region, the driver by its physical address. A buffer the
 * data region does not hold never reaches the driver: it comes back refused.
 * The kernel keeps a stream to one process at a time; a mixer of several
 * would go here.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/sound_server.h"
#include "microkit.h"
#include "sddf/sound/queue.h"
#include "sddf/sound/sound.h"

#define DRIVER 0U
#define KERNEL 1U

/* Written by the start list from its setvars: the driver's queues, the data region, the kernel's.
 */
uintptr_t state_at;
uintptr_t cmd_req_at;
uintptr_t cmd_res_at;
uintptr_t pcm_req_at;
uintptr_t pcm_res_at;
uintptr_t data_at;
uintptr_t data_size;
uintptr_t data_paddr;
uintptr_t kernel_at;
uintptr_t kernel_size;

static sound_queues_t driver;
static sound_queues_t kernel;
static bool offered;

static void print_number(uint32_t value)
{
    char digits[10];
    uint32_t count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count != 0) {
        microkit_dbg_putc(digits[--count]);
    }
}

/* The driver's streams into the kernel's header, field by field. */
static void copy_state(sound_shared_state_t *to, const sound_shared_state_t *from)
{
    to->streams = from->streams;
    for (uint32_t i = 0; i < SOUND_MAX_STREAM_COUNT; i++) {
        to->stream_info[i].formats = from->stream_info[i].formats;
        to->stream_info[i].rates = from->stream_info[i].rates;
        to->stream_info[i].direction = from->stream_info[i].direction;
        to->stream_info[i].channels_min = from->stream_info[i].channels_min;
        to->stream_info[i].channels_max = from->stream_info[i].channels_max;
    }
    to->ready = from->ready;
}

void init(void)
{
    const sound_shared_state_t *shared = (const sound_shared_state_t *) state_at;
    SoundServerHeader *header = (SoundServerHeader *) kernel_at;

    sound_queues_init(&driver, (sound_cmd_queue_t *) cmd_req_at, (sound_cmd_queue_t *) cmd_res_at,
                      (sound_pcm_queue_t *) pcm_res_at, (sound_pcm_queue_t *) pcm_req_at,
                      SOUND_CMD_QUEUE_CAPACITY, SOUND_PCM_QUEUE_CAPACITY);
    sound_queues_init(&kernel, (sound_cmd_queue_t *) (kernel_at + SOUND_SERVER_CMD_REQ),
                      (sound_cmd_queue_t *) (kernel_at + SOUND_SERVER_CMD_RES),
                      (sound_pcm_queue_t *) (kernel_at + SOUND_SERVER_PCM_RES),
                      (sound_pcm_queue_t *) (kernel_at + SOUND_SERVER_PCM_REQ),
                      SOUND_CMD_QUEUE_CAPACITY, SOUND_PCM_QUEUE_CAPACITY);
    if (kernel_size < SOUND_SERVER_REGION_SIZE) {
        microkit_dbg_puts("its region for the kernel is too small\n");
        return;
    }
    sound_queues_init_buffers(&kernel);
    header->magic = SOUND_SERVER_MAGIC;
    header->version = SOUND_SERVER_VERSION;
    header->data_size = (uint32_t) data_size;
    header->reserved = 0;
    copy_state(&header->state, shared);
    if (forever95_offer_sound(header, (void *) data_at, KERNEL) != 1) {
        microkit_dbg_puts("the kernel has a sound device already\n");
        return;
    }
    offered = true;
    microkit_dbg_puts("offered ");
    print_number(shared->ready ? shared->streams : 0);
    microkit_dbg_puts(shared->ready ? " streams\n" : " streams: the driver is not ready\n");
}

/* The kernel's requests to the driver, a buffer's offset turned into its address. */
static void from_kernel(bool *to_driver, bool *to_kernel)
{
    sound_cmd_t command;
    sound_pcm_t buffer;

    while (sound_dequeue_cmd(&kernel.cmd_req, &command) == 0) {
        sound_enqueue_cmd(&driver.cmd_req, &command);
        *to_driver = true;
    }
    while (sound_dequeue_pcm(&kernel.pcm_req, &buffer) == 0) {
        if (buffer.io_or_offset >= data_size || buffer.len > data_size - buffer.io_or_offset) {
            buffer.status = SOUND_S_BAD_MSG;
            buffer.len = 0;
            buffer.latency_bytes = 0;
            sound_enqueue_pcm(&kernel.pcm_res, &buffer);
            *to_kernel = true;
            continue;
        }
        buffer.io_or_offset += data_paddr;
        sound_enqueue_pcm(&driver.pcm_req, &buffer);
        *to_driver = true;
    }
}

/* The driver's answers to the kernel, a buffer's address turned back into its offset. */
static void from_driver(bool *to_kernel)
{
    sound_cmd_t command;
    sound_pcm_t buffer;

    while (sound_dequeue_cmd(&driver.cmd_res, &command) == 0) {
        sound_enqueue_cmd(&kernel.cmd_res, &command);
        *to_kernel = true;
    }
    while (sound_dequeue_pcm(&driver.pcm_res, &buffer) == 0) {
        buffer.io_or_offset -= data_paddr;
        sound_enqueue_pcm(&kernel.pcm_res, &buffer);
        *to_kernel = true;
    }
}

void notified(microkit_channel channel)
{
    bool to_driver = false;
    bool to_kernel = false;

    if (!offered) {
        return;
    }
    if (channel == KERNEL) {
        from_kernel(&to_driver, &to_kernel);
    } else if (channel == DRIVER) {
        from_driver(&to_kernel);
    }
    if (to_driver) {
        microkit_notify(DRIVER);
    }
    if (to_kernel) {
        microkit_notify(KERNEL);
    }
}
