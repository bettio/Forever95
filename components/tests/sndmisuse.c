/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of a sound driver's sDDF queues (ADR-383) that asks for what the
 * driver must refuse, in four rounds, and says each answer's status as it
 * comes: commands out of their order, a take the card cannot play, a second
 * take, a buffer before the stream is prepared, buffers outside the data
 * region, too long or not whole frames; three good buffers queued and
 * released unplayed, which come back with length 0; then a stream taken again
 * that plays the tune its section holds, which the recording is held to.
 */

#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "sddf/sound/queue.h"
#include "sddf/sound/sound.h"
#include "test_print.h"

#define DRIVER 0U
#define STREAM 0U
#define NOTES_MAX 19U
/* A value no tune holds: were a released buffer played, the recording would show it. */
#define NOT_TO_BE_HEARD 1000

typedef struct
{
    uint32_t frames;
    uint32_t steps[2];
} TuneNote;

typedef struct
{
    char magic[4];
    uint32_t rate;
    uint32_t channels;
    uint32_t format;
    uint32_t amplitude;
    uint32_t notes;
    TuneNote note[NOTES_MAX];
} Tune;

_Static_assert(sizeof(Tune) <= 256, "sound_check.py writes 256 bytes");

/* Filled by the start list from sound_check.py's section: a mono s16 tune at 22050 Hz. */
union
{
    Tune tune;
    char bytes[256];
} sound_tune __attribute__((section(".sound_tune")));

/* Written by the start list from its setvars. */
uintptr_t state_at;
uintptr_t cmd_req_at;
uintptr_t cmd_res_at;
uintptr_t pcm_req_at;
uintptr_t pcm_res_at;
uintptr_t data_at;
uintptr_t data_size;
uintptr_t data_paddr;

static sound_queues_t queues;
static uint32_t round;
static uint32_t answers_due;
static uint32_t tune_bytes;

static void command(sound_cmd_code_t code, uint32_t stream, uint8_t channels, uint8_t format,
                    uint8_t rate)
{
    sound_cmd_t cmd = {0};

    cmd.code = code;
    cmd.cookie = round;
    cmd.stream_id = stream;
    cmd.set_params.channels = channels;
    cmd.set_params.format = format;
    cmd.set_params.rate = rate;
    sound_enqueue_cmd(&queues.cmd_req, &cmd);
}

static void take(void)
{
    command(SOUND_CMD_TAKE, STREAM, 1, SOUND_PCM_FMT_S16, SOUND_PCM_RATE_22050);
}

static void plain(sound_cmd_code_t code)
{
    command(code, STREAM, 0, 0, 0);
}

static void buffer(uintptr_t at, uint32_t len)
{
    sound_pcm_t request = {0};

    request.cookie = round;
    request.stream_id = STREAM;
    request.io_or_offset = at;
    request.len = len;
    sound_enqueue_pcm(&queues.pcm_req, &request);
}

static int32_t triangle(uint32_t phase, uint32_t amplitude)
{
    int32_t top = (int32_t) (phase >> 16);
    int32_t value = top < 32768 ? top - 16384 : 49151 - top;

    return (value * (int32_t) amplitude) >> 14;
}

/* The tune, mono and 16-bit, after three buffers' worth of a value it never holds. */
static void write_samples(void)
{
    int16_t *to = (int16_t *) data_at;
    uint32_t at = 0;
    uint32_t phase = 0;

    for (; at < 3U * SOUND_PCM_BUFFER_SIZE / 2U; at++) {
        to[at] = NOT_TO_BE_HEARD;
    }
    for (uint32_t n = 0; n < sound_tune.tune.notes; n++) {
        for (uint32_t frame = 0; frame < sound_tune.tune.note[n].frames; frame++) {
            to[at++] = (int16_t) triangle(phase, sound_tune.tune.amplitude);
            phase += sound_tune.tune.note[n].steps[0];
        }
    }
    tune_bytes = (at - 3U * SOUND_PCM_BUFFER_SIZE / 2U) * 2U;
}

/* What a round asks; the answers it waits for are counted, not the buffers the driver keeps. */
static void send_round(void)
{
    uintptr_t tune_at = data_paddr + 3U * SOUND_PCM_BUFFER_SIZE;
    uint32_t tune_buffers = (tune_bytes + SOUND_PCM_BUFFER_SIZE - 1U) / SOUND_PCM_BUFFER_SIZE;

    switch (round) {
    case 1:
        plain(SOUND_CMD_START);
        command(SOUND_CMD_TAKE, STREAM, 1, SOUND_PCM_FMT_S16, SOUND_PCM_RATE_48000);
        command(SOUND_CMD_TAKE, STREAM, 3, SOUND_PCM_FMT_S16, SOUND_PCM_RATE_22050);
        command(SOUND_CMD_TAKE, STREAM, 1, SOUND_PCM_FMT_S8, SOUND_PCM_RATE_22050);
        take();
        take();
        plain(SOUND_CMD_START);
        buffer(data_paddr, SOUND_PCM_BUFFER_SIZE);
        answers_due = 8;
        break;
    case 2:
        plain(SOUND_CMD_PREPARE);
        plain(SOUND_CMD_PREPARE);
        plain(SOUND_CMD_STOP);
        command(SOUND_CMD_PREPARE, STREAM + 1U, 0, 0, 0);
        buffer(data_paddr + data_size, 4);
        buffer(data_paddr, SOUND_PCM_BUFFER_SIZE + 2U);
        buffer(data_paddr, 3);
        buffer(data_paddr, SOUND_PCM_BUFFER_SIZE);
        buffer(data_paddr + SOUND_PCM_BUFFER_SIZE, SOUND_PCM_BUFFER_SIZE);
        buffer(data_paddr + 2U * SOUND_PCM_BUFFER_SIZE, SOUND_PCM_BUFFER_SIZE);
        answers_due = 7;
        break;
    case 3:
        plain(SOUND_CMD_RELEASE);
        answers_due = 4;
        break;
    case 4:
        take();
        plain(SOUND_CMD_PREPARE);
        for (uint32_t at = 0; at < tune_bytes; at += SOUND_PCM_BUFFER_SIZE) {
            buffer(tune_at + at, tune_bytes - at < SOUND_PCM_BUFFER_SIZE ? tune_bytes - at
                                                                         : SOUND_PCM_BUFFER_SIZE);
        }
        answers_due = 2;
        break;
    case 5:
        plain(SOUND_CMD_START);
        answers_due = 1U + tune_buffers;
        break;
    case 6:
        plain(SOUND_CMD_STOP);
        plain(SOUND_CMD_RELEASE);
        answers_due = 2;
        break;
    default:
        return;
    }
    microkit_notify(DRIVER);
}

void init(void)
{
    const sound_shared_state_t *shared = (const sound_shared_state_t *) state_at;

    sound_queues_init(&queues, (sound_cmd_queue_t *) cmd_req_at, (sound_cmd_queue_t *) cmd_res_at,
                      (sound_pcm_queue_t *) pcm_res_at, (sound_pcm_queue_t *) pcm_req_at,
                      SOUND_CMD_QUEUE_CAPACITY, SOUND_PCM_QUEUE_CAPACITY);
    if (!shared->ready || shared->streams == 0) {
        microkit_dbg_puts("the driver has no stream\n");
        return;
    }
    write_samples();
    microkit_dbg_puts("round 1:");
    round = 1;
    send_round();
}

/* Each answer's status, and for a buffer its length when it is not the one sent. */
void notified(microkit_channel ch)
{
    sound_cmd_t answer;
    sound_pcm_t back;

    if (ch != DRIVER || round == 0) {
        return;
    }
    while (sound_dequeue_cmd(&queues.cmd_res, &answer) == 0) {
        microkit_dbg_puts(" ");
        test_print_number(answer.status);
        answers_due--;
    }
    while (sound_dequeue_pcm(&queues.pcm_res, &back) == 0) {
        microkit_dbg_puts(" b");
        test_print_number(back.status);
        if (back.len == 0) {
            microkit_dbg_puts("/0");
        }
        answers_due--;
    }
    if (answers_due != 0) {
        return;
    }
    microkit_dbg_puts("\n");
    if (round == 6) {
        microkit_dbg_puts("done\n");
        round = 0;
        return;
    }
    round++;
    microkit_dbg_puts("round ");
    test_print_number(round);
    microkit_dbg_puts(":");
    send_round();
}
