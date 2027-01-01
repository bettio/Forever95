/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RECYCLE_H_
#define _RECYCLE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * The Recycle Bin's store, laid out as Windows 95 lays it out in each drive's
 * RECYCLED folder (ADR-225; run 9's Q85SHL2, run 11's Q98SHL3 and SHOTSB5):
 * INFO, a 20-byte header and a 280-byte record for each file in the bin, the
 * files themselves renamed D<drive><n>.<extension>, and desktop.ini.
 */

#define RECYCLE_HEADER_SIZE 20U
#define RECYCLE_RECORD_SIZE 280U
#define RECYCLE_PATH_SIZE 260U

/* desktop.ini's 65 bytes, which name the folder's class (85:158-160). */
#define RECYCLE_DESKTOP_INI_SIZE 65U
extern const char recycle_desktop_ini[RECYCLE_DESKTOP_INI_SIZE + 1];

/* RECYCLED's attributes, and desktop.ini's and INFO's: hidden and system, and hidden and archive.
 */
#define RECYCLE_FOLDER_ATTRIBUTES 0x16U
#define RECYCLE_FILE_ATTRIBUTES 0x22U

typedef struct
{
    /* The file's full path as it was. */
    char path[RECYCLE_PATH_SIZE];
    /* Its n in D<drive><n>, its drive (A: 0), when it was deleted, and its size in the bin's count.
     */
    uint32_t index;
    uint32_t drive;
    uint32_t time_low;
    uint32_t time_high;
    uint32_t size;
} RecycleRecord;

typedef struct
{
    uint32_t count;
    uint32_t next;
    uint32_t sizes;
} RecycleHeader;

/**
 * @brief A new INFO's header: no records, the next file 0
 */
void recycle_header_init(uint8_t *info);

/**
 * @brief Read INFO's header
 *
 * How many records it has is told by its size: a call that was stopped may have
 * written one more, or one less, than its header says.
 *
 * @return false when the bytes are not an INFO this layout knows
 */
bool recycle_header_read(const uint8_t *info, uint32_t size, RecycleHeader *out);

/**
 * @brief How many records an INFO of a size has, one written in part not counted
 */
uint32_t recycle_count(uint32_t size);

/**
 * @brief INFO's size without a record at its end that was written in part
 */
uint32_t recycle_whole(uint32_t size);

/**
 * @brief Whether INFO takes a cluster more as it grows; true for a cluster of 0,
 *        which nobody could tell
 */
bool recycle_takes_more(uint32_t size, uint32_t grown, uint32_t cluster);

/**
 * @brief The next file gets the number after the one it was to have
 */
void recycle_pass_over(uint8_t *info);

/**
 * @brief Add a record at INFO's end, taking the next index and counting it
 *
 * @param record Its index is set from the header
 * @return INFO's new size, or 0 when capacity cannot hold it
 */
uint32_t recycle_add(uint8_t *info, uint32_t size, uint32_t capacity, RecycleRecord *record);

/**
 * @brief Read the record at a position
 */
bool recycle_record(const uint8_t *info, uint32_t size, uint32_t position, RecycleRecord *out);

/**
 * @brief Take a record out, the rest closing up; the next index is kept
 *
 * @return INFO's new size, or size when there is no such record
 */
uint32_t recycle_remove(uint8_t *info, uint32_t size, uint32_t position);

/**
 * @brief A file's name in the bin: "DC5", "DC0.TXT", "DC6.ABCD" (SHOTSB5)
 *
 * @param out 16 bytes
 */
void recycle_file_name(char drive_letter, uint32_t index, const char *original, char *out);

/**
 * @brief A size as the bin counts it: rounded up to the cluster, one cluster at least
 */
uint32_t recycle_rounded_size(uint32_t bytes, uint32_t cluster);

#ifdef __cplusplus
}
#endif

#endif /* _RECYCLE_H_ */
