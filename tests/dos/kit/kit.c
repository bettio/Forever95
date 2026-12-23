/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The kit's C: lines, the command tail, far memory, the tick count and
 * keys. Numbers are spelled with 16-bit operations only, since a 32-bit
 * division would pull in a runtime helper and these programs link none.
 * Lines stay under 128 characters: our kernel's output sink starts a new
 * line past that.
 */
#include "kit.h"

#define LINE_SIZE 128
#define HELD_SIZE 12288
#define TAIL_SIZE 128
#define NO_HANDLE 0xFFFFU
#define DEVICE 0x0080U

static char line[LINE_SIZE];
static int length;
static char held[HELD_SIZE];
static WORD held_length;
static WORD out_handle = NO_HANDLE;
static int out_held;
static int out_started;
static char tail[TAIL_SIZE];
static char out_path[TAIL_SIZE];
static char option_value[TAIL_SIZE];

void dos_regs(DosRegs *regs, WORD ax)
{
    regs->ax = ax;
    regs->bx = 0;
    regs->cx = 0;
    regs->dx = 0;
    regs->si = 0;
    regs->di = 0;
    regs->bp = 0;
    regs->ds = dos_ds();
    regs->es = dos_ds();
    regs->flags_in = 0;
    regs->flags = 0;
}

BYTE dos_peek(WORD segment, WORD offset)
{
    return *(BYTE __far *) (((DWORD) segment << 16) | offset);
}

WORD dos_peekw(WORD segment, WORD offset)
{
    return *(WORD __far *) (((DWORD) segment << 16) | offset);
}

void dos_poke(WORD segment, WORD offset, BYTE value)
{
    *(BYTE __far *) (((DWORD) segment << 16) | offset) = value;
}

void dos_pokew(WORD segment, WORD offset, WORD value)
{
    *(WORD __far *) (((DWORD) segment << 16) | offset) = value;
}

WORD dos_bios = 0x40;

DWORD dos_ticks(void)
{
    WORD low = dos_peekw(dos_bios, 0x6C);
    WORD high = dos_peekw(dos_bios, 0x6E);

    return ((DWORD) high << 16) | low;
}

void dos_wait(WORD ticks)
{
    DWORD start = dos_ticks();
    WORD standing = 0;
    DosRegs regs;

    for (;;) {
        if (dos_ticks() - start > ticks) {
            return;
        }
        if (dos_ticks() == start && ++standing > 20000U) {
            return;
        }
        dos_regs(&regs, 0x1680);
        dos_int(0x2F, &regs);
    }
}

/* The tail at PSP:80h, kept as text once. */
static void read_tail(void)
{
    WORD psp = dos_entry[9];
    BYTE count = dos_peek(psp, 0x80);
    int i;

    if (count >= TAIL_SIZE) {
        count = TAIL_SIZE - 1;
    }
    for (i = 0; i < count; i++) {
        tail[i] = (char) dos_peek(psp, 0x81 + i);
    }
    tail[count] = '\0';
}

static char upper(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

const char *dos_option(char letter)
{
    int i = 0;

    if (tail[0] == '\0') {
        read_tail();
    }
    while (tail[i] != '\0') {
        if (tail[i] == '/' && upper(tail[i + 1]) == upper(letter) && tail[i + 2] == ':') {
            int n = 0;

            i += 3;
            while (tail[i] != '\0' && tail[i] != ' ' && n < TAIL_SIZE - 1) {
                option_value[n++] = tail[i++];
            }
            option_value[n] = '\0';
            return option_value;
        }
        i++;
    }

    return 0;
}

int dos_flag(char letter)
{
    const char *tail = dos_tail();
    int i;

    for (i = 0; tail[i] != '\0'; i++) {
        if (tail[i] == '/' && (tail[i + 1] & 0x5F) == letter) {
            return 1;
        }
    }

    return 0;
}

const char *dos_argument(void)
{
    int i = 0;
    int n = 0;

    if (tail[0] == '\0') {
        read_tail();
    }
    for (;;) {
        while (tail[i] == ' ') {
            i++;
        }
        if (tail[i] != '/') {
            break;
        }
        while (tail[i] != '\0' && tail[i] != ' ') {
            i++;
        }
    }
    while (tail[i] != '\0' && tail[i] != ' ' && n < TAIL_SIZE - 1) {
        option_value[n++] = tail[i++];
    }
    option_value[n] = '\0';

    return option_value;
}

const char *dos_tail(void)
{
    if (tail[0] == '\0') {
        read_tail();
    }

    return tail;
}

/* Where the lines go, decided at the first one. */
static void start_output(void)
{
    const char *path = dos_option('O');
    DosRegs regs;
    int i;

    out_started = 1;
    if (path != 0) {
        for (i = 0; path[i] != '\0' && i < TAIL_SIZE - 1; i++) {
            out_path[i] = path[i];
        }
        out_path[i] = '\0';
        dos_regs(&regs, 0x3C00);
        regs.dx = (WORD) out_path;
        dos_int(0x21, &regs);
        if ((regs.flags & DOS_CARRY) == 0) {
            out_handle = regs.ax;
            return;
        }
    }
    out_handle = 1;
    dos_regs(&regs, 0x4400);
    regs.bx = 1;
    dos_int(0x21, &regs);
    out_held = (regs.flags & DOS_CARRY) == 0 && (regs.dx & DEVICE) != 0;
}

static void write_out(const char *bytes, WORD count)
{
    DosRegs regs;

    dos_regs(&regs, 0x4000);
    regs.bx = out_handle;
    regs.cx = count;
    regs.dx = (WORD) bytes;
    dos_int(0x21, &regs);
}

static void put(char c)
{
    if (length < LINE_SIZE - 2) {
        line[length++] = c;
    }
}

static void put_text(const char *text)
{
    while (*text != '\0') {
        put(*text++);
    }
}

static void put_key(const char *key)
{
    put('|');
    put_text(key);
    put('=');
}

static void put_hex(DWORD value, int digits)
{
    static const char hex[] = "0123456789ABCDEF";
    WORD high = (WORD) (value >> 16);
    WORD low = (WORD) value;

    while (digits > 0) {
        WORD word;
        int shift;

        digits--;
        word = digits >= 4 ? high : low;
        shift = (digits % 4) * 4;
        put(hex[(word >> shift) & 15]);
    }
}

void dos_line(const char *tag)
{
    if (!out_started) {
        start_output();
    }
    length = 0;
    put_text(dos_name);
    put(':');
    put_text(tag);
}

void dos_hex(const char *key, DWORD value, int digits)
{
    put_key(key);
    put_hex(value, digits);
}

void dos_dec(const char *key, long value)
{
    static const DWORD powers[10] = {1000000000UL, 100000000UL, 10000000UL, 1000000UL, 100000UL,
                                     10000UL, 1000UL, 100UL, 10UL, 1UL};
    DWORD magnitude;
    int started = 0;
    int i;

    put_key(key);
    if (value < 0) {
        put('-');
        magnitude = (DWORD) -value;
    } else {
        magnitude = (DWORD) value;
    }
    for (i = 0; i < 10; i++) {
        char digit = '0';

        while (magnitude >= powers[i]) {
            magnitude -= powers[i];
            digit++;
        }
        if (digit != '0' || started || i == 9) {
            put(digit);
            started = 1;
        }
    }
}

void dos_signed(const char *key, DWORD value)
{
    int negative = (value & 0x80000000UL) != 0;

    put_key(key);
    put(negative ? '-' : '+');
    put_hex(negative ? 0UL - value : value, 8);
}

void dos_text(const char *key, const char *text)
{
    put_key(key);
    put_text(text);
}

/* A NUL-ended string in far memory, at most @p limit bytes, unprintable bytes as '.'. */
void dos_ftext(const char *key, WORD segment, WORD offset, WORD limit)
{
    WORD i;

    put_key(key);
    for (i = 0; i < limit; i++) {
        BYTE c = dos_peek(segment, (WORD) (offset + i));

        if (c == 0) {
            break;
        }
        put(c >= 0x20 && c < 0x7F && c != '|' ? (char) c : '.');
    }
}

void dos_bytes(const char *key, WORD segment, WORD offset, WORD count)
{
    WORD i;

    put_key(key);
    for (i = 0; i < count; i++) {
        put_hex(dos_peek(segment, (WORD) (offset + i)), 2);
    }
}

void dos_regs_fields(const DosRegs *regs)
{
    dos_hex("ax", regs->ax, 4);
    dos_hex("bx", regs->bx, 4);
    dos_hex("cx", regs->cx, 4);
    dos_hex("dx", regs->dx, 4);
    dos_hex("si", regs->si, 4);
    dos_hex("di", regs->di, 4);
    dos_hex("es", regs->es, 4);
    dos_dec("cf", (regs->flags & DOS_CARRY) != 0);
    dos_dec("zf", (regs->flags & DOS_ZERO) != 0);
}

void dos_flush(void)
{
    line[length++] = '\r';
    line[length++] = '\n';
    if (out_held) {
        if (held_length + length > HELD_SIZE) {
            write_out(held, held_length);
            held_length = 0;
        }
        {
            int i;

            for (i = 0; i < length; i++) {
                held[held_length++] = line[i];
            }
        }
    } else {
        write_out(line, (WORD) length);
    }
    length = 0;
}

void dos_show(const char *tag, const DosRegs *regs)
{
    dos_line(tag);
    dos_regs_fields(regs);
    dos_flush();
}

void dos_end(int verdict)
{
    DosRegs regs;

    dos_line("END");
    dos_dec("verdict", verdict);
    dos_flush();
    if (out_held && held_length != 0) {
        write_out(held, held_length);
        held_length = 0;
    }
    if (out_handle != NO_HANDLE && out_handle > 4) {
        dos_regs(&regs, 0x3E00);
        regs.bx = out_handle;
        dos_int(0x21, &regs);
        out_handle = NO_HANDLE;
    }
}

void dos_commit(void)
{
    DosRegs regs;

    if (out_handle != NO_HANDLE && out_handle > 4) {
        dos_regs(&regs, 0x6800);
        regs.bx = out_handle;
        dos_int(0x21, &regs);
    }
}

/* Polls with the tick count standing still: no clock runs, so no key is waited for longer. */
#define STANDING_POLLS 20000U

WORD dos_key(WORD ticks)
{
    DWORD start = dos_ticks();
    WORD standing = 0;
    DosRegs regs;

    for (;;) {
        dos_regs(&regs, 0x0100);
        dos_int(0x16, &regs);
        if ((regs.flags & DOS_ZERO) == 0) {
            dos_regs(&regs, 0x0000);
            dos_int(0x16, &regs);
            return regs.ax;
        }
        if (dos_ticks() - start > ticks) {
            return 0xFFFFU;
        }
        if (dos_ticks() == start && ++standing > STANDING_POLLS) {
            return 0xFFFFU;
        }
        /* Give the slice back while waiting, as a well-behaved DOS program does. */
        dos_regs(&regs, 0x1680);
        dos_int(0x2F, &regs);
    }
}

/* "D1 READY name set" on row 0 in attribute 5Eh, written where the screen is. */
void dos_ready(const char *set)
{
    static const char ready[] = "D1 READY ";
    DosRegs regs;
    WORD column = 0;
    const char *text;
    int i;

    while (dos_key(0) != 0xFFFFU) {
    }
    for (text = ready; *text != '\0'; text++) {
        dos_pokew(0xB800, (WORD) (column++ * 2), (WORD) (0x5E00U | (BYTE) *text));
    }
    for (text = dos_name; *text != '\0'; text++) {
        dos_pokew(0xB800, (WORD) (column++ * 2), (WORD) (0x5E00U | (BYTE) *text));
    }
    dos_pokew(0xB800, (WORD) (column++ * 2), 0x5E20U);
    for (text = set; *text != '\0'; text++) {
        dos_pokew(0xB800, (WORD) (column++ * 2), (WORD) (0x5E00U | (BYTE) *text));
    }
    if (out_path[0] != '\0') {
        static char ready_path[TAIL_SIZE];
        int dot = -1;

        for (i = 0; out_path[i] != '\0'; i++) {
            ready_path[i] = out_path[i];
            if (out_path[i] == '.') {
                dot = i;
            }
        }
        if (dot >= 0 && dot + 4 < TAIL_SIZE) {
            ready_path[dot + 1] = 'R';
            ready_path[dot + 2] = 'D';
            ready_path[dot + 3] = 'Y';
            ready_path[dot + 4] = '\0';
            dos_regs(&regs, 0x3C00);
            regs.dx = (WORD) ready_path;
            dos_int(0x21, &regs);
            if ((regs.flags & DOS_CARRY) == 0) {
                regs.bx = regs.ax;
                regs.ax = 0x3E00;
                dos_int(0x21, &regs);
            }
        }
    }
}

WORD dos_show_ring(const char *tag, WORD from)
{
    static const char *keys[6] = {"a", "b", "c", "d", "e", "f"};
    WORD now = dos_ring_next;
    WORD i;

    if ((WORD) (now - from) > DOS_RING) {
        from = (WORD) (now - DOS_RING);
    }
    for (i = from; i != now; i++) {
        volatile WORD *event = &dos_ring[(i & (DOS_RING - 1)) * 8];
        int k;

        dos_line(tag);
        dos_dec("n", i);
        dos_hex("v", event[0], 2);
        for (k = 0; k < 6; k++) {
            dos_hex(keys[k], event[1 + k], 4);
        }
        dos_hex("t", event[7], 4);
        dos_flush();
    }

    return now;
}
