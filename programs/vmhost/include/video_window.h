/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/**
 * @file video_window.h
 * @brief What a DOS program finds at A000h: the card's memory, or the card itself (ADR-364)
 */

#ifndef _VMHOST_VIDEO_WINDOW_H_
#define _VMHOST_VIDEO_WINDOW_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "video.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief The window's 64 KB are the card's memory from @p offset on, or one of VIDEO_WINDOW_* */
bool video_window_at(Video *video, uint32_t offset);

/** @brief The window as the card's registers have it by now */
void video_window_follow(Video *video);

/** @brief The guest wrote @p port, which the card has taken: the window follows it */
void video_port_written(Video *video, uint16_t port);

/**
 * @brief A fault of the guest's: when it is for the closed window, its
 *        instruction is done through the card
 *
 * @param event What the instruction faulted for instead, when it was for more than that
 * @return false when it is still the guest's fault
 */
bool video_window_fault(Video *video, Vm *vm, CpuEvent *event, GuestRegs *regs);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VIDEO_WINDOW_H_ */
