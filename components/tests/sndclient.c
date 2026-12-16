/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of a sound driver's sDDF queues (ADR-383) that plays the tune its
 * section holds, which sound_check.py made from the test's tune file and
 * holds the recording to (ADR-382). It takes the stream in the tune's
 * format, prepares it, sends every buffer ahead, and starts it once the
 * driver has answered the take and the preparation; when every buffer has
 * come back, in order, it stops the stream and releases it.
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
#define FORMAT_U8 0U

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

/* Filled by the start list from sound_check.py's section. */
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

typedef enum
{
    Idle,
    Taking,
    Playing,
    Ending,
    Done
} client_state_t;

static sound_queues_t queues;
static client_state_t state;
static sound_pcm_rate_t rate_name;
static uint32_t answers_due;
static uint32_t buffers;
static uint32_t buffers_back;
static bool in_order = true;

static const uint32_t rates[] = {5512U, 8000U, 11025U, 16000U, 22050U, 32000U, 44100U};
static const sound_pcm_rate_t rate_names[] = {
    SOUND_PCM_RATE_5512,  SOUND_PCM_RATE_8000,  SOUND_PCM_RATE_11025, SOUND_PCM_RATE_16000,
    SOUND_PCM_RATE_22050, SOUND_PCM_RATE_32000, SOUND_PCM_RATE_44100};

static int32_t triangle(uint32_t phase, uint32_t amplitude)
{
    int32_t top = (int32_t) (phase >> 16);
    int32_t value = top < 32768 ? top - 16384 : 49151 - top;

    return (value * (int32_t) amplitude) >> 14;
}

/* The tune's samples, as sound_check.py's played() makes them, into the data region; its size. */
static uint32_t write_tune(void)
{
    const Tune *tune = &sound_tune.tune;
    uint8_t *to = (uint8_t *) data_at;
    uint32_t phases[2] = {0, 0};
    uint32_t at = 0;

    for (uint32_t n = 0; n < tune->notes; n++) {
        for (uint32_t frame = 0; frame < tune->note[n].frames; frame++) {
            for (uint32_t channel = 0; channel < tune->channels; channel++) {
                int32_t value = triangle(phases[channel], tune->amplitude);

                if (tune->format == FORMAT_U8) {
                    to[at++] = (uint8_t) (128 + (value >> 8));
                } else {
                    to[at++] = (uint8_t) value;
                    to[at++] = (uint8_t) (value >> 8);
                }
                phases[channel] += tune->note[n].steps[channel];
            }
        }
    }

    return at;
}

static void send_command(sound_cmd_code_t code, uint32_t cookie)
{
    sound_cmd_t command = {0};

    command.code = code;
    command.cookie = cookie;
    command.stream_id = STREAM;
    if (code == SOUND_CMD_TAKE) {
        command.set_params.channels = (uint8_t) sound_tune.tune.channels;
        command.set_params.format =
            sound_tune.tune.format == FORMAT_U8 ? SOUND_PCM_FMT_U8 : SOUND_PCM_FMT_S16;
        command.set_params.rate = (uint8_t) rate_name;
    }
    sound_enqueue_cmd(&queues.cmd_req, &command);
    answers_due++;
}

void init(void)
{
    const sound_shared_state_t *shared = (const sound_shared_state_t *) state_at;

    sound_queues_init(&queues, (sound_cmd_queue_t *) cmd_req_at, (sound_cmd_queue_t *) cmd_res_at,
                      (sound_pcm_queue_t *) pcm_res_at, (sound_pcm_queue_t *) pcm_req_at,
                      SOUND_CMD_QUEUE_CAPACITY, SOUND_PCM_QUEUE_CAPACITY);
    if (!shared->ready || shared->streams == 0) {
        microkit_dbg_puts(shared->ready ? "the driver has no stream\n"
                                        : "the driver is not ready\n");
        return;
    }
    uint32_t i = 0;

    while (i < sizeof(rates) / sizeof(rates[0]) && rates[i] != sound_tune.tune.rate) {
        i++;
    }
    if (i == sizeof(rates) / sizeof(rates[0])) {
        microkit_dbg_puts("its tune's rate is none it knows\n");
        return;
    }
    rate_name = rate_names[i];
    microkit_dbg_puts("stream 0: ");
    test_print_number(shared->stream_info[STREAM].channels_min);
    microkit_dbg_puts(" to ");
    test_print_number(shared->stream_info[STREAM].channels_max);
    microkit_dbg_puts(" channels\n");

    uint32_t bytes = write_tune();

    send_command(SOUND_CMD_TAKE, 1);
    send_command(SOUND_CMD_PREPARE, 2);
    for (uint32_t at = 0; at < bytes; at += SOUND_PCM_BUFFER_SIZE) {
        sound_pcm_t request = {0};

        request.cookie = buffers;
        request.stream_id = STREAM;
        request.io_or_offset = data_paddr + at;
        request.len = bytes - at < SOUND_PCM_BUFFER_SIZE ? bytes - at : SOUND_PCM_BUFFER_SIZE;
        sound_enqueue_pcm(&queues.pcm_req, &request);
        buffers++;
    }
    state = Taking;
    microkit_notify(DRIVER);
}

void notified(microkit_channel ch)
{
    sound_cmd_t answer;
    sound_pcm_t back;

    if (ch != DRIVER) {
        return;
    }
    while (sound_dequeue_cmd(&queues.cmd_res, &answer) == 0) {
        answers_due--;
        if (answer.status != SOUND_S_OK) {
            microkit_dbg_puts("command ");
            test_print_number(answer.cookie);
            microkit_dbg_puts(" answered ");
            test_print_number(answer.status);
            microkit_dbg_puts("\n");
        }
    }
    while (sound_dequeue_pcm(&queues.pcm_res, &back) == 0) {
        in_order = in_order && back.cookie == buffers_back && back.status == SOUND_S_OK;
        buffers_back++;
    }

    if (state == Taking && answers_due == 0) {
        send_command(SOUND_CMD_START, 3);
        state = Playing;
        microkit_notify(DRIVER);
    } else if (state == Playing && buffers_back == buffers) {
        microkit_dbg_puts(in_order ? "played " : "played, out of order, ");
        test_print_number(buffers);
        microkit_dbg_puts(" buffers\n");
        send_command(SOUND_CMD_STOP, 4);
        send_command(SOUND_CMD_RELEASE, 5);
        state = Ending;
        microkit_notify(DRIVER);
    } else if (state == Ending && answers_due == 0) {
        microkit_dbg_puts("stopped and released\n");
        state = Done;
    }
}
