/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The server of the restart test (ADR-184): a toy file system's server, as
 * toyfs is, which a client calls. It offers C: and answers attribute
 * requests: the root is a directory and \ALIVE.TXT a file; \SERVED reads as
 * the number of calls it has answered, which the region it shares with the
 * client keeps; \CALL has it notify the client, which then calls it to end
 * it, as a server that crashes while serving would. Any other call it
 * answers with the count.
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/component_abi.h"
#include "forever95/fs_server.h"
#include "microkit.h"
#include "restart.h"
#include "test_print.h"

/* A channel the start list leaves unused, which becomes the server's to the kernel. */
#define KERNEL 5
#define CLIENT 0

#define ATTRIBUTE_DIRECTORY 0x10U
#define ATTRIBUTE_ARCHIVE 0x20U
#define ERROR_FILE_NOT_FOUND 2U
#define ERROR_INVALID_FUNCTION 1U

#define KERNEL32_FIRST_SYSCALL 0x0000U

/* Where the start list maps the regions, and the request region's size. */
uintptr_t requests_at;
uintptr_t requests_size;
uintptr_t shared_at;

static FsRegion *requests(void)
{
    return (FsRegion *) requests_at;
}

static RestartShared *shared(void)
{
    return (RestartShared *) shared_at;
}

void init(void)
{
    FsRegion *region = requests();

    region->magic = FS_REGION_MAGIC;
    region->version = FS_REGION_VERSION;
    region->slots = FS_SLOTS;
    microkit_dbg_puts("offered ");
    test_print_number(forever95_offer_drive('C', region, KERNEL));
    microkit_dbg_puts("\n");
}

/* A refused call ends a component without a word from it, as a crash would. */
static void die(void)
{
    unsigned int id = KERNEL32_FIRST_SYSCALL;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory");
}

static void answer(FsSlot *slot)
{
    slot->error = 0;
    if (slot->op != FS_OP_ATTRIBUTES) {
        slot->error = ERROR_INVALID_FUNCTION;
    } else if (strcmp(slot->name, "\\") == 0) {
        slot->results[0] = ATTRIBUTE_DIRECTORY;
    } else if (strcmp(slot->name, "\\ALIVE.TXT") == 0) {
        slot->results[0] = ATTRIBUTE_ARCHIVE;
    } else if (strcmp(slot->name, "\\SERVED") == 0) {
        slot->results[0] = shared()->served;
    } else if (strcmp(slot->name, "\\CALL") == 0) {
        slot->results[0] = ATTRIBUTE_ARCHIVE;
        microkit_notify(CLIENT);
    } else {
        slot->error = ERROR_FILE_NOT_FOUND;
    }
    slot->state = FS_SLOT_ANSWERED;
}

/* The asked slot with the lowest sequence number, or NULL. */
static FsSlot *next_asked(void)
{
    FsSlot *next = NULL;

    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        FsSlot *slot = &requests()->slot[i];

        if (slot->state == FS_SLOT_ASKED && (next == NULL || slot->sequence < next->sequence)) {
            next = slot;
        }
    }

    return next;
}

void notified(microkit_channel ch)
{
    FsSlot *slot;

    if (ch != KERNEL) {
        return;
    }
    while ((slot = next_asked()) != NULL) {
        answer(slot);
    }
    microkit_notify(KERNEL);
}

microkit_msginfo protected(microkit_channel ch, microkit_msginfo msginfo)
{
    (void) ch;

    if (microkit_msginfo_get_label(msginfo) == RESTART_CALL_END) {
        die();
    }
    shared()->served++;
    microkit_mr_set(0, shared()->served);

    return microkit_msginfo_new(0, 1);
}
