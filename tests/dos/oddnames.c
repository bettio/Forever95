/*
 * Copyright 2027 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ODDNAMES: DOS's calls by names that could be taken for another file's (Q138ODD),
 * with short names and with long ones: with a character in them that no name has,
 * a '\' at the end, two in the middle or at the beginning; names longer than
 * eight and three, which the old calls cut; and a folder renamed into itself. A line for each call says its error and what is there after it:
 * F C:\FO, 1 ONE.TXT in it, S its folder SUB, 2 TWO.TXT in that, R C:\ROOT.TXT,
 * '-' for what is gone and '!' for a file with other bytes, then whatever else
 * has come to C:\ or C:\FO. Windows 95 prints the same lines, but that a name
 * with a blank in it that is made is "A B.TXT" there, and AB~1.TXT for a longer
 * "A B.TXT" here; and that "NUL:" is 2 for a search there, and "C:NUL:" for 60h.
 */
#include "kit.h"

const char dos_name[] = "ODDNAMES";

typedef struct
{
    const char *tag;
    WORD function;
} Call;

static const Call calls[] = {
    {"create", 0x3C00},      {"open", 0x3D00},         {"delete", 0x4100},
    {"make", 0x3900},        {"remove", 0x3A00},       {"enter", 0x3B00},
    {"attributes", 0x4300},  {"set", 0x4301},          {"find", 0x4E00},
    {"whole", 0x6000},       {"long_make", 0x7139},    {"long_remove", 0x713A},
    {"long_enter", 0x713B},  {"long_delete", 0x7141},  {"long_attributes", 0x7143},
    {"long_find", 0x714E},   {"long_whole", 0x7160},   {"long_open", 0x716C},
};

static const char *const names[] = {
    "C:\\NONE.TXT",
    "C:\\NONE\\X.TXT",
    "C:\\ROOT.TXT\r",
    "C:\\ROOT.TXT\tX",
    "C:\\ROOT.TXT\001",
    "C:\\ROOT.TXT|",
    "C:\\ROOT.TXT<",
    "C:\\ROOT.TXT ",
    "C:\\ROOT.TXT.",
    "C:\\ROOT.TXT\\",
    "C:\\\\ROOT.TXT",
    "\\\\ROOT.TXT",
    "C:\\FO\\\\ONE.TXT",
    "\\\\FO\\ONE.TXT",
    "\\\\FO\\SUB\\TWO.TXT",
    "C:\\FO\r\\ONE.TXT",
    "C:\\FO\r",
    "C:\\FO\\",
    "C:\\FO\\\\",
    "C:\\\\FO",
    "C:\\\\NEW",
    "C:\\\\",
    "C:",
};

/* By calls from before long names alone, and with the switch /C: what they cut, or refuse to. */
static const Call old_calls[] = {
    {"create", 0x3C00}, {"open", 0x3D00}, {"delete", 0x4100}, {"make", 0x3900},
    {"enter", 0x3B00},  {"find", 0x4E00}, {"whole", 0x6000},
};

static const char *const cut_names[] = {
    "C:\\ROOT.TXTS",
    "C:\\GNUCHESS.LANG",
    "C:\\LONGERNAME.TXT",
    "C:\\A.B.C",
    "C:\\ROOT.",
    "C:\\ROOT.TXT.X",
    "C:\\ROOT..TXT",
    "C:\\A+B.TXT",
    "C:\\A=B.TXT",
    "C:\\A,B.TXT",
    "C:\\A;B.TXT",
    "C:\\A[B.TXT",
    "C:\\A]B.TXT",
    "C:\\A\"B.TXT",
    "C:\\A:B.TXT",
    "C:\\A B.TXT",
    "C:\\ ROOT.TXT",
    "C:\\ROOT .TXT",
    "C:\\ROOT. TXT",
    "C:\\ROOT.TXT X",
    "C:\\ROOT.TXTSS\r",
    "C:\\ROOT.TXTS|",
    "C:\\FO.\\ONE.TXT",
    "C:\\FO..\\ONE.TXT",
    "C:\\FO \\ONE.TXT",
    "C:\\FO.X\\ONE.TXT",
    "C:\\FO\\ONE.TXT\\.",
    "C:\\.\\ROOT.TXT",
    "C:\\FO\\..\\ROOT.TXT",
    "C:\\..\\ROOT.TXT",
    "C:\\...\\ROOT.TXT",
    "C:\\ROOT?TXT",
    "C:\\ROOT.T?T",
    "C:\\ROOT.*",
    "C:\\FO\\*.*",
    "C:\\F*\\ONE.TXT",
    "root.txt",
    "C:ROOT.TXT",
    "\\ROOT.TXT",
    "C:/FO/ONE.TXT",
    "",
    " ROOT.TXT",
    "ROOT.TXT\r",
    "FO",
    "FO\\",
    "C:\\",
    "\\",
    "C:.",
    ".",
    "C:\\FO\\.",
    "C:\\FO\\..",
    "C:\\NUL",
    "C:\\FO\\NUL",
    "NUL.TXT",
    "C:\\NONE\\NUL",
    "NUL\r",
};

/*
 * What is behind the letters that are kept, which nobody reads any more; and a
 * device's name with a colon. By five of the calls.
 */
static const char *const rest_names[] = {
    "C:\\ROOT.TXTS.X",
    "C:\\ROOT.TXTS.",
    "C:\\ROOT.TXTS..",
    "C:\\ROOT.TXTS<",
    "C:\\ROOT.TXTS+",
    "C:\\ROOT.TXTS=",
    "C:\\ROOT.TXTS X",
    "C:\\ROOT.TXTS:",
    "C:\\ROOT.TXTS*",
    "C:\\ROOT.TXTS?",
    "C:\\ROOT.TXT:",
    "C:\\LONGERNA+.TXT",
    "C:\\LONGERNAM+.TXT",
    "C:\\LONGERNAM<.TXT",
    "C:\\LONGERNAM\r.TXT",
    "C:\\LONGERNAM X.TXT",
    "C:\\LONGERNAM*.TXT",
    "C:\\FO.XXX.Y\\ONE.TXT",
    "C:\\FO.XXXX.Y\\ONE.TXT",
    "NUL:",
    "C:\\NUL:",
    "C:\\FO\\NUL:",
    "C:\\NONE\\NUL:",
    "NUL.TXTS.X",
};

typedef struct
{
    const char *from;
    const char *to;
} Pair;

static const Pair pairs[] = {
    {"C:\\ROOT.TXT\r", "C:\\NEW.TXT"},
    {"C:\\ROOT.TXT\\", "C:\\NEW.TXT"},
    {"C:\\\\ROOT.TXT", "C:\\NEW.TXT"},
    {"\\\\ROOT.TXT", "C:\\NEW.TXT"},
    {"\\\\FO\\SUB\\TWO.TXT", "C:\\NEW.TXT"},
    {"C:\\ROOT.TXT", "C:\\NEW.TXT\r"},
    {"C:\\ROOT.TXT", "C:\\NEW\tX"},
    {"C:\\ROOT.TXT", "C:\\NEW.TXT\\"},
    {"C:\\ROOT.TXT", "C:\\\\NEW.TXT"},
    {"C:\\ROOT.TXT", "\\\\NEW.TXT"},
    {"C:\\ROOT.TXT", "C:\\FO\\\\NEW.TXT"},
    {"C:\\ROOT.TXT", "C:\\root.txt"},
    {"C:\\ROOT.TXT", "C:\\FO\\ONE.TXT"},
    {"C:\\FO\r", "C:\\NEW"},
    {"C:\\FO\\", "C:\\NEW"},
    {"C:\\FO", "C:\\NEW\\"},
    {"C:\\FO", "C:\\FO\\NEW"},
    {"C:\\FO", "C:\\FO\\SUB\\NEW"},
    {"C:\\FO", "C:\\NEW"},
};

typedef struct
{
    char letter;
    const char *path;
} Entry;

/* One without a '.' in its name is a folder. */
static const Entry tree[] = {
    {'F', "C:\\FO"},
    {'1', "C:\\FO\\ONE.TXT"},
    {'S', "C:\\FO\\SUB"},
    {'2', "C:\\FO\\SUB\\TWO.TXT"},
    {'R', "C:\\ROOT.TXT"},
};

#define ENTRIES (sizeof(tree) / sizeof(tree[0]))
#define KNOWN_MAX 64

/* What was in C:\ at the start, by sums over the names: nothing of it is new. */
static WORD known[KNOWN_MAX];
static WORD known_count;
static BYTE dta[64];
static BYTE long_found[318];
static char answer[300];
static char shown[80];

static WORD call(WORD function, const char *name, const char *other)
{
    DosRegs regs;
    WORD error;

    dos_regs(&regs, function);
    /* A DOS without the long-name calls leaves the carry as it was. */
    regs.flags_in = DOS_CARRY;
    regs.dx = (WORD) name;
    regs.di = (WORD) other;
    switch (function) {
    case 0x4301:
        regs.cx = 0x20;
        break;
    case 0x4E00:
        regs.cx = 0x10;
        break;
    case 0x714E:
        regs.cx = 0x10;
        regs.si = 1;
        regs.di = (WORD) long_found;
        break;
    case 0x6000:
    case 0x7160:
        regs.si = (WORD) name;
        regs.di = (WORD) answer;
        break;
    case 0x716C:
        regs.si = (WORD) name;
        regs.dx = 1;
        break;
    default:
        break;
    }
    dos_int(0x21, &regs);
    error = (regs.flags & DOS_CARRY) != 0 ? regs.ax : 0;
    if (error != 0) {
        return error;
    }
    if (function == 0x3C00 || function == 0x3D00 || function == 0x716C) {
        regs.bx = regs.ax;
        regs.ax = 0x3E00;
        dos_int(0x21, &regs);
    } else if (function == 0x714E) {
        regs.bx = regs.ax;
        regs.ax = 0x71A1;
        dos_int(0x21, &regs);
    }

    return 0;
}

static int is_folder(const char *path)
{
    while (*path != '\0') {
        if (*path++ == '.') {
            return 0;
        }
    }

    return 1;
}

static WORD sum_of(const char *name)
{
    WORD sum = 0;

    while (*name != '\0') {
        sum = (WORD) (sum * 31U + (BYTE) *name++);
    }

    return sum;
}

/* Everything in a folder that is not known: taken away, and with @p tells named in the line. */
static void each_new(const char *pattern, const char *folder, int tells)
{
    DosRegs regs;
    char path[32];
    WORD number;
    WORD at;
    WORD error = call(0x4E00, pattern, 0);

    while (error == 0) {
        const char *name = (const char *) dta + 30;
        WORD sum = sum_of(name);

        for (number = 0; number < known_count && known[number] != sum; number++) {
        }
        if (number == known_count && name[0] != '.') {
            if (tells) {
                dos_text("new", name);
            }
            for (at = 0; folder[at] != '\0'; at++) {
                path[at] = folder[at];
            }
            for (number = 0; name[number] != '\0'; number++) {
                path[at++] = name[number];
            }
            path[at] = '\0';
            if (!tells && call(0x4100, path, 0) != 0) {
                (void) call(0x3A00, path, 0);
            }
        }
        dos_regs(&regs, 0x4F00);
        dos_int(0x21, &regs);
        error = (regs.flags & DOS_CARRY) != 0;
    }
}

static void know(const char *name)
{
    if (known_count < KNOWN_MAX) {
        known[known_count++] = sum_of(name);
    }
}

static void know_root(void)
{
    DosRegs regs;
    WORD error = call(0x4E00, "C:\\*.*", 0);

    know("FO");
    know("ONE.TXT");
    know("SUB");
    know("ROOT.TXT");
    while (error == 0) {
        know((const char *) dta + 30);
        dos_regs(&regs, 0x4F00);
        dos_int(0x21, &regs);
        error = (regs.flags & DOS_CARRY) != 0;
    }
}

/* A file's first byte, or 0 for one that is not there or is empty. */
static char letter_in(const char *path)
{
    DosRegs regs;
    char letter = 0;

    dos_regs(&regs, 0x3D00);
    regs.dx = (WORD) path;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) != 0) {
        return 0;
    }
    regs.bx = regs.ax;
    regs.ax = 0x3F00;
    regs.cx = 1;
    regs.dx = (WORD) &letter;
    dos_int(0x21, &regs);
    regs.ax = 0x3E00;
    dos_int(0x21, &regs);

    return letter;
}

static void write_letter(const char *path, char letter)
{
    DosRegs regs;

    dos_regs(&regs, 0x3C00);
    regs.dx = (WORD) path;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) != 0) {
        return;
    }
    regs.bx = regs.ax;
    regs.ax = 0x4000;
    regs.cx = 1;
    regs.dx = (WORD) &letter;
    dos_int(0x21, &regs);
    regs.ax = 0x3E00;
    dos_int(0x21, &regs);
}

static void make_tree(void)
{
    WORD at;

    (void) call(0x3B00, "C:\\", 0);
    /* A folder that has moved comes back. */
    (void) call(0x5600, "C:\\NEW", "C:\\FO");
    each_new("C:\\FO\\*.*", "C:\\FO\\", 0);
    each_new("C:\\*.*", "C:\\", 0);
    for (at = 0; at < ENTRIES; at++) {
        if (is_folder(tree[at].path)) {
            (void) call(0x3900, tree[at].path, 0);
        } else if (letter_in(tree[at].path) != tree[at].letter) {
            write_letter(tree[at].path, tree[at].letter);
        }
    }
}

static void tell_tree(void)
{
    char letters[ENTRIES + 1];
    WORD at;

    (void) call(0x3B00, "C:\\", 0);
    for (at = 0; at < ENTRIES; at++) {
        int there = call(0x4300, tree[at].path, 0) == 0;

        letters[at] = !there ? '-'
                      : is_folder(tree[at].path) || letter_in(tree[at].path) == tree[at].letter
                          ? tree[at].letter
                          : '!';
    }
    letters[ENTRIES] = '\0';
    dos_text("tree", letters);
    each_new("C:\\*.*", "C:\\", 1);
    each_new("C:\\FO\\*.*", "C:\\FO\\", 1);
}

/* A name as it was given, a control character as ^ and its letter. */
static const char *shown_name(const char *name)
{
    WORD length = 0;

    for (; *name != '\0' && length + 2 < sizeof(shown); name++) {
        if ((BYTE) *name < ' ') {
            shown[length++] = '^';
            shown[length++] = (char) (*name + '@');
        } else {
            shown[length++] = *name;
        }
    }
    shown[length] = '\0';

    return shown;
}

static void ask(const char *tag, WORD function, const char *name, const char *other)
{
    WORD error;

    make_tree();
    answer[0] = '\0';
    error = call(function, name, other);
    dos_line(tag);
    dos_text("name", shown_name(name));
    if (other != 0) {
        dos_text("to", shown_name(other));
    }
    dos_hex("error", error, 4);
    if (error == 0 && answer[0] != '\0') {
        dos_text("answer", shown_name(answer));
    }
    tell_tree();
    dos_flush();
}

int dos_main(void)
{
    DosRegs regs;
    WORD number;
    WORD name;

    dos_regs(&regs, 0x1A00);
    regs.dx = (WORD) dta;
    dos_int(0x21, &regs);
    /* Names without a drive are C:'s. */
    dos_regs(&regs, 0x0E00);
    regs.dx = 2;
    dos_int(0x21, &regs);
    know_root();
    if (dos_flag('C')) {
        for (number = 0; number < sizeof(old_calls) / sizeof(old_calls[0]); number++) {
            for (name = 0; name < sizeof(cut_names) / sizeof(cut_names[0]); name++) {
                ask(old_calls[number].tag, old_calls[number].function, cut_names[name], 0);
            }
        }
        for (name = 0; name < sizeof(rest_names) / sizeof(rest_names[0]); name++) {
            ask("create", 0x3C00, rest_names[name], 0);
            ask("open", 0x3D00, rest_names[name], 0);
            ask("delete", 0x4100, rest_names[name], 0);
            ask("find", 0x4E00, rest_names[name], 0);
            ask("whole", 0x6000, rest_names[name], 0);
        }
    } else {
        for (number = 0; number < sizeof(calls) / sizeof(calls[0]); number++) {
            for (name = 0; name < sizeof(names) / sizeof(names[0]); name++) {
                ask(calls[number].tag, calls[number].function, names[name], 0);
            }
        }
        for (number = 0; number < sizeof(pairs) / sizeof(pairs[0]); number++) {
            ask("rename", 0x5600, pairs[number].from, pairs[number].to);
            ask("long_rename", 0x7156, pairs[number].from, pairs[number].to);
        }
    }
    make_tree();
    (void) call(0x4100, "C:\\FO\\SUB\\TWO.TXT", 0);
    (void) call(0x4100, "C:\\FO\\ONE.TXT", 0);
    (void) call(0x3A00, "C:\\FO\\SUB", 0);
    (void) call(0x3A00, "C:\\FO", 0);
    (void) call(0x4100, "C:\\ROOT.TXT", 0);
    dos_end(0);

    return 0;
}
