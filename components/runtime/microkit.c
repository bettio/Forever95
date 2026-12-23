/*
 * Copyright 2021, Breakaway Consulting Pty. Ltd.
 * Copyright 2025, UNSW
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * The calls and the event loop follow libmicrokit's (include/microkit.h and
 * src/main.c), changed for Forever95.
 *
 * STYLE EXCEPTION: the public names here are Microkit's (microkit.h).
 */

/*
 * Microkit's interface over the component calls (ADR-176), and the event loop
 * libmicrokit runs: init once, then one wait after another, each handing the
 * protection domain what came, notifications channel by channel from the
 * lowest, or a protected call whose reply goes out with the next wait.
 */

#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "runtime.h"

/* Written when the component is loaded (ADR-177), as Microkit's tool writes them into its images.
 */
char microkit_name[MICROKIT_PD_NAME_LENGTH];
uint64_t microkit_irqs;
uint64_t microkit_notifications;
uint64_t microkit_pps;
uint64_t microkit_ioports;

seL4_Bool microkit_have_signal;
seL4_CPtr microkit_signal_cap;
seL4_MessageInfo_t microkit_signal_msg;

/* A component that answers no calls need not say so. */
__attribute__((weak)) microkit_msginfo protected(microkit_channel ch, microkit_msginfo msginfo)
{
    (void) ch;
    (void) msginfo;

    microkit_dbg_puts("a protected call came to a component that answers none\n");
    __builtin_trap();
}

static char line[COMPONENT_DEBUG_LINE_MAX];
static uint32_t line_length;

static void flush_line(void)
{
    runtime_debug(line, line_length);
    line_length = 0;
}

void microkit_dbg_putc(int c)
{
    if (c == '\n') {
        flush_line();
        return;
    }

    line[line_length++] = (char) c;
    if (line_length == sizeof(line)) {
        flush_line();
    }
}

void microkit_dbg_puts(const char *s)
{
    while (*s != '\0') {
        microkit_dbg_putc(*s++);
    }
}

static void put_number(uint32_t value)
{
    char digits[10];
    uint32_t count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);

    while (count != 0) {
        microkit_dbg_putc(digits[--count]);
    }
}

static bool given(uint64_t channels, microkit_channel ch)
{
    return ch <= MICROKIT_MAX_CHANNEL_ID && (channels & ((uint64_t) 1 << ch)) != 0;
}

/* What libmicrokit does with a channel it was not given: say so, and do nothing. */
static void not_given(const char *call, microkit_channel ch)
{
    microkit_dbg_puts(call);
    microkit_dbg_puts(": channel ");
    put_number(ch);
    microkit_dbg_puts(" was not given\n");
}

void microkit_notify(microkit_channel ch)
{
    if (!given(microkit_notifications, ch)) {
        not_given("microkit_notify", ch);
        return;
    }

    runtime_notify(ch);
}

/*
 * The interrupt's line is let through again (ADR-380); its first
 * acknowledgement the kernel makes itself, when the component first waits,
 * as libmicrokit acknowledges every interrupt once init() has returned.
 */
void microkit_irq_ack(microkit_channel ch)
{
    if (!given(microkit_irqs, ch)) {
        not_given("microkit_irq_ack", ch);
        return;
    }

    runtime_irq_ack(ch);
}

microkit_msginfo microkit_ppcall(microkit_channel ch, microkit_msginfo msginfo)
{
    if (!given(microkit_pps, ch)) {
        not_given("microkit_ppcall", ch);
        return seL4_MessageInfo_new(0, 0, 0, 0);
    }

    microkit_msginfo reply;

    reply.words[0] = runtime_ppcall(ch, msginfo.words[0]);

    return reply;
}

void microkit_deferred_notify(microkit_channel ch)
{
    if (!given(microkit_notifications, ch)) {
        not_given("microkit_deferred_notify", ch);
        return;
    }

    microkit_have_signal = seL4_True;
    microkit_signal_msg = seL4_MessageInfo_new(0, 0, 0, 0);
    microkit_signal_cap = BASE_OUTPUT_NOTIFICATION_CAP + ch;
}

/*
 * Done at once: an interrupt that fires before the entry point returns waits
 * as a notification for the next wait, which is all a deferred one changes.
 */
void microkit_deferred_irq_ack(microkit_channel ch)
{
    if (!given(microkit_irqs, ch)) {
        not_given("microkit_deferred_irq_ack", ch);
        return;
    }

    runtime_irq_ack(ch);
}

/* The lowest channel first, and none looked at in vain: a clock's is often a high one. */
static void handle_notifications(uint64_t channels)
{
    while (channels != 0) {
        uint32_t low = (uint32_t) channels;
        uint32_t high = (uint32_t) (channels >> 32);
        int ch = low != 0 ? __builtin_ctz(low) : 32 + __builtin_ctz(high);

        channels &= channels - 1U;
        notified((microkit_channel) ch);
    }
}

__attribute__((noreturn)) static void handler_loop(void)
{
    bool reply_due = false;
    microkit_msginfo reply = seL4_MessageInfo_new(0, 0, 0, 0);

    for (;;) {
        uint32_t signal = COMPONENT_NO_CHANNEL;

        if (microkit_have_signal) {
            signal = microkit_signal_cap - BASE_OUTPUT_NOTIFICATION_CAP;
            microkit_have_signal = seL4_False;
        }

        RuntimeEvent event = runtime_wait(signal, reply_due ? 1 : 0, reply.words[0]);

        reply_due = false;
        if (event.kind == COMPONENT_EVENT_PROTECTED) {
            microkit_msginfo msginfo;

            msginfo.words[0] = event.second;
            reply = protected(event.first, msginfo);
            reply_due = true;
        } else {
            handle_notifications(((uint64_t) event.second << 32) | event.first);
        }
    }
}

int main(void);

int main(void)
{
    init();
    handler_loop();
}
