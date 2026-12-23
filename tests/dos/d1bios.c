/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D1BIOS: the BIOS a DOS box gives. The data area's fields, the vectors nobody
 * serves, INT 11h, 12h, 15h C0h (its table) and 88h, INT 1Ah's count and clock against DOS's, the
 * ROM's last bytes and the video ROM's signature, the flags PUSHF shows after
 * CLI, STI and a POPF of 7000h, the ports a program reads first, four HLTs,
 * and an interrupt held back by CLI: whether it lands between an STI and a
 * CLI right after it, which a 386 would not allow. What a moment's time
 * gives (the count, the clock) is shown as how it relates to DOS's own.
 */
#include "kit.h"

const char dos_name[] = "D1BIOS";

/* No tick for this many loops: the tick count stands, and nothing here can be timed. */
#define STANDING 3000000UL
/* The BIOS points the vectors nobody serves at one IRET, DOS its own at another: one of each. */
#define BIOS_UNUSED 0xFF
#define DOS_UNUSED 0x3F
/* DOS's too, but programs call it while they wait, so a host may serve it. */
#define DOS_IDLE 0x28
/* The flags this file shows: NT, IOPL and IF. */
#define SHOWN_FLAGS 0x7200U

WORD flags_after_cli(void);
#pragma aux flags_after_cli = "cli" "pushf" "pop ax" "sti" value[ax];
WORD flags_after_sti(void);
#pragma aux flags_after_sti = "cli" "sti" "pushf" "pop ax" value[ax];
WORD flags_after_popf(void);
#pragma aux flags_after_popf = "pushf" "mov ax, 7000h" "push ax" "popf" "pushf" "pop ax" "popf" \
    value[ax];
void sti_cli(void);
#pragma aux sti_cli = "sti" "cli";
void halt(void);
#pragma aux halt = "hlt";

static void data_area(void)
{
    dos_line("bda");
    dos_hex("com1", dos_peekw(0x40, 0x00), 4);
    dos_hex("lpt1", dos_peekw(0x40, 0x08), 4);
    dos_hex("equipment", dos_peekw(0x40, 0x10), 4);
    dos_hex("memory", dos_peekw(0x40, 0x13), 4);
    dos_hex("flags", dos_peekw(0x40, 0x17), 4);
    dos_dec("empty", dos_peekw(0x40, 0x1A) == dos_peekw(0x40, 0x1C));
    dos_flush();
    dos_line("bda_more");
    dos_hex("buffer", dos_peekw(0x40, 0x80), 4);
    dos_hex("buffer_end", dos_peekw(0x40, 0x82), 4);
    dos_hex("disks", dos_peek(0x40, 0x75), 2);
    dos_hex("keyboard", dos_peek(0x40, 0x96), 2);
    dos_hex("leds", dos_peek(0x40, 0x97), 2);
    dos_flush();
    dos_line("bda_video");
    dos_hex("mode", dos_peek(0x40, 0x49), 2);
    dos_hex("columns", dos_peekw(0x40, 0x4A), 4);
    dos_hex("page_size", dos_peekw(0x40, 0x4C), 4);
    dos_hex("page_start", dos_peekw(0x40, 0x4E), 4);
    dos_hex("shape", (WORD) ((dos_peek(0x40, 0x61) << 8) | dos_peek(0x40, 0x60)), 4);
    dos_hex("page", dos_peek(0x40, 0x62), 2);
    dos_flush();
    dos_line("bda_video_more");
    dos_hex("crtc", dos_peekw(0x40, 0x63), 4);
    dos_hex("rows", dos_peek(0x40, 0x84), 2);
    dos_hex("height", dos_peekw(0x40, 0x85), 4);
    dos_hex("control", dos_peek(0x40, 0x87), 2);
    dos_hex("switches", dos_peek(0x40, 0x88), 2);
    dos_flush();
}

static DWORD vector(WORD v)
{
    return ((DWORD) dos_peekw(0, (WORD) (v * 4 + 2)) << 16) | dos_peekw(0, (WORD) (v * 4));
}

static int is_unused(WORD v, int empty)
{
    DWORD at = vector(v);

    if (empty) {
        return at == 0;
    }

    return v != DOS_IDLE && (at == vector(BIOS_UNUSED) || at == vector(DOS_UNUSED));
}

static char *put_vector(char *to, WORD v)
{
    static const char digits[] = "0123456789ABCDEF";

    *to++ = digits[v >> 4];
    *to++ = digits[v & 0x0F];

    return to;
}

/* Which vectors are @p empty, or else unused, in ranges. */
static void unused(const char *tag, int empty)
{
    static char list[400];
    char *to = list;
    WORD first;
    WORD v = 0;

    while (v < 256) {
        for (first = v; v < 256 && is_unused(v, empty); v++) {
        }
        if (v == first) {
            v++;
            continue;
        }
        if (to != list) {
            *to++ = ',';
        }
        to = put_vector(to, first);
        if (v - first > 1) {
            *to++ = '-';
            to = put_vector(to, (WORD) (v - 1));
        }
    }
    *to = '\0';
    dos_line(tag);
    dos_text("v", list);
    dos_flush();
}

static void show(const char *tag, const DosRegs *regs)
{
    dos_line(tag);
    dos_hex("ax", regs->ax, 4);
    dos_dec("cf", (regs->flags & DOS_CARRY) != 0);
    dos_flush();
}

static int bcd_ok(WORD value)
{
    return (value & 0x0F) <= 9 && ((value >> 4) & 0x0F) <= 9 && ((value >> 8) & 0x0F) <= 9 &&
           ((value >> 12) & 0x0F) <= 9;
}

static WORD from_bcd(BYTE value)
{
    return (WORD) ((value >> 4) * 10 + (value & 0x0F));
}

static void clock(void)
{
    DosRegs regs;
    DosRegs dos;
    DWORD bda = dos_ticks();
    DWORD count;

    dos_regs(&regs, 0x0000);
    dos_int(0x1A, &regs);
    count = ((DWORD) regs.cx << 16) | regs.dx;
    dos_line("1a_00");
    dos_dec("count_is_bda", count >= bda && count - bda <= 1);
    dos_hex("al", regs.ax & 0xFF, 2);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();

    dos_regs(&regs, 0x0200);
    dos_int(0x1A, &regs);
    dos_regs(&dos, 0x2C00);
    dos_int(0x21, &dos);
    dos_line("1a_02");
    dos_dec("bcd", bcd_ok(regs.cx) && bcd_ok(regs.dx));
    dos_dec("is_dos_hour_minute", from_bcd((BYTE) (regs.cx >> 8)) == (dos.cx >> 8) &&
                                      from_bcd((BYTE) regs.cx) == (dos.cx & 0xFF));
    dos_hex("dl", regs.dx & 0xFF, 2);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();

    dos_regs(&regs, 0x0400);
    dos_int(0x1A, &regs);
    dos_regs(&dos, 0x2A00);
    dos_int(0x21, &dos);
    dos_line("1a_04");
    dos_dec("bcd", bcd_ok(regs.cx) && bcd_ok(regs.dx));
    dos_dec("is_dos_date", from_bcd((BYTE) (regs.cx >> 8)) * 100 + from_bcd((BYTE) regs.cx) ==
                               dos.cx &&
                               from_bcd((BYTE) (regs.dx >> 8)) == (dos.dx >> 8) &&
                               from_bcd((BYTE) regs.dx) == (dos.dx & 0xFF));
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
}

static void services(void)
{
    DosRegs regs;

    dos_regs(&regs, 0);
    dos_int(0x11, &regs);
    show("11", &regs);
    dos_regs(&regs, 0);
    dos_int(0x12, &regs);
    show("12", &regs);
    dos_regs(&regs, 0xC000);
    regs.es = 0;
    dos_int(0x15, &regs);
    dos_line("15_c0");
    dos_hex("ah", regs.ax >> 8, 2);
    dos_hex("es", regs.es, 4);
    dos_hex("bx", regs.bx, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
    if ((regs.flags & DOS_CARRY) == 0 && regs.es != 0) {
        dos_line("15_c0_table");
        dos_bytes("b", regs.es, regs.bx, 10);
        dos_flush();
    }
    dos_regs(&regs, 0x8800);
    dos_int(0x15, &regs);
    show("15_88", &regs);
    clock();
    dos_line("rom_end");
    dos_bytes("b", 0xF000, 0xFFF0, 16);
    dos_flush();
    dos_line("rom_c000");
    dos_bytes("signature", 0xC000, 0, 2);
    dos_hex("pages", dos_peek(0xC000, 2), 2);
    dos_flush();
}

static void processor(void)
{
    dos_line("pushf");
    dos_hex("cli", flags_after_cli() & SHOWN_FLAGS, 4);
    dos_hex("sti", flags_after_sti() & SHOWN_FLAGS, 4);
    dos_hex("popf7000", flags_after_popf() & SHOWN_FLAGS, 4);
    dos_hex("now", dos_flags() & SHOWN_FLAGS, 4);
    dos_flush();
    dos_line("ports");
    dos_hex("in60", dos_in(0x60), 2);
    dos_hex("in61", dos_in(0x61), 2);
    dos_hex("in64", dos_in(0x64), 2);
    dos_hex("in21", dos_in(0x21), 2);
    dos_hex("inA1", dos_in(0xA1), 2);
    dos_out(0x80, 0x55);
    dos_hex("in80", dos_in(0x80), 2);
    dos_flush();
}

/* HLT with interrupts on waits for the next interrupt: how many ticks four took. */
static void halts(void)
{
    DWORD before = dos_ticks();
    DWORD after;
    int i;

    for (i = 0; i < 4; i++) {
        halt();
    }
    after = dos_ticks();
    dos_line("hlt4");
    dos_dec("ticks", (long) (after - before));
    dos_flush();
}

/* Loops of a fixed body between two tick edges, interrupts on; 0 with no tick. */
static DWORD loops_per_tick(void)
{
    volatile DWORD count = 0;
    DWORD edge = dos_ticks();

    while (dos_ticks() == edge) {
        if (++count > STANDING) {
            return 0;
        }
    }
    count = 0;
    edge = dos_ticks();
    while (dos_ticks() == edge) {
        count++;
    }

    return count;
}

/*
 * A tick held back by CLI: interrupts off over about three ticks of busy
 * time (the BIOS count stands meanwhile, so loops measure it), then STI and
 * CLI at once. The INT 8 count tells whether the held tick landed between
 * them, and after the last STI; the BIOS count how many ticks it took in.
 */
static void sti_shadow(void)
{
    DWORD per_tick = loops_per_tick();
    volatile DWORD spin;
    WORD before;
    WORD between;
    WORD after;
    DWORD start;

    if (per_tick == 0) {
        dos_line("sti_shadow");
        dos_text("skipped", "no_ticks");
        dos_flush();
        return;
    }
    dos_hook(0x08, DOS_HANDLER(dos_h08));
    start = dos_ticks();
    dos_cli();
    before = dos_counts[DOS_COUNT_08];
    /* Three times over by addition: a 32-bit multiply would need a runtime helper. */
    for (spin = 0; spin < per_tick + per_tick + per_tick; spin++) {
    }
    sti_cli();
    between = dos_counts[DOS_COUNT_08];
    dos_sti();
    halt();
    after = dos_counts[DOS_COUNT_08];
    dos_line("sti_shadow");
    dos_dec("ticks_seen", (long) (dos_ticks() - start));
    dos_dec("int8_between", (long) (WORD) (between - before));
    dos_dec("int8_after", (long) (WORD) (after - before));
    dos_flush();
}

int dos_main(void)
{
    data_area();
    unused("ivt_empty", 1);
    unused("ivt_unused", 0);
    services();
    processor();
    halts();
    sti_shadow();
    dos_end(0);

    return 0;
}
