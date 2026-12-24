/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The mouse driver's pointer in the graphics modes under DOSHOST: drawn into
 * the picture, what it covers kept and put back. Portable C over the CPU
 * interface.
 */

#ifndef _VMHOST_MOUSE_POINTER_H_
#define _VMHOST_MOUSE_POINTER_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "mouse.h"
#include "video.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    /* Whether it is drawn, where its first pixel is, and the shape's count then. */
    bool drawn;
    int32_t left;
    int32_t top;
    uint16_t shapes;
    /* The pixels it covers, row by row. */
    uint8_t under[MOUSE_SHAPE][MOUSE_SHAPE];
} MousePointer;

/** @brief The pointer where @p mouse has it now, or away where it is hidden: nothing is touched if it is so already */
void pointer_follow(MousePointer *pointer, const DosMouse *mouse, Video *video, Vm *vm);

/** @brief Put back what it covers, before a mode is set or by itself */
void pointer_lift(MousePointer *pointer, const DosMouse *mouse, Video *video, Vm *vm);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_MOUSE_POINTER_H_ */
