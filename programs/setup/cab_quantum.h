/*
 * Copyright (C) 2003-2023 Stuart Caie
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * Follows libmspack's qtmd.c and qtm.h (https://www.cabextract.org.uk/libmspack/),
 * changed for Forever95 in December 2026. The Quantum method was created by David
 * Stafford, adapted by Microsoft Corporation. libmspack's decompressor is based
 * on an implementation by Matthew Russotto, used with permission.
 */

/*
 * Quantum, the compression most of Windows 95's cabinets use: LZ77 over a
 * window of up to 2 MiB, its literals, matches and lengths coded by a 16-bit
 * arithmetic coder over adaptive models. A folder is one stream of frames,
 * each 32 KiB of output, and a cabinet's data block holds one frame; after
 * each frame the input is realigned to a byte, and the reader skips to the
 * 0xFF that ends the block. The models and the window go on from frame to
 * frame within a folder.
 */

#ifndef _CAB_QUANTUM_H_
#define _CAB_QUANTUM_H_

#include <stdbool.h>
#include <stdint.h>

#define CAB_QUANTUM_FRAME 32768U
#define CAB_QUANTUM_WINDOW_BITS_LOWEST 10U
#define CAB_QUANTUM_WINDOW_BITS_HIGHEST 21U
/* The largest model: position slots for the longest matches, two a window bit. */
#define CAB_QUANTUM_SYMBOLS_MAX 64U

typedef struct CabQuantumSymbol
{
    uint16_t symbol;
    uint16_t cumulative;
} CabQuantumSymbol;

typedef struct CabQuantumModel
{
    uint32_t shifts_left;
    uint32_t entries;
    /* One more than its entries: the last holds 0, the bottom of the cumulative counts. */
    CabQuantumSymbol symbols[CAB_QUANTUM_SYMBOLS_MAX + 1];
} CabQuantumModel;

typedef struct CabQuantum
{
    uint8_t *window;
    uint32_t window_size;
    uint32_t window_at;
    /* What the current frame still has to make. */
    uint32_t frame_left;
    bool frame_started;
    uint32_t high;
    uint32_t low;
    uint32_t code;
    CabQuantumModel literals[4];
    CabQuantumModel matches_3;
    CabQuantumModel matches_4;
    CabQuantumModel matches_long;
    CabQuantumModel lengths;
    CabQuantumModel selector;
} CabQuantum;

typedef enum
{
    CabQuantumOk,
    CabQuantumBadWindow,
    CabQuantumShortInput,
    CabQuantumBadMatch,
    CabQuantumNoTrailer
} cab_quantum_result_t;

/**
 * @brief Start a folder's stream
 *
 * @param window_bits From the folder's compression word, 10 to 21
 * @param window 2 to the @p window_bits bytes of the caller's
 */
cab_quantum_result_t cab_quantum_start(CabQuantum *state, uint32_t window_bits, uint8_t *window,
                                       uint32_t window_size);

/**
 * @brief Decompress one data block into exactly @p out_size bytes
 */
cab_quantum_result_t cab_quantum_block(CabQuantum *state, const uint8_t *in, uint32_t in_size,
                                       uint8_t *out, uint32_t out_size);

#endif
