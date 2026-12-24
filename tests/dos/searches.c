/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SEARCHES: many searches at once. DOS keeps a search in the program's own
 * transfer area or file control block and knows nothing of how many there
 * are, nor does a program ever say that it is through with one. So a search
 * goes on whatever others were begun meanwhile: single names asked for, as a
 * program that copies a folder does for each file; one search within another,
 * folder by folder; and searches begun and left, as IF EXIST does. It goes on
 * past names deleted since, and from another current folder. Last, a name
 * with wildcards is no file's: it has no attributes (4300h), no times (7143h)
 * and no other name (7160h). FreeDOS's COPY asks for a pattern's short name
 * and for the attributes of what it gets, to know whether that is a folder.
 */
#include "kit.h"

const char dos_name[] = "SEARCHES";

#define FILES 12
#define DEEP 12
#define LEFT 80
#define NO_MORE 18

typedef struct
{
    BYTE kept[21];
    BYTE attributes;
    WORD time;
    WORD date;
    DWORD size;
    char name[13];
} Found;

static Found outer;
static Found other;
static Found nested[DEEP];
static char path[] = "C:\\D1\\S\\F00.TXT";
static const char all[] = "C:\\D1\\S\\*.*";
static const char texts[] = "C:\\D1\\S\\F*.TXT";

static WORD call(WORD function, const void *at, WORD cx)
{
    DosRegs regs;

    dos_regs(&regs, function);
    regs.dx = (WORD) at;
    regs.cx = cx;
    dos_int(0x21, &regs);

    return (regs.flags & DOS_CARRY) != 0 ? regs.ax : 0;
}

static WORD first(Found *found, const char *pattern)
{
    (void) call(0x1A00, found, 0);

    return call(0x4E00, pattern, 0);
}

static WORD next(Found *found)
{
    (void) call(0x1A00, found, 0);

    return call(0x4F00, found, 0);
}

/* The file's number in its name. */
static WORD number(const Found *found)
{
    return (found->name[1] - '0') * 10 + (found->name[2] - '0');
}

static const char *file(WORD i)
{
    path[9] = (char) ('0' + i / 10);
    path[10] = (char) ('0' + i % 10);

    return path;
}

static void make(WORD i)
{
    DosRegs regs;

    dos_regs(&regs, 0x3C00);
    regs.dx = (WORD) file(i);
    dos_int(0x21, &regs);
    regs.bx = regs.ax;
    regs.ax = 0x3E00;
    dos_int(0x21, &regs);
}

static void leave_some(void)
{
    WORD i;

    for (i = 0; i < LEFT; i++) {
        (void) first(&other, "C:\\DOS\\*.EXE");
    }
}

/* What is left of a search: how many names, in the files' order, and the error at its end. */
static void rest(const char *tag, Found *found, WORD from)
{
    WORD error;
    WORD count = 0;
    WORD in_order = 1;

    while ((error = next(found)) == 0) {
        in_order &= number(found) == from + count;
        count++;
    }
    dos_line(tag);
    dos_dec("names", count);
    dos_dec("in_order", in_order);
    dos_dec("end", error);
    dos_flush();
}

/* As a program does that copies a folder: for each file, whether it is there already. */
static void try_single(void)
{
    WORD count = 0;
    WORD there = 0;
    WORD again = 0;
    WORD error = first(&outer, all);

    while (error == 0) {
        /* The folder's own two entries are not asked for: files alone. */
        there += first(&other, file(count)) == 0 && number(&other) == count;
        again += next(&other) != NO_MORE;
        count++;
        error = next(&outer);
    }
    dos_line("single");
    dos_dec("names", count);
    dos_dec("there", there);
    dos_dec("another", again);
    dos_dec("end", error);
    dos_flush();
}

/* Each begun in the middle of the one before, and brought to its end before that goes on. */
static void try_nested(void)
{
    char tag[] = "nested00";
    WORD i;
    WORD k;

    for (i = 0; i < DEEP; i++) {
        (void) first(&nested[i], texts);
        for (k = 0; k < i % 4; k++) {
            (void) next(&nested[i]);
        }
    }
    for (i = DEEP; i-- > 0;) {
        tag[6] = (char) ('0' + i / 10);
        tag[7] = (char) ('0' + i % 10);
        rest(tag, &nested[i], i % 4 + 1);
    }
}

static void try_left(void)
{
    (void) first(&outer, texts);
    leave_some();
    rest("left", &outer, 1);

    /* The name it stands at is gone, and those before it: the rest is still to come. */
    (void) first(&outer, texts);
    (void) next(&outer);
    leave_some();
    (void) call(0x4100, file(0), 0);
    (void) call(0x4100, file(1), 0);
    rest("deleted", &outer, 2);
    make(0);
    make(1);
}

/* A name without its folder is the current one's, wherever the program goes then. */
static void try_folder(void)
{
    (void) call(0x3B00, "C:\\D1\\S", 0);
    (void) first(&outer, "F*.TXT");
    (void) call(0x3B00, "C:\\DOS", 0);
    leave_some();
    rest("folder", &outer, 1);
    (void) call(0x3B00, "C:\\", 0);
}

/* 11h and 12h, whose search is in the FCB. */
static void try_fcb(void)
{
    static BYTE fcb[37];
    static BYTE found[43];
    static const char wanted[] = "F???????TXT";
    DosRegs regs;
    WORD count = 0;
    WORD i;

    (void) call(0x3B00, "C:\\D1\\S", 0);
    fcb[0] = 3;
    for (i = 0; i < 11; i++) {
        fcb[1 + i] = wanted[i];
    }
    dos_regs(&regs, 0x1100);
    do {
        (void) call(0x1A00, found, 0);
        regs.dx = (WORD) fcb;
        dos_int(0x21, &regs);
        if ((regs.ax & 0xFF) == 0) {
            count++;
            if (count == 3) {
                leave_some();
            }
        }
        i = regs.ax & 0xFF;
        dos_regs(&regs, 0x1200);
    } while (i == 0 && count < 99);
    dos_line("fcb");
    dos_dec("names", count);
    dos_hex("end", i, 2);
    dos_flush();
    (void) call(0x3B00, "C:\\", 0);
}

static void attributes(const char *tag, const char *name)
{
    DosRegs regs;

    dos_regs(&regs, 0x4300);
    regs.dx = (WORD) name;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", regs.ax, 4);
    dos_flush();
}

/* 7160h's @p form of a name: 1 is the short one, 2 the long one. */
static void name_of(const char *tag, BYTE form, const char *name)
{
    static char text[261];
    DosRegs regs;

    dos_regs(&regs, 0x7160);
    regs.cx = form;
    regs.si = (WORD) name;
    regs.di = (WORD) text;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", regs.ax, 4);
    if ((regs.flags & DOS_CARRY) == 0) {
        dos_text("text", text);
    }
    dos_flush();
}

/* 7143h: 2 is the space on the disk, 4 the time of the last write. */
static void about(const char *tag, BYTE what, const char *name)
{
    DosRegs regs;

    dos_regs(&regs, 0x7143);
    regs.bx = what;
    regs.dx = (WORD) name;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", regs.ax, 4);
    dos_flush();
}

int dos_main(void)
{
    WORD i;

    (void) call(0x3900, "C:\\D1\\S", 0);
    for (i = 0; i < FILES; i++) {
        make(i);
    }
    try_single();
    try_nested();
    try_left();
    try_folder();
    try_fcb();
    attributes("folder_c", "C:\\D1\\S");
    attributes("stars_c", "C:\\D1\\S\\*.*");
    attributes("star_c", "C:\\D1\\S\\F*");
    attributes("marks_c", "C:\\D1\\S\\F0?.TXT");
    attributes("root_c", "C:\\*.*");
    attributes("folder_d", "D:\\DIR");
    attributes("stars_d", "D:\\DIR\\*.*");
    attributes("root_d", "D:\\*.*");
    name_of("short_name", 1, "C:\\D1\\S\\f03.txt");
    name_of("short_stars", 1, "C:\\D1\\S\\*.*");
    name_of("long_stars", 2, "C:\\D1\\S\\*.*");
    name_of("short_disc", 1, "D:\\DIR\\*.*");
    about("space_stars", 2, "C:\\D1\\S\\*.*");
    about("time_stars", 4, "C:\\D1\\S\\*.*");
    dos_end(0);

    return 0;
}
