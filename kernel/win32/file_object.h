/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FILE_OBJECT_H_
#define _FILE_OBJECT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * An open file (ADR-179): one CreateFileA's open on a drive a server offers,
 * named by every handle that duplication and inheritance made from its
 * first, which all share its position. Its last handle closed tells the
 * server so (volume_tell), wherever that happens.
 */

/* The files open at once, machine-wide: a server's 256 opens on each of two drives. */
#define FILE_OBJECTS_MAX 512U

typedef struct FileObject
{
    bool in_use;
    uint32_t references;
    /* The drive's letter, and the server's name for this open. */
    uint32_t drive;
    uint32_t open;
    /* The drive's epoch when the open was asked for: a later one closed it (ADR-183). */
    uint32_t epoch;
    /* Where the next read or write starts. */
    uint32_t position;
    bool readable;
    bool writable;
    /* Opened with FILE_FLAG_NO_BUFFERING: writes go whole sectors at a time. */
    bool unbuffered;
    /* A search FindFirstFileA started: open is the server's search, closed as one. */
    bool search;
    /*
     * A device a name opens on any drive, with no server (device_names.h's
     * device_name_t), or FILE_DEVICE_NONE for a file. NUL and the others read
     * nothing and take every byte written (PROVISIONAL past NUL's).
     */
    uint32_t device;
} FileObject;

/* A file on a served drive: DeviceNameNone. */
#define FILE_DEVICE_NONE 0U

/**
 * @brief An open the server granted, with one reference: its first handle's
 *
 * @param epoch The drive's epoch read before the open was asked for
 * @return NULL when FILE_OBJECTS_MAX are open
 */
FileObject *file_object_create(uint32_t drive, uint32_t open, uint32_t epoch, bool readable,
                               bool writable);

/**
 * @brief A search the server started, with one reference: its handle's
 *
 * @param epoch The drive's epoch read before the search was asked for
 * @return NULL when FILE_OBJECTS_MAX are open
 */
FileObject *file_object_create_search(uint32_t drive, uint32_t search, uint32_t epoch);

/**
 * @brief A device opened, with one reference: its first handle's
 *
 * @return NULL when FILE_OBJECTS_MAX are open
 */
FileObject *file_object_create_device(uint32_t device, bool readable, bool writable);

/**
 * @brief Whether the server still has the open: a device, or one from the drive's epoch
 */
bool file_object_current(const FileObject *file);

/**
 * @brief One more handle names the file
 */
void file_object_hold(FileObject *file);

/**
 * @brief A handle naming the file is gone; the last tells the server to close it
 */
void file_object_release(FileObject *file);

/**
 * @brief A handle naming an open file is closed, and gives its reference back
 *
 * Windows 95 dates the file's access at every handle's close, a duplicate's
 * too, the open lasting (Q76STAMP access, dup_first and dupread_copy): while
 * another reference names the open, the server is told to date it alone.
 * Mappings, a program's file and a load set give theirs back with
 * file_object_release, dating nothing.
 */
void file_object_handle_closed(FileObject *file);

/**
 * @brief How many files are open
 */
uint32_t file_objects_live(void);

/**
 * @brief Whether any file or search of a drive is open, whichever program holds it
 *
 * @param letter 'A' to 'Z'
 */
bool file_objects_on(uint32_t letter);

#ifdef __cplusplus
}
#endif

#endif /* _FILE_OBJECT_H_ */
