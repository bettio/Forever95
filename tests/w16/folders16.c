/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Every drive's current directory for a 16-bit program: it leaves C:\W16 for
 * D:, a disc with DIR\BIG.TXT on it, through DOS's calls, and names like
 * C:NAME count from the directory it left, for OpenFile and _lopen as for DOS.
 */
#include "kit.h"

const char w16_name[] = "W16FOLD";

#define DRIVE_C 2
#define DRIVE_D 3
#define EXIT_CODE 25

/* A DOS call with DS:DX; 0, or its error. */
static WORD dos(WORD ax, WORD dx)
{
    W16Regs regs;
    unsigned at;

    for (at = 0; at < sizeof(regs); at++) {
        ((BYTE *) &regs)[at] = 0;
    }
    regs.ax = ax;
    regs.dx = dx;
    regs.ds = w16_ds();
    regs.es = w16_ds();
    w16_dos(&regs, W16_DOS3CALL);

    return (regs.flags & 1) != 0 ? regs.ax : 0;
}

static void open(const char *tag, LPCSTR name, UINT mode)
{
    OFSTRUCT o;
    HFILE h;
    unsigned at;

    for (at = 0; at < sizeof(o); at++) {
        ((BYTE *) &o)[at] = 0;
    }
    h = OpenFile(name, &o, mode);
    w16_line("openfile");
    w16_text("case", tag);
    w16_dec("h_ok", h != HFILE_ERROR);
    w16_text("path", (LPCSTR) o.szPathName);
    w16_flush();
}

static void lopen(const char *tag, LPCSTR name)
{
    HFILE h = _lopen(name, OF_READ);

    w16_line("lopen");
    w16_text("case", tag);
    w16_dec("h_ok", h != HFILE_ERROR);
    w16_flush();
    if (h != HFILE_ERROR) {
        _lclose(h);
    }
}

int w16_main(void)
{
    static char folder[] = "DIR";

    dos(0x0E00, DRIVE_D);
    open("c_from_d", "C:DATA\\EXIST.TXT", OF_EXIST);
    open("c_parsed", "c:name.txt", OF_PARSE);
    lopen("c_from_d", "C:DATA\\EXIST.TXT");
    w16_line("cd");
    w16_hex("error", dos(0x3B00, (WORD) folder), 4);
    w16_flush();
    dos(0x0E00, DRIVE_C);
    open("d_from_c", "D:BIG.TXT", OF_EXIST);
    lopen("d_from_c", "D:BIG.TXT");
    open("here", "DATA\\EXIST.TXT", OF_EXIST);

    return EXIT_CODE;
}
