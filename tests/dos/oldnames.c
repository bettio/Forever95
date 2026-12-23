/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * OLDNAMES: names longer than eight and three characters, given to the calls
 * a DOS had before long names: 39h, 3Ah and 3Bh on directories, 3Ch, 3Dh, 41h,
 * 43h, 56h and 5Bh on files, 4Eh's patterns and 4Bh's program. "holds" lines
 * are what the directory then holds, by 714Eh: each name and, where it is a
 * long one, the short one beside it. Everything made is taken away again.
 */
#include "kit.h"

const char dos_name[] = "OLDNAMES";

#define FIND_NAME 0x2C
#define FIND_OTHER 0x130

static const char directory[] = "C:\\longdirectory.extension";
static const char root[] = "C:\\";
static const char first[] = "longfilename.text";
static const char second[] = "othernamenow.moved";
static const char truly_long[] = "A long name.text";
static const char program[] = "tinyprogram.command";
/* mov ax, 4C2Ah; int 21h */
static const BYTE tiny[5] = {0xB8, 0x2A, 0x4C, 0xCD, 0x21};
static BYTE dta[48];
static BYTE found[0x13E];
static char text[80];
static WORD block[7];

static int failed(const DosRegs *regs)
{
    return (regs->flags & DOS_CARRY) != 0;
}

/* A line for @p name: the carry, and the error when it is set. */
static void answer(const char *tag, const char *name, const DosRegs *regs)
{
    dos_line(tag);
    dos_text("name", name);
    dos_dec("cf", failed(regs));
    if (failed(regs)) {
        dos_hex("ax", regs->ax, 4);
    }
}

/* INT 21h @p ax with @p name at DS:DX and @p cx, and its line. */
static WORD on_name(const char *tag, WORD ax, WORD cx, const char *name)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.cx = cx;
    regs.dx = (WORD) name;
    dos_int(0x21, &regs);
    answer(tag, name, &regs);
    if (ax == 0x4300 && !failed(&regs)) {
        dos_hex("attributes", regs.cx, 4);
    }
    dos_flush();

    return failed(&regs) ? 0 : regs.ax;
}

static void close(WORD handle)
{
    DosRegs regs;

    if (handle != 0) {
        dos_regs(&regs, 0x3E00);
        regs.bx = handle;
        dos_int(0x21, &regs);
    }
}

static void write(WORD handle, const BYTE *bytes, WORD count)
{
    DosRegs regs;

    dos_regs(&regs, 0x4000);
    regs.bx = handle;
    regs.cx = count;
    regs.dx = (WORD) bytes;
    dos_int(0x21, &regs);
}

/* 3Dh on @p name, and the start of what is in it. */
static void open_and_read(const char *tag, const char *name)
{
    DosRegs regs;
    WORD handle = on_name(tag, 0x3D00, 0, name);

    if (handle == 0) {
        return;
    }
    dos_regs(&regs, 0x3F00);
    regs.bx = handle;
    regs.cx = 3;
    regs.dx = (WORD) text;
    dos_int(0x21, &regs);
    text[failed(&regs) ? 0 : regs.ax] = '\0';
    dos_line("reads");
    dos_text("text", text);
    dos_flush();
    close(handle);
}

static void holds(void)
{
    static const char all[] = "*.*";
    DosRegs regs;
    WORD handle;

    dos_regs(&regs, 0x714E);
    regs.cx = 0x0037;
    regs.dx = (WORD) all;
    regs.si = 1;
    regs.di = (WORD) found;
    dos_int(0x21, &regs);
    handle = regs.ax;
    while (!failed(&regs)) {
        if (found[FIND_NAME] != '.') {
            dos_line("holds");
            dos_ftext("name", dos_ds(), (WORD) (found + FIND_NAME), 40);
            dos_ftext("other", dos_ds(), (WORD) (found + FIND_OTHER), 13);
            dos_flush();
        }
        dos_regs(&regs, 0x714F);
        regs.bx = handle;
        regs.si = 1;
        regs.di = (WORD) found;
        dos_int(0x21, &regs);
    }
    dos_regs(&regs, 0x71A1);
    regs.bx = handle;
    dos_int(0x21, &regs);
}

static void find(const char *pattern)
{
    DosRegs regs;

    dos_regs(&regs, 0x4E00);
    regs.dx = (WORD) pattern;
    dos_int(0x21, &regs);
    answer("4E", pattern, &regs);
    if (!failed(&regs)) {
        dos_ftext("found", dos_ds(), (WORD) (dta + 0x1E), 13);
    }
    dos_flush();
}

static void files(void)
{
    static const BYTE one[3] = {'o', 'n', 'e'};
    DosRegs regs;
    WORD handle = on_name("3C", 0x3C00, 0, first);

    write(handle, one, sizeof(one));
    close(handle);
    holds();
    open_and_read("3D", "longfilethatwas.textual");
    open_and_read("3D", "C:/longdirectory.extension/longfilename.text");
    open_and_read("3D_two_dots", "longfilename.text.old");
    open_and_read("3D", "longfil.text");
    close(on_name("5B", 0x5B00, 0, "longfilename.tex"));
    (void) on_name("43", 0x4300, 0, first);

    dos_regs(&regs, 0x5600);
    regs.dx = (WORD) first;
    regs.di = (WORD) second;
    dos_int(0x21, &regs);
    answer("56", second, &regs);
    dos_flush();
    holds();
    find("*.moved");
    find("othern*now.m*d");
    find("*.move.d");
}

/* A name that is long on the disk: under its first eight and three it is not there. */
static void long_one(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x716C);
    regs.bx = 0x0002;
    regs.dx = 0x0010;
    regs.si = (WORD) truly_long;
    dos_int(0x21, &regs);
    answer("716C", truly_long, &regs);
    dos_flush();
    close(failed(&regs) ? 0 : regs.ax);
    holds();
    open_and_read("3D", truly_long);
    open_and_read("3D", "alongn~1.text");
    find("*.text");
}

static void run(void)
{
    DosRegs regs;
    WORD handle = on_name("3C", 0x3C00, 0, program);

    write(handle, tiny, sizeof(tiny));
    close(handle);
    text[0] = 0;
    text[1] = '\r';
    block[1] = (WORD) text;
    block[2] = dos_ds();
    block[3] = (WORD) dta;
    block[4] = dos_ds();
    block[5] = (WORD) dta;
    block[6] = dos_ds();
    dos_regs(&regs, 0x4B00);
    regs.dx = (WORD) program;
    regs.bx = (WORD) block;
    dos_int(0x21, &regs);
    answer("4B", program, &regs);
    if (!failed(&regs)) {
        dos_regs(&regs, 0x4D00);
        dos_int(0x21, &regs);
        dos_hex("returned", regs.ax, 4);
    }
    dos_flush();
}

int dos_main(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x1A00);
    regs.dx = (WORD) dta;
    dos_int(0x21, &regs);

    (void) on_name("39", 0x3900, 0, directory);
    (void) on_name("3B", 0x3B00, 0, directory);
    dos_regs(&regs, 0x4700);
    regs.si = (WORD) text;
    dos_int(0x21, &regs);
    dos_line("47");
    dos_text("directory", text);
    dos_flush();

    files();
    long_one();
    run();

    (void) on_name("41", 0x4100, 0, second);
    (void) on_name("41", 0x4100, 0, "alongn~1.text");
    (void) on_name("41", 0x4100, 0, program);
    holds();
    (void) on_name("3B", 0x3B00, 0, root);
    (void) on_name("3A", 0x3A00, 0, directory);
    dos_end(0);

    return 0;
}
