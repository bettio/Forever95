/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MOUSE.EXE: the mouse's driver as D1MOU met it in Windows 95's DOS box
 * (ADR-316), in a window of its own: the resets, the version and the
 * sensitivities, the cell under the pointer read from video memory hidden
 * and shown, 000Fh's ratio and an event handler, then the pointer's moves and
 * clicks its test makes: the handler's calls, the buttons' counts, 000Bh's
 * mickeys, the position, and whether INT 74h ever came.
 */
#include "kit.h"

const char dos_name[] = "MOUSE";

/* The handler's calls the test's pointer makes: the last a right button let go. */
#define RIGHT_RELEASED 0x10
#define FIVE_SECONDS 91

static void mouse(const char *tag, WORD ax, WORD bx, WORD cx, WORD dx, DosRegs *regs)
{
    dos_regs(regs, ax);
    regs->bx = bx;
    regs->cx = cx;
    regs->dx = dx;
    dos_int(0x33, regs);
    dos_show(tag, regs);
}

static void cell_under(const char *tag)
{
    DosRegs regs;
    WORD column;
    WORD row;

    dos_regs(&regs, 0x0003);
    dos_int(0x33, &regs);
    column = (WORD) (regs.cx / 8);
    row = (WORD) (regs.dx / 8);
    dos_line(tag);
    dos_dec("row", row);
    dos_dec("col", column);
    dos_hex("cell", dos_peekw(0xB800, (WORD) ((row * 80 + column) * 2)), 4);
    dos_flush();
}

static void say_ready(void)
{
    static const char ready[] = "MOUSE:ready\r\n";
    DosRegs regs;

    dos_regs(&regs, 0x4000);
    regs.bx = 1;
    regs.cx = sizeof(ready) - 1;
    regs.dx = (WORD) ready;
    dos_int(0x21, &regs);
}

static void counts(void)
{
    DosRegs regs;
    WORD button;

    for (button = 0; button < 2; button++) {
        dos_regs(&regs, 0x0005);
        regs.bx = button;
        dos_int(0x33, &regs);
        dos_line("presses");
        dos_dec("button", button);
        dos_regs_fields(&regs);
        dos_flush();
        dos_regs(&regs, 0x0006);
        regs.bx = button;
        dos_int(0x33, &regs);
        dos_line("releases");
        dos_dec("button", button);
        dos_regs_fields(&regs);
        dos_flush();
    }
}

int dos_main(void)
{
    DosRegs regs;
    WORD from;
    DWORD start;

    dos_hook(0x74, DOS_HANDLER(dos_h74));
    mouse("0000", 0x0000, 0, 0, 0, &regs);
    mouse("0021", 0x0021, 0, 0, 0, &regs);
    mouse("0024", 0x0024, 0, 0, 0, &regs);
    mouse("001b", 0x001B, 0, 0, 0, &regs);
    mouse("0003_start", 0x0003, 0, 0, 0, &regs);
    cell_under("cell_hidden");
    mouse("0001", 0x0001, 0, 0, 0, &regs);
    cell_under("cell_shown");
    mouse("000f", 0x000F, 0, 16, 32, &regs);
    dos_regs(&regs, 0x000C);
    regs.cx = 0x001F;
    regs.es = dos_cs();
    regs.dx = DOS_HANDLER(dos_hmouse);
    dos_int(0x33, &regs);
    from = dos_ring_next;
    say_ready();
    start = dos_ticks();
    while (dos_ticks() - start < FIVE_SECONDS * 4) {
        WORD last = (WORD) (dos_ring_next - 1);

        if (dos_ring_next != from && (dos_ring[(last & (DOS_RING - 1)) * 8 + 1] & RIGHT_RELEASED) != 0) {
            break;
        }
        dos_regs(&regs, 0x1680);
        dos_int(0x2F, &regs);
    }
    dos_regs(&regs, 0x000C);
    regs.cx = 0;
    regs.es = 0;
    regs.dx = 0;
    dos_int(0x33, &regs);
    (void) dos_show_ring("call", from);
    counts();
    mouse("000b", 0x000B, 0, 0, 0, &regs);
    mouse("0003_end", 0x0003, 0, 0, 0, &regs);
    mouse("0002", 0x0002, 0, 0, 0, &regs);
    dos_line("irq12");
    dos_dec("int74", dos_counts[DOS_COUNT_74]);
    dos_flush();
    dos_end(0);

    return 0;
}
