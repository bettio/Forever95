/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "dsound_rules.h"

/* DirectX 3's flags, and the later ones a program may ask for (dsound.h marks them). */
#define TAKEN                                                                                      \
    (DSOUND_RULES_PRIMARY | DSOUND_RULES_STATIC | DSOUND_RULES_HARDWARE | DSOUND_RULES_SOFTWARE |  \
     DSOUND_RULES_3D | DSOUND_RULES_FREQUENCY | DSOUND_RULES_PAN | DSOUND_RULES_VOLUME |           \
     DSOUND_RULES_STICKY_FOCUS | DSOUND_RULES_GLOBAL_FOCUS | DSOUND_RULES_POSITION2)

/* The smallest buffer DirectX 6 refused (Q106DSND's b4) and the largest it took. */
#define BYTES_REFUSED 4U

/* DirectX 6's write cursor ran this many frames ahead at 22,050 Hz once playing (Q106DPOS). */
#define DIRECTX_LEAD_FRAMES 429U

/*
 * DirectX 6 on the reference's card: a description of another size, or with
 * a flag DirectX 6 does not know, is refused; LOCHARDWARE finds no hardware
 * buffer there (Q106DSND's f4). A secondary buffer is where DirectX 6 put
 * every one, in software, its size rounded up to whole frames (b1023). The
 * primary takes no size and no format, its own; formats are PCM in the
 * mixer's rates.
 * PROVISIONAL until Q106DSND's later cases: the primary's rules and caps,
 * channels, bits and rates outside the mixer's (DirectX 6 takes rates from
 * 100 Hz; it faulted on no channels).
 */
dsound_rules_answer_t dsound_rules_buffer(const DsoundRulesRequest *request,
                                          DsoundRulesBuffer *buffer)
{
    uint32_t block;

    if (request->size != DSOUND_RULES_DESC_BYTES || (request->flags & ~TAKEN) != 0) {
        return DsoundRulesInvalid;
    }
    if ((request->flags & DSOUND_RULES_HARDWARE) != 0) {
        return DsoundRulesNoHardware;
    }
    if ((request->flags & DSOUND_RULES_PRIMARY) != 0) {
        if (request->bytes != 0 || request->has_format) {
            return DsoundRulesInvalid;
        }
        buffer->primary = true;
        buffer->flags = request->flags | DSOUND_RULES_HARDWARE;
        buffer->bytes = 0;
        buffer->block = 0;
        return DsoundRulesOk;
    }
    if (!request->has_format) {
        return DsoundRulesInvalid;
    }
    if (request->tag != 1U || (request->channels != 1U && request->channels != 2U) ||
        (request->bits != 8U && request->bits != 16U) || request->rate < DSOUND_RULES_RATE_MIN ||
        request->rate > DSOUND_RULES_RATE_MAX) {
        return DsoundRulesBadFormat;
    }
    if (request->bytes <= BYTES_REFUSED || request->bytes > DSOUND_RULES_BYTES_MAX) {
        return DsoundRulesInvalid;
    }
    block = request->channels * request->bits / 8U;
    buffer->primary = false;
    buffer->flags = request->flags | DSOUND_RULES_SOFTWARE;
    buffer->bytes = (request->bytes + block - 1U) / block * block;
    buffer->block = block;
    return DsoundRulesOk;
}

/*
 * As DirectX 3 documents Lock: from an offset, or from the write cursor, at
 * most the whole buffer, the part past the end handed out from the start when
 * the program asks for a second piece, else left out.
 * PROVISIONAL until Q106DSND's lock cases: an empty lock refused, and DirectX
 * 5's DSBLOCK_ENTIREBUFFER refused as any flag DirectX 3 lacks.
 */
dsound_rules_answer_t dsound_rules_lock(uint32_t size, uint32_t offset, uint32_t bytes,
                                        uint32_t flags, uint32_t write_cursor, bool second_wanted,
                                        DsoundRulesLock *lock)
{
    if ((flags & ~DSOUND_RULES_LOCK_FROM_WRITE) != 0) {
        return DsoundRulesInvalid;
    }
    if ((flags & DSOUND_RULES_LOCK_FROM_WRITE) != 0) {
        offset = write_cursor;
    }
    if (bytes == 0 || bytes > size || offset >= size) {
        return DsoundRulesInvalid;
    }
    lock->offset = offset;
    lock->first = bytes < size - offset ? bytes : size - offset;
    lock->second = second_wanted ? bytes - lock->first : 0;
    return DsoundRulesOk;
}

/*
 * The write cursor runs DirectX 6's lead ahead of the play cursor, and past
 * what the server may hold of the buffer while it mixes a piece: the play
 * cursor is where the mixer reads next, so a program writing from the write
 * cursor on never writes what is being read. Less than the buffer, so that
 * the two cursors differ while it plays.
 * PROVISIONAL: DirectX 6 led by half as much right after Play (Q106DPOS).
 */
uint32_t dsound_rules_lead(uint32_t rate, uint32_t block, uint32_t size)
{
    uint32_t piece = ((DSOUND_RULES_PIECE_FRAMES + 2U) * rate + DSOUND_RULES_OUTPUT_RATE - 1U) /
                     DSOUND_RULES_OUTPUT_RATE;
    uint32_t frames = piece + DIRECTX_LEAD_FRAMES * rate / DSOUND_RULES_OUTPUT_RATE;
    uint32_t most;

    if (block == 0 || size <= block) {
        return 0;
    }
    most = (size - block) / block;
    return (frames < most ? frames : most) * block;
}

/* Stopped, the two cursors stand together (Q106DPOS's stop). */
uint32_t dsound_rules_write_cursor(uint32_t play, uint32_t lead, uint32_t size, bool playing)
{
    uint32_t at;

    if (!playing || play >= size || lead >= size) {
        return play;
    }
    at = play + lead;
    return at >= size ? at - size : at;
}

/*
 * The mixer's rates hold every frequency that games ask for; past them a
 * buffer plays at the nearest, a pitch off, rather than not at all.
 * PROVISIONAL: DirectX takes 100 Hz to 100 kHz.
 */
uint32_t dsound_rules_mixer_frequency(uint32_t frequency)
{
    if (frequency == 0) {
        return 0;
    }
    if (frequency < DSOUND_RULES_RATE_MIN) {
        return DSOUND_RULES_RATE_MIN;
    }
    return frequency > DSOUND_RULES_RATE_MAX ? DSOUND_RULES_RATE_MAX : frequency;
}
