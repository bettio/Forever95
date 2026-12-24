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
#define INPUT_GATHERED_SUITE "input.gathered"
#define INPUT_AFTER_WHEEL_SUITE "input.after_wheel"
#define INPUT_TYPED_AT_START_SUITE "input.typed_at_start"
#define IRQ_INPUT_RING_SUITE "irq.input_ring"
#define IRQ_INPUT_RING_OPEN_SUITE "irq.input_ring_open"

/* Events this suite makes up itself, told apart by their stamps. */
#define RING_PROBE_EVENTS 6U
#define RING_PROBE_FIRST_STAMP 100U

/* The controller's ports, and what the mouse is told through them. */
#define PS2_DATA 0x60
#define PS2_STATUS 0x64
#define PS2_COMMAND 0x64
#define PS2_STATUS_OUTPUT_FULL 0x01
#define PS2_STATUS_INPUT_FULL 0x02
#define PS2_TO_MOUSE 0xD4
#define MOUSE_GET_ID 0xF2
#define MOUSE_SET_RATE 0xF3
#define MOUSE_ACK 0xFA
#define MOUSE_ID_WHEEL 0x03
#define MOUSE_ID_FIVE_BUTTONS 0x04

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

/* The same, but nothing the devices send is taken until the host has sent all of it. */
static void await_host_unheard(void)
{
    discard_serial_input();
    serial_write_line("INPUT_READY:");
    while (!serial_has_byte()) {
    }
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
    case InputPointerWheel:
        serial_write("wheel turn=");
        write_signed(event->u.wheel.turn);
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
 * harness holds the event lines to the test's expected file. With
 * @p together, all of it waits in the devices before any is taken.
 */
static void run_input_events_checks(bool together)
{
    InputRing *ring = input_system_ring();
    InputEvent event;

    /* Anything from before the test, such as the BIOS's own traffic, is not its input. */
    while (input_ring_pop(ring, &event)) {
    }

    InputRingStats before = *input_ring_stats(ring);
    Ps2Keyboard keyboard_before = *i8042_keyboard();
    Ps2Mouse mouse_before = *i8042_mouse();

    if (together) {
        await_host_unheard();
    } else {
        input_suites_await_host();
    }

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

static uint8_t mouse_byte(void)
{
    while ((ioport_inb(PS2_STATUS) & PS2_STATUS_OUTPUT_FULL) == 0) {
    }

    return ioport_inb(PS2_DATA);
}

/* One byte to the mouse, past the driver, and whether it was acknowledged. */
static bool tell_mouse(uint8_t value)
{
    ioport_outb(PS2_COMMAND, PS2_TO_MOUSE);
    while ((ioport_inb(PS2_STATUS) & PS2_STATUS_INPUT_FULL) != 0) {
    }
    ioport_outb(PS2_DATA, value);

    return mouse_byte() == MOUSE_ACK;
}

static uint8_t mouse_id(void)
{
    return tell_mouse(MOUSE_GET_ID) ? mouse_byte() : 0xFF;
}

/*
 * A mouse left sending other packets, as a DOS driver leaves one with five
 * buttons that it told the rates 200, 200 and 80 in a row, sends a wheel's
 * once the driver has started, set as Windows 95 sets it (ADR-631, ADR-634).
 * What the host then injects comes back as from any mouse.
 */
static void run_input_after_wheel_checks(void)
{
    static const uint8_t knock[] = {200, 200, 80};
    bool told = true;

    for (uint32_t i = 0; i < sizeof(knock); i++) {
        told = tell_mouse(MOUSE_SET_RATE) && tell_mouse(knock[i]) && told;
    }
    qemu_test_check("mouse_left_otherwise", told && mouse_id() == MOUSE_ID_FIVE_BUTTONS);

    I8042Devices devices = i8042_init(input_system_ring(), scheduler_ticks);

    qemu_test_check("mouse_has_its_wheel",
                    devices.mouse && devices.mouse_set_up.wheel && mouse_id() == MOUSE_ID_WHEEL);
    qemu_test_check("mouse_set_as_windows_95",
                    devices.mouse_set_up.resolution == PS2_MOUSE_RESOLUTION &&
                        devices.mouse_set_up.rate == PS2_MOUSE_RATE);
    run_input_events_checks(false);
}

/*
 * Keys typed while the driver starts the devices are not taken for what these
 * answer. The host types all along: the first keys wait in the keyboard when
 * the driver starts, and the others come at any moment of the starts that
 * follow. The keyboard and the mouse, its wheel with it, are found each time.
 */
static void run_input_typed_at_start_checks(void)
{
    bool keyboard = true;
    bool mouse = true;

    discard_serial_input();
    irq_mask(I8042_KEYBOARD_IRQ);
    serial_write_line("INPUT_READY:");

    irq_window_enter();
    for (uint32_t i = 0; i < INPUT_QUIET_TICKS; i++) {
        cpu_halt();
    }
    irq_window_leave();
    qemu_test_check("keys_waiting", (ioport_inb(PS2_STATUS) & PS2_STATUS_OUTPUT_FULL) != 0);

    do {
        I8042Devices devices = i8042_init(input_system_ring(), scheduler_ticks);

        keyboard = keyboard && devices.keyboard;
        mouse = mouse && devices.mouse && devices.mouse_set_up.wheel;
    } while (!serial_has_byte());

    qemu_test_check("keyboard_found", keyboard);
    qemu_test_check("mouse_found", mouse);
}

/*
 * A thread's kernel code reaches the ring through steps that each put
 * interrupts back as they found them, on or off, and the ring stays whole
 * however its events went in and out (ADR-353). Half the events go in with
 * interrupts off, half inside an interruptible section, where the devices'
 * top halves may run between any two steps.
 */
static void run_irq_input_ring_checks(void)
{
    InputEvent event;
    bool kept = true;
    bool ordered = true;
    uint32_t taken = 0;

    while (input_system_pop(&event)) {
    }

    memset(&event, 0, sizeof(event));
    event.type = InputKey;

    for (uint32_t i = 0; i < RING_PROBE_EVENTS / 2U; i++) {
        event.timestamp_ticks = RING_PROBE_FIRST_STAMP + i;
        kept = input_system_push(&event) && !cpu_interrupts_enabled() && kept;
    }

    irq_window_enter();
    for (uint32_t i = RING_PROBE_EVENTS / 2U; i < RING_PROBE_EVENTS; i++) {
        event.timestamp_ticks = RING_PROBE_FIRST_STAMP + i;
        kept = input_system_push(&event) && cpu_interrupts_enabled() && kept;
    }
    while (input_system_pop(&event)) {
        ordered = ordered && event.timestamp_ticks == RING_PROBE_FIRST_STAMP + taken;
        taken++;
        kept = kept && cpu_interrupts_enabled();
    }
    irq_window_leave();

    qemu_test_check("input_ring_flag_kept", kept && !cpu_interrupts_enabled());
    qemu_test_check("input_ring_whole", ordered && taken == RING_PROBE_EVENTS);
}

/* The ring itself, asked for where a top half could interrupt its user, is refused. */
static void run_irq_input_ring_open_check(void)
{
    irq_window_enter();
    (void) input_system_ring();
    irq_window_leave();
}

bool input_suites_run(const char *name, const SuiteContext *context)
{
    (void) context;

    if (strcmp(name, INPUT_EVENTS_SUITE) == 0) {
        run_input_events_checks(false);
        return true;
    }

    if (strcmp(name, INPUT_GATHERED_SUITE) == 0) {
        run_input_events_checks(true);
        return true;
    }

    if (strcmp(name, INPUT_AFTER_WHEEL_SUITE) == 0) {
        run_input_after_wheel_checks();
        return true;
    }

    if (strcmp(name, INPUT_TYPED_AT_START_SUITE) == 0) {
        run_input_typed_at_start_checks();
        return true;
    }

    if (strcmp(name, IRQ_INPUT_RING_SUITE) == 0) {
        run_irq_input_ring_checks();
        return true;
    }

    if (strcmp(name, IRQ_INPUT_RING_OPEN_SUITE) == 0) {
        run_irq_input_ring_open_check();
        return true;
    }

    return false;
}
