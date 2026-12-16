/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "system_sounds.h"

#include "execution_context.h"
#include "scheduler.h"
#include "thread.h"
#include "user_startup.h"
#include "wait_queue.h"

/* Requests not yet taken: a few, since each plays over the one before. */
#define SYSTEM_SOUNDS_QUEUED 8U

static uint32_t helper;
static uint32_t queued[SYSTEM_SOUNDS_QUEUED];
static uint32_t first_queued;
static uint32_t queued_count;
static uint32_t delivered;
static WaitQueue waiting;
static bool ready;

static void wake_all(void)
{
    Thread *thread;

    while ((thread = wait_queue_pop(&waiting)) != NULL) {
        scheduler_wake(thread, 0);
    }
}

bool system_sound_request(uint32_t kind)
{
    if (helper == 0 || queued_count == SYSTEM_SOUNDS_QUEUED) {
        return false;
    }
    queued[(first_queued + queued_count) % SYSTEM_SOUNDS_QUEUED] = kind;
    queued_count++;
    wake_all();

    return true;
}

void system_sounds_process_ended(const Win32Process *process)
{
    if (helper == 0 || helper != process_id(process)) {
        return;
    }
    helper = 0;
    queued_count = 0;
    wake_all();
}

uint32_t system_sounds_serve(uint32_t operation, uint32_t *value)
{
    uint32_t caller = process_id(process_current());

    if (!ready) {
        wait_queue_init(&waiting);
        ready = true;
    }
    *value = 0;
    switch (operation) {
    case SYSTEM_SOUNDS_REGISTER:
        if (helper != 0 && helper != caller) {
            return SYSTEM_SOUNDS_TAKEN;
        }
        helper = caller;
        return SYSTEM_SOUNDS_OK;
    case SYSTEM_SOUNDS_WAIT:
        while (helper == caller && queued_count == 0) {
            thread_wait_for_reply(&waiting);
        }
        if (helper != caller) {
            return SYSTEM_SOUNDS_NOT_HELPER;
        }
        *value = queued[first_queued];
        first_queued = (first_queued + 1) % SYSTEM_SOUNDS_QUEUED;
        queued_count--;
        delivered++;
        return SYSTEM_SOUNDS_OK;
    default:
        return SYSTEM_SOUNDS_NOT_HELPER;
    }
}

uint32_t system_sounds_delivered(void)
{
    return delivered;
}
