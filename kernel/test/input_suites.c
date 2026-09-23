/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "input_suites.h"

#include "cpu.h"
#include "i8042.h"
#include "input_system.h"
#include "ioport.h"
#include "irq.h"
#include "libk.h"
#include "qemu_test.h"
#include "scheduler.h"
#include "serial.h"

#define INPUT_EVENTS_SUITE "input.events"

#define COM1_DATA 0x3F8
#define COM1_LINE_STATUS 0x3FD
#define LINE_STATUS_DATA_READY 0x01

/*
 * The host has sent everything once its byte arrives on COM1, but the
 * controller hands the guest one byte per interrupt. Input is complete
 * once this many ticks pass with no new byte.
 */
#define INPUT_QUIET_TICKS 20U

static bool serial_has_byte(void)
{
    return (ioport_inb(COM1_LINE_STATUS) & LINE_STATUS_DATA_READY) != 0;
}

static void discard_serial_input(void)
{
    while (serial_has_byte()) {
        (void) ioport_inb(COM1_DATA);
    }
}

static uint32_t device_bytes(void)
{
    return i8042_keyboard_bytes() + i8042_mouse_bytes();
}

/*
 * The host injects input between INPUT_READY and its byte on COM1. The wait
 * is an interruptible section, so the top halves fill the ring as the
 * bytes arrive, and the ring is only read once it has ended (ADR-080).
 */
static void wait_for_input(void)
{
    irq_window_enter();

    while (!serial_has_byte()) {
        cpu_halt();
    }

    uint32_t seen = device_bytes();
    uint32_t since = scheduler_ticks();

    while (scheduler_ticks() - since < INPUT_QUIET_TICKS) {
        cpu_halt();
        if (device_bytes() != seen) {
            seen = device_bytes();
            since = scheduler_ticks();
        }
    }

    irq_window_leave();
    discard_serial_input();
}

void input_suites_await_host(void)
{
    discard_serial_input();
    serial_write_line("INPUT_READY:");
    wait_for_input();
}

static void write_hex(uint32_t value, uint32_t digits)
{
    static const char hex[] = "0123456789ABCDEF";

    for (uint32_t shift = digits * 4; shift != 0; shift -= 4) {
        serial_putc(hex[(value >> (shift - 4)) & 0xFU]);
    }
}

static void write_signed(int32_t value)
{
    if (value < 0) {
        serial_putc('-');
        serial_write_dec((uint32_t) -value);
        return;
    }

    serial_write_dec((uint32_t) value);
}

static const char *button_name(uint8_t button)
{
    switch (button) {
    case InputButtonLeft:
        return "left";
    case InputButtonRight:
        return "right";
    case InputButtonMiddle:
        return "middle";
    default:
        return "unknown";
    }
}

/* One line per event, in the form the tests' expected files hold. */
static void report_event(const InputEvent *event)
{
    serial_write("INPUT_EVENT: ");

    switch (event->type) {
    case InputKey:
        serial_write("key usage=");
        write_hex(event->u.key.usage, 2);
        serial_write(" scan=");
        write_hex(event->u.key.scan, 4);
        serial_write(event->u.key.pressed ? " down" : " up");
        serial_write(" mods=");
        write_hex(event->u.key.modifiers, 2);
        break;
    case InputPointerMove:
        serial_write("move dx=");
        write_signed(event->u.move.dx);
        serial_write(" dy=");
        write_signed(event->u.move.dy);
        break;
    case InputPointerAbsolute:
        serial_write("absolute x=");
        serial_write_dec(event->u.absolute.x);
        serial_write(" y=");
        serial_write_dec(event->u.absolute.y);
        break;
    case InputPointerButton:
        serial_write("button ");
        serial_write(button_name(event->u.button.button));
        serial_write(event->u.button.pressed ? " down" : " up");
        break;
    default:
        serial_write("unknown");
        break;
    }

    serial_putc('\n');
}

/*
 * Whatever the host injects comes back as generic events, in order, with
 * nothing dropped and no packet or prefix out of step (ADR-081). The
 * harness holds the event lines to the test's expected file.
 */
static void run_input_events_checks(void)
{
    InputRing *ring = input_system_ring();
    InputEvent event;

    /* Anything from before the test, such as the BIOS's own traffic, is not its input. */
    while (input_ring_pop(ring, &event)) {
    }

    InputRingStats before = *input_ring_stats(ring);
    Ps2Keyboard keyboard_before = *i8042_keyboard();
    Ps2Mouse mouse_before = *i8042_mouse();

    input_suites_await_host();

    uint32_t count = 0;
    uint32_t last_stamp = 0;
    bool stamps_ordered = true;

    while (input_ring_pop(ring, &event)) {
        report_event(&event);
        if (count != 0 && event.timestamp_ticks < last_stamp) {
            stamps_ordered = false;
        }
        last_stamp = event.timestamp_ticks;
        count++;
    }

    const InputRingStats *after = input_ring_stats(ring);
    const Ps2Keyboard *keyboard = i8042_keyboard();
    const Ps2Mouse *mouse = i8042_mouse();

    serial_write("INPUT_STATS: events=");
    serial_write_dec(count);
    serial_write(" dropped=");
    serial_write_dec(after->dropped - before.dropped);
    serial_write(" high_water=");
    serial_write_dec(after->high_water);
    serial_write(" keyboard_bytes=");
    serial_write_dec(i8042_keyboard_bytes());
    serial_write(" mouse_bytes=");
    serial_write_dec(i8042_mouse_bytes());
    serial_putc('\n');

    qemu_test_check("input_events", count != 0);
    qemu_test_check("input_dropped", after->dropped == before.dropped);
    qemu_test_check("input_keyboard_in_step", keyboard->resyncs == keyboard_before.resyncs &&
                                                  keyboard->unknown == keyboard_before.unknown);
    qemu_test_check("input_mouse_in_step", mouse->desyncs == mouse_before.desyncs &&
                                               mouse->overflows == mouse_before.overflows);
    qemu_test_check("input_timestamps", stamps_ordered);
    qemu_test_check("input_kernel_ticks", scheduler_stats()->kernel_ticks == 0);
}

bool input_suites_run(const char *name, const SuiteContext *context)
{
    (void) context;

    if (strcmp(name, INPUT_EVENTS_SUITE) == 0) {
        run_input_events_checks();
        return true;
    }

    return false;
}
