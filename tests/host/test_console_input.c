/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * A console's input against Q57CON's trace, read at run time: the keys of
 * its input phase become the 17 records Windows 95 handed out, and the line
 * typed in its cooked phase reads and echoes as Windows 95's did. Then the
 * cases no trace holds, which the module marks PROVISIONAL.
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "console_input.h"
#include "console_screen.h"
#include "console_trace.h"

#define VK_BACK 0x08U
#define VK_RETURN 0x0DU
#define VK_SHIFT 0x10U
#define VK_CONTROL 0x11U
#define VK_LEFT 0x25U
#define VK_F1 0x70U
#define CTRL_Z 0x1AU

static ConsoleInput input;
static ConsoleCell cells[CONSOLE_SCREEN_MAX_CELLS];
static ConsoleScreen screen;

static void send(uint16_t vk, uint16_t scan, bool down, bool extended, uint8_t ch)
{
    ConsoleKey key = {vk, scan, down, extended, ch, 0};

    console_input_key(&input, &key);
}

static void tap(uint16_t vk, uint16_t scan, uint8_t ch)
{
    send(vk, scan, true, false, ch);
    send(vk, scan, false, false, ch);
}

/*
 * Q57CON.C's input phase, in raw mode. Its first press went to the system
 * menu's loop, which the probe's K03 step had left open with a single Esc
 * (Q27KMENU's rule), so the console saw the keys from A's release on.
 */
static void replay_records(void)
{
    ConsoleRecord peeked[2];
    ConsoleRecord records[24];
    char made[CONSOLE_TRACE_LINE];
    char prefix[64];

    console_input_init(&input);
    input.mode = 0;
    console_input_flush(&input);

    send('A', 0x1E, false, false, 'a');
    send(VK_SHIFT, 0x2A, true, false, 0);
    tap('B', 0x30, 'B');
    send(VK_SHIFT, 0x2A, false, false, 0);
    tap(VK_F1, 0x3B, 0);
    send(VK_LEFT, 0x4B, true, true, 0);
    send(VK_LEFT, 0x4B, false, true, 0);
    send(VK_CONTROL, 0x1D, true, false, 0);
    tap('C', 0x2E, 3);
    send(VK_CONTROL, 0x1D, false, false, 0);

    uint32_t count = console_input_count(&input);
    uint32_t peek_count = console_input_peek(&input, peeked, 2);

    snprintf(made, sizeof(made), "Q57CON|events|r=1|n=%u|pr=1|pn=%u", (unsigned) count,
             (unsigned) peek_count);
    console_trace_expect("events", "Q57CON|events|", made);

    uint32_t read = console_input_take(&input, records, 24);

    snprintf(made, sizeof(made), "Q57CON|read|r=1|n=%u", (unsigned) read);
    console_trace_expect("read", "Q57CON|read|", made);
    for (uint32_t i = 0; i < read; i++) {
        const ConsoleRecord *record = &records[i];

        snprintf(prefix, sizeof(prefix), "Q57CON|rec|i=%u|", (unsigned) i);
        snprintf(made, sizeof(made),
                 "Q57CON|rec|i=%u|type=%u|down=%u|rep=%u|vk=0x%08X|scan=0x%08X|ch=0x%08X|"
                 "ctl=0x%08X",
                 (unsigned) i, (unsigned) record->type, (unsigned) record->key_down,
                 (unsigned) record->repeat, (unsigned) record->vk, (unsigned) record->scan,
                 (unsigned) (record->ch & 0xFFU), (unsigned) record->control);
        console_trace_expect("rec", prefix, made);
    }
    host_expect("the peek took nothing", peeked[0].vk == records[0].vk);
    send('Z', 0x2C, true, false, 'z');
    send('Y', 0x15, true, false, 'y');
    host_expect("at: the oldest first", console_input_at(&input, 1)->vk == 'Y');
    console_input_drop(&input, 1);
    host_expect("drop: the oldest goes", console_input_at(&input, 0)->vk == 'Y');
    console_input_drop(&input, 5);
    snprintf(made, sizeof(made), "Q57CON|left|n=%u|flush=1",
             (unsigned) console_input_count(&input));
    console_trace_expect("left", "Q57CON|left|", made);
}

/* Q57CON.C's cooked phase: "abc", Backspace, "d", Enter, read by ReadConsoleA. */
static void replay_line(void)
{
    uint8_t line[63];
    char shown[24];
    char made[CONSOLE_TRACE_LINE];

    console_screen_init(&screen, cells, CONSOLE_SCREEN_DEFAULT_WIDTH,
                        CONSOLE_SCREEN_DEFAULT_HEIGHT);
    console_input_init(&input);
    input.mode = CONSOLE_INPUT_LINE_MODE | CONSOLE_INPUT_ECHO | CONSOLE_INPUT_PROCESSED;
    console_input_flush(&input);
    console_screen_set_cursor(&screen, 0, 16);

    tap('A', 0x1E, 'a');
    tap('B', 0x30, 'b');
    tap('C', 0x2E, 'c');
    tap(VK_BACK, 0x0E, '\b');
    tap('D', 0x20, 'd');
    tap(VK_RETURN, 0x1C, '\r');

    host_expect("cooked: a line", console_input_cook(&input, &screen));

    uint32_t count = console_input_take_line(&input, line, sizeof(line), false);

    console_trace_chars(line, count, shown);
    snprintf(made, sizeof(made), "Q57CON|line|wait=0x00000000|r=1|n=%u|c=%s|err=kept",
             (unsigned) count, shown);
    console_trace_expect("line", "Q57CON|line|", made);
    console_trace_expect_cursor(&screen, "line");
    console_trace_expect_row(&screen, "echo", 16, 24);
}

static ConsoleRecord key_record(uint16_t vk, bool down, uint8_t ch)
{
    ConsoleRecord record;

    memset(&record, 0, sizeof(record));
    record.type = CONSOLE_RECORD_KEY;
    record.key_down = down ? 1U : 0U;
    record.repeat = 1;
    record.vk = vk;
    record.ch = ch;

    return record;
}

static void type_text(const char *text)
{
    for (const char *at = text; *at != '\0'; at++) {
        ConsoleRecord press = key_record((uint16_t) *at, true, (uint8_t) *at);
        ConsoleRecord release = key_record((uint16_t) *at, false, (uint8_t) *at);

        console_input_push(&input, &press, 1);
        console_input_push(&input, &release, 1);
    }
}

/* What no trace decides: the module's PROVISIONAL rules, held as written. */
static void test_unmeasured(void)
{
    uint8_t out[16];

    console_input_init(&input);
    host_expect_u32("default mode", input.mode, 0x17);
    host_expect_u32(
        "Shift alone",
        (uint32_t) console_input_key(&input, &(ConsoleKey) {VK_SHIFT, 0x2A, true, false, 0, 0}),
        ConsoleKeyNone);
    send(VK_SHIFT, 0x2A, false, false, 0);
    host_expect_u32("modifiers alone queue nothing", console_input_count(&input), 0);

    send(VK_CONTROL, 0x1D, true, false, 0);
    host_expect_u32(
        "processed Ctrl+C",
        (uint32_t) console_input_key(&input, &(ConsoleKey) {'C', 0x2E, true, false, 3, 0}),
        ConsoleKeyCtrlC);
    send('C', 0x2E, false, false, 3);
    send(VK_CONTROL, 0x1D, false, false, 0);
    host_expect_u32("processed Ctrl+C queues nothing", console_input_count(&input), 0);
    host_expect_u32(
        "processed Ctrl+Break",
        (uint32_t) console_input_key(&input, &(ConsoleKey) {0x03, 0x46, true, true, 0, 0}),
        ConsoleKeyBreak);

    console_input_init(&input);
    send('X', 0x2D, true, false, 'x');
    host_expect_u32("lock bits", input.records[0].control, 0);
    console_input_flush(&input);
    console_input_key(&input, &(ConsoleKey) {'X', 0x2D, true, false, 'X', 0x80});
    host_expect_u32("Caps Lock in the state", input.records[0].control, 0x80);

    console_input_flush(&input);
    send(VK_SHIFT, 0x2A, true, false, 0);
    send(VK_CONTROL, 0x1D, true, true, 0);
    send('K', 0x25, true, false, 0x0B);
    host_expect_u32("two held: five records", console_input_count(&input), 5);
    host_expect("two held: right Ctrl's state",
                input.records[2].control == (CONSOLE_KEY_SHIFT | CONSOLE_KEY_RIGHT_CTRL) &&
                    input.records[1].control == (CONSOLE_KEY_SHIFT | CONSOLE_KEY_ENHANCED));

    console_input_init(&input);
    for (uint32_t i = 0; i < CONSOLE_INPUT_RECORDS + 2U; i++) {
        ConsoleRecord record = key_record('Q', true, 'q');

        console_input_push(&input, &record, 1);
    }
    host_expect_u32("a full queue drops the newest", console_input_count(&input),
                    CONSOLE_INPUT_RECORDS);

    console_input_init(&input);
    type_text("hello\r");
    host_expect("short reads: a line", console_input_cook(&input, NULL));
    host_expect_u32("short reads: the first part", console_input_take_line(&input, out, 3, false),
                    3);
    host_expect("short reads: hel", memcmp(out, "hel", 3) == 0);
    host_expect_u32("short reads: the rest", console_input_take_line(&input, out, 16, false), 4);
    host_expect("short reads: lo\\r\\n", memcmp(out, "lo\r\n", 4) == 0);
    host_expect("short reads: the line is gone", !console_input_cook(&input, NULL));

    char ctrl_z[3] = {(char) CTRL_Z, '\r', '\0'};

    type_text(ctrl_z);
    console_input_cook(&input, NULL);
    host_expect_u32("^Z: ReadFile reads nothing", console_input_take_line(&input, out, 16, true),
                    0);
    host_expect("^Z: the line is gone", !input.line_done);
    type_text(ctrl_z);
    console_input_cook(&input, NULL);
    host_expect_u32("^Z: ReadConsoleA reads it", console_input_take_line(&input, out, 16, false),
                    3);

    console_screen_init(&screen, cells, CONSOLE_SCREEN_DEFAULT_WIDTH,
                        CONSOLE_SCREEN_DEFAULT_HEIGHT);
    console_input_init(&input);
    type_text("\b\bab\b");
    host_expect("backspace on an empty line", !console_input_cook(&input, &screen));
    host_expect("backspace: echo erased",
                screen.cursor_x == 1 && cells[0].ch == 'a' && cells[1].ch == ' ');

    console_input_init(&input);
    type_text("ab");
    host_expect_u32("raw: characters", console_input_take_chars(&input, out, 16), 2);
    host_expect("raw: in order", out[0] == 'a' && out[1] == 'b');
    host_expect_u32("raw: none left", console_input_take_chars(&input, out, 16), 0);

    console_input_init(&input);
    for (uint32_t i = 0; i < CONSOLE_INPUT_LINE + 10U; i++) {
        type_text("z");
        console_input_cook(&input, NULL);
    }
    type_text("\r");
    console_input_cook(&input, NULL);
    host_expect_u32("a full line keeps room for Enter", input.line_length, CONSOLE_INPUT_LINE);
}

void test_console_input(void)
{
    host_expect("Q57CON's trace", console_trace_load());
    replay_records();
    replay_line();
    test_unmeasured();
}
