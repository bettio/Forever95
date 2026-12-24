/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * What DOSHOST.EXE and DOSVIEW.EXE share (ADR-360, 362): one block of memory, a
 * file mapping. The host, whose DOS program draws, keeps a picture in it, a
 * byte a pixel, and what colour each byte is. The viewer shows the picture
 * and puts in what the keyboard and the mouse do. Neither waits for the
 * other: each side writes its own fields and steps a count that the other
 * looks at.
 */

#ifndef _DOS_VIEW_H_
#define _DOS_VIEW_H_

#include "win32.h"

/* The viewer's command line ends with the host's process, in eight digits, as the name does. */
#define DOS_VIEW_PROGRAM "DOSVIEW.EXE"
#define DOS_VIEW_NAME "DosView"
#define DOS_VIEW_DIGITS 8

#define DOS_VIEW_VERSION 2UL
#define DOS_VIEW_COLOURS 256
/* A power of two: the counts of records go on past it. */
#define DOS_VIEW_RECORDS 128UL
/* What a console keeps of its title, with its terminator. */
#define DOS_VIEW_TITLE 256
/* The title's end that tells one console's window from every other's: a letter for each bit. */
#define DOS_VIEW_MARK 32

/* In a record's dwEventFlags: the mouse's position is the pixel it is on, not how far it went. */
#define DOS_VIEW_PLACE 0x00010000UL

/*
 * Between a side's fields and the count that tells of them. An x86 processor
 * keeps loads in order and stores in order; the compiler has to be told to.
 */
#define DOS_VIEW_FENCE() __asm__ __volatile__("" : : : "memory")

/* Where the memory the picture is in begins, at a page of its own. */
#define DOS_VIEW_MEMORY 0x2000UL

typedef struct
{
    DWORD version;
    /* The host's process, whose end is the viewer's. */
    DWORD host;
    /* What the console's window is titled, and the viewer's own; the count steps after each. */
    char title[DOS_VIEW_TITLE];
    volatile DWORD titled;
    /* Whether the console ends with its host, so that its window is not to be shown again. */
    volatile DWORD console_ends;
    /* How many bytes there are at DOS_VIEW_MEMORY. */
    DWORD memory;

    /* The host's: its count steps after every change of what follows, up to the colours. */
    volatile DWORD changes;
    /* Whether there is a picture. */
    volatile DWORD shown;
    /* Whether only the whole screen shows it, and a window says so. */
    DWORD whole_only;
    /* Whether the program has ended, its picture in a window, which stays without it. */
    DWORD finished;
    /* Its size in pixels, and how many times each is to be seen across and down. */
    DWORD width;
    DWORD height;
    DWORD across;
    DWORD down;
    /*
     * Its first row in the memory, and how much further each next one is. What
     * would be past @c wrap, a power of two, is at the memory's beginning.
     */
    DWORD start;
    DWORD pitch;
    DWORD wrap;
    /* Each byte's colour, 00RRGGBB, as a DIB has it. */
    DWORD colours[DOS_VIEW_COLOURS];

    /* The viewer's: it has looked for the console's window, whose title can be its own again. */
    volatile DWORD looked;
    /* And it has hidden that window, which nobody else will show again. */
    volatile DWORD hidden;
    /* The picture is in a window, not on the whole screen. */
    volatile DWORD windowed;
    /*
     * Its records, those put in and those taken out: a key as KEY_EVENT, and
     * the mouse as MOUSE_EVENT, whose position is how far it went, or with
     * DOS_VIEW_PLACE where it is.
     */
    volatile DWORD put;
    volatile DWORD taken;
    INPUT_RECORD records[DOS_VIEW_RECORDS];
} DosViewBlock;

/* A process's digits, and a terminator. */
static inline void dos_view_digits(char *out, DWORD process)
{
    for (int at = 0; at < DOS_VIEW_DIGITS; at++) {
        DWORD digit = (process >> (4 * (DOS_VIEW_DIGITS - 1 - at))) & 0xFU;

        out[at] = (char) (digit < 10U ? '0' + digit : 'A' + digit - 10U);
    }
    out[DOS_VIEW_DIGITS] = '\0';
}

/*
 * The title by which the viewer finds its host's console window: its own,
 * then two kinds of space that spell the host's process. The two programs
 * share no window, and a console's title is what a program can set and a
 * window shows: the way Windows 95's own documentation gives. Spaces, so
 * that nothing is seen of it.
 */
static inline void dos_view_mark(char *out, const char *title, DWORD process)
{
    int length = 0;

    while (title[length] != '\0' && length < DOS_VIEW_TITLE - DOS_VIEW_MARK - 1) {
        out[length] = title[length];
        length++;
    }
    for (int bit = 0; bit < DOS_VIEW_MARK; bit++) {
        out[length++] = (process & (1UL << bit)) != 0 ? '\xA0' : ' ';
    }
    out[length] = '\0';
}

#endif /* _DOS_VIEW_H_ */
