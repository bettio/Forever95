/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef FOREVER95_SYSTEM_SOUNDS_H
#define FOREVER95_SYSTEM_SOUNDS_H

/**
 * @file
 * @brief System sounds: the kernel's requests to MMTASK.EXE (ADR-390).
 *
 * MessageBeep, Beep and a message box's appearance ask for a sound of the
 * scheme; the kernel never reads a sound file, so it hands each request to
 * the helper process that registered for them, MMTASK.EXE, which plays it
 * through WINMM. With no helper, a request is not taken.
 */

#include <stdbool.h>
#include <stdint.h>

#include "process.h"

/** @brief A request's kinds: MessageBeep's types as they are, and these. */
#define SYSTEM_SOUND_BEEP 0xFFFFFFFEU

/** @brief Hand a request to the helper; false when there is none, or its queue is full. */
bool system_sound_request(uint32_t kind);

/** @brief The helper process ended: no more requests are taken until another registers. */
void system_sounds_process_ended(const Win32Process *process);

/**
 * @brief Private call 0xF043 (user_startup.h), for the current process. Answers
 * a SYSTEM_SOUNDS_ result; @p value is the request's kind for a wait.
 */
uint32_t system_sounds_serve(uint32_t operation, uint32_t *value);

/** @brief Requests the helper has taken since the boot: for the tests. */
uint32_t system_sounds_delivered(void);

#endif /* FOREVER95_SYSTEM_SOUNDS_H */
