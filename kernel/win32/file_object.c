/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "file_object.h"

#include "libk.h"
#include "volume.h"

static FileObject file_objects[FILE_OBJECTS_MAX];

FileObject *file_object_create(uint32_t drive, uint32_t open, bool readable, bool writable)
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
        file->readable = readable;
        file->writable = writable;

        return file;
    }

    return NULL;
}

FileObject *file_object_create_search(uint32_t drive, uint32_t search)
{
    FileObject *file = file_object_create(drive, search, false, false);

    if (file != NULL) {
        file->search = true;
    }

    return file;
}

FileObject *file_object_create_device(uint32_t device, bool readable, bool writable)
{
    FileObject *file = file_object_create(0, 0, readable, writable);

    if (file != NULL) {
        file->device = device;
    }

    return file;
}

void file_object_hold(FileObject *file)
{
    file->references++;
}

/*
 * A server that has ended has nothing open to close, and a told request
 * that finds no room is lost with it (PROVISIONAL: the queue holds one for
 * every file object, so only a server that has ended refuses one).
 */
void file_object_release(FileObject *file)
{
    if (--file->references != 0) {
        return;
    }
    if (file->device == FILE_DEVICE_NONE) {
        volume_tell(file->drive, file->search ? FS_OP_FIND_CLOSE : FS_OP_CLOSE, file->open);
    }
    file->in_use = false;
}

uint32_t file_objects_live(void)
{
    uint32_t live = 0;

    for (uint32_t i = 0; i < FILE_OBJECTS_MAX; i++) {
        live += file_objects[i].in_use ? 1U : 0U;
    }

    return live;
}
