/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The text screen a DOS program draws on under DOSHOST: video memory at
 * B800h, the BIOS data area's video fields, the CRTC's registers, and INT
 * 10h's text services over them. Portable C over the CPU interface; DOSHOST
 * only. Graphics modes are not built.
 */

#ifndef _VMHOST_VIDEO_H_
#define _VMHOST_VIDEO_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VIDEO_SEGMENT 0xB800U
/* The CRTC's registers this screen keeps: 0 to 18h. */
#define VIDEO_CRTC_REGISTERS 0x19U

#define VIDEO_CRTC_CURSOR_START 0x0AU
#define VIDEO_CRTC_CURSOR_END 0x0BU
#define VIDEO_CRTC_START_HIGH 0x0CU
#define VIDEO_CRTC_START_LOW 0x0DU
#define VIDEO_CRTC_CURSOR_HIGH 0x0EU
#define VIDEO_CRTC_CURSOR_LOW 0x0FU
/* Bit 5 of the cursor's start register: no cursor shown. */
#define VIDEO_CURSOR_OFF 0x20U

typedef struct
{
    uint8_t crtc[VIDEO_CRTC_REGISTERS];
    /* 3D4h's index. */
    uint8_t crtc_index;
    /* 1003h's choice, or the attribute controller's mode control: blinking, not bright, backgrounds. */
    bool blink;
    /* The attribute controller's flip-flop (an index next, else data) and its index. */
    bool attribute_data;
    uint8_t attribute_index;
    /* 3DAh's display-enable and retrace bits, which change on every read. */
    bool retrace;
} Video;

/**
 * @brief The screen as a program finds it at its start: mode 3, the cursor's
 *        shape and place from the data area bios_start laid
 */
bool video_start(Video *video, Vm *vm);

/**
 * @brief INT 10h, answered in @p regs
 *
 * @return false for a service not built, which the caller says
 */
bool video_call(Video *video, Vm *vm, GuestRegs *regs);

/**
 * @brief Write @p c as INT 10h 0Eh would, on page @p page: DOS's console output
 *        goes this way too
 */
bool video_teletype(Video *video, Vm *vm, uint8_t c, uint8_t page);

/** @brief A VGA port of the colour text screen's: false for one it has none of */
bool video_port_in(Video *video, uint16_t port, uint8_t *value_out);

/** @brief A VGA port of the colour text screen's: false for one it has none of */
bool video_port_out(Video *video, uint16_t port, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VIDEO_H_ */
