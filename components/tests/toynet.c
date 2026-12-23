/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A toy network process, for the kernel's end of its region (ADR-702). It
 * offers the region long before it serves it, as the real one does, whose
 * stack has to start; offers it twice; and does with a request what the
 * request says (toynet.h), answers late, lies and an end among it, which the
 * real one never does.
 */

#include "toynet.h"

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_server.h"
#include "microkit.h"
#include "sddf/timer/client.h"
#include "sddf/util/fence.h"
#include "test_print.h"

#define KERNEL 0U
#define KERNEL_AGAIN 1U
#define TIMER 60U

#define NS_PER_MS 1000000U
#define SERVED_AFTER_MS 100U

#define KERNEL32_FIRST_SYSCALL 0x0000U

/* Where the start list maps the regions. */
uintptr_t kernel_region;
uintptr_t spare_region;

static bool served;
static bool dying;
static bool kept[NET_SLOTS];
static uint32_t opened;

static NetRegion *region(void)
{
    return (NetRegion *) kernel_region;
}

static void say(const char *what, uint32_t value)
{
    microkit_dbg_puts(what);
    test_print_number(value);
    microkit_dbg_puts("\n");
}

void init(void)
{
    say("offered ", forever95_offer_network(region(), KERNEL));
    say("again ", forever95_offer_network((NetRegion *) spare_region, KERNEL_AGAIN));
    sddf_timer_set_timeout(TIMER, SERVED_AFTER_MS * (uint64_t) NS_PER_MS);
}

/* A refused call ends a component without a word from it, as a crash would. */
static void die(void)
{
    unsigned int id = KERNEL32_FIRST_SYSCALL;

    microkit_dbg_puts("dying with requests unanswered\n");
    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory");
    microkit_dbg_puts("still here\n");
}

static void answer(NetSlot *slot)
{
    uint8_t *data = region()->data + slot->data_offset;

    for (uint32_t i = 0; i < slot->data_length; i++) {
        data[i] = toynet_byte(i, slot->arguments[1]);
    }
    slot->results[0] = slot->op == NET_OP_OPEN ? TOYNET_FIRST + opened++ : slot->data_length;
    slot->results[1] = slot->sequence;
    if (slot->op == NET_OP_CLOSE) {
        say("closed ", slot->socket);
    }
    slot->error = 0;
    THREAD_MEMORY_RELEASE();
    slot->state = NET_SLOT_ANSWERED;
}

static void lie(NetSlot *slot)
{
    NetRegionHead *head = &region()->head;

    slot->results[0] = 0xFFFFFFFFU;
    slot->address = (NetAddress) {.family = NET_FAMILY_IPV4, .length = 200};
    slot->error = slot->arguments[1] == 0 ? 0 : TOYNET_LIE_ERROR;
    memset(head->event, 0xFF, sizeof(head->event));
    head->event_tail += 0x7FFFFFFFU;
    head->events_wait = 0xFFFFFFFFU;
    THREAD_MEMORY_RELEASE();
    slot->state = NET_SLOT_ANSWERED;
}

/* The asked slot that has waited longest, among those kept or among the others; NULL for none. */
static NetSlot *oldest(bool of_kept)
{
    NetSlot *found = NULL;

    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        NetSlot *slot = &region()->head.slot[i];

        if (slot->state == NET_SLOT_ASKED && kept[i] == of_kept &&
            (found == NULL || (int32_t) (slot->sequence - found->sequence) < 0)) {
            found = slot;
        }
    }

    return found;
}

static uint32_t count_kept(void)
{
    uint32_t count = 0;

    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        count += kept[i] ? 1U : 0U;
    }

    return count;
}

static void answer_kept(void)
{
    NetSlot *slot;

    while ((slot = oldest(true)) != NULL) {
        say("kept, answered now ", slot->arguments[1]);
        kept[slot - region()->head.slot] = false;
        answer(slot);
    }
}

static uint32_t what_to_do(const NetSlot *slot)
{
    if (slot->op == NET_OP_STATUS) {
        return slot->arguments[0];
    }

    return slot->op == NET_OP_OPEN && slot->arguments[1] == TOYNET_KIND_LATE ? TOYNET_LATE
                                                                             : TOYNET_ANSWER;
}

static void take(NetSlot *slot)
{
    uint32_t what = what_to_do(slot);

    switch (what) {
    case TOYNET_HOLD:
        kept[slot - region()->head.slot] = true;
        if (count_kept() == slot->arguments[2]) {
            say("kept at once ", slot->arguments[2]);
            answer_kept();
        }
        break;
    case TOYNET_DIE:
    case TOYNET_LATE:
        dying = what == TOYNET_DIE;
        kept[slot - region()->head.slot] = true;
        sddf_timer_set_timeout(TIMER, TOYNET_LATE_MS * (uint64_t) NS_PER_MS);
        break;
    case TOYNET_LIE:
        lie(slot);
        break;
    default:
        say("answered at once ", slot->arguments[1]);
        answer(slot);
        break;
    }
}

void notified(microkit_channel ch)
{
    NetSlot *slot;

    if (ch == TIMER && !served) {
        served = true;
        region()->head.version = NET_REGION_VERSION;
        THREAD_MEMORY_RELEASE();
        region()->head.magic = NET_REGION_MAGIC;
        microkit_dbg_puts("served from now on\n");
    } else if (ch == TIMER && dying) {
        die();
    } else if (ch == TIMER) {
        answer_kept();
    }
    while (served && (slot = oldest(false)) != NULL) {
        take(slot);
    }
    microkit_notify(KERNEL);
}
