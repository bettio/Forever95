/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The BIOS's keyboard (ADR-309): what INT 9 makes of the bytes port 60h
 * gives, into the data area's buffer and flags, and INT 16h, which programs
 * read keys through. Portable; DOSHOST only.
 */

#ifndef _VMHOST_KEYBOARD_H_
#define _VMHOST_KEYBOARD_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief What INT 16h made of a call */
typedef enum
{
    /* Answered: the registers and flags say it. */
    KeyboardAnswered,
    /* A read with no key yet: the caller waits and makes the call again. */
    KeyboardWait,
    /* Not a function of INT 16h's: the registers stay as they were. */
    KeyboardNotOurs
} keyboard_call_t;

/**
 * @brief The byte INT 9 read from port 60h, taken as the BIOS's INT 9 takes
 *        it: a prefix, the shift and lock flags, or a key into the buffer
 *
 * @return Whether it was Ctrl+Break, after which INT 9 calls INT 1Bh
 */
bool keyboard_byte(Vm *vm, uint8_t byte);

/** @brief INT 16h's functions, AH as the BIOS reads it */
keyboard_call_t keyboard_call(Vm *vm, GuestRegs *regs);

/** @brief Whether the buffer has room for a key */
bool keyboard_room(Vm *vm);

/** @brief DOS's read of a key, as INT 16h 00h gives it, if one is there; taken or only looked at */
bool keyboard_take(Vm *vm, uint16_t *code_out);
bool keyboard_peek(Vm *vm, uint16_t *code_out);

/** @brief Every key in the buffer dropped */
void keyboard_flush(Vm *vm);

/**
 * @brief A character into the buffer as the key that gives it: the first
 *        whose plain, Shift or Ctrl code does, else a key with scan code 0
 *
 * @return False when the buffer is full
 */
bool keyboard_put_char(Vm *vm, uint8_t c);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_KEYBOARD_H_ */
