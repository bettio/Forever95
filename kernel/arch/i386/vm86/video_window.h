/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VM86_VIDEO_WINDOW_H_
#define _VM86_VIDEO_WINDOW_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Serve SYSCALL_VIDEO_WINDOW for the current process (ADR-358)
 *
 * @param handle A PAGE_READWRITE mapping, VIDEO_WINDOW_CLOSED or VIDEO_WINDOW_OWN
 * @param offset The byte of the mapping that A0000h is, a whole page's first
 * @return false, and nothing changed, for a handle, an offset or a process it cannot serve
 */
bool vm86_video_serve(uint32_t handle, uint32_t offset);

#ifdef __cplusplus
}
#endif

#endif /* _VM86_VIDEO_WINDOW_H_ */
