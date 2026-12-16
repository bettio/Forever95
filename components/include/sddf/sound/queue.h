/*
 * Copyright 2023, UNSW
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Most of it is sDDF's (include/sddf/sound/queue.h), changed for Forever95.
 *
 * STYLE EXCEPTION: the names below are sDDF's sound class (sound_cmd_t,
 * sound_enqueue_pcm, ...), so that sDDF's sound code builds against them
 * unchanged.
 */

#ifndef _SDDF_SOUND_QUEUE_H_
#define _SDDF_SOUND_QUEUE_H_

/*
 * sDDF's sound queues (ADR-383): a client and a driver share two pairs of
 * queues, commands and PCM buffers, each a request queue and a response
 * queue, every one a ring that one side adds to at its tail and the other
 * takes from at its head. A stream is taken with its channels, format and
 * rate, prepared, started and stopped, and released; a PCM request names a
 * buffer of up to SOUND_PCM_BUFFER_SIZE bytes, which the driver answers once
 * it has finished with it. Layouts are sDDF's.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "sddf/sound/sound.h"
#include "sddf/util/fence.h"

#define SOUND_CMD_QUEUE_CAPACITY 64
#define SOUND_PCM_QUEUE_CAPACITY 256
#define SOUND_PCM_BUFFER_SIZE 4096

typedef enum
{
    SOUND_CMD_TAKE,
    SOUND_CMD_PREPARE,
    SOUND_CMD_RELEASE,
    SOUND_CMD_START,
    SOUND_CMD_STOP,
} sound_cmd_code_t;

typedef enum
{
    SOUND_S_OK = 0,
    SOUND_S_BAD_MSG,
    SOUND_S_NOT_SUPP,
    SOUND_S_IO_ERR,
    SOUND_S_BUSY,
} sound_status_t;

/* A take's channels, and its format and rate as sound.h numbers them. */
typedef struct sound_pcm_set_params
{
    uint8_t channels;
    uint8_t format;
    uint8_t rate;
} sound_pcm_set_params_t;

/* The cookie comes back in the answer; a take carries its parameters, an answer its status. */
typedef struct sound_cmd
{
    sound_cmd_code_t code;
    uint32_t cookie;
    uint32_t stream_id;
    union
    {
        sound_pcm_set_params_t set_params;
        sound_status_t status;
    };
} sound_cmd_t;

/*
 * A buffer: to a driver, its physical address; to a virtualiser's client, its
 * offset in the data region. An answer adds its status and how many bytes
 * were still to play, or to record, when it was made.
 */
typedef struct sound_pcm
{
    uint32_t cookie;
    uint32_t stream_id;
    uintptr_t io_or_offset;
    unsigned int len;
    sound_status_t status;
    uint32_t latency_bytes;
} sound_pcm_t;

typedef struct sound_cmd_queue_t
{
    uint32_t tail;
    uint32_t head;
    sound_cmd_t buffers[];
} sound_cmd_queue_t;

typedef struct sound_pcm_queue
{
    uint32_t tail;
    uint32_t head;
    sound_pcm_t buffers[];
} sound_pcm_queue_t;

typedef struct sound_cmd_queue_handle
{
    sound_cmd_queue_t *q;
    uint32_t capacity;
} sound_cmd_queue_handle_t;

typedef struct sound_pcm_queue_handle
{
    sound_pcm_queue_t *q;
    uint32_t capacity;
} sound_pcm_queue_handle_t;

typedef struct sound_queues
{
    sound_cmd_queue_handle_t cmd_req;
    sound_cmd_queue_handle_t cmd_res;
    sound_pcm_queue_handle_t pcm_req;
    sound_pcm_queue_handle_t pcm_res;
} sound_queues_t;

/* Both sides call it, with the same capacities. */
static inline void sound_queues_init(sound_queues_t *queues, sound_cmd_queue_t *cmd_req,
                                     sound_cmd_queue_t *cmd_res, sound_pcm_queue_t *pcm_res,
                                     sound_pcm_queue_t *pcm_req, uint32_t cmd_count,
                                     uint32_t pcm_count)
{
    queues->cmd_req.q = cmd_req;
    queues->cmd_res.q = cmd_res;
    queues->pcm_req.q = pcm_req;
    queues->pcm_res.q = pcm_res;
    queues->cmd_req.capacity = cmd_count;
    queues->cmd_res.capacity = cmd_count;
    queues->pcm_req.capacity = pcm_count;
    queues->pcm_res.capacity = pcm_count;
}

/* One side empties the queues, once, before either uses them. */
static inline void sound_queues_init_buffers(sound_queues_t *queues)
{
    queues->cmd_req.q->head = 0;
    queues->cmd_res.q->head = 0;
    queues->pcm_req.q->head = 0;
    queues->pcm_res.q->head = 0;
    queues->cmd_req.q->tail = 0;
    queues->cmd_res.q->tail = 0;
    queues->pcm_req.q->tail = 0;
    queues->pcm_res.q->tail = 0;
}

static inline bool sound_cmd_queue_empty(sound_cmd_queue_handle_t *h)
{
    return h->q->tail == h->q->head;
}

static inline bool sound_pcm_queue_empty(sound_pcm_queue_handle_t *h)
{
    return h->q->tail == h->q->head;
}

static inline bool sound_cmd_queue_full(sound_cmd_queue_handle_t *h)
{
    return h->q->tail - h->q->head == h->capacity;
}

static inline bool sound_pcm_queue_full(sound_pcm_queue_handle_t *h)
{
    return h->q->tail - h->q->head == h->capacity;
}

static inline int sound_cmd_queue_length(sound_cmd_queue_handle_t *h)
{
    return (int) (h->q->tail - h->q->head);
}

static inline int sound_pcm_queue_length(sound_pcm_queue_handle_t *h)
{
    return (int) (h->q->tail - h->q->head);
}

/* 0, or -1 when the queue is full. The element is written before the tail says so. */
static inline int sound_enqueue_cmd(sound_cmd_queue_handle_t *h, const sound_cmd_t *command)
{
    if (sound_cmd_queue_full(h)) {
        return -1;
    }

    /* Whole: a take's parameters and an answer's status share their bytes. */
    h->q->buffers[h->q->tail % h->capacity] = *command;
    THREAD_MEMORY_RELEASE();
    h->q->tail++;

    return 0;
}

static inline int sound_enqueue_pcm(sound_pcm_queue_handle_t *h, sound_pcm_t *pcm)
{
    if (sound_pcm_queue_full(h)) {
        return -1;
    }

    h->q->buffers[h->q->tail % h->capacity] = *pcm;
    THREAD_MEMORY_RELEASE();
    h->q->tail++;

    return 0;
}

/* 0, or -1 when the queue is empty. The element is read before the head gives its slot back. */
static inline int sound_dequeue_cmd(sound_cmd_queue_handle_t *h, sound_cmd_t *out)
{
    if (sound_cmd_queue_empty(h)) {
        return -1;
    }

    THREAD_MEMORY_ACQUIRE();

    *out = h->q->buffers[h->q->head % h->capacity];
    THREAD_MEMORY_RELEASE();
    h->q->head++;

    return 0;
}

static inline int sound_dequeue_pcm(sound_pcm_queue_handle_t *h, sound_pcm_t *out)
{
    if (sound_pcm_queue_empty(h)) {
        return -1;
    }

    THREAD_MEMORY_ACQUIRE();

    *out = h->q->buffers[h->q->head % h->capacity];
    THREAD_MEMORY_RELEASE();
    h->q->head++;

    return 0;
}

#endif /* _SDDF_SOUND_QUEUE_H_ */
