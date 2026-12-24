/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_MOUSE_H_
#define _VMHOST_MOUSE_H_

/*
 * The mouse's driver, INT 33h, as Windows 95's DOS box answers it: in a window
 * (D1MOU; ADR-316) positions in cells of 8 by 8 on a plane of 640 by 200,
 * mickeys by 000Fh's ratio, and an event handler called through the ROM at
 * most once a tick; in a mode of pixels, on the whole screen (D3MOU; ADR-360),
 * a plane of the mode's own, pixel by pixel, and ranges that hold the pointer.
 * No cursor is drawn. Pure: guest memory only through the CPU interface.
 */

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The buttons a record or a call names: bit 0 the left, bit 1 the right. */
#define MOUSE_LEFT 0x01U
#define MOUSE_RIGHT 0x02U
#define MOUSE_BUTTONS 2U
/* The rows of the pointer's shape, and the pixels of each. */
#define MOUSE_SHAPE 16U

typedef struct
{
    /* The BIOS's mode the plane is for, and whether it is one of pixels. */
    uint8_t mode;
    bool pixels;
    /*
     * The plane: 640 wide, 8 high for each row of text there was at the last
     * reset, or the mode's own; and how far apart its places are across, 2
     * where the screen's pixels are.
     */
    int16_t width;
    int16_t height;
    int16_t step;
    /* What is left of the mickeys that made no whole place, in 1/ratio of one. */
    int16_t rest_x;
    int16_t rest_y;
    /* The pointer on the plane, at its cell's corner in text, and its buttons. */
    int16_t x;
    int16_t y;
    uint16_t buttons;
    /* 0005h's and 0006h's counts since each last asked, and where the last one was. */
    uint16_t presses[MOUSE_BUTTONS];
    uint16_t releases[MOUSE_BUTTONS];
    int16_t pressed_x[MOUSE_BUTTONS];
    int16_t pressed_y[MOUSE_BUTTONS];
    int16_t released_x[MOUSE_BUTTONS];
    int16_t released_y[MOUSE_BUTTONS];
    /* Mickeys since 000Bh last read them, and since the reset: the handler's SI and DI. */
    int16_t motion_x;
    int16_t motion_y;
    int16_t running_x;
    int16_t running_y;
    /* 000Fh's mickeys a cell of 8 pixels, across and down. */
    uint16_t ratio_x;
    uint16_t ratio_y;
    /* 001Ah's sensitivities and threshold, which 001Bh gives back. */
    uint16_t speeds[3];
    /*
     * 0007h's and 0008h's ranges, which hold the pointer in a mode of pixels
     * (D3MOU), and in a window are kept alone (D1MOU).
     */
    int16_t range[4];
    /* 0001h's and 0002h's count: 0 shown, below hidden. mouse_pointer.c draws it in pixels. */
    int16_t shown;
    /*
     * 0009h's: which pixels of a row stay, which are turned after, the first
     * the highest bit; and the one of them that is on the pointer's place. How
     * often a shape was set tells the one drawn from the one to draw.
     */
    uint16_t stays[MOUSE_SHAPE];
    uint16_t turned[MOUSE_SHAPE];
    int16_t spot_x;
    int16_t spot_y;
    uint16_t shapes;
    /* 0010h's area, which hides the pointer once it is there: left, top, right, bottom. */
    bool away;
    int16_t away_area[4];
    /* 000Ch's events and handler, the events the handler has not had, and its call. */
    uint16_t mask;
    uint16_t handler_segment;
    uint16_t handler_offset;
    uint16_t pending;
    bool in_call;
    uint32_t called;
} DosMouse;

/* A pixel of a picture, and how many there are across and down. */
typedef struct
{
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
} MousePixel;

/** @brief The driver as at its reset, no handler set, on the plane of the mode the BIOS keeps */
void mouse_start(DosMouse *mouse, Vm *vm);

/** @brief Take the plane of a mode set since the driver last looked */
void mouse_follow_mode(DosMouse *mouse, Vm *vm);

/**
 * @brief A console's pointer record: its cell, @p column and @p row, and the
 *        buttons it holds (MOUSE_LEFT, MOUSE_RIGHT)
 */
void mouse_record(DosMouse *mouse, uint16_t column, uint16_t row, uint16_t buttons);

/** @brief The mouse went @p across and @p down, in its own counts, and holds @p buttons */
void mouse_moved(DosMouse *mouse, Vm *vm, int16_t across, int16_t down, uint16_t buttons);

/** @brief The mouse is on @p pixel of the picture in a window, and holds @p buttons */
void mouse_placed(DosMouse *mouse, Vm *vm, const MousePixel *pixel, uint16_t buttons);

/**
 * @brief INT 33h with @p regs: false for a function not built. 000Ch writes
 *        the handler's address at @p handler_at in the ROM's segment.
 */
bool mouse_call(DosMouse *mouse, Vm *vm, GuestRegs *regs, uint16_t handler_at);

/**
 * @brief Whether the handler is to be called now: events under its mask, none
 *        running, and in text a tick since the last
 */
bool mouse_due(const DosMouse *mouse, uint32_t now);

/**
 * @brief Whether the handler has still to hear of a button: what the mouse did
 *        next waits, or a press and its release are one call with no button down
 */
bool mouse_behind(const DosMouse *mouse);

/** @brief The machine entered the ROM's call of the handler at @p now */
void mouse_entered(DosMouse *mouse, uint32_t now);

/** @brief The handler's registers for the events it has not had, which it now has */
void mouse_arguments(DosMouse *mouse, GuestRegs *regs);

/** @brief The handler returned */
void mouse_returned(DosMouse *mouse);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_MOUSE_H_ */
