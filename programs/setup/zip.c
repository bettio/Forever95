/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "zip.h"

#define END_SIGNATURE 0x06054B50U
#define CENTRAL_SIGNATURE 0x02014B50U
#define LOCAL_SIGNATURE 0x04034B50U
#define END_SIZE 22U
#define CENTRAL_SIZE 46U
#define LOCAL_SIZE 30U
/* An archive's comment, after its end record, is at most this long. */
#define COMMENT_MOST 0xFFFFU
#define METHOD_STORED 0U
#define METHOD_DEFLATED 8U
#define FLAG_ENCRYPTED 0x0001U
#define CRC_POLYNOMIAL 0xEDB88320U

static uint32_t read_u16(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8);
}

static uint32_t read_u32(const uint8_t *at)
{
    return read_u16(at) | (read_u16(at + 2) << 16);
}

setup_zip_result_t setup_zip_open(SetupZip *zip, const uint8_t *data, uint32_t size)
{
    if (size < END_SIZE) {
        return SetupZipNotZip;
    }
    uint32_t last = size - END_SIZE;
    uint32_t lowest = last > COMMENT_MOST ? last - COMMENT_MOST : 0;

    /* The end record nearest the archive's end whose comment reaches exactly to it. */
    for (uint32_t at = last + 1; at-- > lowest;) {
        const uint8_t *end = data + at;

        if (read_u32(end) != END_SIGNATURE || read_u16(end + 20) != last - at) {
            continue;
        }
        uint32_t length = read_u32(end + 12);
        uint32_t directory = read_u32(end + 16);

        if (directory > at || length > at - directory) {
            return SetupZipNotZip;
        }
        zip->data = data;
        zip->size = size;
        zip->directory = directory;
        zip->directory_end = directory + length;
        zip->entries = read_u16(end + 10);

        return SetupZipOk;
    }

    return SetupZipNotZip;
}

setup_zip_result_t setup_zip_entry(const SetupZip *zip, uint32_t at, SetupZipEntry *entry)
{
    const uint8_t *data = zip->data;

    if (at > zip->directory_end || zip->directory_end - at < CENTRAL_SIZE ||
        read_u32(data + at) != CENTRAL_SIGNATURE) {
        return SetupZipBadEntry;
    }
    const uint8_t *central = data + at;
    uint32_t name_length = read_u16(central + 28);
    uint32_t tail = name_length + read_u16(central + 30) + read_u16(central + 32);
    uint32_t local = read_u32(central + 42);

    if (zip->directory_end - at - CENTRAL_SIZE < tail) {
        return SetupZipBadEntry;
    }
    entry->name = (const char *) central + CENTRAL_SIZE;
    entry->name_length = name_length;
    entry->folder = name_length > 0 && entry->name[name_length - 1] == '/';
    entry->method = read_u16(central + 10);
    entry->dos_time = read_u16(central + 12);
    entry->dos_date = read_u16(central + 14);
    entry->crc = read_u32(central + 16);
    entry->packed = read_u32(central + 20);
    entry->size = read_u32(central + 24);
    entry->next = at + CENTRAL_SIZE + tail;
    entry->at = 0;
    if ((read_u16(central + 8) & FLAG_ENCRYPTED) != 0) {
        return SetupZipMethod;
    }
    /* The local header's name and extra field may differ from the directory's in length. */
    if (local > zip->directory || zip->directory - local < LOCAL_SIZE ||
        read_u32(data + local) != LOCAL_SIGNATURE) {
        return SetupZipBadEntry;
    }
    uint32_t start = local + LOCAL_SIZE + read_u16(data + local + 26) + read_u16(data + local + 28);

    if (start > zip->directory || zip->directory - start < entry->packed) {
        return SetupZipBadEntry;
    }
    entry->at = start;

    return SetupZipOk;
}

setup_zip_result_t setup_zip_extract(const SetupZip *zip, const SetupZipEntry *entry,
                                     CabInflate *inflate, uint8_t *out)
{
    const uint8_t *in = zip->data + entry->at;

    switch (entry->method) {
    case METHOD_STORED:
        if (entry->packed != entry->size) {
            return SetupZipBadEntry;
        }
        for (uint32_t i = 0; i < entry->size; i++) {
            out[i] = in[i];
        }
        break;
    case METHOD_DEFLATED:
        cab_inflate_start(inflate);
        if (cab_inflate_raw(inflate, in, entry->packed, out, entry->size) != CabInflateOk) {
            return SetupZipInflate;
        }
        break;
    default:
        return SetupZipMethod;
    }

    return setup_zip_crc32(out, entry->size) == entry->crc ? SetupZipOk : SetupZipCrc;
}

uint32_t setup_zip_crc32(const uint8_t *data, uint32_t size)
{
    uint32_t crc = 0xFFFFFFFFU;

    for (uint32_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (uint32_t bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ ((crc & 1U) != 0 ? CRC_POLYNOMIAL : 0);
        }
    }

    return ~crc;
}
