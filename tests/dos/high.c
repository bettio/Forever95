/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * HIGH: the 64 KiB less a paragraph past the megabyte, which real mode reaches
 * from FFFF:0010 up while the A20 line is on. First what tells the line's
 * state: 0000:0020 beside FFFF:0030, which differ. Then that one place is the
 * same by every segment that reaches it.
 *
 *   /W   write there too: that what is written stays, by each kind of
 *        instruction, and leaves the first 64 KiB alone; that a tick in a
 *        long copy finds the program's segments; and that one which waits for
 *        the program's STI still comes with it after an instruction there.
 *        Never where DOS is loaded high: its code is what lies there.
 */
#include "kit.h"

const char dos_name[] = "HIGH";

#define TOP 0xFFFF
#define WORDS 32
#define TICKS 8
#define ROUNDS 2000

/* high_a.asm */
WORD high_differs(void);
WORD high_read(WORD segment, WORD offset, WORD by);
WORD high_copy(WORD from_segment, WORD from, WORD to_segment, WORD to);
WORD high_load(WORD offset, WORD *segment_out);
void high_loop(WORD count);
void high_chain(DWORD old);
WORD high_wait(void);
extern void high_tick(void);
extern volatile WORD high_ticks;
extern volatile WORD high_moved;
#pragma aux high_tick "high_tick_"
#pragma aux high_ticks "high_ticks_"
#pragma aux high_moved "high_moved_"

/* The first byte past the megabyte, from the highest segment to the lowest that reaches it. */
static const struct
{
    WORD segment;
    WORD offset;
} first[] = {{TOP, 0x0010}, {0xF800, 0x8000}, {0xF001, 0xFFF0}};

static WORD out[WORDS];
static WORD back[WORDS];

/* Whether every way to the first word there finds @p word. */
static int same_word(WORD word)
{
    int same = 1;
    WORD by;
    int i;

    for (i = 0; i < (int) (sizeof(first) / sizeof(first[0])); i++) {
        for (by = 0; by < 4; by++) {
            same &= high_read(first[i].segment, first[i].offset, by) == word;
        }
    }

    return same;
}

static void written(void)
{
    WORD low = dos_peekw(0, 0);
    WORD i;
    WORD kept;
    int same;

    dos_line("untouched");
    dos_hex("first", dos_peekw(TOP, 0x0010), 4);
    dos_hex("last", dos_peekw(TOP, 0xFFFE), 4);
    dos_flush();
    dos_pokew(TOP, 0x0010, 0x1234);
    same = same_word(0x1234);
    dos_pokew(0xF001, 0xFFF0, 0xA55A);
    same &= same_word(0xA55A);
    dos_pokew(TOP, 0xFFFE, 0x4321);
    dos_line("written");
    dos_dec("same", same);
    dos_dec("low_kept", dos_peekw(0, 0) == low);
    dos_hex("last", dos_peekw(TOP, 0xFFFE), 4);
    dos_flush();

    for (i = 0; i < WORDS; i++) {
        out[i] = (WORD) (0x0101 * i + 0x8040);
    }
    kept = high_copy(dos_ds(), (WORD) out, TOP, 0x0400);
    kept &= high_copy(TOP, 0x0400, dos_ds(), (WORD) back);
    same = 1;
    for (i = 0; i < WORDS; i++) {
        same &= back[i] == out[i];
    }
    dos_line("copied");
    dos_dec("same", same);
    dos_dec("registers", kept);
    dos_flush();
}

/* An instruction that loads the segment it reached through: what it loaded stays. */
static void loaded(void)
{
    WORD segment = 0;
    WORD offset;

    dos_pokew(TOP, 0x0800, 0x5678);
    dos_pokew(TOP, 0x0802, 0x2345);
    offset = high_load(0x0800, &segment);
    dos_line("loaded");
    dos_hex("es", segment, 4);
    dos_hex("di", offset, 4);
    dos_flush();
}

static void ticks(void)
{
    int round;

    dos_cli();
    high_chain(dos_hook(0x08, DOS_HANDLER(high_tick)));
    dos_sti();
    for (round = 0; round < ROUNDS && high_ticks < TICKS; round++) {
        high_loop(0x0400);
    }
    dos_line("ticks");
    dos_dec("seen", high_ticks >= TICKS);
    dos_dec("moved", high_moved);
    dos_flush();
    dos_line("waited");
    dos_dec("ticks", high_wait());
    dos_flush();
}

int dos_main(void)
{
    WORD word;

    dos_line("a20");
    dos_dec("differs", high_differs());
    dos_flush();
    word = high_read(TOP, 0x0010, 0);
    dos_line("read");
    dos_dec("same", same_word(word));
    dos_hex("trap", dos_flags() & 0x0100, 4);
    dos_flush();
    if (dos_flag('W')) {
        written();
        loaded();
        ticks();
    }
    dos_end(0);

    return 0;
}
