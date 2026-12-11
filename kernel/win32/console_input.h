/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CONSOLE_INPUT_H_
#define _CONSOLE_INPUT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "console_screen.h"

/*
 * A console's input: the records ReadConsoleInputA hands out, made from the
 * keys the console's window receives, and the line a cooked read edits and
 * echoes. The records follow the rule Q57CON measured on Windows 95; the
 * editing follows its typed line. Pure, so the host holds it to Q57CON's
 * trace.
 */

#define CONSOLE_INPUT_RECORDS 128U
#define CONSOLE_INPUT_LINE 256U

/* SetConsoleMode's input bits. */
#define CONSOLE_INPUT_PROCESSED 0x01U
#define CONSOLE_INPUT_LINE_MODE 0x02U
#define CONSOLE_INPUT_ECHO 0x04U
#define CONSOLE_INPUT_WINDOW 0x08U
#define CONSOLE_INPUT_MOUSE 0x10U
#define CONSOLE_INPUT_MODES 0x1FU
/* Q57CON's `mode` line: processed, line, echo and mouse input. */
#define CONSOLE_INPUT_DEFAULT_MODE 0x17U

/* INPUT_RECORD's EventType for a key, and for the pointer (a DOS host's raw records only). */
#define CONSOLE_RECORD_KEY 1U
#define CONSOLE_RECORD_MOUSE 2U

/* KEY_EVENT_RECORD's dwControlKeyState bits. */
#define CONSOLE_KEY_RIGHT_CTRL 0x04U
#define CONSOLE_KEY_LEFT_CTRL 0x08U
#define CONSOLE_KEY_SHIFT 0x10U
#define CONSOLE_KEY_NUM_LOCK 0x20U
#define CONSOLE_KEY_SCROLL_LOCK 0x40U
#define CONSOLE_KEY_CAPS_LOCK 0x80U
#define CONSOLE_KEY_LOCKS 0xE0U
#define CONSOLE_KEY_ENHANCED 0x100U

/* INPUT_RECORD's layout, with the KEY_EVENT_RECORD a console's keys fill. */
typedef struct
{
    uint16_t type;
    uint16_t reserved;
    uint32_t key_down;
    uint16_t repeat;
    uint16_t vk;
    uint16_t scan;
    uint16_t ch;
    uint32_t control;
} ConsoleRecord;

_Static_assert(sizeof(ConsoleRecord) == 20, "INPUT_RECORD's size");
_Static_assert(offsetof(ConsoleRecord, key_down) == 4, "KEY_EVENT_RECORD's place");
_Static_assert(offsetof(ConsoleRecord, ch) == 14, "uChar's place");
_Static_assert(offsetof(ConsoleRecord, control) == 16, "dwControlKeyState's place");

/* A key as the console's window received it. */
typedef struct
{
    uint16_t vk;
    uint16_t scan;
    bool down;
    bool extended;
    /* The character the key makes with the modifiers held, or 0. */
    uint8_t ch;
    /* The lock bits of dwControlKeyState. */
    uint32_t locks;
} ConsoleKey;

typedef enum
{
    ConsoleKeyQueued,
    ConsoleKeyNone,
    ConsoleKeyCtrlC,
    ConsoleKeyBreak
} console_key_result_t;

typedef struct
{
    ConsoleRecord records[CONSOLE_INPUT_RECORDS];
    uint32_t head;
    uint32_t count;
    uint32_t mode;
    /* The scan codes of the Shift and Ctrl keys held, 0 while up. */
    uint16_t shift_scan;
    uint16_t ctrl_scan;
    bool ctrl_right;
    /* The line a cooked read edits, and how much of a finished one was read. */
    uint8_t line[CONSOLE_INPUT_LINE];
    uint32_t line_length;
    uint32_t line_taken;
    bool line_done;
} ConsoleInput;

/**
 * @brief An empty input in Windows 95's default mode
 */
void console_input_init(ConsoleInput *input);

/**
 * @brief How many records wait
 */
uint32_t console_input_count(const ConsoleInput *input);

/**
 * @brief Queue records, as WriteConsoleInputA does
 *
 * Records past the queue's room are dropped (PROVISIONAL).
 *
 * @return How many were queued
 */
uint32_t console_input_push(ConsoleInput *input, const ConsoleRecord *records, uint32_t count);

/**
 * @brief Copy the oldest records without taking them
 *
 * @return How many were copied
 */
uint32_t console_input_peek(const ConsoleInput *input, ConsoleRecord *out, uint32_t count);

/**
 * @brief Take the oldest records
 *
 * @return How many were taken
 */
uint32_t console_input_take(ConsoleInput *input, ConsoleRecord *out, uint32_t count);

/**
 * @brief The record @p index places after the oldest, which must be waiting
 */
const ConsoleRecord *console_input_at(const ConsoleInput *input, uint32_t index);

/**
 * @brief Drop the oldest records
 */
void console_input_drop(ConsoleInput *input, uint32_t count);

/**
 * @brief Drop every record and the line being edited, as FlushConsoleInputBuffer does
 */
void console_input_flush(ConsoleInput *input);

/**
 * @brief Turn a key the window received into records
 *
 * Shift and Ctrl alone make no record. A key with neither held makes one; a
 * key with one held makes three: the modifier released, the key, the
 * modifier pressed again, for the key's press and for its release alike
 * (Q57CON's 17 `rec` lines). In processed mode Ctrl+C and Ctrl+Break make
 * no record.
 *
 * @return ConsoleKeyQueued when records were queued, ConsoleKeyCtrlC or
 *         ConsoleKeyBreak when those keys are pressed in processed mode, else
 *         ConsoleKeyNone
 */
console_key_result_t console_input_key(ConsoleInput *input, const ConsoleKey *key);

/**
 * @brief Edit the line from the queued records
 *
 * Each pressed key's character joins the line and is echoed onto @p echo;
 * a backspace takes the last one back; Enter ends the line with "\r\n"
 * (Q57CON's `line`, `cursor` and `echo` lines). The backspace echoes
 * "\b \b" (PROVISIONAL: Q57CON typed over the erased cell, so a bare "\b"
 * would have shown the same row).
 *
 * @param echo The page the line is echoed on, or NULL for none
 * @return Whether a line is finished
 */
bool console_input_cook(ConsoleInput *input, ConsoleScreen *echo);

/**
 * @brief Read from a finished line
 *
 * A read shorter than the line leaves the rest for the next one. Read as a
 * file, a line that starts with ^Z reads as nothing, as the end of the
 * input (PROVISIONAL: Windows NT's rule; typing to I02ECHO needs an end).
 *
 * @param file Whether the read is ReadFile's rather than ReadConsoleA's
 * @return How many bytes were read
 */
uint32_t console_input_take_line(ConsoleInput *input, uint8_t *out, uint32_t size, bool file);

/**
 * @brief Read characters without a line, from pressed keys' records
 *
 * @return How many characters were read, 0 when no record made one
 */
uint32_t console_input_take_chars(ConsoleInput *input, uint8_t *out, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _CONSOLE_INPUT_H_ */
