/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The screen a DOS program draws on under DOSHOST: its card, the BIOS data
 * area's video fields, video memory at B800h and A000h, and INT 10h's
 * services over them. Portable C over the CPU interface; DOSHOST only. Of
 * the graphics modes 13h is built and VESA's of 256 colours (vesa.h), without
 * text in them.
 */

#ifndef _VMHOST_VIDEO_H_
#define _VMHOST_VIDEO_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "vga.h"
#include "video_modes.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VIDEO_SEGMENT 0xB800U
/* Bit 5 of the cursor's start register: no cursor shown. */
#define VIDEO_CURSOR_OFF 0x20U

/* What VideoHost's window takes for the guest's own memory, and for none, so that each access faults. */
#define VIDEO_WINDOW_OWN 0xFFFFFFFFU
#define VIDEO_WINDOW_CLOSED 0xFFFFFFFEU

/* What the card needs of the host. */
typedef struct
{
    /* The timer, 1193182 counts a second, for the retrace. */
    uint32_t (*counts)(void *context);
    /*
     * Memory for pictures, @p size bytes of zeroes, asked for when the first
     * one is to be drawn. NULL where there is none to have: a VGA's pixels are
     * then in the guest's own memory at A000h, where nobody sees them, and
     * there are no larger pictures.
     */
    uint8_t *(*memory)(void *context, uint32_t size);
    /* The 64 KB at A000h are that memory's from @p offset on. */
    bool (*window)(void *context, uint32_t offset);
    /*
     * The picture is another part of that memory from now on. Whoever shows it
     * is told at once: the program goes on to draw where the last one was.
     */
    void (*moved)(void *context);
    /* So many of the timer's counts go by. */
    void (*wait)(void *context, uint32_t counts);
} VideoHost;

typedef struct
{
    Vga card;
    const VideoHost *host;
    void *context;
    /* Whose A000h it is, and what is there now: a place in the card's memory, or VIDEO_WINDOW_*. */
    Vm *vm;
    uint32_t window;
    uint8_t *memory;
    /* Something may have changed what the planes show since their picture was last made. */
    bool drawn;
    /* VESA's mode as it was asked for, while one is shown, and where its window is, in steps. */
    uint16_t vesa_mode;
    uint16_t vesa_step;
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

/** @brief Whether INT 10h with @p regs is to set a mode, 00h's or 4F02h's */
bool video_sets_mode(const GuestRegs *regs);

/**
 * @brief Write @p c as INT 10h 0Eh would, on page @p page: DOS's console output
 *        goes this way too. @p colour counts in the graphics modes alone.
 */
bool video_teletype(Video *video, Vm *vm, uint8_t c, uint8_t page, uint8_t colour);

/** @brief The colour of a pixel of the page shown in a graphics mode, and @p colour for it */
uint8_t video_pixel(Video *video, Vm *vm, uint32_t x, uint32_t y);
void video_pixel_set(Video *video, Vm *vm, uint32_t x, uint32_t y, uint8_t colour);

/** @brief What the card shows now */
void video_shape(const Video *video, VideoShape *shape_out);

/**
 * @brief 00h: mode @p number, video memory kept or cleared, and AL's answer
 *
 * @return false for a mode not built
 */
bool video_set_mode(Video *video, Vm *vm, uint8_t number, bool keep, uint8_t *answer_out);

/**
 * @brief What any mode set does but clear: the data area as @p mode has it, its
 *        number @p number, the card's registers, and the card's memory at A000h
 */
void video_enter_mode(Video *video, Vm *vm, const VideoMode *mode, uint8_t number, bool keep);

/** @brief The mode the data area keeps */
uint8_t video_mode_now(Vm *vm);

/** @brief The card's memory, asked of the host the first time; NULL when there is none */
uint8_t *video_memory(Video *video);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VIDEO_H_ */
