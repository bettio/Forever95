/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "i8042.h"

#include <stddef.h>

#include "input_gather.h"
#include "ioport.h"
#include "irq.h"
#include "pit.h"

#define DATA_PORT 0x60
#define STATUS_PORT 0x64
#define COMMAND_PORT 0x64

#define STATUS_OUTPUT_FULL 0x01U
#define STATUS_INPUT_FULL 0x02U
#define STATUS_FROM_MOUSE 0x20U

#define COMMAND_READ_CONFIG 0x20U
#define COMMAND_WRITE_CONFIG 0x60U
#define COMMAND_DISABLE_MOUSE 0xA7U
#define COMMAND_ENABLE_MOUSE 0xA8U
#define COMMAND_DISABLE_KEYBOARD 0xADU
#define COMMAND_ENABLE_KEYBOARD 0xAEU
#define COMMAND_TO_MOUSE 0xD4U

#define CONFIG_KEYBOARD_IRQ 0x01U
#define CONFIG_MOUSE_IRQ 0x02U
#define CONFIG_KEYBOARD_CLOCK_OFF 0x10U
#define CONFIG_MOUSE_CLOCK_OFF 0x20U
#define CONFIG_TRANSLATE 0x40U

#define DEVICE_ENABLE_REPORTING 0xF4U
#define DEVICE_ACK 0xFAU

/*
 * Polls, not a clock: the controller answers within microseconds when it is
 * there at all, and these are far longer than that on any 386.
 */
#define POLL_LIMIT 100000U
#define FLUSH_LIMIT 64U

/* A mouse tests itself for up to half a second after a reset: this many of the timer's ticks. */
#define RESET_TICKS (PIT_TICK_HZ * 3U / 4U)

/* More bytes than one interrupt can have queued, so a top half is bounded. */
#define DRAIN_LIMIT 16U

typedef struct
{
    InputRing *ring;
    i8042_clock_t clock;
    Ps2Keyboard keyboard;
    Ps2Mouse mouse;
    InputGather gather;
    uint32_t keyboard_bytes;
    uint32_t mouse_bytes;
} I8042;

/* There is one controller, and its top halves need it from interrupt context. */
static I8042 controller;

static bool wait_writable(void)
{
    for (uint32_t i = 0; i < POLL_LIMIT; i++) {
        if ((ioport_inb(STATUS_PORT) & STATUS_INPUT_FULL) == 0) {
            return true;
        }
    }

    return false;
}

static bool wait_readable(void)
{
    for (uint32_t i = 0; i < POLL_LIMIT; i++) {
        if ((ioport_inb(STATUS_PORT) & STATUS_OUTPUT_FULL) != 0) {
            return true;
        }
    }

    return false;
}

static bool command(uint8_t value)
{
    if (!wait_writable()) {
        return false;
    }

    ioport_outb(COMMAND_PORT, value);
    return true;
}

static bool write_data(uint8_t value)
{
    if (!wait_writable()) {
        return false;
    }

    ioport_outb(DATA_PORT, value);
    return true;
}

static bool read_data(uint8_t *out)
{
    if (!wait_readable()) {
        return false;
    }

    *out = ioport_inb(DATA_PORT);
    return true;
}

static void flush(void)
{
    for (uint32_t i = 0; i < FLUSH_LIMIT; i++) {
        if ((ioport_inb(STATUS_PORT) & STATUS_OUTPUT_FULL) == 0) {
            return;
        }
        (void) ioport_inb(DATA_PORT);
    }
}

/* The keys that were on their way come before the keyboard's acknowledgement, and go. */
static bool start_keyboard(void)
{
    uint8_t answer = 0;

    if (!command(COMMAND_ENABLE_KEYBOARD) || !write_data(DEVICE_ENABLE_REPORTING)) {
        return false;
    }
    for (uint32_t i = 0; i < FLUSH_LIMIT && answer != DEVICE_ACK; i++) {
        if (!read_data(&answer)) {
            return false;
        }
    }

    return answer == DEVICE_ACK;
}

/*
 * A byte the mouse takes its time over, waited for by the timer's own count,
 * since no interrupt is taken yet: each time the count starts again is a tick.
 */
static bool read_slowly(uint8_t *out)
{
    uint32_t divisor;
    uint32_t last = pit_elapsed(&divisor);

    for (uint32_t ticks = 0; ticks < RESET_TICKS;) {
        if ((ioport_inb(STATUS_PORT) & STATUS_OUTPUT_FULL) != 0) {
            *out = ioport_inb(DATA_PORT);
            return true;
        }

        uint32_t now = pit_elapsed(&divisor);

        if (now < last) {
            ticks++;
        }
        last = now;
    }

    return false;
}

/* The way to the mouse that ps2_mouse_start sets it up by, through the controller. */
static bool tell_mouse(void *context, uint8_t byte)
{
    uint8_t answer;

    (void) context;

    return command(COMMAND_TO_MOUSE) && write_data(byte) && read_data(&answer) &&
           answer == DEVICE_ACK;
}

static bool hear_mouse(void *context, uint8_t *out, bool slowly)
{
    (void) context;

    return slowly ? read_slowly(out) : read_data(out);
}

static void drop_mouse(void *context)
{
    (void) context;

    flush();
}

static bool start_mouse(Ps2MouseSetUp *out)
{
    static const Ps2MousePort port = {tell_mouse, hear_mouse, drop_mouse, NULL};

    return command(COMMAND_ENABLE_MOUSE) && ps2_mouse_start(&port, out);
}

static void push(InputEvent *event)
{
    InputEvent ready[INPUT_GATHER_EVENTS_MAX];

    event->timestamp_ticks = controller.clock();

    size_t count = input_gather_take(&controller.gather, event, ready);

    for (size_t i = 0; i < count; i++) {
        input_ring_push(controller.ring, &ready[i]);
    }
}

static void feed(uint8_t status, uint8_t byte)
{
    if ((status & STATUS_FROM_MOUSE) != 0) {
        InputEvent events[PS2_MOUSE_EVENTS_MAX];

        controller.mouse_bytes++;
        size_t count = ps2_mouse_feed(&controller.mouse, byte, events);
        for (size_t i = 0; i < count; i++) {
            push(&events[i]);
        }
        return;
    }

    InputEvent event = {0};

    controller.keyboard_bytes++;
    if (ps2_keyboard_feed(&controller.keyboard, byte, &event.u.key) == Ps2KeyboardKey) {
        event.type = InputKey;
        push(&event);
    }
}

/*
 * Both lines share the one output buffer, whose status says which device a
 * byte came from, so either line's interrupt drains whatever is there. The
 * moves among it are one movement (ADR-631).
 */
static void top_half(uint32_t line, void *context, const TrapFrame *frame)
{
    (void) line;
    (void) context;
    (void) frame;

    for (uint32_t i = 0; i < DRAIN_LIMIT; i++) {
        uint8_t status = ioport_inb(STATUS_PORT);

        if ((status & STATUS_OUTPUT_FULL) == 0) {
            break;
        }

        feed(status, ioport_inb(DATA_PORT));
    }

    InputEvent move;

    if (input_gather_end(&controller.gather, &move)) {
        input_ring_push(controller.ring, &move);
    }
}

static void open_line(I8042Devices *devices, uint32_t line)
{
    irq_register(line, top_half, NULL);
    irq_unmask(line);
    devices->lines |= (uint16_t) (1U << line);
}

I8042Devices i8042_init(InputRing *ring, i8042_clock_t clock)
{
    I8042Devices devices = {0};
    uint8_t config;

    controller.ring = ring;
    controller.clock = clock;
    ps2_keyboard_init(&controller.keyboard);
    input_gather_init(&controller.gather);

    /* Quiet both devices, so nothing they send is taken for an answer. */
    if (!command(COMMAND_DISABLE_KEYBOARD) || !command(COMMAND_DISABLE_MOUSE)) {
        return devices;
    }
    flush();

    if (!command(COMMAND_READ_CONFIG) || !read_data(&config)) {
        return devices;
    }

    /* Interrupts stay off in the controller until both devices are set up. */
    config &= (uint8_t) ~(CONFIG_KEYBOARD_IRQ | CONFIG_MOUSE_IRQ | CONFIG_KEYBOARD_CLOCK_OFF |
                          CONFIG_MOUSE_CLOCK_OFF);
    config |= CONFIG_TRANSLATE;

    if (!command(COMMAND_WRITE_CONFIG) || !write_data(config)) {
        return devices;
    }
    devices.controller = true;

    devices.keyboard = start_keyboard();
    /* The keyboard holds what is typed: a key would be taken for something the mouse says. */
    (void) command(COMMAND_DISABLE_KEYBOARD);
    flush();
    devices.mouse = start_mouse(&devices.mouse_set_up);
    (void) command(COMMAND_ENABLE_KEYBOARD);
    ps2_mouse_init(&controller.mouse, devices.mouse_set_up.wheel);

    config |= CONFIG_KEYBOARD_IRQ;
    if (devices.mouse) {
        config |= CONFIG_MOUSE_IRQ;
    }

    if (!command(COMMAND_WRITE_CONFIG) || !write_data(config)) {
        devices.keyboard = false;
        devices.mouse = false;
        return devices;
    }
    flush();

    /*
     * A keyboard is heard whether or not it answered. The firmware that shows
     * a USB one as this controller's may pass its keys on and say nothing.
     */
    open_line(&devices, I8042_KEYBOARD_IRQ);
    if (devices.mouse) {
        open_line(&devices, I8042_MOUSE_IRQ);
    }

    return devices;
}

const Ps2Keyboard *i8042_keyboard(void)
{
    return &controller.keyboard;
}

const Ps2Mouse *i8042_mouse(void)
{
    return &controller.mouse;
}

uint32_t i8042_keyboard_bytes(void)
{
    return controller.keyboard_bytes;
}

uint32_t i8042_mouse_bytes(void)
{
    return controller.mouse_bytes;
}
