/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A Microsoft cabinet (MSCF), as Windows 95's and Windows 98's CDs keep
 * their files: a header, folders, files and data blocks. A folder is one
 * compressed stream, MSZIP's deflate or Quantum's; a file is a stretch of
 * its folder's uncompressed bytes. A set's cabinets go on from one to the
 * next: a folder's stream, and a file, can start in one cabinet and end in
 * a later one, and a data block itself can be cut between two (ADR-453).
 *
 * The cabinet is read from memory, every field at its offset, so a short
 * or damaged one is refused rather than followed.
 */

#ifndef _CAB_H_
#define _CAB_H_

#include <stdbool.h>
#include <stdint.h>

#include "cab_inflate.h"
#include "cab_quantum.h"

/* A file's name, or another cabinet's, as the header keeps it. */
#define CAB_NAME_SIZE 256
/* A data block's uncompressed bytes: one MSZIP block, one Quantum frame. */
#define CAB_BLOCK_SIZE 32768U
/* A data block's compressed bytes, at most: a block cut between cabinets is joined here first. */
#define CAB_BLOCK_INPUT_MAX (CAB_BLOCK_SIZE + 6144U)

/* A file's folder, when it goes on from the previous cabinet, into the next, or both. */
#define CAB_FOLDER_FROM_PREVIOUS 0xFFFDU
#define CAB_FOLDER_TO_NEXT 0xFFFEU
#define CAB_FOLDER_BOTH 0xFFFFU

#define CAB_COMPRESSION_NONE 0U
#define CAB_COMPRESSION_MSZIP 1U
#define CAB_COMPRESSION_QUANTUM 2U
#define CAB_COMPRESSION_LZX 3U

typedef struct CabCabinet
{
    const uint8_t *data;
    uint32_t size;
    uint32_t folders_at;
    uint32_t folders_len;
    uint32_t files_at;
    uint32_t files_len;
    uint32_t set_id;
    uint32_t index;
    uint32_t folder_reserve;
    uint32_t block_reserve;
    char previous[CAB_NAME_SIZE];
    char next[CAB_NAME_SIZE];
} CabCabinet;

typedef struct CabFolder
{
    uint32_t blocks_at;
    uint32_t blocks_len;
    /* The compression word: its low four bits the kind, Quantum's window above them. */
    uint32_t compression;
} CabFolder;

typedef struct CabFile
{
    char name[CAB_NAME_SIZE];
    uint32_t size;
    uint32_t offset;
    uint32_t folder;
    uint32_t date;
    uint32_t time;
    uint32_t attributes;
} CabFile;

typedef struct CabBlock
{
    const uint8_t *bytes;
    uint32_t size;
    /* 0 for a block cut here, whose rest is the next cabinet's first block. */
    uint32_t uncompressed;
} CabBlock;

typedef enum
{
    CabOk,
    CabNotCabinet,
    CabTruncated,
    CabBadVersion,
    CabBadFolder,
    CabBadFile,
    CabBadBlock,
    CabUnknownCompression,
    CabCorrupt
} cab_result_t;

/* A folder's stream being decompressed, block by block. */
typedef struct CabDecoder
{
    uint32_t kind;
    CabInflate inflate;
    CabQuantum quantum;
} CabDecoder;

/**
 * @brief Open the set's next cabinet, the one @p name gives; false when it
 *        cannot be had
 */
typedef bool (*cab_open_next_t)(void *context, const char *name, CabCabinet *out);

/* A folder's stream followed block by block, from cabinet to cabinet. */
typedef struct CabStream
{
    CabCabinet cabinet;
    CabFolder folder;
    uint32_t folder_index;
    uint32_t block;
    CabDecoder *decoder;
    uint8_t joined[CAB_BLOCK_INPUT_MAX];
} CabStream;

/**
 * @brief Read a cabinet's header
 *
 * @param data The whole cabinet, which must stay where it is while it is read
 */
cab_result_t cab_open(const uint8_t *data, uint32_t size, CabCabinet *out);

/**
 * @brief A cabinet's first bytes, enough of them for its folders and its
 *        files' list: a list of what it holds, read without its data
 *        blocks, which reading one of them refuses as CabTruncated
 */
cab_result_t cab_open_header(const uint8_t *data, uint32_t size, CabCabinet *out);

/**
 * @brief A folder, by its number in this cabinet
 */
cab_result_t cab_folder(const CabCabinet *cabinet, uint32_t index, CabFolder *out);

/**
 * @brief The file at @p cursor, which starts at 0, and the cursor moved past it
 */
cab_result_t cab_file(const CabCabinet *cabinet, uint32_t *cursor, CabFile *out);

/**
 * @brief A folder's data block, by its number in this cabinet
 */
cab_result_t cab_block(const CabCabinet *cabinet, const CabFolder *folder, uint32_t index,
                       CabBlock *out);

/**
 * @brief Start a folder's stream
 *
 * @param window Quantum's window, of @p window_size bytes; at least
 *        cab_window_size(compression) are needed, and none for MSZIP
 */
cab_result_t cab_decoder_start(CabDecoder *decoder, uint32_t compression, uint8_t *window,
                               uint32_t window_size);

/**
 * @brief The window a folder's compression needs: Quantum's is 2 to the
 *        bits its word gives, MSZIP's is the decoder's own
 */
uint32_t cab_window_size(uint32_t compression);

/**
 * @brief Decompress one data block, whole: a cut one joined first
 *
 * @param out Exactly @p out_size bytes, the block's uncompressed size
 */
cab_result_t cab_decoder_block(CabDecoder *decoder, const uint8_t *in, uint32_t in_size,
                               uint8_t *out, uint32_t out_size);

/**
 * @brief Start following a folder of @p cabinet, from its first block here
 */
cab_result_t cab_stream_start(CabStream *stream, const CabCabinet *cabinet, uint32_t folder,
                              CabDecoder *decoder, uint8_t *window, uint32_t window_size);

/**
 * @brief The folder's next block, decompressed into @p out (CAB_BLOCK_SIZE
 *        bytes of room)
 *
 * A folder that goes on into the next cabinet, its last block cut there or
 * a file of it going on, is followed through @p next.
 *
 * @param made The block's bytes; 0 once the folder has ended
 */
cab_result_t cab_stream_next(CabStream *stream, cab_open_next_t next, void *context, uint8_t *out,
                             uint32_t *made);

#endif
