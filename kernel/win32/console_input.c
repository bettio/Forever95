/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "console_input.h"

#include <stddef.h>

#include "libk.h"

#define VK_CANCEL 0x03U
#define VK_SHIFT 0x10U
#define VK_CONTROL 0x11U
#define VK_C 0x43U

#define CTRL_Z 0x1AU
/* Enter's "\r\n" always fits behind the longest line. */
#define LINE_TEXT (CONSOLE_INPUT_LINE - 2U)

void console_input_init(ConsoleInput *input)
{
    memset(input, 0, sizeof(*input));
    input->mode = CONSOLE_INPUT_DEFAULT_MODE;
}

uint32_t console_input_count(const ConsoleInput *input)
{
    return input->count;
}

uint32_t console_input_push(ConsoleInput *input, const ConsoleRecord *records, uint32_t count)
{
    uint32_t room = CONSOLE_INPUT_RECORDS - input->count;
    uint32_t taken = count < room ? count : room;

    for (uint32_t i = 0; i < taken; i++) {
        uint32_t at = (input->head + input->count) % CONSOLE_INPUT_RECORDS;

        input->records[at] = records[i];
        input->count++;
    }

    return taken;
}

uint32_t console_input_peek(const ConsoleInput *input, ConsoleRecord *out, uint32_t count)
{
    uint32_t copied = count < input->count ? count : input->count;

    for (uint32_t i = 0; i < copied; i++) {
        out[i] = input->records[(input->head + i) % CONSOLE_INPUT_RECORDS];
    }

    return copied;
}

uint32_t console_input_take(ConsoleInput *input, ConsoleRecord *out, uint32_t count)
{
    uint32_t taken = console_input_peek(input, out, count);

    console_input_drop(input, taken);

    return taken;
}

const ConsoleRecord *console_input_at(const ConsoleInput *input, uint32_t index)
{
    return &input->records[(input->head + index) % CONSOLE_INPUT_RECORDS];
}

void console_input_drop(ConsoleInput *input, uint32_t count)
{
    uint32_t dropped = count < input->count ? count : input->count;

    input->head = (input->head + dropped) % CONSOLE_INPUT_RECORDS;
    input->count -= dropped;
}

static void reset_line(ConsoleInput *input)
{
    input->line_length = 0;
    input->line_taken = 0;
    input->line_done = false;
}

void console_input_flush(ConsoleInput *input)
{
    input->head = 0;
    input->count = 0;
    reset_line(input);
}

static void make_record(ConsoleRecord *out, uint16_t vk, uint16_t scan, bool down, uint8_t ch,
                        uint32_t control)
{
    memset(out, 0, sizeof(*out));
    out->type = CONSOLE_RECORD_KEY;
    out->key_down = down ? 1U : 0U;
    out->repeat = 1;
    out->vk = vk;
    out->scan = scan;
    out->ch = ch;
    out->control = control;
}

static uint32_t ctrl_flag(const ConsoleInput *input)
{
    if (input->ctrl_scan == 0) {
        return 0;
    }

    return input->ctrl_right ? CONSOLE_KEY_RIGHT_CTRL : CONSOLE_KEY_LEFT_CTRL;
}

static uint32_t shift_flag(const ConsoleInput *input)
{
    return input->shift_scan != 0 ? CONSOLE_KEY_SHIFT : 0;
}

/*
 * A key pressed or released while Shift or Ctrl is held comes with the
 * modifier released before it and pressed again after it, each record
 * saying the state the modifier leaves (Q57CON's `rec` lines 1-6 and 11-16).
 * With both held, each is wrapped around the key in turn, Shift first
 * (PROVISIONAL: Q57CON held one at a time).
 */
static void queue_key(ConsoleInput *input, const ConsoleKey *key, uint32_t locks)
{
    uint32_t held = shift_flag(input) | ctrl_flag(input);
    uint32_t ctrl_enhanced = input->ctrl_right ? CONSOLE_KEY_ENHANCED : 0;
    uint32_t enhanced = key->extended ? CONSOLE_KEY_ENHANCED : 0;
    ConsoleRecord made[5];
    uint32_t count = 0;

    if (input->shift_scan != 0) {
        make_record(&made[count++], VK_SHIFT, input->shift_scan, false, 0,
                    locks | (held & ~CONSOLE_KEY_SHIFT));
    }
    if (input->ctrl_scan != 0) {
        make_record(&made[count++], VK_CONTROL, input->ctrl_scan, false, 0,
                    locks | (held & ~ctrl_flag(input)) | ctrl_enhanced);
    }
    make_record(&made[count++], key->vk, key->scan, key->down, key->ch, locks | held | enhanced);
    if (input->shift_scan != 0) {
        make_record(&made[count++], VK_SHIFT, input->shift_scan, true, 0, locks | held);
    }
    if (input->ctrl_scan != 0) {
        make_record(&made[count++], VK_CONTROL, input->ctrl_scan, true, 0,
                    locks | held | ctrl_enhanced);
    }
    console_input_push(input, made, count);
}

console_key_result_t console_input_key(ConsoleInput *input, const ConsoleKey *key)
{
    uint32_t locks = key->locks & CONSOLE_KEY_LOCKS;

    if (key->vk == VK_SHIFT) {
        input->shift_scan = key->down ? key->scan : 0;
        return ConsoleKeyNone;
    }
    if (key->vk == VK_CONTROL) {
        input->ctrl_scan = key->down ? key->scan : 0;
        input->ctrl_right = key->down && key->extended;
        return ConsoleKeyNone;
    }

    /* Processed input keeps Ctrl+C and Ctrl+Break out of the records, both
     * their press and their release (PROVISIONAL: Q57CON read Ctrl+C with
     * processing off). */
    if ((input->mode & CONSOLE_INPUT_PROCESSED) != 0) {
        if (key->vk == VK_CANCEL) {
            return key->down ? ConsoleKeyBreak : ConsoleKeyNone;
        }
        if (key->vk == VK_C && input->ctrl_scan != 0) {
            return key->down ? ConsoleKeyCtrlC : ConsoleKeyNone;
        }
    }
    queue_key(input, key, locks);

    return ConsoleKeyQueued;
}

static void echo_bytes(ConsoleScreen *echo, const char *bytes, uint32_t count)
{
    if (echo != NULL) {
        console_screen_write(echo, (const uint8_t *) bytes, count);
    }
}

static void edit(ConsoleInput *input, uint8_t ch, ConsoleScreen *echo)
{
    if (ch == '\r') {
        input->line[input->line_length++] = '\r';
        input->line[input->line_length++] = '\n';
        input->line_done = true;
        echo_bytes(echo, "\r\n", 2);
        return;
    }
    if (ch == '\b') {
        if (input->line_length > 0) {
            input->line_length--;
            echo_bytes(echo, "\b \b", 3);
        }
        return;
    }
    /* A full line takes nothing more but Enter (PROVISIONAL). */
    if (input->line_length < LINE_TEXT) {
        input->line[input->line_length++] = ch;
        echo_bytes(echo, (const char *) &ch, 1);
    }
}

bool console_input_cook(ConsoleInput *input, ConsoleScreen *echo)
{
    while (!input->line_done && input->count != 0) {
        ConsoleRecord record;

        console_input_take(input, &record, 1);
        if (record.type == CONSOLE_RECORD_KEY && record.key_down != 0 && record.ch != 0) {
            edit(input, (uint8_t) record.ch, echo);
        }
    }

    return input->line_done;
}

uint32_t console_input_take_line(ConsoleInput *input, uint8_t *out, uint32_t size, bool file)
{
    if (!input->line_done) {
        return 0;
    }
    if (file && input->line_taken == 0 && input->line[0] == CTRL_Z) {
        reset_line(input);
        return 0;
    }

    uint32_t left = input->line_length - input->line_taken;
    uint32_t copied = size < left ? size : left;

    memcpy(out, input->line + input->line_taken, copied);
    input->line_taken += copied;
    if (input->line_taken == input->line_length) {
        reset_line(input);
    }

    return copied;
}

uint32_t console_input_take_chars(ConsoleInput *input, uint8_t *out, uint32_t size)
{
    uint32_t copied = 0;

    while (copied < size && input->count != 0) {
        ConsoleRecord record;

        console_input_take(input, &record, 1);
        if (record.type == CONSOLE_RECORD_KEY && record.key_down != 0 && record.ch != 0) {
            out[copied++] = (uint8_t) record.ch;
        }
    }

    return copied;
}
