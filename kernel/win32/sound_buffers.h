/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef FOREVER95_SOUND_BUFFERS_H
#define FOREVER95_SOUND_BUFFERS_H

/**
 * @file
 * @brief DirectSound's buffers (ADR-492): samples a program writes, for the audio server to mix.
 *
 * A buffer is the program's own memory and a status area of its own, which
 * the kernel writes; the kernel keeps a record of it in a frame taken when it
 * is made, and nothing holds a table of them: the records are a list through
 * their frames. Nothing is mapped, into the program or into the audio server,
 * so a program's end drops its buffers at once, and a program may make as
 * many as its memory holds.
 */

#include <stdint.h>

#include "process.h"
#include "trap_frame.h"

/**
 * @brief Private call 0xF070 (user_startup.h's SOUND_BUFFER_OP_ operations), for the current
 * process. Answers a SOUND_BUFFER_ result; @p value is the operation's value.
 */
uint32_t sound_buffers_serve(uint32_t operation, uint32_t first, uint32_t second, uint32_t *value);

/** @brief A process ended: every buffer it made is forgotten, its record's frame freed. */
void sound_buffers_process_ended(const Win32Process *process);

/**
 * @brief Component call 0xE010 (component_abi.h), for the sound server: the next playing buffer's
 * head and samples, read from its program's memory a piece at a time.
 */
void sound_buffers_serve_next(TrapFrame *frame);

/** @brief Component call 0xE011, for the sound server: a buffer mixed, its position moved on. */
void sound_buffers_serve_done(TrapFrame *frame);

/** @brief The buffers made and not given back, every program's: for the tests. */
uint32_t sound_buffers_live(void);

#endif /* FOREVER95_SOUND_BUFFERS_H */
