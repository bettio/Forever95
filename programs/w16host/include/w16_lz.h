/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A file packed as COMPRESS.EXE packs one, which LZEXPAND unpacks: a header
 * with the last letter of the name it had and the length it had, then single
 * bytes and runs out of the last 4,096, which begin as blanks. And the names
 * such a file goes by. Portable C.
 */
#ifndef _W16HOST_W16_LZ_H_
#define _W16HOST_W16_LZ_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define W16_LZ_HEADER 14U
#define W16_LZ_WINDOW 4096U

typedef enum
{
    /* Not packed. */
    W16LzPlain,
    W16LzPacked,
    /* Packed in a way that is not this one. */
    W16LzOther
} w16_lz_t;

typedef struct
{
    /* The last letter of the extension the file had, 0 where it had one less. */
    char last;
    uint32_t size;
} W16LzHeader;

typedef struct
{
    uint8_t window[W16_LZ_WINDOW];
    /* Where in the window the next byte goes. */
    uint16_t at;
    /* What the next steps are, a bit each, a 1 above them. */
    uint16_t steps;
    /* A run under way: where its next byte is, and how many are left of it. */
    uint16_t from;
    uint16_t left;
} W16LzUnpack;

/* The next packed byte; false when there is none. */
typedef bool (*W16LzNext)(void *context, uint8_t *byte_out);

/** @brief What the first @p count bytes of a file say, at least W16_LZ_HEADER of a packed one */
w16_lz_t w16_lz_header(const uint8_t *bytes, uint32_t count, W16LzHeader *header_out);

/** @brief Ready for the first byte past the header */
void w16_lz_start(W16LzUnpack *unpack);

/**
 * @brief The next @p count bytes unpacked into @p out, or passed over where it is NULL
 *
 * @return How many there were before the packed bytes ended
 */
uint32_t w16_lz_unpack(W16LzUnpack *unpack, W16LzNext next, void *context, uint8_t *out,
                       uint32_t count);

/**
 * @brief The name that the packed file @p name had: the "_" its extension ends in is @p last, in
 * capitals, or with 0 goes, and a dot with nothing after it
 *
 * @return false where @p out, of @p size bytes, has no room for it
 */
bool w16_lz_name_before(const char *name, char last, char *out, uint32_t size);

/**
 * @brief The name that @p name has packed: "_" for an extension's third letter, or put after a
 * shorter one
 *
 * @return false where @p out, of @p size bytes, has no room for it
 */
bool w16_lz_name_packed(const char *name, char *out, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_LZ_H_ */
