/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The component calls (component_abi.h, ADR-176): the only way a component
 * reaches the kernel. A component is no Win32 program, so every other ID it
 * could send, a system DLL's or a private call's, is refused, and so is a
 * component call that breaks the calls' rules; a refusal ends the component.
 */

#include "component.h"

#include "libk.h"
#include "scheduler.h"
#include "serial.h"
#include "thread.h"
#include "user_access.h"

/* The line a component writes, its framing and name included, as one serial line. */
#define COMPONENT_OUTPUT_MARKER "COMPONENT_OUT: "

__attribute__((noreturn)) static void refuse(const Component *component, const char *reason,
                                             uint32_t value)
{
    serial_write("COMPONENT: ");
    serial_write(component->name);
    serial_write(" refused ");
    serial_write(reason);
    serial_write_hex8(value);
    serial_putc('\n');

    process_stop();
}

/*
 * One line, which nothing in it can end early or turn into another: a line
 * break or any other control character becomes a question mark, so a
 * component can never start a line of its own on the serial line (ADR-029's
 * reasoning for programs).
 */
static void serve_debug(const Component *component, const TrapFrame *frame)
{
    char text[COMPONENT_DEBUG_LINE_MAX];
    uint32_t length = frame->edx < sizeof(text) ? frame->edx : sizeof(text);

    if (!user_copy_from(process_space_of(component->process), text, frame->ecx, length)) {
        refuse(component, "debug text at ", frame->ecx);
    }

    serial_write(COMPONENT_OUTPUT_MARKER);
    serial_write(component->name);
    serial_write(": ");
    for (uint32_t i = 0; i < length; i++) {
        char c = text[i];

        serial_putc(c >= ' ' && c != 0x7F ? c : '?');
    }
    serial_putc('\n');
}

/*
 * A notification sets the other end's bit, which stays until that component
 * waits, however many come before: Microkit's notifications are binary
 * semaphores. One to a component not started yet waits for it; one to a
 * component that has ended, or whose entry another has taken, reaches nobody.
 */
static void deliver(const ComponentLink *link)
{
    Component *peer = link->peer;

    if (!peer->in_use || peer->generation != link->peer_generation || peer->ended) {
        return;
    }

    peer->pending |= (uint64_t) 1 << link->peer_id;

    Thread *waiter = wait_queue_pop(&peer->waiting);

    if (waiter != NULL) {
        scheduler_wake(waiter, 0);
    }
}

static void notify(Component *component, uint32_t channel)
{
    if (channel >= COMPONENT_CHANNELS || (component->notifies & ((uint64_t) 1 << channel)) == 0) {
        refuse(component, "channel ", channel);
    }

    deliver(&component->links[channel]);
}

/*
 * What libmicrokit's loop does in one system call: the deferred notification
 * goes out, then the component waits for whatever comes next, notifications
 * all at once. Its first wait is when its init() has returned: it is ready.
 */
static void serve_wait(Component *component, TrapFrame *frame)
{
    if (frame->ebx != 0) {
        refuse(component, "a reply to no call: ", frame->edx);
    }
    if (frame->ecx != COMPONENT_NO_CHANNEL) {
        notify(component, frame->ecx);
    }

    component->ready = true;
    while (component->pending == 0) {
        thread_wait_for_component(&component->waiting);
    }

    uint64_t channels = component->pending;

    component->pending = 0;
    frame->eax = COMPONENT_EVENT_NOTIFIED;
    frame->ecx = (uint32_t) channels;
    frame->edx = (uint32_t) (channels >> 32);
}

void component_calls_serve(TrapFrame *frame)
{
    Component *component = component_of(process_current());

    switch (frame->eax) {
    case COMPONENT_CALL_WAIT:
        serve_wait(component, frame);
        return;

    case COMPONENT_CALL_NOTIFY:
        notify(component, frame->ecx);
        frame->eax = 0;
        return;

    case COMPONENT_CALL_DEBUG:
        serve_debug(component, frame);
        frame->eax = 0;
        return;

    default:
        refuse(component, "syscall ", frame->eax);
    }
}
