/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A toy file system's server, for the kernel's end of the request ring
 * (ADR-178). It offers C: with a region of its own, and offers it again with
 * a spare one, which the kernel turns down. It answers attribute requests
 * from a table, in the order they were asked: the root is a directory,
 * \ALIVE.TXT a file, any other name not found. A request for \DIE ends it
 * with the request unanswered, as a server that crashes would. Requests for
 * names under \HELD wait until every slot of the ring has been asked at
 * once, so whoever asks while they wait has to wait for a slot. \HOLD.INI
 * opens, and a read of it is never answered: \HOLDING is a file while one
 * waits, and the close of that open is said. Any directory can be made: it
 * says the moment that request carries, and how many before it carried none.
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/component_abi.h"
#include "forever95/fs_server.h"
#include "microkit.h"
#include "test_print.h"

/* Channels the start list leaves unused, which become the server's to the kernel. */
#define KERNEL 5
#define KERNEL_SPARE 6

#define ATTRIBUTE_DIRECTORY 0x10U
#define ATTRIBUTE_ARCHIVE 0x20U
#define ERROR_FILE_NOT_FOUND 2U
#define ERROR_INVALID_FUNCTION 1U

/* The server's name for its one open, \HOLD.INI's. */
#define HOLD_OPEN 7U

#define KERNEL32_FIRST_SYSCALL 0x0000U

/* Where the start list maps the regions, and their sizes. */
uintptr_t requests_at;
uintptr_t requests_size;
uintptr_t spare_at;

static uint32_t answered;
static uint32_t held_answered;
static uint32_t last_sequence;
static uint32_t out_of_order;
static uint32_t undated;
static bool ring_was_full;
static bool holding;

static FsRegion *requests(void)
{
    return (FsRegion *) requests_at;
}

static void say(const char *what, uint32_t value)
{
    microkit_dbg_puts(what);
    test_print_number(value);
    microkit_dbg_puts("\n");
}

static void lay_out(FsRegion *region)
{
    region->magic = FS_REGION_MAGIC;
    region->version = FS_REGION_VERSION;
    region->slots = FS_SLOTS;
}

void init(void)
{
    lay_out(requests());
    lay_out((FsRegion *) spare_at);
    say("room ", (uint32_t) (requests_size >= sizeof(FsRegion)));
    say("offered ", forever95_offer_drive('C', requests(), KERNEL));
    say("again ", forever95_offer_drive('c', (FsRegion *) spare_at, KERNEL_SPARE));
}

static bool held(const FsSlot *slot)
{
    return strncmp(slot->name, "\\HELD", 5) == 0;
}

/* A read of \HOLD.INI's open, which waits for good. */
static bool holds(const FsSlot *slot)
{
    return slot->op == FS_OP_READ && slot->arguments[0] == HOLD_OPEN;
}

static bool waits(const FsSlot *slot)
{
    return (held(slot) && !ring_was_full) || holds(slot);
}

/* A refused call ends a component without a word from it, as a crash would. */
static void die(void)
{
    unsigned int id = KERNEL32_FIRST_SYSCALL;

    microkit_dbg_puts("dying with a request unanswered\n");
    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory");
    microkit_dbg_puts("still here\n");
}

static bool carries_moment(const FsSlot *slot)
{
    return slot->dos_date != 0 || slot->dos_time != 0 || slot->hundredths != 0;
}

/* A directory made is dated: the moment's date, and its time without the seconds, which go on. */
static void say_moment(const FsSlot *slot)
{
    say("date ", slot->dos_date);
    say("hour_minute ", (uint32_t) slot->dos_time >> 5);
    say("hundredths_fit ", (uint32_t) (slot->hundredths < 200U));
    say("asked before it without a moment ", undated);
}

static void answer(FsSlot *slot)
{
    undated += carries_moment(slot) ? 0U : 1U;
    slot->error = 0;
    if (slot->op == FS_OP_OPEN && strcmp(slot->name, "\\HOLD.INI") == 0) {
        slot->results[0] = HOLD_OPEN;
        slot->results[1] = 1;
        slot->results[2] = 10;
    } else if (slot->op == FS_OP_CLOSE && slot->arguments[0] == HOLD_OPEN) {
        say("closed ", HOLD_OPEN);
    } else if (slot->op == FS_OP_MAKE_DIRECTORY) {
        say_moment(slot);
    } else if (slot->op != FS_OP_ATTRIBUTES) {
        slot->error = ERROR_INVALID_FUNCTION;
    } else if (strcmp(slot->name, "\\HOLDING") == 0) {
        slot->results[0] = ATTRIBUTE_ARCHIVE;
        slot->error = holding ? 0 : ERROR_FILE_NOT_FOUND;
    } else if (strcmp(slot->name, "\\") == 0) {
        slot->results[0] = ATTRIBUTE_DIRECTORY;
    } else if (strcmp(slot->name, "\\ALIVE.TXT") == 0 || held(slot)) {
        slot->results[0] = ATTRIBUTE_ARCHIVE;
    } else if (strcmp(slot->name, "\\DIE") == 0) {
        die();
    } else {
        slot->error = ERROR_FILE_NOT_FOUND;
    }

    if (slot->sequence <= last_sequence) {
        out_of_order++;
    }
    last_sequence = slot->sequence;
    answered++;
    held_answered += held(slot) ? 1U : 0U;
    slot->state = FS_SLOT_ANSWERED;
}

/* The asked slot with the lowest sequence number that may be answered now, or NULL. */
static FsSlot *next_asked(void)
{
    FsSlot *next = NULL;

    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        FsSlot *slot = &requests()->slot[i];

        if (slot->state != FS_SLOT_ASKED || waits(slot)) {
            continue;
        }
        if (next == NULL || slot->sequence < next->sequence) {
            next = slot;
        }
    }

    return next;
}

static void serve(void)
{
    uint32_t asked = 0;
    FsSlot *slot;

    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        asked += requests()->slot[i].state == FS_SLOT_ASKED ? 1U : 0U;
        if (requests()->slot[i].state == FS_SLOT_ASKED && holds(&requests()->slot[i]) && !holding) {
            holding = true;
            say("holding a read, with a moment ", (uint32_t) carries_moment(&requests()->slot[i]));
        }
    }

    if (asked == FS_SLOTS && !ring_was_full) {
        ring_was_full = true;
        say("full ", asked);
    }
    while ((slot = next_asked()) != NULL) {
        answer(slot);
    }
    microkit_notify(KERNEL);
}

void notified(microkit_channel ch)
{
    if (ch != KERNEL) {
        say("notified on another channel ", ch);
        return;
    }
    serve();
    say("answered ", answered);
    if (held_answered != 0) {
        say("held answered ", held_answered);
        held_answered = 0;
    }
    if (out_of_order != 0) {
        say("out of order ", out_of_order);
    }
}
