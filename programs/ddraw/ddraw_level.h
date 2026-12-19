/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDRAW_LEVEL_H_
#define _DDRAW_LEVEL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * IDirectDraw::SetCooperativeLevel's rules (ADR-482): which flags go
 * together, when a window is needed, and one exclusive owner at a time.
 * Pure, so the host tests it.
 */

/* SetCooperativeLevel's flags, as ddraw.h's DDSCL_; the DLL asserts they agree. */
#define DDRAW_LEVEL_FULLSCREEN 0x00000001U
#define DDRAW_LEVEL_ALLOWREBOOT 0x00000002U
#define DDRAW_LEVEL_NOWINDOWCHANGES 0x00000004U
#define DDRAW_LEVEL_NORMAL 0x00000008U
#define DDRAW_LEVEL_EXCLUSIVE 0x00000010U
#define DDRAW_LEVEL_ALLOWMODEX 0x00000040U

typedef enum
{
    DdrawLevelTaken,
    DdrawLevelInvalid,
    DdrawLevelExclusiveHeld
} ddraw_level_answer_t;

/**
 * @brief What SetCooperativeLevel answers
 *
 * @param window Whether a window was given
 * @param window_valid Whether what was given is a window
 * @param held_elsewhere Whether another DirectDraw object holds exclusive mode
 */
ddraw_level_answer_t ddraw_level_check(uint32_t flags, bool window, bool window_valid,
                                       bool held_elsewhere);

#ifdef __cplusplus
}
#endif

#endif /* _DDRAW_LEVEL_H_ */
