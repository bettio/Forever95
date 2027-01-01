/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "recycle.h"

#include "libk.h"

const char recycle_desktop_ini[RECYCLE_DESKTOP_INI_SIZE + 1] =
    "[.ShellClassInfo]\r\nCLSID={645FF040-5081-101B-9F08-00AA002F954E}\r\n";

/* The header: 0, the record count, the next index, the record's size, the sizes' sum. */
#define HEADER_COUNT 4U
#define HEADER_NEXT 8U
#define HEADER_RECORD 12U
#define HEADER_SIZES 16U

#define RECORD_INDEX 260U
#define RECORD_DRIVE 264U
#define RECORD_TIME 268U
#define RECORD_SIZE 276U

static uint32_t get(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8) | ((uint32_t) at[2] << 16) |
           ((uint32_t) at[3] << 24);
}

static void put(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
    at[2] = (uint8_t) (value >> 16);
    at[3] = (uint8_t) (value >> 24);
}

void recycle_header_init(uint8_t *info)
{
    memset(info, 0, RECYCLE_HEADER_SIZE);
    put(info + HEADER_RECORD, RECYCLE_RECORD_SIZE);
}

bool recycle_header_read(const uint8_t *info, uint32_t size, RecycleHeader *out)
{
    if (size < RECYCLE_HEADER_SIZE || get(info + HEADER_RECORD) != RECYCLE_RECORD_SIZE ||
        (size - RECYCLE_HEADER_SIZE) % RECYCLE_RECORD_SIZE != 0) {
        return false;
    }
    out->count = recycle_count(size);
    out->next = get(info + HEADER_NEXT);
    out->sizes = get(info + HEADER_SIZES);

    return true;
}

uint32_t recycle_count(uint32_t size)
{
    return size < RECYCLE_HEADER_SIZE ? 0 : (size - RECYCLE_HEADER_SIZE) / RECYCLE_RECORD_SIZE;
}

uint32_t recycle_whole(uint32_t size)
{
    return size < RECYCLE_HEADER_SIZE ? size
                                      : size - (size - RECYCLE_HEADER_SIZE) % RECYCLE_RECORD_SIZE;
}

bool recycle_takes_more(uint32_t size, uint32_t grown, uint32_t cluster)
{
    return cluster == 0 || (grown + cluster - 1) / cluster > (size + cluster - 1) / cluster;
}

void recycle_pass_over(uint8_t *info)
{
    put(info + HEADER_NEXT, get(info + HEADER_NEXT) + 1);
}

uint32_t recycle_add(uint8_t *info, uint32_t size, uint32_t capacity, RecycleRecord *record)
{
    RecycleHeader header;

    if (!recycle_header_read(info, size, &header) || size + RECYCLE_RECORD_SIZE > capacity) {
        return 0;
    }

    uint8_t *at = info + size;

    record->index = header.next;
    memset(at, 0, RECYCLE_RECORD_SIZE);
    size_t length = strlen(record->path);

    memcpy(at, record->path, length < RECYCLE_PATH_SIZE ? length : RECYCLE_PATH_SIZE - 1);
    put(at + RECORD_INDEX, record->index);
    put(at + RECORD_DRIVE, record->drive);
    put(at + RECORD_TIME, record->time_low);
    put(at + RECORD_TIME + 4, record->time_high);
    put(at + RECORD_SIZE, record->size);
    put(info + HEADER_COUNT, header.count + 1);
    put(info + HEADER_NEXT, header.next + 1);
    put(info + HEADER_SIZES, header.sizes + record->size);

    return size + RECYCLE_RECORD_SIZE;
}

bool recycle_record(const uint8_t *info, uint32_t size, uint32_t position, RecycleRecord *out)
{
    uint32_t offset = RECYCLE_HEADER_SIZE + position * RECYCLE_RECORD_SIZE;

    if (offset + RECYCLE_RECORD_SIZE > size) {
        return false;
    }

    const uint8_t *at = info + offset;

    memcpy(out->path, at, RECYCLE_PATH_SIZE);
    out->path[RECYCLE_PATH_SIZE - 1] = '\0';
    out->index = get(at + RECORD_INDEX);
    out->drive = get(at + RECORD_DRIVE);
    out->time_low = get(at + RECORD_TIME);
    out->time_high = get(at + RECORD_TIME + 4);
    out->size = get(at + RECORD_SIZE);

    return true;
}

uint32_t recycle_remove(uint8_t *info, uint32_t size, uint32_t position)
{
    RecycleHeader header;
    RecycleRecord gone;
    uint32_t offset = RECYCLE_HEADER_SIZE + position * RECYCLE_RECORD_SIZE;

    if (!recycle_header_read(info, size, &header) || !recycle_record(info, size, position, &gone)) {
        return size;
    }
    memmove(info + offset, info + offset + RECYCLE_RECORD_SIZE,
            size - offset - RECYCLE_RECORD_SIZE);
    put(info + HEADER_COUNT, header.count != 0 ? header.count - 1 : 0);
    put(info + HEADER_SIZES, header.sizes - gone.size);

    return size - RECYCLE_RECORD_SIZE;
}

void recycle_file_name(char drive_letter, uint32_t index, const char *original, char *out)
{
    const char *extension = NULL;
    char digits[12];
    uint32_t count = 0;
    size_t at = 0;

    for (const char *letter = original; *letter != '\0'; letter++) {
        if (*letter == '.') {
            extension = letter + 1;
        } else if (*letter == '\\') {
            extension = NULL;
        }
    }

    out[at++] = 'D';
    out[at++] =
        (drive_letter >= 'a' && drive_letter <= 'z') ? (char) (drive_letter - 32) : drive_letter;
    do {
        digits[count++] = (char) ('0' + index % 10);
        index /= 10;
    } while (index != 0);
    while (count != 0) {
        out[at++] = digits[--count];
    }
    if (extension != NULL && *extension != '\0') {
        out[at++] = '.';
        for (; *extension != '\0' && at < 15; extension++) {
            char letter = *extension;

            out[at++] = (letter >= 'a' && letter <= 'z') ? (char) (letter - 32) : letter;
        }
    }
    out[at] = '\0';
}

uint32_t recycle_rounded_size(uint32_t bytes, uint32_t cluster)
{
    if (cluster == 0) {
        return bytes;
    }

    uint32_t clusters = bytes / cluster + (bytes % cluster != 0 ? 1U : 0U);

    return (clusters == 0 ? 1U : clusters) * cluster;
}
