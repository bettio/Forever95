/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TITLEP N: runs C:\DOS\WINCHILD.EXE, a Win32 console program, then TITLEC,
 * which runs TITLEG; then makes C:\ATN.TXT and waits for C:\GON.TXT, so that
 * its window's titles can be seen as Windows 95 showed TITLE.BAT's (D2's
 * BT1). In a window of its own: "TITLEP - TITLEG" while the grandchild runs,
 * "TITLEP - TITLEC" after it (PROVISIONAL: D2 ran no grandchild), "TITLEP"
 * after TITLEC. Given handles, its window keeps the Win32 child's name to
 * the end (D2's T05, T09, S06).
 */
#include "kit.h"

const char dos_name[] = "TITLEP";

static const char win_child[] = "C:\\DOS\\WINCHILD.EXE";
static const char child[] = "C:\\DOS\\TITLEC.EXE";
static char tail[2] = {0, '\r'};
static BYTE fcb[16] = {0, ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};
static WORD block[7];
static char at[] = "C:\\AT0.TXT";
static char go[] = "C:\\GO0.TXT";

/* Runs @p path with an empty tail: whether EXEC took it. */
static int run(const char *path)
{
    DosRegs regs;

    block[0] = 0;
    block[1] = (WORD) tail;
    block[2] = dos_ds();
    block[3] = (WORD) fcb;
    block[4] = dos_ds();
    block[5] = (WORD) fcb;
    block[6] = dos_ds();
    dos_regs(&regs, 0x4B00);
    regs.dx = (WORD) path;
    regs.bx = (WORD) block;
    dos_int(0x21, &regs);

    return (regs.flags & DOS_CARRY) == 0;
}

/* Until @p path is there, giving the time slice away between looks. */
static void wait_for(const char *path)
{
    DosRegs regs;

    for (;;) {
        dos_regs(&regs, 0x4300);
        regs.dx = (WORD) path;
        dos_int(0x21, &regs);
        if ((regs.flags & DOS_CARRY) == 0) {
            return;
        }
        dos_regs(&regs, 0x1680);
        dos_int(0x2F, &regs);
    }
}

/* Makes @p path, an empty file. */
static void make(const char *path)
{
    DosRegs regs;

    dos_regs(&regs, 0x3C00);
    regs.dx = (WORD) path;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) == 0) {
        regs.bx = regs.ax;
        regs.ax = 0x3E00;
        dos_int(0x21, &regs);
    }
}

int dos_main(void)
{
    char digit = dos_argument()[0];
    int ran;

    at[5] = digit;
    go[5] = digit;
    ran = run(win_child);
    ran = run(child) && ran;
    make(at);
    wait_for(go);
    dos_end(ran ? 0 : 1);

    return 0;
}
