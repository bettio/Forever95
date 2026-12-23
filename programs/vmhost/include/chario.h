/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's character input (ADR-310): INT 21h 01h, 06h, 07h, 08h, 0Ah, 0Bh,
 * 0Ch, 3300h/3301h and 3Fh on CON, as text or binary (ADR-349), over the
 * BIOS's keyboard buffer.
 * Portable; DOSHOST only.
 */

#ifndef _VMHOST_CHARIO_H_
#define _VMHOST_CHARIO_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dos.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A line DOS reads for 3Fh on CON, as long as its own buffer. */
#define CHARS_LINE 128U

typedef struct
{
    /* An extended key's scan code, which the next byte-reading call gives. */
    bool scan_pending;
    uint8_t scan;
    /* The line 0Ah or 3Fh is reading, kept across the waits for its keys. */
    bool line_active;
    uint8_t line[CHARS_LINE];
    uint8_t line_length;
    uint8_t line_column;
    /*
     * The line's template: 0Ah's caller's buffer as the line before left it,
     * or 3Fh's line before; the place the next template key takes from,
     * whether typing inserts, and F2's or F4's scan code while it waits for
     * the character it looks for.
     */
    uint8_t template_text[CHARS_LINE];
    uint8_t template_length;
    uint8_t template_at;
    bool inserting;
    uint8_t template_wait;
    /* 3Fh's finished line, CR LF after it, and how much of it was handed out. */
    uint8_t cooked[CHARS_LINE + 2U];
    uint16_t cooked_length;
    uint16_t cooked_taken;
    /* The bytes a binary 3Fh has so far, kept across the waits for the rest. */
    uint32_t binary_done;
    /* 0Ch has emptied the buffer for the call it is waiting in. */
    bool flushed;
    /*
     * Whether the call under way reads its keys from handle 0's file, and
     * whether the last byte taken from it was a CR.
     */
    bool redirected;
    bool file_cr;
    /* DOS's BREAK setting (3300h/3301h), and a Ctrl+Break INT 1Bh marked. */
    bool break_on;
    bool break_pending;
} DosChars;

/** @brief What a character call came to */
typedef enum
{
    /* Answered: the registers and flags say it. */
    CharsAnswered,
    /* No key yet: the caller waits and makes the call again. */
    CharsWait,
    /* ^C or Ctrl+Break, echoed: the caller runs INT 23h, which makes the call again. */
    CharsBreak,
    /* Not one of these calls. */
    CharsNotOurs
} chars_call_t;

void chars_start(DosChars *chars);

/**
 * @brief An INT 21h call, if it is one of the character calls
 *
 * @param con Whether BX names CON, for 3Fh
 */
chars_call_t chars_call(DosChars *chars, Vm *vm, Dos *dos, GuestRegs *regs, bool con);

/** @brief DOS's INT 1Bh: Ctrl+Break, which the next call that checks for ^C takes as one */
void chars_ctrl_break(DosChars *chars);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_CHARIO_H_ */
