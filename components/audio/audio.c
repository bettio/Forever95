/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The audio server (ADR-386, ADR-491): between the kernel and a sound driver,
 * in the place sDDF gives a virtualiser, with a mixer. Towards the kernel it
 * serves sDDF's queues in a region of its own, which it offers to the kernel
 * (forever95/sound_server.h), and answers the commands for the kernel's
 * stream as the driver does, taking what the driver says it takes. Towards the
 * driver it keeps one stream of its own, 16-bit stereo at 22,050 Hz, into which
 * the mixer (mixer.c) turns the kernel's pieces, in output pieces of its own at
 * the data region's end. A kernel piece goes back once the output piece
 * holding its last frame has been played, so a buffer finishes when it has been
 * heard; one never mixed goes back with len 0 when its stream is released, as
 * the driver hands back what it never played. While the kernel's stream is the
 * only input, the driver's stream follows it: taken, started, stopped and
 * released with it, so a pause is heard at once.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/sound_server.h"
#include "microkit.h"
#include "mixer.h"
#include "sddf/sound/queue.h"
#include "sddf/sound/sound.h"

#define DRIVER 0U
#define KERNEL 1U

/* sDDF's stream on either side. */
#define STREAM 0U

/* The output: QEMU's Sound Blaster 16 stalls at 44.1 kHz stereo under load (PROVISIONAL). */
#define OUT_RATE 22050U
#define OUT_PIECE_FRAMES 1024U
#define OUT_PIECE_BYTES (OUT_PIECE_FRAMES * MIXER_OUT_FRAME_BYTES)
/*
 * Output pieces at the driver at once, about 0.37 s: the driver answers a
 * piece at the end of its ring's tenth-second block, so two blocks at least
 * must be queued, or the card plays a gap before the answers come.
 */
#define OUT_PIECES 8U
#define OUT_AREA (OUT_PIECES * OUT_PIECE_BYTES)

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

typedef enum
{
    StreamFree,
    StreamTaken,
    StreamPrepared,
    StreamPlaying,
    StreamStopped,
} stream_state_t;

/* A kernel piece waiting, and the bytes of it mixed so far. */
typedef struct
{
    sound_pcm_t request;
    uint32_t taken;
} Piece;

/* The kernel's stream, as the driver kept it for the kernel before the mixer. */
typedef struct
{
    stream_state_t state;
    MixerStream mixer;
    /* Pieces not yet mixed whole, oldest first. */
    Piece waiting[SOUND_PCM_QUEUE_CAPACITY];
    uint32_t waiting_head;
    uint32_t waiting_count;
    /* Pieces mixed whole, waiting for the output piece they end in to be played, oldest first. */
    sound_pcm_t mixed[SOUND_PCM_QUEUE_CAPACITY];
    uint32_t mixed_head;
    uint32_t mixed_count;
} Input;

/* The driver's stream as the server asked it, and its output pieces at the driver, oldest first. */
typedef struct
{
    stream_state_t state;
    uint32_t next_cookie;
    /* The mixed kernel pieces that end in each output piece. */
    uint32_t ends[OUT_PIECES];
    uint32_t head;
    uint32_t count;
    /* The last piece mixed a DirectSound buffer: the driver's stream is theirs as well. */
    bool buffers;
} Output;

/*
 * The server's state for a DirectSound buffer, which the kernel keeps between
 * pieces (ADR-493): the generation it was made for first, as 0xE011 reads it.
 */
typedef struct
{
    uint32_t generation;
    MixerStream mixer;
} BufferState;

_Static_assert(sizeof(BufferState) <= SOUND_SERVER_BUFFER_STATE, "the kernel keeps a whole state");

static sound_queues_t driver;
static sound_queues_t kernel;
static bool offered;
static Input input;
static Output output;
/* The data region's first part is the kernel's; the output pieces are past it. */
static uint32_t kernel_data_size;
/* An output piece's sum, built here: too large for the stack it would share. */
static int32_t sum[OUT_PIECE_FRAMES * 2U];
/* A buffer's head and samples as the kernel copies them. */
static union
{
    SoundServerBuffer head;
    uint8_t bytes[sizeof(SoundServerBuffer) + SOUND_SERVER_READ_MAX];
} buffer_read;

/* sDDF's rates by their names; past 48 kHz the mixer takes none. */
static const uint32_t rate_hz[] = {5512, 8000, 11025, 16000, 22050, 32000, 44100, 48000};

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
    if (data_size < OUT_AREA + SOUND_PCM_BUFFER_SIZE) {
        microkit_dbg_puts("its data region is too small for the mixer\n");
        return;
    }
    kernel_data_size = (uint32_t) data_size - OUT_AREA;
    sound_queues_init_buffers(&kernel);
    header->magic = SOUND_SERVER_MAGIC;
    header->version = SOUND_SERVER_VERSION;
    header->data_size = kernel_data_size;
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

/* A command to the driver for the server's own stream; its answer is the server's alone. */
static void ask_driver(sound_cmd_code_t code)
{
    sound_cmd_t command;

    command.code = code;
    command.cookie = ++output.next_cookie;
    command.stream_id = STREAM;
    if (code == SOUND_CMD_TAKE) {
        command.set_params.channels = 2;
        command.set_params.format = SOUND_PCM_FMT_S16;
        command.set_params.rate = SOUND_PCM_RATE_22050;
    } else {
        command.status = SOUND_S_OK;
    }
    sound_enqueue_cmd(&driver.cmd_req, &command);
}

static void answer_piece(sound_pcm_t *request, bool played, bool *to_kernel)
{
    if (!played) {
        request->len = 0;
    }
    request->status = SOUND_S_OK;
    request->latency_bytes = 0;
    sound_enqueue_pcm(&kernel.pcm_res, request);
    *to_kernel = true;
}

/* The oldest mixed pieces, @p count of them, back to the kernel. */
static void answer_mixed(uint32_t count, bool played, bool *to_kernel)
{
    while (count != 0 && input.mixed_count != 0) {
        answer_piece(&input.mixed[input.mixed_head], played, to_kernel);
        input.mixed_head = (input.mixed_head + 1U) % SOUND_PCM_QUEUE_CAPACITY;
        input.mixed_count--;
        count--;
    }
}

/*
 * Pieces mixed whole into nothing more: an interpolating stream holds its last
 * frame for the next piece. They end with the output piece before, or at once.
 */
static void end_with_newest(uint32_t ends, bool *to_kernel)
{
    if (output.count != 0) {
        output.ends[(output.head + output.count - 1U) % OUT_PIECES] += ends;
    } else {
        answer_mixed(ends, true, to_kernel);
    }
}

/*
 * One buffer's frames into the piece's sum, from its read position; a looping
 * buffer whose samples run out before the piece does is read again past its
 * wrap. The kernel holds the buffer's mixing state between pieces.
 */
static void mix_buffer(uint32_t name)
{
    uint32_t filled = 0;

    for (;;) {
        SoundServerBuffer *head = &buffer_read.head;
        BufferState *state = (BufferState *) head->state;
        uint32_t used = 0;

        if (state->generation != head->generation) {
            MixerFormat format = {head->rate, head->channels, head->bits};

            /*
             * A new volume or pan keeps the stream's phase and the frames it
             * interpolates between, so the sound goes on without a step.
             */
            if ((state->generation == 0 || format.rate != state->mixer.format.rate ||
                 format.channels != state->mixer.format.channels ||
                 format.bits != state->mixer.format.bits) &&
                !mixer_stream_start(&state->mixer, &format, OUT_RATE)) {
                forever95_sound_done(name, state, head->bytes);
                return;
            }
            mixer_stream_gains(&state->mixer, head->volume, head->pan);
            state->generation = head->generation;
        }
        filled += mixer_add(&state->mixer, buffer_read.bytes + sizeof(SoundServerBuffer),
                            head->bytes, sum + filled * 2U, OUT_PIECE_FRAMES - filled, &used);
        forever95_sound_done(name, state, used);
        if (filled >= OUT_PIECE_FRAMES || used == 0 || used < head->bytes ||
            head->play != SOUND_SERVER_LOOP ||
            forever95_sound_next(name - 1U, &buffer_read.head, SOUND_SERVER_READ_MAX) != name) {
            return;
        }
    }
}

/* Every playing buffer's frames into the piece's sum: true when any played. */
static bool mix_buffers(void)
{
    uint32_t after = 0;
    uint32_t name;
    bool any = false;

    while ((name = forever95_sound_next(after, &buffer_read.head, SOUND_SERVER_READ_MAX)) != 0) {
        mix_buffer(name);
        any = true;
        after = name;
    }
    return any;
}

/* The driver's stream taken and playing before a piece goes to it. */
static void driver_playing(bool *to_driver)
{
    if (output.state == StreamFree) {
        ask_driver(SOUND_CMD_TAKE);
        ask_driver(SOUND_CMD_PREPARE);
        output.state = StreamPrepared;
    }
    if (output.state == StreamPrepared || output.state == StreamStopped) {
        ask_driver(SOUND_CMD_START);
        output.state = StreamPlaying;
    }
    *to_driver = true;
}

/*
 * Output pieces mixed while the driver has room: the kernel's stream's pieces
 * and every playing DirectSound buffer. With no buffer playing, a piece holds
 * just the frames the stream gives, so a lone stream is never padded with
 * silence; with one, every piece is whole.
 */
static void mix_more(bool *to_driver, bool *to_kernel)
{
    while (output.count < OUT_PIECES) {
        uint32_t made = 0;
        uint32_t ends = 0;

        for (uint32_t i = 0; i < OUT_PIECE_FRAMES * 2U; i++) {
            sum[i] = 0;
        }
        while (input.state == StreamPlaying && made < OUT_PIECE_FRAMES &&
               input.waiting_count != 0) {
            Piece *piece = &input.waiting[input.waiting_head];
            uint32_t used = 0;

            made += mixer_add(
                &input.mixer,
                (const uint8_t *) data_at + piece->request.io_or_offset + piece->taken,
                piece->request.len - piece->taken, sum + made * 2U, OUT_PIECE_FRAMES - made, &used);
            piece->taken += used;
            if (piece->request.len - piece->taken >= input.mixer.frame_bytes) {
                break;
            }
            input.mixed[(input.mixed_head + input.mixed_count) % SOUND_PCM_QUEUE_CAPACITY] =
                piece->request;
            input.mixed_count++;
            ends++;
            input.waiting_head = (input.waiting_head + 1U) % SOUND_PCM_QUEUE_CAPACITY;
            input.waiting_count--;
        }
        output.buffers = mix_buffers();
        if (output.buffers) {
            made = OUT_PIECE_FRAMES;
        }
        if (made == 0) {
            end_with_newest(ends, to_kernel);
            break;
        }
        driver_playing(to_driver);

        uint32_t slot = (output.head + output.count) % OUT_PIECES;
        uint32_t offset = kernel_data_size + slot * OUT_PIECE_BYTES;
        sound_pcm_t request;

        mixer_out(sum, made, (uint8_t *) data_at + offset);
        output.ends[slot] = ends;
        output.count++;
        request.cookie = slot;
        request.stream_id = STREAM;
        request.io_or_offset = data_paddr + offset;
        request.len = made * MIXER_OUT_FRAME_BYTES;
        request.status = SOUND_S_OK;
        request.latency_bytes = 0;
        sound_enqueue_pcm(&driver.pcm_req, &request);
    }
}

static sound_status_t take(const sound_pcm_set_params_t *params)
{
    const sound_pcm_info_t *info = &((const SoundServerHeader *) kernel_at)->state.stream_info[0];
    MixerFormat format;

    if (input.state != StreamFree) {
        return SOUND_S_BUSY;
    }
    if (params->rate >= sizeof(rate_hz) / sizeof(rate_hz[0]) ||
        (info->rates & (1UL << params->rate)) == 0 || params->channels < 1 ||
        params->channels > 2 ||
        (params->format != SOUND_PCM_FMT_U8 && params->format != SOUND_PCM_FMT_S16)) {
        return SOUND_S_NOT_SUPP;
    }
    format.rate = rate_hz[params->rate];
    format.channels = params->channels;
    format.bits = params->format == SOUND_PCM_FMT_U8 ? 8U : 16U;
    if (!mixer_stream_start(&input.mixer, &format, OUT_RATE)) {
        return SOUND_S_NOT_SUPP;
    }
    input.state = StreamTaken;
    if (output.state == StreamFree) {
        ask_driver(SOUND_CMD_TAKE);
        ask_driver(SOUND_CMD_PREPARE);
        output.state = StreamPrepared;
    }
    return SOUND_S_OK;
}

/* Every piece never mixed whole goes back unplayed, and the driver hands back what it holds. */
static void release(bool *to_kernel)
{
    while (input.waiting_count != 0) {
        answer_piece(&input.waiting[input.waiting_head].request, false, to_kernel);
        input.waiting_head = (input.waiting_head + 1U) % SOUND_PCM_QUEUE_CAPACITY;
        input.waiting_count--;
    }
    if (output.state != StreamFree && !output.buffers) {
        ask_driver(SOUND_CMD_RELEASE);
        output.state = StreamFree;
    }
    /* With nothing at the driver, what it would hand back is handed back here. */
    if (output.count == 0) {
        answer_mixed(input.mixed_count, false, to_kernel);
    }
    input.state = StreamFree;
}

static sound_status_t command(const sound_cmd_t *command, bool *to_driver, bool *to_kernel)
{
    if (command->stream_id != STREAM) {
        return SOUND_S_BAD_MSG;
    }
    switch (command->code) {
    case SOUND_CMD_TAKE:
        *to_driver = true;
        return take(&command->set_params);
    case SOUND_CMD_PREPARE:
        if (input.state != StreamTaken) {
            return SOUND_S_BAD_MSG;
        }
        input.state = StreamPrepared;
        return SOUND_S_OK;
    case SOUND_CMD_START:
        if (input.state != StreamPrepared && input.state != StreamStopped) {
            return SOUND_S_BAD_MSG;
        }
        input.state = StreamPlaying;
        if (output.state == StreamPrepared || output.state == StreamStopped) {
            ask_driver(SOUND_CMD_START);
            output.state = StreamPlaying;
            *to_driver = true;
        }
        return SOUND_S_OK;
    case SOUND_CMD_STOP:
        if (input.state != StreamPlaying) {
            return SOUND_S_BAD_MSG;
        }
        input.state = StreamStopped;
        if (output.state == StreamPlaying && !output.buffers) {
            ask_driver(SOUND_CMD_STOP);
            output.state = StreamStopped;
            *to_driver = true;
        }
        return SOUND_S_OK;
    case SOUND_CMD_RELEASE:
        if (input.state == StreamFree) {
            return SOUND_S_BAD_MSG;
        }
        release(to_kernel);
        *to_driver = true;
        return SOUND_S_OK;
    }
    return SOUND_S_BAD_MSG;
}

/* The kernel's commands answered here, its pieces kept for the mixer. */
static void from_kernel(bool *to_driver, bool *to_kernel)
{
    sound_cmd_t request;
    sound_pcm_t buffer;

    while (sound_dequeue_cmd(&kernel.cmd_req, &request) == 0) {
        request.status = command(&request, to_driver, to_kernel);
        sound_enqueue_cmd(&kernel.cmd_res, &request);
        *to_kernel = true;
    }
    while (sound_dequeue_pcm(&kernel.pcm_req, &buffer) == 0) {
        if (buffer.stream_id != STREAM || input.state == StreamFree ||
            buffer.io_or_offset >= kernel_data_size ||
            buffer.len > kernel_data_size - buffer.io_or_offset ||
            input.waiting_count + input.mixed_count >= SOUND_PCM_QUEUE_CAPACITY) {
            buffer.status = SOUND_S_BAD_MSG;
            buffer.len = 0;
            buffer.latency_bytes = 0;
            sound_enqueue_pcm(&kernel.pcm_res, &buffer);
            *to_kernel = true;
            continue;
        }
        input.waiting[(input.waiting_head + input.waiting_count) % SOUND_PCM_QUEUE_CAPACITY] =
            (Piece) {buffer, 0};
        input.waiting_count++;
    }
    mix_more(to_driver, to_kernel);
}

/* The driver's answers: an output piece played, or handed back, ends the kernel pieces in it. */
static void from_driver(bool *to_driver, bool *to_kernel)
{
    sound_cmd_t answer;
    sound_pcm_t buffer;

    while (sound_dequeue_cmd(&driver.cmd_res, &answer) == 0) {
        if (answer.status != SOUND_S_OK) {
            microkit_dbg_puts("the driver refused a command of the mixer's\n");
        }
    }
    while (sound_dequeue_pcm(&driver.pcm_res, &buffer) == 0) {
        if (output.count == 0 || buffer.cookie != output.head) {
            continue;
        }
        answer_mixed(output.ends[output.head], buffer.len != 0, to_kernel);
        output.head = (output.head + 1U) % OUT_PIECES;
        output.count--;
    }
    if (output.count == 0 && output.state == StreamFree) {
        answer_mixed(input.mixed_count, false, to_kernel);
    }
    mix_more(to_driver, to_kernel);
    /* Nothing plays and nothing is queued: the card is let go until something plays again. */
    if (output.count == 0 && input.state == StreamFree && !output.buffers &&
        output.state != StreamFree) {
        ask_driver(SOUND_CMD_RELEASE);
        output.state = StreamFree;
        *to_driver = true;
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
        from_driver(&to_driver, &to_kernel);
    }
    if (to_driver) {
        microkit_notify(DRIVER);
    }
    if (to_kernel) {
        microkit_notify(KERNEL);
    }
}
