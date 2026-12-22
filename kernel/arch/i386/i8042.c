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

#define DEVICE_RESET 0xFFU
#define DEVICE_SET_DEFAULTS 0xF6U
#define DEVICE_ENABLE_REPORTING 0xF4U
#define DEVICE_SET_RATE 0xF3U
#define DEVICE_GET_ID 0xF2U
#define DEVICE_GET_STATUS 0xE9U
#define DEVICE_SET_RESOLUTION 0xE8U
#define DEVICE_ACK 0xFAU
#define DEVICE_TEST_PASSED 0xAAU

/* What a mouse that sends the standard three-byte packets calls itself. */
#define MOUSE_ID_STANDARD 0x00U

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

/* A device command answered by an acknowledgement, the mouse's through the controller. */
static bool device_command(bool to_mouse, uint8_t value)
{
    if (to_mouse && !command(COMMAND_TO_MOUSE)) {
        return false;
    }

    uint8_t answer;

    return write_data(value) && read_data(&answer) && answer == DEVICE_ACK;
}

/* A mouse command and the byte that goes with it, each acknowledged. */
static bool mouse_setting(uint8_t value, uint8_t argument)
{
    return device_command(true, value) && device_command(true, argument);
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

/*
 * The mouse sending standard packets, whatever the system before this one
 * left it sending: a DOS mouse driver may have asked for a wheel's four-byte
 * ones, which only a reset ends.
 */
static bool standard_mouse(void)
{
    uint8_t answer;

    if (!device_command(true, DEVICE_GET_ID) || !read_data(&answer)) {
        return false;
    }
    if (answer == MOUSE_ID_STANDARD) {
        return true;
    }

    return device_command(true, DEVICE_RESET) && read_slowly(&answer) &&
           answer == DEVICE_TEST_PASSED && read_data(&answer) && answer == MOUSE_ID_STANDARD;
}

/*
 * The mouse set up as Windows 95's driver sets it up (Q112's run, from QEMU's
 * record of it): 8 counts a millimetre and 40 reports a second. How many
 * counts a report holds decides which movements SPI_SETMOUSE's thresholds
 * take further, so with the mouse's own defaults, 4 and 100, the hand would
 * have to go five times as fast (PROVISIONAL: no real mouse has been heard
 * from; QEMU's keeps the numbers and does nothing with them). A mouse that
 * takes neither still points.
 */
static bool start_mouse(I8042Devices *devices)
{
    uint8_t status;

    if (!command(COMMAND_ENABLE_MOUSE) || !device_command(true, DEVICE_SET_DEFAULTS) ||
        !standard_mouse()) {
        return false;
    }

    (void) mouse_setting(DEVICE_SET_RESOLUTION, I8042_MOUSE_RESOLUTION);
    (void) mouse_setting(DEVICE_SET_RATE, I8042_MOUSE_RATE);
    if (!device_command(true, DEVICE_GET_STATUS) || !read_data(&status) ||
        !read_data(&devices->mouse_resolution) || !read_data(&devices->mouse_rate)) {
        flush();
    }

    return device_command(true, DEVICE_ENABLE_REPORTING);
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

I8042Devices i8042_init(InputRing *ring, i8042_clock_t clock)
{
    I8042Devices devices = {false, false, false, 0, 0};
    uint8_t config;

    controller.ring = ring;
    controller.clock = clock;
    ps2_keyboard_init(&controller.keyboard);
    ps2_mouse_init(&controller.mouse);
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

    devices.keyboard =
        command(COMMAND_ENABLE_KEYBOARD) && device_command(false, DEVICE_ENABLE_REPORTING);
    devices.mouse = start_mouse(&devices);

    if (devices.keyboard) {
        config |= CONFIG_KEYBOARD_IRQ;
    }
    if (devices.mouse) {
        config |= CONFIG_MOUSE_IRQ;
    }

    if (!command(COMMAND_WRITE_CONFIG) || !write_data(config)) {
        devices.keyboard = false;
        devices.mouse = false;
        return devices;
    }
    flush();

    if (devices.keyboard) {
        irq_register(I8042_KEYBOARD_IRQ, top_half, NULL);
        irq_unmask(I8042_KEYBOARD_IRQ);
    }
    if (devices.mouse) {
        irq_register(I8042_MOUSE_IRQ, top_half, NULL);
        irq_unmask(I8042_MOUSE_IRQ);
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
