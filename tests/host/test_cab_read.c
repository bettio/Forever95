/*
 * Copyright (C) 2003-2023 Stuart Caie (qtm_model_start, qtm_model_update)
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * The encoder's model follows libmspack's qtmd.c, as the decoder's does
 * (programs/setup/cab_quantum.c names its authors). Everything else here may
 * also be used under Apache-2.0.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cab.h"
#include "sha256.h"

/*
 * Cabinets of the test's own, made once by zlib and a short script:
 *
 *   mszip_cabinet  one MSZIP folder of two blocks, ONE.TXT and TWO.TXT; the
 *                  second block was deflated with the first's text as its
 *                  preset dictionary, so its matches reach back into the
 *                  first block, as MSZIP's do;
 *   set_a, set_b   a set of two uncompressed cabinets: set_a's one block is
 *                  cut, its rest set_b's first block; FIRST.TXT is set_a's,
 *                  SPAN.TXT goes on from one into the other, SECOND.TXT is
 *                  set_b's.
 *
 * The texts below are the ones the script compressed.
 */
static const uint8_t mszip_cabinet[247] = {
    0x4D, 0x53, 0x43, 0x46, 0x00, 0x00, 0x00, 0x00, 0xF7, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x2C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x01, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00,
    0x95, 0x19, 0x00, 0x00, 0x5C, 0x00, 0x00, 0x00, 0x02, 0x00, 0x01, 0x00, 0xD0, 0x07, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 0x2C, 0x00, 0x60, 0x20, 0x00, 0x4F, 0x4E, 0x45, 0x2E,
    0x54, 0x58, 0x54, 0x00, 0x47, 0x05, 0x00, 0x00, 0xD0, 0x07, 0x00, 0x00, 0x00, 0x00, 0x21, 0x2C,
    0x00, 0x60, 0x20, 0x00, 0x54, 0x57, 0x4F, 0x2E, 0x54, 0x58, 0x54, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x4E, 0x00, 0xD0, 0x07, 0x43, 0x4B, 0x73, 0xCB, 0x2F, 0x4A, 0x2D, 0x4B, 0x2D, 0xB2, 0x34, 0x55,
    0xC8, 0x4E, 0x4D, 0x2D, 0x28, 0x56, 0xC8, 0x2C, 0x29, 0x56, 0x48, 0xCB, 0xCC, 0x49, 0x05, 0xB2,
    0xF2, 0x14, 0x92, 0x13, 0x93, 0x32, 0xF3, 0x52, 0x4B, 0x8A, 0x75, 0x14, 0x12, 0x8B, 0x15, 0xC2,
    0x33, 0xF3, 0x52, 0xF2, 0xCB, 0x8B, 0x15, 0x80, 0x4A, 0x53, 0x32, 0x53, 0xF4, 0x14, 0xDC, 0x46,
    0x75, 0x8E, 0xEA, 0x1C, 0xD5, 0x39, 0xAA, 0x73, 0x54, 0xE7, 0xA8, 0xCE, 0x51, 0x9D, 0x83, 0x44,
    0x27, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3D, 0x00, 0x47, 0x05, 0x43, 0x4B, 0x1B, 0x0D, 0x99, 0x51,
    0x9D, 0xA3, 0x3A, 0x87, 0xBF, 0x4E, 0x85, 0xC4, 0xBC, 0x14, 0x85, 0x92, 0x8C, 0x54, 0x85, 0xE2,
    0xD4, 0xE4, 0x7C, 0x20, 0x33, 0x29, 0x27, 0x3F, 0x39, 0x5B, 0xA1, 0x28, 0x35, 0x31, 0x39, 0x03,
    0xA8, 0x2B, 0x29, 0x11, 0xC8, 0xC9, 0xCC, 0x2B, 0xC9, 0x07, 0x2B, 0x49, 0xCB, 0x2C, 0x2A, 0x2E,
    0x19, 0x0D, 0x4C, 0x52, 0x74, 0x02, 0x00,
};

static const uint8_t set_a[153] = {
    0x4D, 0x53, 0x43, 0x46, 0x00, 0x00, 0x00, 0x00, 0x99, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x3B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x01, 0x01, 0x00, 0x02, 0x00, 0x02, 0x00,
    0x95, 0x19, 0x00, 0x00, 0x73, 0x65, 0x74, 0x5F, 0x62, 0x2E, 0x63, 0x61, 0x62, 0x00, 0x44, 0x49,
    0x53, 0x4B, 0x00, 0x6E, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0F, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 0x2C, 0x00, 0x60, 0x20, 0x00, 0x46, 0x49, 0x52, 0x53, 0x54,
    0x2E, 0x54, 0x58, 0x54, 0x00, 0x3D, 0x00, 0x00, 0x00, 0x0F, 0x00, 0x00, 0x00, 0xFE, 0xFF, 0x21,
    0x2C, 0x00, 0x60, 0x20, 0x00, 0x53, 0x50, 0x41, 0x4E, 0x2E, 0x54, 0x58, 0x54, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x23, 0x00, 0x00, 0x00, 0x66, 0x69, 0x72, 0x73, 0x74, 0x20, 0x63, 0x61, 0x62, 0x69,
    0x6E, 0x65, 0x74, 0x3A, 0x20, 0x74, 0x68, 0x69, 0x73, 0x20, 0x66, 0x69, 0x6C, 0x65, 0x20, 0x73,
    0x74, 0x61, 0x72, 0x74, 0x73, 0x20, 0x69, 0x6E, 0x20,
};

static const uint8_t set_b[181] = {
    0x4D, 0x53, 0x43, 0x46, 0x00, 0x00, 0x00, 0x00, 0xB5, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x3B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x01, 0x01, 0x00, 0x02, 0x00, 0x01, 0x00,
    0x95, 0x19, 0x01, 0x00, 0x73, 0x65, 0x74, 0x5F, 0x61, 0x2E, 0x63, 0x61, 0x62, 0x00, 0x44, 0x49,
    0x53, 0x4B, 0x00, 0x6F, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x3D, 0x00, 0x00, 0x00, 0x0F,
    0x00, 0x00, 0x00, 0xFD, 0xFF, 0x21, 0x2C, 0x00, 0x60, 0x20, 0x00, 0x53, 0x50, 0x41, 0x4E, 0x2E,
    0x54, 0x58, 0x54, 0x00, 0x15, 0x00, 0x00, 0x00, 0x4C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 0x2C,
    0x00, 0x60, 0x20, 0x00, 0x53, 0x45, 0x43, 0x4F, 0x4E, 0x44, 0x2E, 0x54, 0x58, 0x54, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x3E, 0x00, 0x61, 0x00, 0x74, 0x68, 0x65, 0x20, 0x66, 0x69, 0x72, 0x73, 0x74,
    0x20, 0x63, 0x61, 0x62, 0x69, 0x6E, 0x65, 0x74, 0x20, 0x61, 0x6E, 0x64, 0x20, 0x65, 0x6E, 0x64,
    0x73, 0x20, 0x69, 0x6E, 0x20, 0x74, 0x68, 0x65, 0x20, 0x73, 0x65, 0x63, 0x6F, 0x6E, 0x64, 0x2E,
    0x20, 0x73, 0x65, 0x63, 0x6F, 0x6E, 0x64, 0x20, 0x63, 0x61, 0x62, 0x69, 0x6E, 0x65, 0x74, 0x20,
    0x6F, 0x6E, 0x6C, 0x79, 0x2E,
};

#define ONE_SIZE 2000U
#define TWO_SIZE 1351U
#define SET_TEXT                                                                                   \
    "first cabinet: this file starts in the first cabinet and ends in the second. second cabinet " \
    "only."

static char one_text[ONE_SIZE];
static char two_text[TWO_SIZE];
static CabDecoder decoder;
static CabStream stream;
static uint8_t block[CAB_BLOCK_SIZE];

static void put_u32_le(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
    at[2] = (uint8_t) (value >> 16);
    at[3] = (uint8_t) (value >> 24);
}

static void make_texts(void)
{
    static const char line[] = "Forever95 keeps its files in cabinets, as Windows 95 did. ";
    static const char middle[] = " and the second block reaches back into the first. ";
    size_t at = 0;

    for (size_t i = 0; i < ONE_SIZE; i++) {
        one_text[i] = line[i % (sizeof(line) - 1)];
    }
    memcpy(two_text, one_text + 500, 1000);
    at = 1000;
    memcpy(two_text + at, middle, sizeof(middle) - 1);
    at += sizeof(middle) - 1;
    memcpy(two_text + at, one_text, 300);
}

static void check_header(void)
{
    CabCabinet cabinet;
    CabFolder folder;
    CabFile file;
    uint32_t cursor = 0;

    host_expect("cab.open", cab_open(mszip_cabinet, sizeof(mszip_cabinet), &cabinet) == CabOk);
    host_expect_u32("cab.folders", cabinet.folders_len, 1);
    host_expect_u32("cab.files", cabinet.files_len, 2);
    host_expect("cab.folder", cab_folder(&cabinet, 0, &folder) == CabOk);
    host_expect_u32("cab.folder_blocks", folder.blocks_len, 2);
    host_expect_u32("cab.folder_mszip", folder.compression, CAB_COMPRESSION_MSZIP);
    host_expect("cab.file_one", cab_file(&cabinet, &cursor, &file) == CabOk);
    host_expect_string("cab.file_one_name", file.name, "ONE.TXT");
    host_expect_u32("cab.file_one_size", file.size, ONE_SIZE);
    host_expect("cab.file_two", cab_file(&cabinet, &cursor, &file) == CabOk);
    host_expect_string("cab.file_two_name", file.name, "TWO.TXT");
    host_expect_u32("cab.file_two_offset", file.offset, ONE_SIZE);
    host_expect_u32("cab.file_two_size", file.size, TWO_SIZE);
}

static void check_mszip(void)
{
    CabCabinet cabinet;
    CabFolder folder;
    CabBlock second;
    uint32_t made = 0;

    (void) cab_open(mszip_cabinet, sizeof(mszip_cabinet), &cabinet);
    host_expect("mszip.start", cab_stream_start(&stream, &cabinet, 0, &decoder, NULL, 0) == CabOk);
    host_expect("mszip.first", cab_stream_next(&stream, NULL, NULL, block, &made) == CabOk);
    host_expect("mszip.first_text", made == ONE_SIZE && memcmp(block, one_text, ONE_SIZE) == 0);
    host_expect("mszip.second", cab_stream_next(&stream, NULL, NULL, block, &made) == CabOk);
    host_expect("mszip.second_text", made == TWO_SIZE && memcmp(block, two_text, TWO_SIZE) == 0);
    host_expect("mszip.end", cab_stream_next(&stream, NULL, NULL, block, &made) == CabOk);
    host_expect_u32("mszip.end_made", made, 0);

    /* The second block alone, its window empty: its matches reach before it. */
    (void) cab_folder(&cabinet, 0, &folder);
    (void) cab_block(&cabinet, &folder, 1, &second);
    (void) cab_decoder_start(&decoder, CAB_COMPRESSION_MSZIP, NULL, 0);
    host_expect("mszip.needs_window", cab_decoder_block(&decoder, second.bytes, second.size, block,
                                                        TWO_SIZE) == CabCorrupt);
}

static bool open_set_b(void *context, const char *name, CabCabinet *out)
{
    int *opened = context;

    (*opened)++;
    return strcmp(name, "set_b.cab") == 0 && cab_open(set_b, sizeof(set_b), out) == CabOk;
}

static bool open_nothing(void *context, const char *name, CabCabinet *out)
{
    (void) context;
    (void) name;
    (void) out;
    return false;
}

static void check_set(void)
{
    CabCabinet cabinet;
    CabFile file;
    uint32_t cursor = 0;
    uint32_t made = 0;
    int opened = 0;

    host_expect("set.open", cab_open(set_a, sizeof(set_a), &cabinet) == CabOk);
    host_expect_string("set.next", cabinet.next, "set_b.cab");
    (void) cab_file(&cabinet, &cursor, &file);
    (void) cab_file(&cabinet, &cursor, &file);
    host_expect_u32("set.span_goes_on", file.folder, CAB_FOLDER_TO_NEXT);
    host_expect("set.start", cab_stream_start(&stream, &cabinet, 0, &decoder, NULL, 0) == CabOk);
    host_expect("set.joined", cab_stream_next(&stream, open_set_b, &opened, block, &made) == CabOk);
    host_expect_u32("set.opened", (uint32_t) opened, 1);
    host_expect("set.joined_text", made == strlen(SET_TEXT) && memcmp(block, SET_TEXT, made) == 0);
    host_expect("set.end", cab_stream_next(&stream, open_set_b, &opened, block, &made) == CabOk);
    host_expect_u32("set.end_made", made, 0);

    (void) cab_stream_start(&stream, &cabinet, 0, &decoder, NULL, 0);
    host_expect("set.next_missing",
                cab_stream_next(&stream, open_nothing, NULL, block, &made) == CabTruncated);

    cursor = 0;
    (void) cab_open(set_b, sizeof(set_b), &cabinet);
    (void) cab_file(&cabinet, &cursor, &file);
    host_expect_u32("set.span_goes_on_from", file.folder, CAB_FOLDER_FROM_PREVIOUS);
    host_expect_string("set.previous", cabinet.previous, "set_a.cab");
}

static void check_refusals(void)
{
    static uint8_t copy[sizeof(mszip_cabinet)];
    CabCabinet cabinet;
    CabFolder folder;
    uint32_t made = 0;

    memcpy(copy, mszip_cabinet, sizeof(copy));
    copy[0] = 'X';
    host_expect("refuse.not_cabinet", cab_open(copy, sizeof(copy), &cabinet) == CabNotCabinet);
    host_expect("refuse.short", cab_open(mszip_cabinet, 100, &cabinet) == CabTruncated);

    memcpy(copy, mszip_cabinet, sizeof(copy));
    copy[24] = 2;
    host_expect("refuse.version", cab_open(copy, sizeof(copy), &cabinet) == CabBadVersion);

    host_expect("refuse.lzx",
                cab_decoder_start(&decoder, CAB_COMPRESSION_LZX, NULL, 0) == CabUnknownCompression);
    host_expect("refuse.quantum_no_window",
                cab_decoder_start(&decoder, 0x1572U, NULL, 0) == CabUnknownCompression);
    host_expect_u32("quantum.window", cab_window_size(0x1572U), 1U << 21);

    /* A block whose CK is gone, and one cut short. */
    memcpy(copy, mszip_cabinet, sizeof(copy));
    (void) cab_open(copy, sizeof(copy), &cabinet);
    (void) cab_folder(&cabinet, 0, &folder);
    copy[folder.blocks_at + 8] = 'X';
    (void) cab_stream_start(&stream, &cabinet, 0, &decoder, NULL, 0);
    host_expect("refuse.no_ck", cab_stream_next(&stream, NULL, NULL, block, &made) == CabCorrupt);
    (void) cab_open(mszip_cabinet, sizeof(mszip_cabinet) - 10, &cabinet);
    (void) cab_stream_start(&stream, &cabinet, 0, &decoder, NULL, 0);
    (void) cab_stream_next(&stream, NULL, NULL, block, &made);
    host_expect("refuse.block_cut_short",
                cab_stream_next(&stream, NULL, NULL, block, &made) == CabBadBlock);
}

/*
 * A Quantum encoder of the test's own, literals only: the same models, an
 * arithmetic coder that mirrors the decoder's, a flush of the coder's low
 * end at each frame's end. Matches would need their extra bits interleaved
 * with the coder's lookahead; Windows 95's own cabinets check those, where
 * the machine has them.
 */
#define QTM_STEP 8U
#define QTM_LIMIT 3800U

typedef struct
{
    uint8_t *out;
    uint32_t bits;
} QtmWriter;

typedef struct
{
    QtmWriter *writer;
    uint32_t low;
    uint32_t high;
    uint32_t pending;
} QtmEncoder;

static void qtm_bit(QtmWriter *writer, uint32_t bit)
{
    if (bit != 0) {
        writer->out[writer->bits / 8] |= (uint8_t) (0x80U >> (writer->bits % 8));
    }
    writer->bits++;
}

static void qtm_emit(QtmEncoder *encoder, uint32_t bit)
{
    qtm_bit(encoder->writer, bit);
    for (; encoder->pending > 0; encoder->pending--) {
        qtm_bit(encoder->writer, bit ^ 1U);
    }
}

static void qtm_model_start(CabQuantumModel *model, uint32_t first, uint32_t entries)
{
    model->shifts_left = 4;
    model->entries = entries;
    for (uint32_t i = 0; i <= entries; i++) {
        model->symbols[i].symbol = (uint16_t) (first + i);
        model->symbols[i].cumulative = (uint16_t) (entries - i);
    }
}

/* libmspack's model update, as the decoder has it: the encoder must keep the same counts. */
static void qtm_model_update(CabQuantumModel *model)
{
    CabQuantumSymbol *symbols = model->symbols;

    if (--model->shifts_left != 0) {
        for (int i = (int) model->entries - 1; i >= 0; i--) {
            symbols[i].cumulative >>= 1;
            if (symbols[i].cumulative <= symbols[i + 1].cumulative) {
                symbols[i].cumulative = (uint16_t) (symbols[i + 1].cumulative + 1);
            }
        }
        return;
    }
    model->shifts_left = 50;
    for (uint32_t i = 0; i < model->entries; i++) {
        symbols[i].cumulative = (uint16_t) (symbols[i].cumulative - symbols[i + 1].cumulative);
        symbols[i].cumulative = (uint16_t) ((symbols[i].cumulative + 1U) >> 1);
    }
    for (uint32_t i = 0; i + 1 < model->entries; i++) {
        for (uint32_t j = i + 1; j < model->entries; j++) {
            if (symbols[i].cumulative < symbols[j].cumulative) {
                CabQuantumSymbol moving = symbols[i];

                symbols[i] = symbols[j];
                symbols[j] = moving;
            }
        }
    }
    for (int i = (int) model->entries - 1; i >= 0; i--) {
        symbols[i].cumulative = (uint16_t) (symbols[i].cumulative + symbols[i + 1].cumulative);
    }
}

static void qtm_encode(QtmEncoder *encoder, CabQuantumModel *model, uint32_t symbol)
{
    CabQuantumSymbol *symbols = model->symbols;
    uint32_t j = 0;

    while (symbols[j].symbol != symbol) {
        j++;
    }

    uint32_t range = encoder->high - encoder->low + 1U;
    uint32_t total = symbols[0].cumulative;

    encoder->high = (encoder->low + (symbols[j].cumulative * range) / total - 1U) & 0xFFFFU;
    encoder->low = (encoder->low + (symbols[j + 1].cumulative * range) / total) & 0xFFFFU;
    for (uint32_t k = j + 1; k > 0; k--) {
        symbols[k - 1].cumulative = (uint16_t) (symbols[k - 1].cumulative + QTM_STEP);
    }
    if (symbols[0].cumulative > QTM_LIMIT) {
        qtm_model_update(model);
    }
    for (;;) {
        if ((encoder->low & 0x8000U) == (encoder->high & 0x8000U)) {
            qtm_emit(encoder, encoder->high >> 15);
        } else if ((encoder->low & 0x4000U) != 0 && (encoder->high & 0x4000U) == 0) {
            encoder->pending++;
            encoder->low &= 0x3FFFU;
            encoder->high |= 0x4000U;
        } else {
            break;
        }
        encoder->low = (encoder->low << 1) & 0xFFFFU;
        encoder->high = ((encoder->high << 1) | 1U) & 0xFFFFU;
    }
}

/* The coder's low end, all sixteen bits, so the decoder's register lands inside the last interval.
 */
static void qtm_flush(QtmEncoder *encoder)
{
    qtm_emit(encoder, (encoder->low >> 15) & 1U);
    for (int shift = 14; shift >= 0; shift--) {
        qtm_bit(encoder->writer, (encoder->low >> shift) & 1U);
    }
}

#define QTM_TEXT 40000U
#define QTM_WINDOW_BITS 21U
#define QTM_COMPRESSION ((QTM_WINDOW_BITS << 8) | CAB_COMPRESSION_QUANTUM)

static uint8_t qtm_text[QTM_TEXT];
static uint8_t qtm_blocks[2][QTM_TEXT];
static uint32_t qtm_block_bytes[2];
static uint8_t qtm_cabinet[200 + 2 * QTM_TEXT];
static CabQuantumModel qtm_selector;
static CabQuantumModel qtm_literals[4];

/* Two blocks: one whole frame, 32 KiB, then the rest, each from a fresh coder over the same models.
 */
static uint32_t qtm_make_cabinet(void)
{
    static const char words[] = "Quantum keeps Windows 95's files small. ";
    uint32_t sizes[2] = {CAB_QUANTUM_FRAME, QTM_TEXT - CAB_QUANTUM_FRAME};
    uint32_t at = 0;

    for (uint32_t i = 0; i < QTM_TEXT; i++) {
        qtm_text[i] = (uint8_t) ((i % 7U) == 3U ? (i * 37U) & 0xFFU : (uint8_t) words[i % 40U]);
    }
    qtm_model_start(&qtm_selector, 0, 7);
    for (uint32_t i = 0; i < 4; i++) {
        qtm_model_start(&qtm_literals[i], i * 64U, 64);
    }
    for (uint32_t block_index = 0; block_index < 2; block_index++) {
        QtmWriter writer = {qtm_blocks[block_index], 0};
        QtmEncoder encoder = {&writer, 0, 0xFFFFU, 0};

        memset(qtm_blocks[block_index], 0, sizeof(qtm_blocks[block_index]));
        for (uint32_t i = 0; i < sizes[block_index]; i++, at++) {
            qtm_encode(&encoder, &qtm_selector, qtm_text[at] >> 6);
            qtm_encode(&encoder, &qtm_literals[qtm_text[at] >> 6], qtm_text[at]);
        }
        qtm_flush(&encoder);
        qtm_block_bytes[block_index] = (writer.bits + 7U) / 8U;
    }

    /* The cabinet around them: a header, one folder, one file, two data blocks. */
    static const char name[] = "QUANTUM.TXT";
    uint32_t files_at = 36 + 8;
    uint32_t blocks_at = files_at + 16 + (uint32_t) sizeof(name);
    uint32_t size = blocks_at + 2 * 8 + qtm_block_bytes[0] + qtm_block_bytes[1];
    uint8_t *c = qtm_cabinet;

    memset(qtm_cabinet, 0, sizeof(qtm_cabinet));
    memcpy(c, "MSCF", 4);
    put_u32_le(c + 8, size);
    put_u32_le(c + 16, files_at);
    c[24] = 3;
    c[25] = 1;
    c[26] = 1;
    c[28] = 1;
    put_u32_le(c + 36, blocks_at);
    c[40] = 2;
    c[42] = (uint8_t) QTM_COMPRESSION;
    c[43] = (uint8_t) (QTM_COMPRESSION >> 8);
    put_u32_le(c + files_at, QTM_TEXT);
    memcpy(c + files_at + 16, name, sizeof(name));
    at = blocks_at;
    for (uint32_t block_index = 0; block_index < 2; block_index++) {
        c[at + 4] = (uint8_t) qtm_block_bytes[block_index];
        c[at + 5] = (uint8_t) (qtm_block_bytes[block_index] >> 8);
        c[at + 6] = (uint8_t) sizes[block_index];
        c[at + 7] = (uint8_t) (sizes[block_index] >> 8);
        memcpy(c + at + 8, qtm_blocks[block_index], qtm_block_bytes[block_index]);
        at += 8 + qtm_block_bytes[block_index];
    }

    return size;
}

static void check_quantum(void)
{
    static uint8_t window[1U << QTM_WINDOW_BITS];
    CabCabinet cabinet;
    uint32_t size = qtm_make_cabinet();
    uint32_t made = 0;

    host_expect("quantum.open", cab_open(qtm_cabinet, size, &cabinet) == CabOk);
    host_expect("quantum.start",
                cab_stream_start(&stream, &cabinet, 0, &decoder, window, sizeof(window)) == CabOk);
    host_expect("quantum.frame", cab_stream_next(&stream, NULL, NULL, block, &made) == CabOk);
    host_expect("quantum.frame_text",
                made == CAB_QUANTUM_FRAME && memcmp(block, qtm_text, CAB_QUANTUM_FRAME) == 0);
    host_expect("quantum.rest", cab_stream_next(&stream, NULL, NULL, block, &made) == CabOk);
    host_expect("quantum.rest_text", made == QTM_TEXT - CAB_QUANTUM_FRAME &&
                                         memcmp(block, qtm_text + CAB_QUANTUM_FRAME, made) == 0);

    /* A window too small for the folder's word is refused at the start. */
    host_expect("quantum.small_window", cab_stream_start(&stream, &cabinet, 0, &decoder, window,
                                                         1024) == CabUnknownCompression);
}

/*
 * Windows 95's own cabinets, where the machine has them (tools/win95-cabinets.sh,
 * local only): Quantum and a folder going on from one cabinet into the next,
 * each file held to a copy the tree pins by its digest.
 */
#ifdef FOREVER95_LOCAL_DIR
#define CAB_STRINGIFY_VALUE(value) #value
#define CAB_STRINGIFY(value) CAB_STRINGIFY_VALUE(value)
#define CABINETS CAB_STRINGIFY(FOREVER95_LOCAL_DIR) "/f95/win95cab/"

static uint8_t *read_whole(const char *path, uint32_t *size)
{
    FILE *file = fopen(path, "rb");
    uint8_t *data = NULL;
    long length;

    if (file == NULL) {
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) == 0 && (length = ftell(file)) > 0 &&
        fseek(file, 0, SEEK_SET) == 0) {
        data = malloc((size_t) length);
        if (data != NULL && fread(data, 1, (size_t) length, file) == (size_t) length) {
            *size = (uint32_t) length;
        } else {
            free(data);
            data = NULL;
        }
    }
    fclose(file);

    return data;
}

static bool open_local(void *context, const char *name, CabCabinet *out)
{
    char path[512];
    uint32_t size = 0;
    uint8_t *data;

    (void) context;
    snprintf(path, sizeof(path), "%s%s", CABINETS,
             strcmp(name, "win95_03.cab") == 0 ? "WIN95_03.CAB" : name);
    data = read_whole(path, &size);

    return data != NULL && cab_open(data, size, out) == CabOk;
}

/* The digest of [offset, offset + size) of a folder's stream, followed from its first block. */
static bool stream_digest(const char *cabinet_name, uint32_t folder, uint32_t offset, uint32_t size,
                          char hex[SHA256_HEX_SIZE])
{
    static uint8_t window[1U << 21];
    char path[512];
    CabCabinet cabinet;
    Sha256 hash;
    uint8_t digest[SHA256_DIGEST_SIZE];
    uint32_t at = 0;
    uint32_t data_size = 0;
    uint8_t *data;

    snprintf(path, sizeof(path), "%s%s", CABINETS, cabinet_name);
    data = read_whole(path, &data_size);
    if (data == NULL || cab_open(data, data_size, &cabinet) != CabOk ||
        cab_stream_start(&stream, &cabinet, folder, &decoder, window, sizeof(window)) != CabOk) {
        return false;
    }
    sha256_init(&hash);
    while (at < offset + size) {
        uint32_t made = 0;

        if (cab_stream_next(&stream, open_local, NULL, block, &made) != CabOk || made == 0) {
            return false;
        }
        for (uint32_t i = 0; i < made; i++) {
            if (at + i >= offset && at + i < offset + size) {
                sha256_update(&hash, block + i, 1);
            }
        }
        at += made;
    }
    sha256_final(&hash, digest);
    sha256_to_hex(digest, hex);

    return true;
}

static void check_windows_95(void)
{
    char hex[SHA256_HEX_SIZE];
    FILE *probe = fopen(CABINETS "WIN95_03.CAB", "rb");

    if (probe == NULL) {
        return;
    }
    fclose(probe);
    /* WIN95_03.CAB's second folder, Quantum with a 2 MiB window, from its start. */
    host_expect("w95.calc", stream_digest("WIN95_03.CAB", 1, 1800224, 59392, hex));
    host_expect_string("w95.calc_digest", hex,
                       "b064b0ac430264eff7b79b91e743bcd36d7b3707857f5bcdc4db146911dd0e28");
    host_expect("w95.msvcrt20", stream_digest("WIN95_03.CAB", 1, 1546272, 253952, hex));
    host_expect_string("w95.msvcrt20_digest", hex,
                       "4b3b86420b99341d00b2e55c6273f54e40595978c0c671c8d2f9430a075634ee");
    /* MFC30.DLL starts in WIN95_02.CAB's folder and ends in WIN95_03.CAB's first. */
    host_expect("w95.mfc30", stream_digest("WIN95_02.CAB", 0, 1121823, 322832, hex));
    host_expect_string("w95.mfc30_digest", hex,
                       "4adcdda8035a13b8a942c8d6d65709707e1c36033006c25b7352ff0f9cbe9d82");
}
#else
static void check_windows_95(void)
{
}
#endif

/*
 * A cabinet the build made with tools/cab_image.py (ADR-469), one stored
 * folder with a stand-in for Calculator's file in it, read back whole, as
 * Setup reads the cabinets it finds in C:\WIN95.
 */
#if defined(FOREVER95_CABS_DIR) && defined(FOREVER95_SETUP_TESTS_DIR)
#define BUILT_STRINGIFY_VALUE(value) #value
#define BUILT_STRINGIFY(value) BUILT_STRINGIFY_VALUE(value)
#define BUILT_CABINET BUILT_STRINGIFY(FOREVER95_CABS_DIR) "/setup_folder.CAB"
#define BUILT_SOURCE BUILT_STRINGIFY(FOREVER95_SETUP_TESTS_DIR) "/calc_folder.txt"
#define BUILT_MOST 4096U

static size_t read_small(const char *path, uint8_t *into)
{
    FILE *file = fopen(path, "rb");
    size_t size;

    if (file == NULL) {
        return 0;
    }
    size = fread(into, 1, BUILT_MOST, file);
    fclose(file);

    return size;
}

static void check_built(void)
{
    static uint8_t built[BUILT_MOST];
    static uint8_t source[BUILT_MOST];
    size_t built_size = read_small(BUILT_CABINET, built);
    size_t source_size = read_small(BUILT_SOURCE, source);
    CabCabinet cabinet;
    CabFolder folder = {0};
    CabFile file = {0};
    uint32_t cursor = 0;
    uint32_t made = 0;

    host_expect("built.read", built_size > 0 && built_size < BUILT_MOST && source_size > 0);
    if (built_size == 0 || cab_open(built, (uint32_t) built_size, &cabinet) != CabOk) {
        host_expect("built.open", false);
        return;
    }
    host_expect_u32("built.folders", cabinet.folders_len, 1);
    host_expect_u32("built.files", cabinet.files_len, 1);
    host_expect("built.folder", cab_folder(&cabinet, 0, &folder) == CabOk);
    host_expect_u32("built.stored", folder.compression, CAB_COMPRESSION_NONE);
    host_expect("built.file", cab_file(&cabinet, &cursor, &file) == CabOk);
    host_expect_string("built.file_name", file.name, "calc.exe");
    host_expect_u32("built.file_size", file.size, (uint32_t) source_size);
    host_expect("built.start", cab_stream_start(&stream, &cabinet, 0, &decoder, NULL, 0) == CabOk);
    host_expect("built.block", cab_stream_next(&stream, NULL, NULL, block, &made) == CabOk);
    host_expect("built.bytes", made == source_size && memcmp(block, source, source_size) == 0);
}
#else
static void check_built(void)
{
}
#endif

void test_cab_read(void)
{
    make_texts();
    check_header();
    check_mszip();
    check_set();
    check_refusals();
    check_quantum();
    check_windows_95();
    check_built();
}
