/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "file_object.h"

#include "libk.h"
#include "volume.h"

static FileObject file_objects[FILE_OBJECTS_MAX];

FileObject *file_object_create(uint32_t drive, uint32_t open, uint32_t epoch, bool readable,
                               bool writable)
{
    for (uint32_t i = 0; i < FILE_OBJECTS_MAX; i++) {
        FileObject *file = &file_objects[i];

        if (file->in_use) {
            continue;
        }
        memset(file, 0, sizeof(*file));
        file->in_use = true;
        file->references = 1;
        file->drive = drive;
        file->open = open;
        file->epoch = epoch;
        file->readable = readable;
        file->writable = writable;

        return file;
    }

    return NULL;
}

FileObject *file_object_create_search(uint32_t drive, uint32_t search, uint32_t epoch)
{
    FileObject *file = file_object_create(drive, search, epoch, false, false);

    if (file != NULL) {
        file->search = true;
    }

    return file;
}

FileObject *file_object_create_device(uint32_t device, bool readable, bool writable)
{
    FileObject *file = file_object_create(0, 0, 0, readable, writable);

    if (file != NULL) {
        file->device = device;
    }

    return file;
}

bool file_object_current(const FileObject *file)
{
    return file->device != FILE_DEVICE_NONE || file->epoch == volume_epoch(file->drive);
}

void file_object_hold(FileObject *file)
{
    file->references++;
}

/*
 * A server that has ended has nothing open to close, and a told request
 * that finds no room is lost with it (PROVISIONAL: the queue holds one for
 * every file object, and room beside them for what a volume's lock tells, so
 * only a server that has ended refuses one). An open an unmount closed, or a
 * server that has ended since, is not told at all: its name may be another
 * open's now (ADR-183).
 */
void file_object_release(FileObject *file)
{
    if (--file->references != 0) {
        return;
    }
    if (file->device == FILE_DEVICE_NONE && file_object_current(file)) {
        volume_tell(file->drive, file->search ? FS_OP_FIND_CLOSE : FS_OP_CLOSE, file->open);
    }
    file->in_use = false;
}

void file_object_handle_closed(FileObject *file)
{
    if (file->references > 1 && file->device == FILE_DEVICE_NONE && !file->search &&
        file_object_current(file)) {
        volume_tell(file->drive, FS_OP_ACCESSED, file->open);
    }
    file_object_release(file);
}

bool file_objects_on(uint32_t letter)
{
    for (uint32_t i = 0; i < FILE_OBJECTS_MAX; i++) {
        const FileObject *file = &file_objects[i];

        if (file->in_use && file->device == FILE_DEVICE_NONE && (file->drive & ~0x20U) == letter &&
            file_object_current(file)) {
            return true;
        }
    }

    return false;
}

uint32_t file_objects_live(void)
{
    uint32_t live = 0;

    for (uint32_t i = 0; i < FILE_OBJECTS_MAX; i++) {
        live += file_objects[i].in_use ? 1U : 0U;
    }

    return live;
}
