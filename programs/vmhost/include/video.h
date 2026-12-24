/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The screen a DOS program draws on under DOSHOST: its card, the BIOS data
 * area's video fields, video memory at B800h and A000h, and INT 10h's
 * services over them. Portable C over the CPU interface; DOSHOST only. Of
 * the graphics modes 13h is built, without text in it.
 */

#ifndef _VMHOST_VIDEO_H_
#define _VMHOST_VIDEO_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "vga.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VIDEO_SEGMENT 0xB800U
/* Bit 5 of the cursor's start register: no cursor shown. */
#define VIDEO_CURSOR_OFF 0x20U

/* The memory a VGA has. */
#define VIDEO_CARD_MEMORY 0x40000U
/* What VideoHost's window takes for the guest's own memory. */
#define VIDEO_WINDOW_OWN 0xFFFFFFFFU

/* What the card needs of the host. */
typedef struct
{
    /* The timer, 1193182 counts a second, for the retrace. */
    uint32_t (*counts)(void *context);
    /*
     * Memory for pictures, @p size bytes of zeroes, asked for when the first
     * one is to be drawn. NULL where there is none to have: the pixels are
     * then in the guest's own memory at A000h, where nobody sees them.
     */
    uint8_t *(*memory)(void *context, uint32_t size);
    /* The 64 KB at A000h are that memory's from @p offset on. */
    bool (*window)(void *context, uint32_t offset);
} VideoHost;

typedef struct
{
    Vga card;
    const VideoHost *host;
    void *context;
    uint8_t *memory;
} Video;

/* The text the card shows, as the CRTC's registers have it, whoever wrote them. */
typedef struct
{
    /* Its first cell in video memory, and how many cells further each row starts. */
    uint16_t start;
    uint16_t pitch;
    uint16_t columns;
    uint16_t rows;
    /* A cell's height in lines. */
    uint16_t height;
} VideoShape;

/**
 * @brief The screen as a program finds it at its start: mode 3, the cursor's
 *        shape and place from the data area bios_start laid
 */
bool video_start(Video *video, Vm *vm, const VideoHost *host, void *context);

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

/** @brief What the card shows now */
void video_shape(const Video *video, VideoShape *shape_out);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VIDEO_H_ */
