/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A Sound Blaster 16's driver (ADR-384), serving one client through sDDF's
 * sound class (ADR-383): one playback stream, unsigned 8-bit or signed
 * 16-bit, one or two channels, at the rates sDDF names that the card plays.
 *
 * The card plays a ring of four blocks in the driver's DMA memory over its
 * 16-bit channel, interrupting at the end of each; the driver fills the block
 * just played from the client's buffers, widening 8-bit samples as it copies
 * them, so the card always plays 16 bits, and has three blocks' time to do
 * it. A buffer is answered once the block holding its last byte has been
 * played. More that comes while the card plays goes into the blocks it has
 * not reached, after the data they hold, so it follows with no gap. With
 * nothing more queued, the card plays a block of silence and stops, and
 * starts again when more comes.
 */

#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "sddf/sound/queue.h"
#include "sddf/sound/sound.h"

/* The DSP's ports, from its base. */
#define DSP_RESET 0x6U
#define DSP_READ 0xAU
#define DSP_WRITE 0xCU
#define DSP_READ_STATUS 0xEU
/* Read, acknowledges the card's 16-bit interrupt. */
#define DSP_ACK_16 0xFU
#define MIXER_INDEX 0x4U
#define MIXER_DATA 0x5U
#define DSP_READY 0x80U
#define DSP_RESET_ANSWER 0xAAU
#define DSP_TRIES 100000U

#define DSP_OUTPUT_RATE 0x41U
#define DSP_PLAY_16_AUTO 0xB6U
#define DSP_MODE_MONO_SIGNED 0x10U
#define DSP_MODE_STEREO_SIGNED 0x30U
#define DSP_PAUSE_16 0xD5U
#define DSP_CONTINUE_16 0xD6U
#define DSP_EXIT_AUTO_16 0xD9U
#define DSP_SPEAKER_ON 0xD1U
#define DSP_VERSION 0xE1U
#define MIXER_IRQ_SELECT 0x80U
#define MIXER_DMA_SELECT 0x81U
#define MIXER_IRQ_STATUS 0x82U
#define MIXER_IRQ_16 0x2U

/* The 8237's channel 5: the second controller's channel 1. */
#define DMA5_ADDRESS 0xC4U
#define DMA5_COUNT 0xC6U
#define DMA_SINGLE_MASK 0xD4U
#define DMA_MODE 0xD6U
#define DMA_CLEAR_FLIP_FLOP 0xD8U
#define DMA5_PAGE 0x8BU
#define DMA5_MASK_ON 0x05U
#define DMA5_MASK_OFF 0x01U
/* Single transfers, auto-initialised, memory to the card, channel 5. */
#define DMA5_PLAY_AUTO 0x59U

#define CLIENT 0U
#define STREAM 0U
/*
 * A block: a tenth of a second at most, so the card interrupts often enough
 * for anyone waiting; four of them in the ring give the driver the time of
 * three to fill the one just played.
 */
#define BLOCK_DIVISOR 10U
#define BLOCKS 4U

/* Written by the start list from its setvars. */
uintptr_t card_id;
uintptr_t card_base;
uintptr_t dma_id;
uintptr_t dma_control_id;
uintptr_t dma_page_id;
uintptr_t irq;
uintptr_t state_at;
uintptr_t cmd_req_at;
uintptr_t cmd_res_at;
uintptr_t pcm_req_at;
uintptr_t pcm_res_at;
uintptr_t data_at;
uintptr_t data_size;
uintptr_t data_paddr;
uintptr_t ring_at;
uintptr_t ring_size;
uintptr_t ring_paddr;

typedef enum
{
    StreamFree,
    StreamTaken,
    StreamPrepared,
    StreamPlaying,
    StreamStopped
} stream_state_t;

/* A buffer taken from the queue: how much of it is in the ring, the block holding its end. */
typedef struct
{
    sound_pcm_t request;
    uint32_t copied;
    uint32_t last_block;
} Buffer;

static sound_queues_t queues;
static sound_shared_state_t *shared;
static bool card;

static stream_state_t stream_state;
static uint32_t rate;
static uint32_t channels;
static bool widen;
static uint32_t block_bytes;

/* The buffers taken and not yet answered, oldest first. */
static Buffer buffers[SOUND_PCM_QUEUE_CAPACITY];
static uint32_t buffers_head;
static uint32_t buffers_len;

/* Halves filled and blocks played since the card last started; whether it is playing. */
static uint32_t blocks_filled;
static uint32_t blocks_played;
static bool card_running;
/* The first block with no data in it: the card stops once it has been played. */
static uint32_t silent_from;
/* The samples of data each block of the ring held when it was filled, silence after them. */
static uint32_t block_data[BLOCKS];

static const uint32_t rates[] = {5512U, 8000U, 11025U, 16000U, 22050U, 32000U, 44100U};
static const sound_pcm_rate_t rate_names[] = {
    SOUND_PCM_RATE_5512,  SOUND_PCM_RATE_8000,  SOUND_PCM_RATE_11025, SOUND_PCM_RATE_16000,
    SOUND_PCM_RATE_22050, SOUND_PCM_RATE_32000, SOUND_PCM_RATE_44100};

static uint8_t card_read(uint32_t offset)
{
    return (uint8_t) microkit_x86_ioport_read_8((microkit_ioport) card_id, card_base + offset);
}

static void card_write(uint32_t offset, uint8_t value)
{
    microkit_x86_ioport_write_8((microkit_ioport) card_id, card_base + offset, value);
}

static bool dsp_write(uint8_t value)
{
    for (uint32_t i = 0; i < DSP_TRIES; i++) {
        if ((card_read(DSP_WRITE) & DSP_READY) == 0) {
            card_write(DSP_WRITE, value);
            return true;
        }
    }

    return false;
}

static int32_t dsp_read(void)
{
    for (uint32_t i = 0; i < DSP_TRIES; i++) {
        if ((card_read(DSP_READ_STATUS) & DSP_READY) != 0) {
            return card_read(DSP_READ);
        }
    }

    return -1;
}

static void say_number(uint32_t value, uint32_t base)
{
    char digits[10];
    uint32_t count = 0;

    do {
        digits[count++] = "0123456789ABCDEF"[value % base];
        value /= base;
    } while (value != 0);
    while (count != 0) {
        microkit_dbg_putc(digits[--count]);
    }
}

static uint8_t mixer_read(uint8_t index)
{
    card_write(MIXER_INDEX, index);

    return card_read(MIXER_DATA);
}

/* The first line or channel a mixer register's bits name, as the card's setup set them. */
static uint32_t first_named(uint8_t bits, const uint8_t *names, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        if ((bits & (1U << i)) != 0 && names[i] != 0xFFU) {
            return names[i];
        }
    }

    return 0;
}

static bool find_card(void)
{
    card_write(DSP_RESET, 1);
    /* The card wants the reset held for 3 microseconds; a port read takes about one. */
    for (uint32_t i = 0; i < 8U; i++) {
        (void) card_read(DSP_RESET);
    }
    card_write(DSP_RESET, 0);
    if (dsp_read() != DSP_RESET_ANSWER || !dsp_write(DSP_VERSION)) {
        return false;
    }

    int32_t major = dsp_read();
    int32_t minor = dsp_read();

    if (major < 4) {
        return false;
    }
    static const uint8_t irqs[] = {2, 5, 7, 10};
    static const uint8_t dmas_16[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 5, 6, 7};

    microkit_dbg_puts("Sound Blaster 16 at ");
    say_number((uint32_t) card_base, 16);
    microkit_dbg_puts("h, DSP ");
    say_number((uint32_t) major, 10);
    microkit_dbg_puts(minor < 10 ? ".0" : ".");
    say_number((uint32_t) minor, 10);
    microkit_dbg_puts(", IRQ ");
    say_number(first_named(mixer_read(MIXER_IRQ_SELECT), irqs, 4), 10);
    microkit_dbg_puts(", DMA ");
    say_number(first_named(mixer_read(MIXER_DMA_SELECT), dmas_16, 8), 10);
    microkit_dbg_puts("\n");
    dsp_write(DSP_SPEAKER_ON);

    return true;
}

/* The DMA controller's channel 5 over the whole ring, auto-initialised. */
static void dma_start(uint32_t ring_bytes)
{
    uint32_t words = ring_bytes / 2U;
    uint32_t address = (uint32_t) ring_paddr;

    microkit_x86_ioport_write_8((microkit_ioport) dma_control_id, DMA_SINGLE_MASK, DMA5_MASK_ON);
    microkit_x86_ioport_write_8((microkit_ioport) dma_control_id, DMA_CLEAR_FLIP_FLOP, 0);
    microkit_x86_ioport_write_8((microkit_ioport) dma_control_id, DMA_MODE, DMA5_PLAY_AUTO);
    microkit_x86_ioport_write_8((microkit_ioport) dma_id, DMA5_ADDRESS, (address >> 1) & 0xFFU);
    microkit_x86_ioport_write_8((microkit_ioport) dma_id, DMA5_ADDRESS, (address >> 9) & 0xFFU);
    microkit_x86_ioport_write_8((microkit_ioport) dma_page_id, DMA5_PAGE, (address >> 16) & 0xFEU);
    microkit_x86_ioport_write_8((microkit_ioport) dma_id, DMA5_COUNT, (words - 1U) & 0xFFU);
    microkit_x86_ioport_write_8((microkit_ioport) dma_id, DMA5_COUNT, ((words - 1U) >> 8) & 0xFFU);
    microkit_x86_ioport_write_8((microkit_ioport) dma_control_id, DMA_SINGLE_MASK, DMA5_MASK_OFF);
}

static void answer_pcm(sound_pcm_t *request, sound_status_t status, uint32_t latency)
{
    request->status = status;
    request->latency_bytes = latency;
    sound_enqueue_pcm(&queues.pcm_res, request);
}

static void answer_cmd(sound_cmd_t *command, sound_status_t status)
{
    command->status = status;
    sound_enqueue_cmd(&queues.cmd_res, command);
}

/* Where a buffer's bytes are, or NULL when they are not all in the data region. */
static const uint8_t *buffer_bytes(const sound_pcm_t *request)
{
    uintptr_t at = request->io_or_offset;
    uint32_t frame = channels * (widen ? 1U : 2U);

    if (request->len == 0 || request->len > SOUND_PCM_BUFFER_SIZE || request->len % frame != 0 ||
        at < data_paddr || at - data_paddr > data_size ||
        request->len > data_size - (at - data_paddr)) {
        return NULL;
    }

    return (const uint8_t *) (data_at + (at - data_paddr));
}

/*
 * One block filled from the buffers in order, from sample @p start on,
 * silence after them; the samples of data it then holds.
 */
static uint32_t fill_block(uint32_t block, uint32_t start)
{
    int16_t *to = (int16_t *) (ring_at + (block % BLOCKS) * block_bytes);
    uint32_t samples = block_bytes / 2U;
    uint32_t done = start;

    for (uint32_t i = 0; i < buffers_len && done < samples; i++) {
        Buffer *buffer = &buffers[(buffers_head + i) % SOUND_PCM_QUEUE_CAPACITY];
        const uint8_t *from = buffer_bytes(&buffer->request);

        while (buffer->copied < buffer->request.len && done < samples) {
            if (widen) {
                to[done++] = (int16_t) (((int32_t) from[buffer->copied] - 128) * 256);
                buffer->copied++;
            } else {
                to[done++] = (int16_t) (from[buffer->copied] | (from[buffer->copied + 1U] << 8));
                buffer->copied += 2U;
            }
        }
        if (buffer->copied == buffer->request.len && buffer->last_block == UINT32_MAX) {
            buffer->last_block = block;
        }
    }

    uint32_t data = done;

    while (done < samples) {
        to[done++] = 0;
    }
    block_data[block % BLOCKS] = data;

    return data;
}

/*
 * More came while the card plays: it goes into the blocks the card has not
 * started yet, after the data each already holds, in place of the silence
 * they were filled with, so that it follows the data before it with no gap.
 * The block the card plays now is left alone: its DMA is reading it.
 */
static void top_up(void)
{
    uint32_t samples = block_bytes / 2U;

    silent_from = UINT32_MAX;
    for (uint32_t block = blocks_played + 1U; block < blocks_filled; block++) {
        uint32_t held = block_data[block % BLOCKS];

        if (held < samples) {
            held = fill_block(block, held);
        }
        if (held == 0 && silent_from == UINT32_MAX) {
            silent_from = block;
        }
    }
}

/*
 * The buffers whose last byte the card has played, answered: once the block
 * after the one holding it has been played too. The card interrupts when its
 * DMA has taken a block, while the block's end is still in the card on its
 * way out (in QEMU, its audio buffer); a client that stopped the stream at
 * the earlier answer would cut its own end off.
 */
static bool answer_played(void)
{
    bool any = false;

    while (buffers_len != 0) {
        Buffer *buffer = &buffers[buffers_head];

        if (buffer->last_block == UINT32_MAX || buffer->last_block + 1U >= blocks_played) {
            break;
        }
        answer_pcm(&buffer->request, SOUND_S_OK, (blocks_filled - blocks_played) * block_bytes);
        buffers_head = (buffers_head + 1U) % SOUND_PCM_QUEUE_CAPACITY;
        buffers_len--;
        any = true;
    }

    return any;
}

static void card_start(void)
{
    uint32_t samples = block_bytes / 2U;

    blocks_filled = 0;
    blocks_played = 0;
    silent_from = UINT32_MAX;
    for (uint32_t i = 0; i < buffers_len; i++) {
        buffers[(buffers_head + i) % SOUND_PCM_QUEUE_CAPACITY].copied = 0;
        buffers[(buffers_head + i) % SOUND_PCM_QUEUE_CAPACITY].last_block = UINT32_MAX;
    }
    for (uint32_t block = 0; block < BLOCKS; block++) {
        if (fill_block(blocks_filled++, 0) == 0 && silent_from == UINT32_MAX) {
            silent_from = block;
        }
    }

    dma_start(BLOCKS * block_bytes);
    dsp_write(DSP_OUTPUT_RATE);
    dsp_write((uint8_t) (rate >> 8));
    dsp_write((uint8_t) rate);
    dsp_write(DSP_PLAY_16_AUTO);
    dsp_write(channels == 2U ? DSP_MODE_STEREO_SIGNED : DSP_MODE_MONO_SIGNED);
    dsp_write((uint8_t) (samples - 1U));
    dsp_write((uint8_t) ((samples - 1U) >> 8));
    card_running = true;
    /* Harmless on a line already let through: it says an interrupt is to come (ADR-385). */
    microkit_irq_ack((microkit_channel) irq);
}

static void card_halt(void)
{
    if (card_running) {
        dsp_write(DSP_PAUSE_16);
        dsp_write(DSP_EXIT_AUTO_16);
        microkit_x86_ioport_write_8((microkit_ioport) dma_control_id, DMA_SINGLE_MASK,
                                    DMA5_MASK_ON);
        card_running = false;
    }
}

/* Every buffer still held, handed back unplayed: len 0 says so. */
static void hand_back_all(void)
{
    while (buffers_len != 0) {
        sound_pcm_t *request = &buffers[buffers_head].request;

        request->len = 0;
        answer_pcm(request, SOUND_S_OK, 0);
        buffers_head = (buffers_head + 1U) % SOUND_PCM_QUEUE_CAPACITY;
        buffers_len--;
    }
}

static sound_status_t take(const sound_pcm_set_params_t *params)
{
    uint32_t i = 0;

    if (stream_state != StreamFree) {
        return SOUND_S_BUSY;
    }
    while (i < sizeof(rates) / sizeof(rates[0]) && rate_names[i] != params->rate) {
        i++;
    }
    if (i == sizeof(rates) / sizeof(rates[0]) || params->channels < 1 || params->channels > 2 ||
        (params->format != SOUND_PCM_FMT_U8 && params->format != SOUND_PCM_FMT_S16)) {
        return SOUND_S_NOT_SUPP;
    }

    rate = rates[i];
    channels = params->channels;
    widen = params->format == SOUND_PCM_FMT_U8;
    /* A tenth of a second of the card's frames, or as many as a quarter of the ring holds. */
    uint32_t frame_bytes = channels * 2U;
    uint32_t frames = rate / BLOCK_DIVISOR;

    if (frames * frame_bytes > (uint32_t) ring_size / BLOCKS) {
        frames = (uint32_t) ring_size / BLOCKS / frame_bytes;
    }
    block_bytes = frames * frame_bytes;
    stream_state = StreamTaken;

    return SOUND_S_OK;
}

static sound_status_t command(const sound_cmd_t *command)
{
    if (command->stream_id != STREAM || !card) {
        return SOUND_S_BAD_MSG;
    }

    switch (command->code) {
    case SOUND_CMD_TAKE:
        return take(&command->set_params);
    case SOUND_CMD_PREPARE:
        if (stream_state != StreamTaken) {
            return SOUND_S_BAD_MSG;
        }
        stream_state = StreamPrepared;
        return SOUND_S_OK;
    case SOUND_CMD_START:
        if (stream_state == StreamStopped && card_running) {
            dsp_write(DSP_CONTINUE_16);
        } else if (stream_state == StreamPrepared || stream_state == StreamStopped) {
            if (buffers_len != 0) {
                card_start();
            }
        } else {
            return SOUND_S_BAD_MSG;
        }
        stream_state = StreamPlaying;
        return SOUND_S_OK;
    case SOUND_CMD_STOP:
        if (stream_state != StreamPlaying) {
            return SOUND_S_BAD_MSG;
        }
        if (card_running) {
            dsp_write(DSP_PAUSE_16);
        }
        stream_state = StreamStopped;
        return SOUND_S_OK;
    case SOUND_CMD_RELEASE:
        if (stream_state == StreamFree) {
            return SOUND_S_BAD_MSG;
        }
        card_halt();
        hand_back_all();
        stream_state = StreamFree;
        return SOUND_S_OK;
    }

    return SOUND_S_BAD_MSG;
}

static void from_client(void)
{
    sound_cmd_t cmd;
    sound_pcm_t request;

    while (sound_dequeue_cmd(&queues.cmd_req, &cmd) == 0) {
        answer_cmd(&cmd, command(&cmd));
    }
    while (sound_dequeue_pcm(&queues.pcm_req, &request) == 0) {
        if (request.stream_id != STREAM || stream_state < StreamPrepared ||
            buffer_bytes(&request) == NULL || buffers_len == SOUND_PCM_QUEUE_CAPACITY) {
            answer_pcm(&request, SOUND_S_BAD_MSG, 0);
            continue;
        }

        Buffer *buffer = &buffers[(buffers_head + buffers_len) % SOUND_PCM_QUEUE_CAPACITY];

        buffer->request = request;
        buffer->copied = 0;
        buffer->last_block = UINT32_MAX;
        buffers_len++;
    }
    if (stream_state == StreamPlaying && !card_running && buffers_len != 0) {
        card_start();
    } else if (card_running && buffers_len != 0) {
        top_up();
    }
    microkit_notify(CLIENT);
}

static void from_card(void)
{
    if ((mixer_read(MIXER_IRQ_STATUS) & MIXER_IRQ_16) != 0) {
        (void) card_read(DSP_ACK_16);
    }
    microkit_irq_ack((microkit_channel) irq);
    if (!card_running) {
        return;
    }

    blocks_played++;

    bool answered = answer_played();

    if (silent_from != UINT32_MAX && blocks_played > silent_from) {
        /* A whole block of silence played after the last data: the card stops at its next end. */
        dsp_write(DSP_EXIT_AUTO_16);
        card_running = false;
    } else if (fill_block(blocks_filled, 0) == 0 && silent_from == UINT32_MAX) {
        silent_from = blocks_filled;
    }
    blocks_filled++;
    if (answered) {
        microkit_notify(CLIENT);
    }
}

void init(void)
{
    shared = (sound_shared_state_t *) state_at;
    sound_queues_init(&queues, (sound_cmd_queue_t *) cmd_req_at, (sound_cmd_queue_t *) cmd_res_at,
                      (sound_pcm_queue_t *) pcm_res_at, (sound_pcm_queue_t *) pcm_req_at,
                      SOUND_CMD_QUEUE_CAPACITY, SOUND_PCM_QUEUE_CAPACITY);
    sound_queues_init_buffers(&queues);

    card = find_card();
    if (!card) {
        microkit_dbg_puts("no Sound Blaster at ");
        say_number((uint32_t) card_base, 16);
        microkit_dbg_puts("h\n");
        shared->streams = 0;
        shared->ready = true;
        return;
    }

    sound_pcm_info_t *info = &shared->stream_info[STREAM];

    info->formats = (1ULL << SOUND_PCM_FMT_U8) | (1ULL << SOUND_PCM_FMT_S16);
    info->rates = 0;
    for (uint32_t i = 0; i < sizeof(rates) / sizeof(rates[0]); i++) {
        info->rates |= 1ULL << rate_names[i];
    }
    info->direction = SOUND_D_OUTPUT;
    info->channels_min = 1;
    info->channels_max = 2;
    shared->streams = 1;
    shared->ready = true;
}

void notified(microkit_channel ch)
{
    if (ch == irq) {
        from_card();
    } else if (ch == CLIENT) {
        from_client();
    }
}
