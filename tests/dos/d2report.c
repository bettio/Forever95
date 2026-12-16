/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D2REPORT: what D2's D2APP wrote of its start, line for line, for the tests
 * that hold a start to D2APP's: its path, its tail and the tail's bytes, its
 * file control blocks with AX at its entry, the directory it runs in, its
 * environment, DOS's version and the two titles 168Eh gives back. Its copy
 * on a test's disk is C:\D2\BIN\D2APP.EXE, and like D2's it adds its lines
 * to C:\D2\OUT\D2APP.TXT, whatever its tail. /X:n is its exit code. D2APP's
 * other lines (memory, XMS, EMS, DPMI, the mouse, the screen, its wait) are
 * not written: no test holds them.
 */
#include "kit.h"

const char dos_name[] = "D2APP";

static char own[80];
static char text[80];
static WORD psp;

/* The path at the environment's end, past its strings and the count. */
static void own_path(void)
{
    WORD env = dos_peekw(psp, 0x2C);
    WORD at = 0;
    WORD n = 0;

    while (dos_peek(env, at) != 0) {
        while (dos_peek(env, at) != 0) {
            at++;
        }
        at++;
    }
    /* An empty environment is two NULs; then the count word, then the path. */
    at = (WORD) (at == 0 ? 4 : at + 3);
    while (n < sizeof(own) - 1) {
        BYTE c = dos_peek(env, (WORD) (at + n));

        if (c == 0) {
            break;
        }
        own[n++] = (char) c;
    }
    own[n] = '\0';
}

/* C:\D2\OUT\D2APP.TXT as handle 1, at its end, before the first line. */
static void report_file(void)
{
    static const char path[] = "C:\\D2\\OUT\\D2APP.TXT";
    DosRegs regs;
    WORD file;

    dos_regs(&regs, 0x3D02);
    regs.dx = (WORD) path;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) != 0) {
        dos_regs(&regs, 0x3C00);
        regs.cx = 0;
        regs.dx = (WORD) path;
        dos_int(0x21, &regs);
        if ((regs.flags & DOS_CARRY) != 0) {
            return;
        }
    }
    file = regs.ax;
    dos_regs(&regs, 0x4202);
    regs.bx = file;
    dos_int(0x21, &regs);
    dos_regs(&regs, 0x4600);
    regs.bx = file;
    regs.cx = 1;
    dos_int(0x21, &regs);
    dos_regs(&regs, 0x3E00);
    regs.bx = file;
    dos_int(0x21, &regs);
}

static void show_environment(void)
{
    WORD env = dos_peekw(psp, 0x2C);
    WORD at = 0;
    int count = 0;

    while (dos_peek(env, at) != 0 && count < 60) {
        dos_line("env");
        dos_dec("i", count++);
        dos_ftext("s", env, at, 100);
        dos_flush();
        while (dos_peek(env, at) != 0) {
            at++;
        }
        at++;
    }
    dos_line("envx");
    dos_dec("count", count);
    dos_dec("bytes", at);
    dos_hex("seg", env, 4);
    dos_hex("mcb_owner", dos_peekw((WORD) (env - 1), 1), 4);
    dos_hex("mcb_paras", dos_peekw((WORD) (env - 1), 3), 4);
    dos_flush();
}

/* The application's title, then the virtual machine's, as 168Eh gives them back. */
static void show_title(const char *tag, WORD which)
{
    DosRegs regs;

    text[0] = '\0';
    dos_regs(&regs, 0x168E);
    regs.dx = which;
    regs.cx = sizeof(text);
    regs.di = (WORD) text;
    dos_int(0x2F, &regs);
    text[sizeof(text) - 1] = '\0';
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_text("text", text);
    dos_flush();
}

static int number(const char *digits)
{
    int value = 0;

    while (*digits >= '0' && *digits <= '9') {
        value = value * 10 + (*digits++ - '0');
    }

    return value;
}

int dos_main(void)
{
    DosRegs regs;
    WORD count;
    const char *option;

    psp = dos_entry[9];
    own_path();
    report_file();

    dos_line("run");
    dos_text("own", own);
    dos_hex("psp", psp, 4);
    dos_hex("parent", dos_peekw(psp, 0x16), 4);
    dos_flush();

    count = dos_peek(psp, 0x80);
    dos_line("tail");
    dos_dec("len", count);
    dos_ftext("a", psp, 0x81, (WORD) (count > 60 ? 60 : count));
    dos_flush();
    if (count > 60) {
        dos_line("tail2");
        dos_ftext("b", psp, 0x81 + 60, (WORD) (count - 60));
        dos_flush();
    }
    dos_line("tailhex");
    dos_bytes("bytes", psp, 0x80, (WORD) (count + 2 > 40 ? 40 : count + 2));
    dos_flush();
    dos_line("fcb");
    dos_bytes("one", psp, 0x5C, 12);
    dos_bytes("two", psp, 0x6C, 12);
    dos_hex("ax", dos_entry[0], 4);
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

    show_environment();

    dos_regs(&regs, 0x3000);
    dos_int(0x21, &regs);
    dos_line("ver");
    dos_hex("ax", regs.ax, 4);
    dos_hex("bx", regs.bx, 4);
    dos_hex("cx", regs.cx, 4);
    dos_flush();

    show_title("title_app", 0x0002);
    show_title("title_vm", 0x0003);
    dos_end(0);

    option = dos_option('X');

    return option != 0 ? number(option) : 0;
}
