/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D4FM: the FM chip of a sound card, as DOS programs find and play it one
 * after the other. It starts itself three times and leaves the chip alone,
 * as an interpreter does:
 *   /P looks for the chip as AdLib's guide told programs to, at 388h and at a
 *      Sound Blaster's own ports, tries the two timers' masks, starts and
 *      clears, and plays pure tones, one through each of those ports;
 *   /C plays a note whose release never ends, and is gone with its key down;
 *   /A plays a note in the voice that /P made, which it does not make again.
 * With no chip, the first says what it found and the others play nothing.
 * By hand, /S counts how many reads of a port and how many registers written
 * as the guide says, with their waits, a second has room for.
 */
#include "kit.h"

#define ADLIB 0x388U
#define CARD 0x220U
#define CARD_MONO 0x228U

#define TIMER_1 0x02
#define TIMER_2 0x03
#define TIMERS 0x04
#define TIMERS_OFF 0x60
#define TIMERS_CLEAR 0x80

/* The chip is busy after a register's number and after its value for so many reads of a port. */
#define NUMBER_READS 6
#define VALUE_READS 35
/* Timer 2's 320 microseconds at least, at half of one a read. */
#define TIMER_READS 1000

/* Block 4's numbers for a pitch: Hz * 65536 / 49716. */
#define BLOCK 4
#define NOTE_A4 580U
#define NOTE_C5 690U
#define NOTE_CIS5 731U
#define NOTE_E5 869U

#define NOTE_TICKS 6
#define QUIET_TICKS 5
/* Sustained at the loudest: a release at once, and one that never ends. */
#define RELEASE_FAST 0x0F
#define RELEASE_NEVER 0x00

const char dos_name[] = "D4FM";

static void put(WORD port, BYTE number, BYTE value)
{
    int i;

    dos_out(port, number);
    for (i = 0; i < NUMBER_READS; i++) {
        (void) dos_in(port);
    }
    dos_out(port + 1, value);
    for (i = 0; i < VALUE_READS; i++) {
        (void) dos_in(port);
    }
}

static void pass(WORD port)
{
    int i;

    for (i = 0; i < TIMER_READS; i++) {
        (void) dos_in(port);
    }
}

static void quiet_timers(WORD port)
{
    put(port, TIMERS, TIMERS_OFF);
    put(port, TIMERS, TIMERS_CLEAR);
}

/* Whether timer 1 runs out once it is started, as the guide's program looks for it. */
static int find(const char *tag, WORD port)
{
    BYTE first;
    BYTE started;
    BYTE cleared;

    quiet_timers(port);
    first = dos_in(port);
    put(port, TIMER_1, 0xFF);
    put(port, TIMERS, 0x21);
    pass(port);
    started = dos_in(port);
    quiet_timers(port);
    cleared = dos_in(port);
    dos_line(tag);
    dos_hex("first", first, 2);
    dos_hex("started", started, 2);
    dos_hex("cleared", cleared, 2);
    dos_flush();

    return (first & 0xE0) == 0 && (started & 0xE0) == 0xC0;
}

static void read_ports(void)
{
    static const WORD ports[] = {0x388, 0x389, 0x38A, 0x38B, 0x220,
                                 0x221, 0x222, 0x223, 0x228, 0x229};
    static const char *keys[] = {"388", "389", "38A", "38B", "220",
                                 "221", "222", "223", "228", "229"};
    int i;

    dos_line("ports");
    for (i = 0; i < sizeof(ports) / sizeof(ports[0]); i++) {
        dos_hex(keys[i], dos_in(ports[i]), 2);
    }
    dos_flush();
}

/* The flags once both timers would have run out, after @p control. */
static BYTE flags_after(BYTE control)
{
    put(ADLIB, TIMERS, control);
    pass(ADLIB);

    return dos_in(ADLIB);
}

static void try_timers(void)
{
    BYTE one;
    BYTE two;
    BYTE masked;
    BYTE again;
    BYTE on;
    BYTE stopped;

    put(ADLIB, TIMER_1, 0xFF);
    put(ADLIB, TIMER_2, 0xFF);
    /* Timer 1 alone; both, 1 masked; 1 no longer masked, both running on. */
    one = flags_after(0x01);
    quiet_timers(ADLIB);
    masked = flags_after(0x43);
    two = flags_after(0x03);
    /* The flags cleared under running timers come again. */
    again = flags_after(TIMERS_CLEAR);
    /* Stopped, the flags stay; cleared, they stay away. */
    on = flags_after(0x00);
    stopped = flags_after(TIMERS_CLEAR);
    dos_line("timers");
    dos_hex("one", one, 2);
    dos_hex("masked", masked, 2);
    dos_hex("two", two, 2);
    dos_hex("again", again, 2);
    dos_hex("stopped", on, 2);
    dos_hex("cleared", stopped, 2);
    dos_flush();
}

/* What makes @p voice, 0 to 2, a pure tone: its carrier alone heard. */
static void make_tone(WORD port, BYTE voice, BYTE release)
{
    put(port, 0x20 + voice, 0x21);
    put(port, 0x40 + voice, 0x3F);
    put(port, 0x60 + voice, 0xF0);
    put(port, 0x80 + voice, 0x0F);
    put(port, 0x23 + voice, 0x21);
    put(port, 0x43 + voice, 0x08);
    put(port, 0x63 + voice, 0xF0);
    put(port, 0x83 + voice, release);
    put(port, 0xC0 + voice, 0x01);
}

static void key(WORD port, BYTE voice, WORD note, BYTE down)
{
    put(port, 0xA0 + voice, (BYTE) note);
    put(port, 0xB0 + voice, (BYTE) (down | BLOCK << 2 | note >> 8));
}

static void play(WORD port, BYTE voice, WORD note)
{
    key(port, voice, note, 0x20);
    dos_wait(NOTE_TICKS);
    key(port, voice, note, 0);
}

/* This program again, with /@p letter: its exit code, or FFh when it did not start. */
static BYTE run_self(char letter)
{
    static char path[80];
    static char tail[] = "\003 /?\r";
    static WORD block[7];
    DosRegs regs;
    WORD at = 0;
    WORD i;
    WORD environment = dos_peekw(dos_entry[9], 0x2C);

    /* Past the environment's end and the count after it, the program's own path. */
    while (dos_peekw(environment, at) != 0) {
        at++;
    }
    at += 4;
    for (i = 0; i < sizeof(path) - 1; i++) {
        path[i] = dos_peek(environment, at + i);
    }
    tail[3] = letter;
    block[1] = (WORD) tail;
    block[2] = dos_ds();
    block[3] = 0x5C;
    block[4] = dos_entry[9];
    block[5] = 0x6C;
    block[6] = dos_entry[9];
    dos_regs(&regs, 0x4B00);
    regs.dx = (WORD) path;
    regs.bx = (WORD) block;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) != 0) {
        return 0xFF;
    }
    dos_regs(&regs, 0x4D00);
    dos_int(0x21, &regs);

    return (BYTE) regs.ax;
}

/* How fast the ports are: the counts of eighteen of the BIOS's ticks. */
static void show_speed(void)
{
    DWORD reads = 0;
    DWORD writes = 0;
    DWORD start = dos_ticks() + 1;

    while ((long) (dos_ticks() - start) < 0) {
    }
    for (; dos_ticks() - start < 18; reads++) {
        (void) dos_in(ADLIB);
    }
    start = dos_ticks() + 1;
    while ((long) (dos_ticks() - start) < 0) {
    }
    for (; dos_ticks() - start < 18; writes++) {
        put(ADLIB, 0x40, 0x3F);
    }
    dos_line("speed");
    dos_dec("reads", (long) reads);
    dos_dec("writes", (long) writes);
    dos_flush();
}

/* Finds the chip and plays it: 0 when there is one. */
static int play_ports(void)
{
    int found = find("adlib", ADLIB);

    read_ports();
    if (found) {
        try_timers();
        (void) find("card", CARD);
        (void) find("mono", CARD_MONO);
        put(ADLIB, 0x01, 0x20);
        make_tone(ADLIB, 0, RELEASE_FAST);
        make_tone(CARD_MONO, 1, RELEASE_FAST);
        make_tone(CARD, 2, RELEASE_FAST);
        play(ADLIB, 0, NOTE_A4);
        play(CARD_MONO, 1, NOTE_CIS5);
        play(CARD, 2, NOTE_E5);
    }
    dos_end(0);

    return !found;
}

int dos_main(void)
{
    if (dos_flag('S')) {
        show_speed();
        dos_end(0);
        return 0;
    }
    if (dos_flag('P')) {
        return play_ports();
    }
    if (dos_flag('C')) {
        make_tone(ADLIB, 1, RELEASE_NEVER);
        key(ADLIB, 1, NOTE_C5, 0x20);
        dos_wait(NOTE_TICKS);
        return 0;
    }
    if (dos_flag('A')) {
        play(ADLIB, 0, NOTE_A4);
        return 0;
    }

    if (run_self('P') == 0) {
        dos_wait(QUIET_TICKS);
        (void) run_self('C');
        dos_wait(QUIET_TICKS);
        (void) run_self('A');
    }
    dos_end(0);

    return 0;
}
