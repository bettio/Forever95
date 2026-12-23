/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * LISTS: what a program walks from 52h's list of lists, as MEM does: the
 * memory chain from the word before the list to its last header; the devices
 * from NUL's header in the list to the one whose link says that there is no
 * other; where upper memory's headers start, FFFFh for nowhere, which is what
 * tells MEM that the chain is conventional memory; and the machine's kilobytes
 * above 1 MB, MEM's total of them. Then the flag 34h names, 0 outside DOS, and
 * the area 5D06h does, a resident program's to swap, whose second byte that
 * flag is.
 */
#include "kit.h"

const char dos_name[] = "LISTS";

#define NUL_AT 0x22
#define EXTENDED_AT 0x45
#define UPPER_AT 0x66
#define DEVICE_ATTRIBUTES 4
#define DEVICE_NAME 10
#define NO_DEVICE 0xFFFF
/* More headers than any chain has. */
#define ENOUGH 1000

int dos_main(void)
{
    DosRegs regs;
    WORD list;
    WORD segment;
    WORD at;
    WORD last;
    int walked = 0;

    dos_regs(&regs, 0x5200);
    dos_int(0x21, &regs);
    list = regs.bx;

    segment = dos_peekw(regs.es, (WORD) (list - 2));
    last = segment;
    while (walked < ENOUGH && (dos_peek(segment, 0) == 'M' || dos_peek(segment, 0) == 'Z')) {
        last = segment;
        walked++;
        if (dos_peek(segment, 0) == 'Z') {
            break;
        }
        segment = (WORD) (segment + dos_peekw(segment, 3) + 1);
    }
    dos_line("memory");
    dos_dec("ends", dos_peek(last, 0) == 'Z');
    dos_hex("to", (WORD) (last + dos_peekw(last, 3) + 1), 4);
    dos_flush();

    dos_line("nul");
    dos_hex("attributes", dos_peekw(regs.es, (WORD) (list + NUL_AT + DEVICE_ATTRIBUTES)), 4);
    dos_ftext("name", regs.es, (WORD) (list + NUL_AT + DEVICE_NAME), 8);
    dos_flush();

    segment = regs.es;
    at = (WORD) (list + NUL_AT);
    for (walked = 0; walked < ENOUGH && at != NO_DEVICE; walked++) {
        WORD next = dos_peekw(segment, at);

        segment = dos_peekw(segment, (WORD) (at + 2));
        at = next;
    }
    dos_line("devices");
    dos_dec("ends", at == NO_DEVICE);
    dos_flush();

    dos_line("upper");
    dos_hex("first", dos_peekw(regs.es, (WORD) (list + UPPER_AT)), 4);
    dos_flush();

    dos_line("extended");
    dos_dec("kb", dos_peekw(regs.es, (WORD) (list + EXTENDED_AT)));
    dos_flush();

    dos_regs(&regs, 0x3400);
    dos_int(0x21, &regs);
    segment = regs.es;
    at = regs.bx;
    dos_line("in_dos");
    dos_dec("flag", dos_peek(segment, at));
    dos_flush();
    dos_regs(&regs, 0x5D06);
    dos_int(0x21, &regs);
    dos_line("swap");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_dec("same_segment", regs.ds == segment);
    dos_dec("flag_at", (WORD) (at - regs.si));
    dos_dec("critical", dos_peek(regs.ds, regs.si));
    dos_hex("in_call", regs.cx, 4);
    dos_hex("always", regs.dx, 4);
    dos_flush();
    dos_end(0);

    return 0;
}
