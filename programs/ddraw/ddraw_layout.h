/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDRAW_LAYOUT_H_
#define _DDRAW_LAYOUT_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * A surface's memory and its lock (ADR-482), with nothing of Windows in it:
 * the rows' pitch, the bytes, which part a lock hands out, and the checks a
 * lock and an unlock make.
 */

/* The largest side a surface may have, and the most bytes it may take. */
#define DDRAW_LAYOUT_SIDE_MAX 8192U
#define DDRAW_LAYOUT_BYTES_MAX 0x01000000U

/* The lock flags as DirectX numbers them. */
#define DDRAW_LOCK_WAIT 0x00000001U
#define DDRAW_LOCK_EVENT 0x00000002U
#define DDRAW_LOCK_READONLY 0x00000010U
#define DDRAW_LOCK_WRITEONLY 0x00000020U
/*
 * Introduced in DirectX 5; not in Windows 95.
 * Taken by a lock and changing nothing: there is no Win16 lock to skip.
 */
#define DDRAW_LOCK_NOSYSLOCK 0x00000800U

typedef struct DdrawLayout
{
    uint32_t width;
    uint32_t height;
    uint32_t bytes_per_pixel;
    uint32_t pitch;
    uint32_t size;
} DdrawLayout;

/* A rectangle as a program gives one: left and top in, right and bottom out. */
typedef struct DdrawRect
{
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} DdrawRect;

typedef struct DdrawLockState
{
    bool locked;
    /* Where the part handed out starts, from the surface's first byte. */
    uint32_t offset;
} DdrawLockState;

typedef enum
{
    DdrawLockTaken,
    DdrawLockBusy,
    DdrawLockBadRect,
    DdrawLockBadFlags
} ddraw_lock_answer_t;

typedef enum
{
    DdrawUnlockDone,
    DdrawUnlockNotLocked,
    DdrawUnlockWrongPointer
} ddraw_unlock_answer_t;

/**
 * @brief Lays out a surface of @p width by @p height pixels
 *
 * @return Whether it can be made: both sides from 1 to DDRAW_LAYOUT_SIDE_MAX, 1 to 4 bytes a
 *         pixel, and no more than DDRAW_LAYOUT_BYTES_MAX bytes
 */
bool ddraw_layout_make(uint32_t width, uint32_t height, uint32_t bytes_per_pixel,
                       DdrawLayout *layout);

/** @brief Whether a rectangle is a part of the surface with at least one pixel */
bool ddraw_layout_rect_inside(const DdrawLayout *layout, const DdrawRect *rect);

/** @brief Where a rectangle's first pixel is, from the surface's first byte */
uint32_t ddraw_layout_offset(const DdrawLayout *layout, int32_t x, int32_t y);

/**
 * @brief Takes a surface's lock, the whole of it when @p rect is NULL
 *
 * @param offset Where the part handed out starts, when the lock is taken
 */
ddraw_lock_answer_t ddraw_lock_take(DdrawLockState *state, const DdrawLayout *layout,
                                    const DdrawRect *rect, uint32_t flags, uint32_t *offset);

/**
 * @brief Gives a surface's lock back
 *
 * @param named Whether the program named the pointer it was given, at @p offset from the
 *              surface's first byte; one outside the surface is never the lock's
 */
ddraw_unlock_answer_t ddraw_lock_give(DdrawLockState *state, bool named, bool inside,
                                      uint32_t offset);

#ifdef __cplusplus
}
#endif

#endif /* _DDRAW_LAYOUT_H_ */
