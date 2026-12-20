/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DirectSound's rules that need no system (ADR-494): which buffer a
 * description makes, the two pieces a Lock hands out, and the write cursor's
 * lead, so the host tests hold them as DSOUND.DLL keeps them.
 */

#ifndef _DSOUND_RULES_H_
#define _DSOUND_RULES_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* DirectX 3's DSBUFFERDESC, DSBCAPS and DSCAPS, and what GetFormat writes. */
#define DSOUND_RULES_DESC_BYTES 20U
#define DSOUND_RULES_BUFFER_CAPS_BYTES 20U
#define DSOUND_RULES_CAPS_BYTES 0x60U
#define DSOUND_RULES_FORMAT_BYTES 16U

#define DSOUND_RULES_PRIMARY 0x00000001U
#define DSOUND_RULES_STATIC 0x00000002U
#define DSOUND_RULES_HARDWARE 0x00000004U
#define DSOUND_RULES_SOFTWARE 0x00000008U
#define DSOUND_RULES_3D 0x00000010U
#define DSOUND_RULES_FREQUENCY 0x00000020U
#define DSOUND_RULES_PAN 0x00000040U
#define DSOUND_RULES_VOLUME 0x00000080U
#define DSOUND_RULES_STICKY_FOCUS 0x00004000U
#define DSOUND_RULES_GLOBAL_FOCUS 0x00008000U
#define DSOUND_RULES_POSITION2 0x00010000U

#define DSOUND_RULES_LOCK_FROM_WRITE 0x00000001U

/* The rates the mixer takes (components/audio/mixer.h), DirectSound's sizes. */
#define DSOUND_RULES_RATE_MIN 4000U
#define DSOUND_RULES_RATE_MAX 48000U
#define DSOUND_RULES_FREQUENCY_MIN 100U
#define DSOUND_RULES_FREQUENCY_MAX 100000U
#define DSOUND_RULES_BYTES_MAX 0x0FFFFFFFU

/* The mixer's output rate and the frames it reads for one piece (components/audio/audio.c). */
#define DSOUND_RULES_OUTPUT_RATE 22050U
#define DSOUND_RULES_PIECE_FRAMES 1024U

typedef enum
{
    DsoundRulesOk,
    DsoundRulesInvalid,
    DsoundRulesBadFormat,
    DsoundRulesNoHardware
} dsound_rules_answer_t;

typedef struct DsoundRulesRequest
{
    /* The description's dwSize, dwFlags and dwBufferBytes. */
    uint32_t size;
    uint32_t flags;
    uint32_t bytes;
    bool has_format;
    uint32_t tag;
    uint32_t channels;
    uint32_t rate;
    uint32_t bits;
} DsoundRulesRequest;

typedef struct DsoundRulesBuffer
{
    bool primary;
    /* What GetCaps answers: the flags asked for and where the buffer is. */
    uint32_t flags;
    /* Whole frames: a size between two is rounded up. */
    uint32_t bytes;
    uint32_t block;
} DsoundRulesBuffer;

typedef struct DsoundRulesLock
{
    uint32_t offset;
    uint32_t first;
    /* From the buffer's start, past its end; 0 when nothing wraps. */
    uint32_t second;
} DsoundRulesLock;

dsound_rules_answer_t dsound_rules_buffer(const DsoundRulesRequest *request,
                                          DsoundRulesBuffer *buffer);
dsound_rules_answer_t dsound_rules_lock(uint32_t size, uint32_t offset, uint32_t bytes,
                                        uint32_t flags, uint32_t write_cursor, bool second_wanted,
                                        DsoundRulesLock *lock);
uint32_t dsound_rules_lead(uint32_t rate, uint32_t block, uint32_t size);
uint32_t dsound_rules_write_cursor(uint32_t play, uint32_t lead, uint32_t size, bool playing);
uint32_t dsound_rules_mixer_frequency(uint32_t frequency);

#ifdef __cplusplus
}
#endif

#endif
