/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The FAT server (ADR-178, ADR-181): FatFs over the RAM disk's blocks,
 * answering the kernel's requests for C:. It mounts the volume in init()
 * and offers C: only once the volume is mounted; a disk it cannot mount it
 * says so on its debug line, and C: stays without a server.
 *
 * Every Win32 error is produced here, by the request that meets it, from
 * what FatFs said and what the request was: FatFs's results are not Win32's,
 * and the same result means different errors to different calls.
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "ff.h"

#include "fat.h"
#include "files.h"
#include "forever95/block.h"
#include "forever95/fs_server.h"
#include "microkit.h"
#include "names.h"
#include "win32_errors.h"

/* Where the start list maps the region C: is offered with, and its size. */
uintptr_t requests_at;
uintptr_t requests_size;

static FATFS volume;
/* The moment of the request being answered, which FatFs stamps every change with. */
static DWORD request_stamp;
static char path[NAMES_UTF8_SIZE];

static FsRegion *requests(void)
{
    return (FsRegion *) requests_at;
}

DWORD get_fattime(void)
{
    return request_stamp;
}

/* A line of the debug output with a number in it. */
static void say(const char *before, uint32_t value, const char *after)
{
    char digits[11];
    uint32_t length = 0;

    do {
        digits[length++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);

    microkit_dbg_puts(before);
    while (length != 0) {
        microkit_dbg_putc(digits[--length]);
    }
    microkit_dbg_puts(after);
}

void init(void)
{
    FsRegion *region = requests();

    if (requests_size < sizeof(FsRegion)) {
        microkit_dbg_puts("C: has no room for its requests\n");
        return;
    }
    region->magic = FS_REGION_MAGIC;
    region->version = FS_REGION_VERSION;
    region->slots = FS_SLOTS;

    FRESULT mounted = f_mount(&volume, "", 1);

    if (mounted != FR_OK) {
        say("C: cannot be mounted: FatFs says ", mounted, "\n");
        return;
    }
    if (forever95_offer_drive('C', region, FAT_KERNEL_CHANNEL) != 1) {
        microkit_dbg_puts("C: has a server already\n");
        return;
    }
    say("C: mounted, ", volume.csize, " sectors a cluster\n");
}

/* PROVISIONAL past 2 and 3. */
uint32_t fat_name_error(FRESULT result)
{
    switch (result) {
    case FR_NO_FILE:
        return ERROR_FILE_NOT_FOUND;
    case FR_NO_PATH:
        return ERROR_PATH_NOT_FOUND;
    case FR_INVALID_NAME:
        return ERROR_INVALID_NAME;
    default:
        return ERROR_GEN_FAILURE;
    }
}

/* The name a request carries, as FatFs takes it; false when it cannot be one. */
static bool take_name(FsSlot *slot)
{
    slot->name[FS_NAME_SIZE - 1] = '\0';

    return names_to_utf8(slot->name, path, sizeof(path));
}

static bool is_root(const char *name)
{
    return name[0] == '\\' && name[1] == '\0';
}

/* FatFs keeps no entry for the root, so its attributes are a directory's and nothing else. */
static void answer_attributes(FsSlot *slot)
{
    FILINFO info;

    if (!take_name(slot)) {
        slot->error = ERROR_INVALID_NAME;
        return;
    }
    if (is_root(slot->name)) {
        slot->results[0] = AM_DIR;
        return;
    }

    FRESULT result = f_stat(path, &info);

    if (result != FR_OK) {
        slot->error = fat_name_error(result);
        return;
    }
    slot->results[0] = info.fattrib;
}

/* The volume's own numbers; KERNEL32 decides what a program is told of them. */
static void answer_free_space(FsSlot *slot)
{
    DWORD free_clusters;
    FATFS *mounted;
    FRESULT result = f_getfree("", &free_clusters, &mounted);

    if (result != FR_OK) {
        slot->error = ERROR_GEN_FAILURE;
        return;
    }
    slot->results[0] = mounted->csize;
    slot->results[1] = BLOCK_SECTOR_SIZE;
    slot->results[2] = free_clusters;
    slot->results[3] = mounted->n_fatent - 2;
}

static void answer(FsSlot *slot)
{
    request_stamp = ((DWORD) slot->dos_date << 16) | slot->dos_time;
    slot->error = 0;
    if (slot->op != FS_OP_WRITE) {
        slot->data_length = 0;
    }

    switch (slot->op) {
    case FS_OP_ATTRIBUTES:
        answer_attributes(slot);
        break;
    case FS_OP_FREE_SPACE:
        answer_free_space(slot);
        break;
    case FS_OP_OPEN:
        if (!take_name(slot) || path[0] == '\0') {
            slot->error = ERROR_INVALID_NAME;
        } else if (path[strlen(path) - 1] == '\\') {
            /* Q55FILE dir_slash: a name ending in '\\' names no file. */
            slot->error = ERROR_PATH_NOT_FOUND;
        } else {
            files_open(slot, path);
        }
        break;
    case FS_OP_CLOSE:
        files_close(slot);
        break;
    case FS_OP_READ:
        files_read(slot);
        break;
    case FS_OP_WRITE:
        files_write(slot);
        break;
    case FS_OP_SIZE:
        files_size(slot);
        break;
    case FS_OP_SET_END:
        files_set_end(slot);
        break;
    case FS_OP_FLUSH:
        files_flush(slot);
        break;
    default:
        slot->error = ERROR_INVALID_FUNCTION;
        break;
    }
    slot->state = FS_SLOT_ANSWERED;
}

/* The asked slot with the lowest sequence number, or NULL: requests are answered as asked. */
static FsSlot *next_asked(void)
{
    FsSlot *next = NULL;

    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        FsSlot *slot = &requests()->slot[i];

        if (slot->state == FS_SLOT_ASKED &&
            (next == NULL || (int32_t) (slot->sequence - next->sequence) < 0)) {
            next = slot;
        }
    }

    return next;
}

void notified(microkit_channel ch)
{
    FsSlot *slot;
    bool answered = false;

    if (ch != FAT_KERNEL_CHANNEL) {
        return;
    }
    while ((slot = next_asked()) != NULL) {
        answer(slot);
        answered = true;
    }
    if (answered) {
        microkit_notify(FAT_KERNEL_CHANNEL);
    }
}
