/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KNOWN: what a DOS program finds of the settings Windows 95 keeps for a
 * program it knows by name. Copies of it carry such names, as D2APP's did on
 * Windows 95 (D2, W6): its tail, the directory it runs in, and the two
 * titles INT 2Fh 168Eh gives back, the application's and the virtual
 * machine's. /T:text sets the application's title first, as D1TITLE did;
 * /W:n waits n BIOS ticks before the end, so that its window can be read
 * while it runs; /E:n then empties the application's title again and waits
 * n ticks more. /S shows whether it can tell that Windows runs it: what INT
 * 2Fh 1600h and 160Ah leave in AX, and whether its environment has windir=.
 */
#include "kit.h"

const char dos_name[] = "KNOWN";

static char text[80];
static char given[80];

/* The BIOS ticks option @p letter gives, 0 without it. */
static WORD ticks(char letter)
{
    const char *option = dos_option(letter);
    WORD count = 0;
    int i;

    for (i = 0; option != 0 && option[i] >= '0' && option[i] <= '9'; i++) {
        count = (WORD) (count * 10 + (WORD) (option[i] - '0'));
    }

    return count;
}

/* The application's title becomes the one in given[]. */
static void set_title(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x168E);
    regs.dx = 0x0000;
    regs.di = (WORD) given;
    dos_int(0x2F, &regs);
}

static void show_title(const char *tag, WORD which)
{
    DosRegs regs;

    text[0] = '\0';
    dos_regs(&regs, 0x168E);
    regs.dx = which;
    regs.cx = sizeof(text) - 1;
    regs.di = (WORD) text;
    dos_int(0x2F, &regs);
    text[sizeof(text) - 1] = '\0';
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_text("text", text);
    dos_flush();
}

/* Whether the environment of @p psp has a string that begins with windir=, as Windows spells it. */
static WORD has_windir(WORD psp)
{
    static const char name[] = "windir=";
    WORD environment = dos_peekw(psp, 0x2C);
    WORD at = 0;
    WORD i;

    while (dos_peek(environment, at) != 0) {
        i = 0;
        while (name[i] != '\0' && dos_peek(environment, (WORD) (at + i)) == (BYTE) name[i]) {
            i++;
        }
        if (name[i] == '\0') {
            return 1;
        }
        while (dos_peek(environment, at) != 0) {
            at++;
        }
        at++;
    }

    return 0;
}

static void show_windows(WORD psp)
{
    DosRegs regs;

    dos_line("windows");
    dos_regs(&regs, 0x1600);
    dos_int(0x2F, &regs);
    dos_hex("version", regs.ax, 4);
    dos_regs(&regs, 0x160A);
    dos_int(0x2F, &regs);
    dos_hex("known", regs.ax, 4);
    dos_dec("windir", has_windir(psp));
    dos_flush();
}

int dos_main(void)
{
    const char *option;
    DosRegs regs;
    WORD wait = ticks('W');
    WORD emptied = ticks('E');
    WORD count;
    WORD psp;
    int i;

    option = dos_option('T');
    if (option != 0) {
        for (i = 0; option[i] != '\0' && i < (int) sizeof(given) - 1; i++) {
            given[i] = option[i];
        }
        given[i] = '\0';
        set_title();
    }

    dos_regs(&regs, 0x6200);
    dos_int(0x21, &regs);
    psp = regs.bx;

    count = dos_peek(psp, 0x80);
    dos_line("tail");
    dos_dec("len", count);
    dos_ftext("a", psp, 0x81, (WORD) (count > 60 ? 60 : count));
    dos_flush();

    dos_regs(&regs, 0x1900);
    dos_int(0x21, &regs);
    dos_line("cwd");
    dos_dec("drive", regs.ax & 0xFF);
    text[0] = '\0';
    dos_regs(&regs, 0x4700);
    regs.si = (WORD) text;
    dos_int(0x21, &regs);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_text("dir", text);
    dos_flush();

    show_title("title_app", 0x0002);
    show_title("title_vm", 0x0003);
    if (dos_flag('S')) {
        show_windows(psp);
    }
    if (wait != 0) {
        (void) dos_key(wait);
    }
    if (emptied != 0) {
        given[0] = '\0';
        set_title();
        (void) dos_key(emptied);
    }
    dos_end(0);

    return 0;
}
