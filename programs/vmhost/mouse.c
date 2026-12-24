/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 33h as Windows 95's DOS box answered it, D1MOU in a window (ANSWERS-D1
 * section 13; PROVISIONAL, one sample): a two-button PS/2 mouse of the
 * driver's version 8.30, the pointer at a cell's corner on a plane of 640 by
 * 200, (320,96) after a reset, 000Bh's and the handler's mickeys by 000Fh's
 * ratio (8 and 16 a cell), ranges kept but not holding the pointer, no cursor
 * drawn into video memory. Each call answers AX as D1MOU saw it: FFFFh at a
 * reset, the buttons from 0005h and 0006h, kept otherwise. On a screen of
 * more rows a reset makes the plane higher, 8 for each row (PROVISIONAL:
 * D1MOU had 25). The state 0016h and 0017h keep in the program's memory is
 * as long as Windows 95's (D3DOS), what is in it this driver's own.
 *
 * And as it answered D3MOU in modes of pixels, which have the whole screen
 * (ADR-360): the plane 640 wide and the mode's lines high, even places alone
 * where the screen has 320, 2048 by 2048 in VESA's modes; (320,100) after a
 * reset in 13h; 0004h's place held by the ranges, which can go past the plane.
 * There the mouse's movements come, not the pointer's place: by 000Fh's ratio
 * they move it, and what makes no whole place waits for the next. A mode set
 * with no reset after it has its own plane at once, the pointer in its middle
 * (PROVISIONAL: every one of D3MOU's was reset); the handler hears of every
 * movement, the pointer held or not, as often as they come (PROVISIONAL).
 */
#include "mouse.h"

#define OFFSET_MASK 0xFFFFU
#define ROM_SEGMENT 0xF000U

/* The plane, and a cell of it. */
#define PLANE_WIDTH 640
#define PLANE_HEIGHT 200
#define CELL 8
/* VESA's modes have one plane, whatever their size. */
#define VESA_PLANE 2048

/*
 * The BIOS data area's mode, its columns, its rows less one, 0 in one from
 * before they were kept there, for 25, and a row's lines.
 */
#define DATA_SEGMENT 0x0040U
#define DATA_MODE 0x49U
#define DATA_COLUMNS 0x4AU
#define DATA_ROWS 0x84U
#define DATA_HEIGHT 0x85U

/* The modes of text, and what the BIOS keeps for one of VESA's. */
#define MODE_TEXT 0x03U
#define MODE_LAST_TEXT 0x03U
#define MODE_MONOCHROME 0x07U
#define MODE_VESA 0xFFU
#define COLUMNS_WIDE 40U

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
/* 002Ah's kind of mouse, a PS/2, and 0031h's furthest place, whatever the mode (D3MOU). */
#define KIND_PS2 0x0004U
#define FURTHEST 0x0400U

/* 000Fh's ratio is the mickeys of this many pixels. */
#define RATIO_PIXELS 8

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

static int16_t held_in(int32_t value, int16_t least, int16_t most)
{
    if (value > most) {
        value = most;
    }

    return (int16_t) (value < least ? least : value);
}

/* Where a place is held: by the plane's edge and its cells in text, by the ranges in pixels. */
static int16_t held_x(const DosMouse *mouse, int32_t value)
{
    if (!mouse->pixels) {
        return on_plane(value, mouse->width);
    }

    return held_in(value, mouse->range[0], mouse->range[1]);
}

static int16_t held_y(const DosMouse *mouse, int32_t value)
{
    if (!mouse->pixels) {
        return on_plane(value, mouse->height);
    }

    return held_in(value, mouse->range[2], mouse->range[3]);
}

/* The place across as a program reads it: a screen of 320 has every other one. */
static uint16_t shown_x(const DosMouse *mouse, int16_t x)
{
    return (uint16_t) (x - x % mouse->step);
}

/* The plane of the mode the BIOS keeps, all of it the range, the pointer in its middle. */
static void take_plane(DosMouse *mouse, Vm *vm)
{
    uint8_t mode = MODE_TEXT;
    uint8_t last_row = 0;
    uint16_t columns = 0;
    uint16_t lines = 0;

    (void) cpu_low_read(vm, DATA_SEGMENT, DATA_MODE, &mode, 1);
    (void) cpu_low_read(vm, DATA_SEGMENT, DATA_ROWS, &last_row, 1);
    (void) cpu_low_read16(vm, DATA_SEGMENT, DATA_COLUMNS, &columns);
    (void) cpu_low_read16(vm, DATA_SEGMENT, DATA_HEIGHT, &lines);
    mouse->mode = mode;
    mouse->pixels = mode > MODE_LAST_TEXT && mode != MODE_MONOCHROME;
    mouse->width = PLANE_WIDTH;
    mouse->step = 1;
    if (!mouse->pixels) {
        mouse->height = (int16_t) (last_row == 0 ? PLANE_HEIGHT : (last_row + 1) * CELL);
    } else if (mode == MODE_VESA) {
        mouse->width = VESA_PLANE;
        mouse->height = VESA_PLANE;
    } else {
        mouse->height = (int16_t) ((last_row + 1) * lines);
        mouse->step = columns == COLUMNS_WIDE ? 2 : 1;
    }
    mouse->range[0] = 0;
    mouse->range[1] = (int16_t) (mouse->width - 1);
    mouse->range[2] = 0;
    mouse->range[3] = (int16_t) (mouse->height - 1);
    mouse->rest_x = 0;
    mouse->rest_y = 0;
    mouse->x = held_x(mouse, mouse->width / 2);
    mouse->y = held_y(mouse, mouse->height / 2);
}

/* A mode set since the driver last looked has a plane of its own. */
void mouse_follow_mode(DosMouse *mouse, Vm *vm)
{
    uint8_t mode = mouse->mode;

    if (cpu_low_read(vm, DATA_SEGMENT, DATA_MODE, &mode, 1) && mode != mouse->mode) {
        take_plane(mouse, vm);
    }
}

/*
 * The pointer until a program gives one of its own: an arrow like the
 * desktop's, black outside and white inside. Windows 95's has another shape.
 */
static const uint16_t arrow_stays[MOUSE_SHAPE] = {0x7FFF, 0x3FFF, 0x1FFF, 0x0FFF, 0x07FF, 0x03FF,
                                                  0x01FF, 0x00FF, 0x007F, 0x003F, 0x001F, 0x00FF,
                                                  0x087F, 0x187F, 0x3C3F, 0x7E7F};
static const uint16_t arrow_turned[MOUSE_SHAPE] = {0x0000, 0x0000, 0x4000, 0x6000, 0x7000, 0x7800,
                                                   0x7C00, 0x7E00, 0x7F00, 0x7F80, 0x7E00, 0x7600,
                                                   0x6300, 0x4300, 0x0180, 0x0000};

static void take_arrow(DosMouse *mouse)
{
    for (uint32_t row = 0; row < MOUSE_SHAPE; row++) {
        mouse->stays[row] = arrow_stays[row];
        mouse->turned[row] = arrow_turned[row];
    }
    mouse->spot_x = 0;
    mouse->spot_y = 0;
    mouse->shapes++;
}

/* 0009h: BX and CX the pixel on the pointer's place, ES:DX its rows, those that stay first. */
static void take_shape(DosMouse *mouse, Vm *vm, const GuestRegs *regs)
{
    uint32_t at = cpu_offset(vm, regs->edx);

    if (!cpu_read(vm, regs->es, at, mouse->stays, sizeof(mouse->stays)) ||
        !cpu_read(vm, regs->es, cpu_offset(vm, at + sizeof(mouse->stays)), mouse->turned,
                  sizeof(mouse->turned))) {
        take_arrow(mouse);
        return;
    }
    mouse->spot_x = (int16_t) (regs->ebx & OFFSET_MASK);
    mouse->spot_y = (int16_t) (regs->ecx & OFFSET_MASK);
    mouse->shapes++;
}

/*
 * 0010h's area hides the pointer that is in it or comes there, as 0002h does,
 * and is forgotten then, or at the next 0001h (PROVISIONAL: the driver's
 * documentation, no probe has asked).
 */
static void look_at_area(DosMouse *mouse)
{
    if (mouse->away && mouse->x >= mouse->away_area[0] && mouse->y >= mouse->away_area[1] &&
        mouse->x <= mouse->away_area[2] && mouse->y <= mouse->away_area[3]) {
        mouse->shown--;
        mouse->away = false;
    }
}

/* All of a reset but the plane. */
static void reset(DosMouse *mouse)
{
    take_arrow(mouse);
    mouse->away = false;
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
    mouse->shown = -1;
    mouse->mask = 0;
    mouse->pending = 0;
}

void mouse_start(DosMouse *mouse, Vm *vm)
{
    mouse->buttons = 0;
    mouse->speeds[0] = 50;
    mouse->speeds[1] = 50;
    mouse->speeds[2] = 0;
    mouse->handler_segment = 0;
    mouse->handler_offset = 0;
    mouse->in_call = false;
    mouse->called = 0;
    reset(mouse);
    take_plane(mouse, vm);
}

static void count_mickeys(DosMouse *mouse, int16_t across, int16_t down)
{
    mouse->motion_x = (int16_t) (mouse->motion_x + across);
    mouse->motion_y = (int16_t) (mouse->motion_y + down);
    mouse->running_x = (int16_t) (mouse->running_x + across);
    mouse->running_y = (int16_t) (mouse->running_y + down);
    mouse->pending |= MOVED;
}

static void take_buttons(DosMouse *mouse, uint16_t buttons)
{
    for (uint32_t button = 0; button < MOUSE_BUTTONS; button++) {
        uint16_t bit = (uint16_t) (1U << button);

        if ((buttons & bit) != 0 && (mouse->buttons & bit) == 0) {
            mouse->presses[button]++;
            mouse->pressed_x[button] = mouse->x;
            mouse->pressed_y[button] = mouse->y;
            mouse->pending |= button == 0 ? LEFT_PRESSED : RIGHT_PRESSED;
        } else if ((buttons & bit) == 0 && (mouse->buttons & bit) != 0) {
            mouse->releases[button]++;
            mouse->released_x[button] = mouse->x;
            mouse->released_y[button] = mouse->y;
            mouse->pending |= button == 0 ? LEFT_RELEASED : RIGHT_RELEASED;
        }
    }
    mouse->buttons = buttons & (MOUSE_LEFT | MOUSE_RIGHT);
}

void mouse_record(DosMouse *mouse, uint16_t column, uint16_t row, uint16_t buttons)
{
    int16_t x = on_plane((int32_t) column * CELL, mouse->width);
    int16_t y = on_plane((int32_t) row * CELL, mouse->height);

    if (x != mouse->x || y != mouse->y) {
        count_mickeys(mouse, (int16_t) ((x - mouse->x) / CELL * (int16_t) mouse->ratio_x),
                      (int16_t) ((y - mouse->y) / CELL * (int16_t) mouse->ratio_y));
        mouse->x = x;
        mouse->y = y;
    }
    take_buttons(mouse, buttons);
}

/* The whole places @p mickeys make with what was left, and what is left now. */
static int32_t places(int16_t *rest, int16_t mickeys, uint16_t ratio)
{
    int32_t all = *rest + (int32_t) mickeys * RATIO_PIXELS;
    int32_t whole = all / ratio;

    *rest = (int16_t) (all - whole * ratio);

    return whole;
}

void mouse_moved(DosMouse *mouse, Vm *vm, int16_t across, int16_t down, uint16_t buttons)
{
    mouse_follow_mode(mouse, vm);
    if (across != 0 || down != 0) {
        count_mickeys(mouse, across, down);
        mouse->x = held_x(mouse, mouse->x + places(&mouse->rest_x, across, mouse->ratio_x));
        mouse->y = held_y(mouse, mouse->y + places(&mouse->rest_y, down, mouse->ratio_y));
        look_at_area(mouse);
    }
    take_buttons(mouse, buttons);
}

/*
 * In a window the desktop's pointer is seen, and the driver's goes where it
 * is, the mickeys being those of the way there, as in a window of text
 * (PROVISIONAL: D3 moved the mouse on the whole screen alone).
 */
void mouse_placed(DosMouse *mouse, Vm *vm, const MousePixel *pixel, uint16_t buttons)
{
    mouse_follow_mode(mouse, vm);
    if (mouse->pixels && pixel->width != 0 && pixel->height != 0) {
        int16_t x = held_x(mouse, (int32_t) pixel->x * mouse->width / pixel->width);
        int16_t y = held_y(mouse, (int32_t) pixel->y * mouse->height / pixel->height);

        if (x != mouse->x || y != mouse->y) {
            int32_t across = (x - mouse->x) * (int32_t) mouse->ratio_x / RATIO_PIXELS;
            int32_t down = (y - mouse->y) * (int32_t) mouse->ratio_y / RATIO_PIXELS;

            count_mickeys(mouse, (int16_t) across, (int16_t) down);
            mouse->x = x;
            mouse->y = y;
            mouse->rest_x = 0;
            mouse->rest_y = 0;
            look_at_area(mouse);
        }
    }
    take_buttons(mouse, buttons);
}

/*
 * 0007h and 0008h, the two ends in either order, as the driver's documentation
 * has it; and a pointer outside a range that holds it comes in at once
 * (PROVISIONAL: D3MOU placed it by 0004h after each).
 */
static void set_range(DosMouse *mouse, uint32_t at, int16_t one, int16_t other)
{
    mouse->range[at] = one < other ? one : other;
    mouse->range[at + 1U] = one < other ? other : one;
    if (mouse->pixels) {
        mouse->x = held_x(mouse, mouse->x);
        mouse->y = held_y(mouse, mouse->y);
    }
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
        set_word(&regs->ecx, shown_x(mouse, mouse->pressed_x[button]));
        set_word(&regs->edx, (uint16_t) mouse->pressed_y[button]);
        mouse->presses[button] = 0;
    } else {
        set_word(&regs->ebx, mouse->releases[button]);
        set_word(&regs->ecx, shown_x(mouse, mouse->released_x[button]));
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
    bool in_call = mouse->in_call;
    uint32_t called = mouse->called;
    uint16_t buttons = mouse->buttons;
    uint16_t shapes = mouse->shapes;

    if (!cpu_read(vm, regs->es, cpu_offset(vm, regs->edx), mouse, sizeof(*mouse))) {
        return;
    }
    mouse->in_call = in_call;
    mouse->called = called;
    mouse->buttons = buttons;
    mouse->shapes = (uint16_t) (shapes + 1U);
    (void) handler_set(mouse, vm, mouse->mask, mouse->handler_segment, mouse->handler_offset,
                       handler_at);
}

bool mouse_call(DosMouse *mouse, Vm *vm, GuestRegs *regs, uint16_t handler_at)
{
    uint16_t mask = mouse->mask;

    mouse_follow_mode(mouse, vm);
    switch (regs->eax & OFFSET_MASK) {
    case 0x0000:
    case 0x0021:
        reset(mouse);
        take_plane(mouse, vm);
        set_word(&regs->eax, PRESENT);
        set_word(&regs->ebx, MOUSE_BUTTONS);
        return true;
    case 0x0001:
        if (mouse->shown < 0) {
            mouse->shown++;
        }
        mouse->away = false;
        return true;
    case 0x0002:
        mouse->shown--;
        return true;
    case 0x0003:
        set_word(&regs->ebx, mouse->buttons);
        set_word(&regs->ecx, shown_x(mouse, mouse->x));
        set_word(&regs->edx, (uint16_t) mouse->y);
        return true;
    case 0x0004:
        mouse->x = held_x(mouse, (int16_t) (regs->ecx & OFFSET_MASK));
        mouse->y = held_y(mouse, (int16_t) (regs->edx & OFFSET_MASK));
        look_at_area(mouse);
        return true;
    case 0x0005:
    case 0x0006:
        button_call(mouse, regs, (regs->eax & OFFSET_MASK) == 0x0005);
        return true;
    case 0x0007:
    case 0x0008:
        set_range(mouse, (regs->eax & OFFSET_MASK) == 0x0007 ? 0U : 2U,
                  (int16_t) (regs->ecx & OFFSET_MASK), (int16_t) (regs->edx & OFFSET_MASK));
        return true;
    case 0x0009:
        take_shape(mouse, vm, regs);
        return true;
    /* The pointer's look in text, which the console's window has instead. */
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
    case 0x0010:
        mouse->away_area[0] = (int16_t) (regs->ecx & OFFSET_MASK);
        mouse->away_area[1] = (int16_t) (regs->edx & OFFSET_MASK);
        mouse->away_area[2] = (int16_t) (regs->esi & OFFSET_MASK);
        mouse->away_area[3] = (int16_t) (regs->edi & OFFSET_MASK);
        mouse->away = true;
        look_at_area(mouse);
        return true;
    case 0x0015:
        set_word(&regs->ebx, STATE_SIZE);
        return true;
    case 0x0016:
        state_save(mouse, vm, regs);
        return true;
    case 0x0017:
        state_restore(mouse, vm, regs, handler_at);
        return true;
    /* What was left of the mickeys was in the old ratio's parts. */
    case 0x000F:
        if ((regs->ecx & OFFSET_MASK) != 0) {
            mouse->ratio_x = (uint16_t) (regs->ecx & OFFSET_MASK);
            mouse->rest_x = 0;
        }
        if ((regs->edx & OFFSET_MASK) != 0) {
            mouse->ratio_y = (uint16_t) (regs->edx & OFFSET_MASK);
            mouse->rest_y = 0;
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
    /* The plane's last place; BX is 0 for a driver that is on. */
    case 0x0026:
        set_word(&regs->ebx, 0);
        set_word(&regs->ecx, (uint16_t) (mouse->width - 1));
        set_word(&regs->edx, (uint16_t) (mouse->height - 1));
        return true;
    /* The count of 0001h and 0002h, the cursor's hot spot, and the kind of mouse. */
    case 0x002A:
        set_word(&regs->eax, (uint16_t) mouse->shown);
        set_word(&regs->ebx, (uint16_t) mouse->spot_x);
        set_word(&regs->ecx, (uint16_t) mouse->spot_y);
        set_word(&regs->edx, KIND_PS2);
        return true;
    /* The first and the last places (PROVISIONAL: asked with no range set). */
    case 0x0031:
        set_word(&regs->eax, 0);
        set_word(&regs->ebx, 0);
        set_word(&regs->ecx, FURTHEST);
        set_word(&regs->edx, FURTHEST);
        return true;
    default:
        return false;
    }
}

bool mouse_due(const DosMouse *mouse, uint32_t now)
{
    return (mouse->pending & mouse->mask) != 0 && !mouse->in_call &&
           (mouse->pixels || mouse->called == 0 || now - mouse->called >= CALL_INTERVAL);
}

bool mouse_behind(const DosMouse *mouse)
{
    return (mouse->pending & mouse->mask & ~MOVED) != 0;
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
    set_word(&regs->ecx, shown_x(mouse, mouse->x));
    set_word(&regs->edx, (uint16_t) mouse->y);
    set_word(&regs->esi, (uint16_t) mouse->running_x);
    set_word(&regs->edi, (uint16_t) mouse->running_y);
    mouse->pending = 0;
}

void mouse_returned(DosMouse *mouse)
{
    mouse->in_call = false;
}
