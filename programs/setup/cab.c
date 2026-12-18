/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "cab.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* The header's fields, by offset (CFHEADER). */
#define HEADER_CABINET_SIZE 8
#define HEADER_FILES_AT 16
#define HEADER_VERSION_MINOR 24
#define HEADER_VERSION_MAJOR 25
#define HEADER_FOLDERS 26
#define HEADER_FILES 28
#define HEADER_FLAGS 30
#define HEADER_SET_ID 32
#define HEADER_INDEX 34
#define HEADER_SIZE 36
#define HEADER_RESERVE_SIZES 4

#define FLAG_PREVIOUS 0x0001U
#define FLAG_NEXT 0x0002U
#define FLAG_RESERVE 0x0004U

#define VERSION_MAJOR 1
#define VERSION_MINOR 3

/* A folder's fields (CFFOLDER), a file's (CFFILE) and a data block's (CFDATA). */
#define FOLDER_BLOCKS_AT 0
#define FOLDER_BLOCKS 4
#define FOLDER_COMPRESSION 6
#define FOLDER_SIZE 8
#define FILE_SIZE_FIELD 0
#define FILE_OFFSET 4
#define FILE_FOLDER 8
#define FILE_DATE 10
#define FILE_TIME 12
#define FILE_ATTRIBUTES 14
#define FILE_NAME 16
#define BLOCK_COMPRESSED 4
#define BLOCK_UNCOMPRESSED 6
#define BLOCK_HEADER 8

#define COMPRESSION_KIND 0x000FU
#define QUANTUM_WINDOW_SHIFT 8
#define QUANTUM_WINDOW_BITS 0x1FU

static uint32_t read_u16(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8);
}

static uint32_t read_u32(const uint8_t *at)
{
    return read_u16(at) | (read_u16(at + 2) << 16);
}

/* A terminated string inside the cabinet, copied; false when it runs off its end or its room. */
static bool read_name(const CabCabinet *cabinet, uint32_t *at, char *out)
{
    uint32_t length = 0;

    while (*at < cabinet->size && cabinet->data[*at] != 0) {
        if (length + 1 == CAB_NAME_SIZE) {
            return false;
        }
        out[length++] = (char) cabinet->data[(*at)++];
    }
    out[length] = '\0';
    if (*at == cabinet->size) {
        return false;
    }
    (*at)++;

    return true;
}

/* A cabinet's header, its folders and where its files' list starts; @p whole when all of it is
 * there. */
static cab_result_t open_cabinet(const uint8_t *data, uint32_t size, bool whole, CabCabinet *out)
{
    char disk[CAB_NAME_SIZE];
    uint32_t at = HEADER_SIZE;
    uint32_t flags;

    out->data = data;
    out->size = size;
    out->previous[0] = '\0';
    out->next[0] = '\0';
    if (size < HEADER_SIZE || data[0] != 'M' || data[1] != 'S' || data[2] != 'C' ||
        data[3] != 'F') {
        return CabNotCabinet;
    }
    if (whole && read_u32(data + HEADER_CABINET_SIZE) > size) {
        return CabTruncated;
    }
    if (data[HEADER_VERSION_MAJOR] != VERSION_MAJOR ||
        data[HEADER_VERSION_MINOR] != VERSION_MINOR) {
        return CabBadVersion;
    }
    out->folders_len = read_u16(data + HEADER_FOLDERS);
    out->files_len = read_u16(data + HEADER_FILES);
    out->files_at = read_u32(data + HEADER_FILES_AT);
    out->set_id = read_u16(data + HEADER_SET_ID);
    out->index = read_u16(data + HEADER_INDEX);
    out->folder_reserve = 0;
    out->block_reserve = 0;
    flags = read_u16(data + HEADER_FLAGS);
    if ((flags & FLAG_RESERVE) != 0) {
        if (at + HEADER_RESERVE_SIZES > size) {
            return CabTruncated;
        }
        out->folder_reserve = data[at + 2];
        out->block_reserve = data[at + 3];
        at += HEADER_RESERVE_SIZES + read_u16(data + at);
    }
    if (((flags & FLAG_PREVIOUS) != 0 &&
         (!read_name(out, &at, out->previous) || !read_name(out, &at, disk))) ||
        ((flags & FLAG_NEXT) != 0 &&
         (!read_name(out, &at, out->next) || !read_name(out, &at, disk)))) {
        return CabTruncated;
    }
    out->folders_at = at;
    if (at + out->folders_len * (FOLDER_SIZE + out->folder_reserve) > size ||
        out->files_at > size) {
        return CabTruncated;
    }

    return CabOk;
}

cab_result_t cab_open(const uint8_t *data, uint32_t size, CabCabinet *out)
{
    return open_cabinet(data, size, true, out);
}

cab_result_t cab_open_header(const uint8_t *data, uint32_t size, CabCabinet *out)
{
    return open_cabinet(data, size, false, out);
}

cab_result_t cab_folder(const CabCabinet *cabinet, uint32_t index, CabFolder *out)
{
    if (index >= cabinet->folders_len) {
        return CabBadFolder;
    }

    const uint8_t *entry =
        cabinet->data + cabinet->folders_at + index * (FOLDER_SIZE + cabinet->folder_reserve);

    out->blocks_at = read_u32(entry + FOLDER_BLOCKS_AT);
    out->blocks_len = read_u16(entry + FOLDER_BLOCKS);
    out->compression = read_u16(entry + FOLDER_COMPRESSION);
    if (out->blocks_at > cabinet->size) {
        return CabBadFolder;
    }

    return CabOk;
}

cab_result_t cab_file(const CabCabinet *cabinet, uint32_t *cursor, CabFile *out)
{
    uint32_t at = *cursor == 0 ? cabinet->files_at : *cursor;

    if (at + FILE_NAME > cabinet->size) {
        return CabBadFile;
    }

    const uint8_t *entry = cabinet->data + at;

    out->size = read_u32(entry + FILE_SIZE_FIELD);
    out->offset = read_u32(entry + FILE_OFFSET);
    out->folder = read_u16(entry + FILE_FOLDER);
    out->date = read_u16(entry + FILE_DATE);
    out->time = read_u16(entry + FILE_TIME);
    out->attributes = read_u16(entry + FILE_ATTRIBUTES);
    at += FILE_NAME;
    if (!read_name(cabinet, &at, out->name)) {
        return CabBadFile;
    }
    *cursor = at;

    return CabOk;
}

cab_result_t cab_block(const CabCabinet *cabinet, const CabFolder *folder, uint32_t index,
                       CabBlock *out)
{
    uint32_t at = folder->blocks_at;

    if (index >= folder->blocks_len) {
        return CabBadBlock;
    }
    for (uint32_t i = 0;; i++) {
        if (at + BLOCK_HEADER + cabinet->block_reserve > cabinet->size) {
            return CabBadBlock;
        }

        uint32_t compressed = read_u16(cabinet->data + at + BLOCK_COMPRESSED);
        uint32_t bytes_at = at + BLOCK_HEADER + cabinet->block_reserve;

        if (bytes_at + compressed > cabinet->size) {
            return CabBadBlock;
        }
        if (i == index) {
            out->bytes = cabinet->data + bytes_at;
            out->size = compressed;
            out->uncompressed = read_u16(cabinet->data + at + BLOCK_UNCOMPRESSED);
            return out->uncompressed <= CAB_BLOCK_SIZE ? CabOk : CabBadBlock;
        }
        at = bytes_at + compressed;
    }
}

uint32_t cab_window_size(uint32_t compression)
{
    if ((compression & COMPRESSION_KIND) != CAB_COMPRESSION_QUANTUM) {
        return 0;
    }

    return 1U << ((compression >> QUANTUM_WINDOW_SHIFT) & QUANTUM_WINDOW_BITS);
}

cab_result_t cab_decoder_start(CabDecoder *decoder, uint32_t compression, uint8_t *window,
                               uint32_t window_size)
{
    decoder->kind = compression & COMPRESSION_KIND;
    switch (decoder->kind) {
    case CAB_COMPRESSION_NONE:
        return CabOk;
    case CAB_COMPRESSION_MSZIP:
        cab_inflate_start(&decoder->inflate);
        return CabOk;
    case CAB_COMPRESSION_QUANTUM:
        return cab_quantum_start(&decoder->quantum,
                                 (compression >> QUANTUM_WINDOW_SHIFT) & QUANTUM_WINDOW_BITS,
                                 window, window_size) == CabQuantumOk
                   ? CabOk
                   : CabUnknownCompression;
    default:
        return CabUnknownCompression;
    }
}

cab_result_t cab_decoder_block(CabDecoder *decoder, const uint8_t *in, uint32_t in_size,
                               uint8_t *out, uint32_t out_size)
{
    switch (decoder->kind) {
    case CAB_COMPRESSION_NONE:
        if (in_size != out_size) {
            return CabCorrupt;
        }
        for (uint32_t i = 0; i < out_size; i++) {
            out[i] = in[i];
        }
        return CabOk;
    case CAB_COMPRESSION_MSZIP:
        return cab_inflate_block(&decoder->inflate, in, in_size, out, out_size) == CabInflateOk
                   ? CabOk
                   : CabCorrupt;
    case CAB_COMPRESSION_QUANTUM:
        return cab_quantum_block(&decoder->quantum, in, in_size, out, out_size) == CabQuantumOk
                   ? CabOk
                   : CabCorrupt;
    default:
        return CabUnknownCompression;
    }
}

cab_result_t cab_stream_start(CabStream *stream, const CabCabinet *cabinet, uint32_t folder,
                              CabDecoder *decoder, uint8_t *window, uint32_t window_size)
{
    cab_result_t result = cab_folder(cabinet, folder, &stream->folder);

    if (result != CabOk) {
        return result;
    }
    stream->cabinet = *cabinet;
    stream->folder_index = folder;
    stream->block = 0;
    stream->decoder = decoder;

    return cab_decoder_start(decoder, stream->folder.compression, window, window_size);
}

/*
 * A cabinet's last folder goes on into the next cabinet when a file of it
 * does: its entry is marked so, and the next cabinet's first folder is the
 * rest of the stream.
 */
static bool goes_on(const CabStream *stream)
{
    const CabCabinet *cabinet = &stream->cabinet;
    uint32_t cursor = 0;
    CabFile file;

    if (cabinet->next[0] == '\0' || stream->folder_index + 1 != cabinet->folders_len) {
        return false;
    }
    for (uint32_t i = 0; i < cabinet->files_len; i++) {
        if (cab_file(cabinet, &cursor, &file) != CabOk) {
            return false;
        }
        if (file.folder == CAB_FOLDER_TO_NEXT || file.folder == CAB_FOLDER_BOTH) {
            return true;
        }
    }

    return false;
}

/* The next cabinet's first folder, the rest of this stream; its blocks from the first. */
static cab_result_t follow(CabStream *stream, cab_open_next_t next, void *context)
{
    CabCabinet following;

    if (next == NULL || !next(context, stream->cabinet.next, &following)) {
        return CabTruncated;
    }
    stream->cabinet = following;
    stream->folder_index = 0;
    stream->block = 0;

    return cab_folder(&stream->cabinet, 0, &stream->folder);
}

cab_result_t cab_stream_next(CabStream *stream, cab_open_next_t next, void *context, uint8_t *out,
                             uint32_t *made)
{
    CabBlock block;
    cab_result_t result;

    *made = 0;
    if (stream->block == stream->folder.blocks_len) {
        if (!goes_on(stream)) {
            return CabOk;
        }
        result = follow(stream, next, context);
        if (result != CabOk) {
            return result;
        }
    }
    result = cab_block(&stream->cabinet, &stream->folder, stream->block++, &block);
    if (result != CabOk) {
        return result;
    }
    if (block.uncompressed == 0) {
        /* Cut here: its first part, then the next cabinet's first block, its rest. */
        uint32_t first = block.size;

        if (first > CAB_BLOCK_INPUT_MAX) {
            return CabBadBlock;
        }
        for (uint32_t i = 0; i < first; i++) {
            stream->joined[i] = block.bytes[i];
        }
        result = follow(stream, next, context);
        if (result != CabOk) {
            return result;
        }
        result = cab_block(&stream->cabinet, &stream->folder, stream->block++, &block);
        if (result != CabOk) {
            return result;
        }
        if (first + block.size > CAB_BLOCK_INPUT_MAX) {
            return CabBadBlock;
        }
        for (uint32_t i = 0; i < block.size; i++) {
            stream->joined[first + i] = block.bytes[i];
        }
        block.bytes = stream->joined;
        block.size += first;
    }
    result = cab_decoder_block(stream->decoder, block.bytes, block.size, out, block.uncompressed);
    if (result == CabOk) {
        *made = block.uncompressed;
    }

    return result;
}
