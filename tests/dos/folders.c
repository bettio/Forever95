/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * FOLDERS: DOS keeps a current directory for every drive. A program that goes
 * to another drive and back stands where it stood, as a game does that
 * selects every letter in turn to see which drives there are, and then names
 * its files from its own directory. 3Bh with another drive's letter moves
 * that drive's directory and leaves the program on its own, and a name like
 * D:NAME counts from D:'s directory in every call that takes one. C: can be
 * written; D: is a disc with DIR\BIG.TXT on it.
 */
#include "kit.h"

const char dos_name[] = "FOLDERS";

#define DRIVE_C 2
#define DRIVE_D 3
#define LETTERS 26
/* What 714Eh writes for a name it finds. */
#define LONG_FOUND_SIZE 318

static char buffer[128];
static BYTE long_found[LONG_FOUND_SIZE];

/* A call with DS:DX at @p name: 0, or its error. */
static WORD call(WORD function, const char *name, WORD cx)
{
    DosRegs regs;

    dos_regs(&regs, function);
    regs.dx = (WORD) name;
    regs.cx = cx;
    dos_int(0x21, &regs);

    return (regs.flags & DOS_CARRY) != 0 ? regs.ax : 0;
}

static void go(WORD drive)
{
    DosRegs regs;

    dos_regs(&regs, 0x0E00);
    regs.dx = drive;
    dos_int(0x21, &regs);
}

/* 47h's answer for a drive, 0 for the current one. */
static void directory(const char *key, WORD drive)
{
    DosRegs regs;

    buffer[0] = '\0';
    dos_regs(&regs, 0x4700);
    regs.dx = drive;
    regs.si = (WORD) buffer;
    dos_int(0x21, &regs);
    dos_text(key, (regs.flags & DOS_CARRY) != 0 ? "?" : buffer);
}

/* Where the program stands, and each drive's directory. */
static void stand(const char *tag, WORD error)
{
    DosRegs regs;
    char letter[2];

    dos_regs(&regs, 0x1900);
    dos_int(0x21, &regs);
    letter[0] = (char) ('A' + (regs.ax & 0xFF));
    letter[1] = '\0';
    dos_line(tag);
    dos_hex("error", error, 4);
    dos_text("on", letter);
    directory("here", 0);
    directory("c", DRIVE_C + 1);
    directory("d", DRIVE_D + 1);
    dos_flush();
}

/* A file opened, or made with 3Ch, and closed: 0, or the error. */
static WORD open(WORD function, const char *name)
{
    DosRegs regs;

    dos_regs(&regs, function);
    regs.dx = (WORD) name;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) != 0) {
        return regs.ax;
    }
    regs.bx = regs.ax;
    regs.ax = 0x3E00;
    dos_int(0x21, &regs);

    return 0;
}

static void result(const char *tag, WORD error)
{
    dos_line(tag);
    dos_hex("error", error, 4);
    dos_flush();
}

static WORD rename(const char *from, const char *to)
{
    DosRegs regs;

    dos_regs(&regs, 0x5600);
    regs.dx = (WORD) from;
    regs.di = (WORD) to;
    dos_int(0x21, &regs);

    return (regs.flags & DOS_CARRY) != 0 ? regs.ax : 0;
}

/* A search with long names, begun and given back: 0, or its error. */
static WORD find_long(const char *pattern)
{
    DosRegs regs;

    dos_regs(&regs, 0x714E);
    regs.dx = (WORD) pattern;
    regs.di = (WORD) long_found;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) != 0) {
        return regs.ax;
    }
    regs.bx = regs.ax;
    regs.ax = 0x71A1;
    dos_int(0x21, &regs);

    return 0;
}

/* 60h's or 7160h's name for @p name. */
static void whole(const char *tag, WORD function, const char *name)
{
    DosRegs regs;

    buffer[0] = '\0';
    dos_regs(&regs, function);
    regs.si = (WORD) name;
    regs.di = (WORD) buffer;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_text("name", (regs.flags & DOS_CARRY) != 0 ? "?" : buffer);
    dos_flush();
}

int dos_main(void)
{
    WORD drive;

    stand("cd_c", call(0x3B00, "C:\\DOS", 0));
    go(DRIVE_D);
    stand("to_d", 0);

    /* From D:, names that count from C:'s directory. */
    result("open", open(0x3D00, "C:FOLDERS.EXE"));
    result("make", open(0x3C00, "C:MADE.TMP"));
    result("rename", rename("C:MADE.TMP", "C:OTHER.TMP"));
    result("attributes", call(0x4300, "C:\\DOS\\OTHER.TMP", 0));
    result("find", call(0x4E00, "C:OTHER.*", 0));
    result("delete", call(0x4100, "C:OTHER.TMP", 0));
    result("folder", call(0x3900, "C:MADE", 0));
    result("folder_there", call(0x4300, "C:\\DOS\\MADE", 0));
    result("no_folder", call(0x3A00, "C:MADE", 0));

    /* Each drive's directory moved, on it and from the other one. */
    stand("cd_dir", call(0x3B00, "DIR", 0));
    stand("cd_c_up", call(0x3B00, "C:..", 0));
    stand("cd_c_down", call(0x3B00, "C:DOS", 0));
    go(DRIVE_C);
    stand("to_c", 0);
    result("open_d", open(0x3D00, "D:BIG.TXT"));
    result("attributes_d", call(0x4300, "D:BIG.TXT", 0));
    result("find_d", call(0x4E00, "D:B*.TXT", 0));
    result("find_long_d", find_long("D:B*.TXT"));
    whole("name_d", 0x6000, "D:BIG.TXT");
    whole("long_name_d", 0x7160, "D:BIG.TXT");
    stand("cd_d_root", call(0x3B00, "D:\\", 0));
    stand("cd_d_none", call(0x3B00, "D:\\NONE", 0));
    stand("cd_no_drive", call(0x3B00, "X:\\", 0));
    stand("cd_d_same", call(0x3B00, "D:", 0));
    stand("cd_d_long", call(0x713B, "d:\\dir", 0));

    for (drive = 0; drive < LETTERS; drive++) {
        go(drive);
        go(DRIVE_C);
    }
    stand("every_letter", 0);
    dos_end(0);

    return 0;
}
