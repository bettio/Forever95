/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 33h as Windows 95's DOS box answered D1MOU in a window (ANSWERS-D1
 * section 13; PROVISIONAL, one sample): a two-button PS/2 mouse of the
 * driver's version 8.30, the pointer at a cell's corner on a plane of 640 by
 * 200, (320,96) after a reset, 000Bh's and the handler's mickeys by 000Fh's
 * ratio (8 and 16 a cell), ranges kept but not holding the pointer, no cursor
 * drawn into video memory. Each call answers AX as D1MOU saw it: FFFFh at a
 * reset, the buttons from 0005h and 0006h, kept otherwise. On a screen of
 * more rows a reset makes the plane higher, 8 for each row (PROVISIONAL:
 * D1MOU had 25). The state 0016h and 0017h keep in the program's memory is
 * as long as Windows 95's (D3DOS), what is in it this driver's own.
 */
#include "mouse.h"

#define OFFSET_MASK 0xFFFFU
#define ROM_SEGMENT 0xF000U

/* The plane, and a cell of it. */
#define PLANE_WIDTH 640
#define PLANE_HEIGHT 200
#define CELL 8

/* The BIOS data area's rows, less one; 0 in one from before it was kept there, for 25. */
#define DATA_SEGMENT 0x0040U
#define DATA_ROWS 0x84U

/* 000Ch's events: the pointer moved, a button pressed or released. */
#define MOVED 0x01U
#define LEFT_PRESSED 0x02U
#define LEFT_RELEASED 0x04U
#define RIGHT_PRESSED 0x08U
#define RIGHT_RELEASED 0x10U

/* A handler is called at most once a tick of the BIOS's, in milliseconds (D1MOU). */
#define CALL_INTERVAL 55U

/* 0015h's bytes. */
#define STATE_SIZE 0x01A1U

#define PRESENT 0xFFFFU
#define VERSION 0x0830U
#define PS2_IRQ0 0x0400U

static void set_word(uint32_t *reg, uint16_t value)
{
    *reg = (*reg & ~(uint32_t) OFFSET_MASK) | value;
}

static int16_t on_plane(int32_t value, int32_t size)
{
    if (value < 0) {
        return 0;
    }
    if (value > size - CELL) {
        value = size - CELL;
    }

    return (int16_t) (value - value % CELL);
}

static void reset(DosMouse *mouse, int32_t height)
{
    mouse->height = (int16_t) height;
    mouse->x = PLANE_WIDTH / 2;
    mouse->y = on_plane(height / 2, height);
    for (uint32_t button = 0; button < MOUSE_BUTTONS; button++) {
        mouse->presses[button] = 0;
        mouse->releases[button] = 0;
        mouse->pressed_x[button] = 0;
        mouse->pressed_y[button] = 0;
        mouse->released_x[button] = 0;
        mouse->released_y[button] = 0;
    }
    mouse->motion_x = 0;
    mouse->motion_y = 0;
    mouse->running_x = 0;
    mouse->running_y = 0;
    mouse->ratio_x = 8;
    mouse->ratio_y = 16;
    mouse->range[0] = 0;
    mouse->range[1] = PLANE_WIDTH - 1;
    mouse->range[2] = 0;
    mouse->range[3] = (int16_t) (height - 1);
    mouse->shown = -1;
    mouse->mask = 0;
    mouse->pending = 0;
}

void mouse_start(DosMouse *mouse)
{
    mouse->buttons = 0;
    mouse->speeds[0] = 50;
    mouse->speeds[1] = 50;
    mouse->speeds[2] = 0;
    mouse->handler_segment = 0;
    mouse->handler_offset = 0;
    mouse->in_call = false;
    mouse->called = 0;
    reset(mouse, PLANE_HEIGHT);
}

void mouse_record(DosMouse *mouse, uint16_t column, uint16_t row, uint16_t buttons)
{
    int16_t x = on_plane((int32_t) column * CELL, PLANE_WIDTH);
    int16_t y = on_plane((int32_t) row * CELL, mouse->height);

    if (x != mouse->x || y != mouse->y) {
        int16_t across = (int16_t) ((x - mouse->x) / CELL * (int16_t) mouse->ratio_x);
        int16_t down = (int16_t) ((y - mouse->y) / CELL * (int16_t) mouse->ratio_y);

        mouse->motion_x = (int16_t) (mouse->motion_x + across);
        mouse->motion_y = (int16_t) (mouse->motion_y + down);
        mouse->running_x = (int16_t) (mouse->running_x + across);
        mouse->running_y = (int16_t) (mouse->running_y + down);
        mouse->x = x;
        mouse->y = y;
        mouse->pending |= MOVED;
    }
    for (uint32_t button = 0; button < MOUSE_BUTTONS; button++) {
        uint16_t bit = (uint16_t) (1U << button);

        if ((buttons & bit) != 0 && (mouse->buttons & bit) == 0) {
            mouse->presses[button]++;
            mouse->pressed_x[button] = x;
            mouse->pressed_y[button] = y;
            mouse->pending |= button == 0 ? LEFT_PRESSED : RIGHT_PRESSED;
        } else if ((buttons & bit) == 0 && (mouse->buttons & bit) != 0) {
            mouse->releases[button]++;
            mouse->released_x[button] = x;
            mouse->released_y[button] = y;
            mouse->pending |= button == 0 ? LEFT_RELEASED : RIGHT_RELEASED;
        }
    }
    mouse->buttons = buttons & (MOUSE_LEFT | MOUSE_RIGHT);
}

/* 0005h and 0006h: BX's button, its count since it was last asked, where its last one was. */
static void button_call(DosMouse *mouse, GuestRegs *regs, bool presses)
{
    uint16_t button = (uint16_t) (regs->ebx & OFFSET_MASK);

    set_word(&regs->eax, mouse->buttons);
    if (button >= MOUSE_BUTTONS) {
        set_word(&regs->ebx, 0);
        set_word(&regs->ecx, 0);
        set_word(&regs->edx, 0);
        return;
    }
    if (presses) {
        set_word(&regs->ebx, mouse->presses[button]);
        set_word(&regs->ecx, (uint16_t) mouse->pressed_x[button]);
        set_word(&regs->edx, (uint16_t) mouse->pressed_y[button]);
        mouse->presses[button] = 0;
    } else {
        set_word(&regs->ebx, mouse->releases[button]);
        set_word(&regs->ecx, (uint16_t) mouse->released_x[button]);
        set_word(&regs->edx, (uint16_t) mouse->released_y[button]);
        mouse->releases[button] = 0;
    }
}

/* 000Ch: the events in @p mask are @p segment : @p offset's from now on. */
static bool handler_set(DosMouse *mouse, Vm *vm, uint16_t mask, uint16_t segment, uint16_t offset,
                        uint16_t handler_at)
{
    mouse->mask = mask;
    mouse->handler_segment = segment;
    mouse->handler_offset = offset;
    mouse->pending = 0;

    return cpu_low_write16(vm, ROM_SEGMENT, handler_at, offset) &&
           cpu_low_write16(vm, ROM_SEGMENT, (uint16_t) (handler_at + 2U), segment);
}

/*
 * 0016h's state into the program's memory, and 0017h's back. PROVISIONAL:
 * memory that cannot be read changes nothing. A handler's call under way
 * is no part of it.
 */
static void state_save(const DosMouse *mouse, Vm *vm, const GuestRegs *regs)
{
    const uint8_t *from = (const uint8_t *) mouse;
    uint8_t state[STATE_SIZE];

    _Static_assert(sizeof(*mouse) <= STATE_SIZE, "the driver's state is within what 0015h says");
    for (uint32_t at = 0; at < STATE_SIZE; at++) {
        state[at] = at < sizeof(*mouse) ? from[at] : 0;
    }
    (void) cpu_write(vm, regs->es, cpu_offset(vm, regs->edx), state, sizeof(state));
}

static void state_restore(DosMouse *mouse, Vm *vm, const GuestRegs *regs, uint16_t handler_at)
{
    DosMouse kept;

    if (!cpu_read(vm, regs->es, cpu_offset(vm, regs->edx), &kept, sizeof(kept))) {
        return;
    }
    kept.in_call = mouse->in_call;
    kept.called = mouse->called;
    kept.buttons = mouse->buttons;
    *mouse = kept;
    (void) handler_set(mouse, vm, kept.mask, kept.handler_segment, kept.handler_offset, handler_at);
}

bool mouse_call(DosMouse *mouse, Vm *vm, GuestRegs *regs, uint16_t handler_at)
{
    uint16_t mask = mouse->mask;

    switch (regs->eax & OFFSET_MASK) {
    case 0x0000:
    case 0x0021: {
        uint8_t last_row = 0;

        (void) cpu_low_read(vm, DATA_SEGMENT, DATA_ROWS, &last_row, 1);
        reset(mouse, last_row == 0 ? PLANE_HEIGHT : (last_row + 1) * CELL);
        set_word(&regs->eax, PRESENT);
        set_word(&regs->ebx, MOUSE_BUTTONS);
        return true;
    }
    case 0x0001:
        if (mouse->shown < 0) {
            mouse->shown++;
        }
        return true;
    case 0x0002:
        mouse->shown--;
        return true;
    case 0x0003:
        set_word(&regs->ebx, mouse->buttons);
        set_word(&regs->ecx, (uint16_t) mouse->x);
        set_word(&regs->edx, (uint16_t) mouse->y);
        return true;
    case 0x0004:
        mouse->x = on_plane((int16_t) (regs->ecx & OFFSET_MASK), PLANE_WIDTH);
        mouse->y = on_plane((int16_t) (regs->edx & OFFSET_MASK), mouse->height);
        return true;
    case 0x0005:
    case 0x0006:
        button_call(mouse, regs, (regs->eax & OFFSET_MASK) == 0x0005);
        return true;
    case 0x0007:
    case 0x0008: {
        uint32_t at = (regs->eax & OFFSET_MASK) == 0x0007 ? 0U : 2U;

        mouse->range[at] = (int16_t) (regs->ecx & OFFSET_MASK);
        mouse->range[at + 1U] = (int16_t) (regs->edx & OFFSET_MASK);
        return true;
    }
    case 0x000A:
        return true;
    case 0x000B:
        set_word(&regs->ecx, (uint16_t) mouse->motion_x);
        set_word(&regs->edx, (uint16_t) mouse->motion_y);
        mouse->motion_x = 0;
        mouse->motion_y = 0;
        return true;
    case 0x000C:
        return handler_set(mouse, vm, (uint16_t) (regs->ecx & OFFSET_MASK), regs->es,
                           (uint16_t) (regs->edx & OFFSET_MASK), handler_at);
    /* 000Ch that gives back what it replaced. */
    case 0x0014: {
        uint16_t segment = mouse->handler_segment;
        uint16_t offset = mouse->handler_offset;

        (void) handler_set(mouse, vm, (uint16_t) (regs->ecx & OFFSET_MASK), regs->es,
                           (uint16_t) (regs->edx & OFFSET_MASK), handler_at);
        set_word(&regs->ecx, mask);
        set_word(&regs->edx, offset);
        regs->es = segment;
        return true;
    }
    case 0x0015:
        set_word(&regs->ebx, STATE_SIZE);
        return true;
    case 0x0016:
        state_save(mouse, vm, regs);
        return true;
    case 0x0017:
        state_restore(mouse, vm, regs, handler_at);
        return true;
    case 0x000F:
        if ((regs->ecx & OFFSET_MASK) != 0) {
            mouse->ratio_x = (uint16_t) (regs->ecx & OFFSET_MASK);
        }
        if ((regs->edx & OFFSET_MASK) != 0) {
            mouse->ratio_y = (uint16_t) (regs->edx & OFFSET_MASK);
        }
        return true;
    case 0x001A:
        mouse->speeds[0] = (uint16_t) (regs->ebx & OFFSET_MASK);
        mouse->speeds[1] = (uint16_t) (regs->ecx & OFFSET_MASK);
        mouse->speeds[2] = (uint16_t) (regs->edx & OFFSET_MASK);
        return true;
    case 0x001B:
        set_word(&regs->ebx, mouse->speeds[0]);
        set_word(&regs->ecx, mouse->speeds[1]);
        set_word(&regs->edx, mouse->speeds[2]);
        return true;
    case 0x0024:
        set_word(&regs->ebx, VERSION);
        set_word(&regs->ecx, PS2_IRQ0);
        return true;
    default:
        return false;
    }
}

bool mouse_due(const DosMouse *mouse, uint32_t now)
{
    return (mouse->pending & mouse->mask) != 0 && !mouse->in_call &&
           (mouse->called == 0 || now - mouse->called >= CALL_INTERVAL);
}

void mouse_entered(DosMouse *mouse, uint32_t now)
{
    mouse->in_call = true;
    mouse->called = now == 0 ? 1U : now;
}

void mouse_arguments(DosMouse *mouse, GuestRegs *regs)
{
    set_word(&regs->eax, (uint16_t) (mouse->pending & mouse->mask));
    set_word(&regs->ebx, mouse->buttons);
    set_word(&regs->ecx, (uint16_t) mouse->x);
    set_word(&regs->edx, (uint16_t) mouse->y);
    set_word(&regs->esi, (uint16_t) mouse->running_x);
    set_word(&regs->edi, (uint16_t) mouse->running_y);
    mouse->pending = 0;
}

void mouse_returned(DosMouse *mouse)
{
    mouse->in_call = false;
}
