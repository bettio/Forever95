/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DOS test programs' kit. A program defines dos_name and dos_main; the
 * startup keeps the registers it began with, and the program prints what it
 * finds as lines "NAME:tag|key=value|..." ending "NAME:END|verdict=n". The
 * lines go to the file named by /O:path in the command tail when there is
 * one, written line by line so that a hang keeps what came before, and to
 * DOS handle 1 otherwise, held until the end when handle 1 is a device so
 * that a program never draws on the screen it measures. A program prints
 * data, never a verdict of its own about Windows 95.
 *
 * No C runtime is linked: every DOS or BIOS call is a real INT instruction
 * made from a register block, since what a far call through the vector
 * table would reach is not what an INT reaches under Windows 95.
 */
#ifndef DOS_KIT_H
#define DOS_KIT_H

typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;

#define DOS_CARRY 0x0001U
#define DOS_ZERO 0x0040U
#define DOS_INTERRUPT 0x0200U

/* A call's registers: going in, and as the interrupt left them. */
typedef struct
{
    WORD ax, bx, cx, dx, si, di, bp, ds, es;
    /* Going in: only the carry counts, set or cleared just before the INT. */
    WORD flags_in;
    /* Coming back: the flags the interrupt returned. */
    WORD flags;
} DosRegs;

/* The startup's records: ax bx cx dx si di bp sp ds es ss cs flags at entry. */
extern WORD dos_entry[13];
/* The high words of eax ebx ecx edx esi edi ebp esp at entry. */
extern WORD dos_entry_high[8];
/* The word at SS:SP at entry (a .COM's), and 4Ah's answer: ax, bx and the carry. */
extern WORD dos_entry_top;
extern WORD dos_shrink[3];
/* What the kit's INT 23h and 24h recorders saw. */
extern WORD dos_breaks;
extern WORD dos_asked_again;
extern WORD dos_critical;
#pragma aux dos_entry "dos_entry_"
#pragma aux dos_entry_high "dos_entry_high_"
#pragma aux dos_entry_top "dos_entry_top_"
#pragma aux dos_shrink "dos_shrink_"
#pragma aux dos_breaks "dos_breaks_"
#pragma aux dos_asked_again "dos_asked_again_"
#pragma aux dos_critical "dos_critical_"

/* Each program's own; its answer is its exit code. */
extern const char dos_name[];
int dos_main(void);

/* INT @p vector with @p regs, which come back as the interrupt left them. */
void dos_int(BYTE vector, DosRegs *regs);
/* A register block with everything zero but AX and DS=ES=DGROUP. */
void dos_regs(DosRegs *regs, WORD ax);

/* DGROUP's segment, for a call's DS, and the code's, for a handler's address. */
WORD dos_ds(void);
#pragma aux dos_ds = "mov ax, ds" value[ax];
WORD dos_cs(void);
#pragma aux dos_cs = "mov ax, cs" value[ax];

/* Far memory, byte and word at a time. */
BYTE dos_peek(WORD segment, WORD offset);
WORD dos_peekw(WORD segment, WORD offset);
void dos_poke(WORD segment, WORD offset, BYTE value);
void dos_pokew(WORD segment, WORD offset, WORD value);

/* Ports. */
BYTE dos_in(WORD port);
void dos_out(WORD port, BYTE value);
#pragma aux dos_in = "in al, dx" parm[dx] value[al];
#pragma aux dos_out = "out dx, al" parm[dx] [al];

/* The flags as PUSHF shows them now, and the interrupt flag set or cleared. */
WORD dos_flags(void);
#pragma aux dos_flags = "pushf" "pop ax" value[ax];
void dos_cli(void);
void dos_sti(void);
#pragma aux dos_cli = "cli";
#pragma aux dos_sti = "sti";

/* The command tail's words: /O:path is the kit's, the rest each program's. */
const char *dos_option(char letter);
/* The tail's first word that is not an option, or "". */
const char *dos_argument(void);
/* The command tail as PSP:80h holds it, NUL-ended. */
const char *dos_tail(void);
/* Whether the tail has the switch /letter, with a value or without. */
int dos_flag(char letter);

/* A line: dos_line starts it, the others add fields, dos_flush ends it. */
void dos_line(const char *tag);
void dos_hex(const char *key, DWORD value, int digits);
void dos_dec(const char *key, long value);
/* A 32-bit difference as a sign and eight digits. */
void dos_signed(const char *key, DWORD value);
void dos_text(const char *key, const char *text);
void dos_ftext(const char *key, WORD segment, WORD offset, WORD limit);
void dos_bytes(const char *key, WORD segment, WORD offset, WORD count);
/* A call's block as fields ax..di ds es and cf, zf. */
void dos_regs_fields(const DosRegs *regs);
void dos_flush(void);
/* A whole line of a call's results, tagged. */
void dos_show(const char *tag, const DosRegs *regs);
/* The last line, "NAME:END|verdict=n", and the held lines' output. */
void dos_end(int verdict);

/* The lines' file committed (68h), so that what was written survives a guest that is killed. */
void dos_commit(void);

/*
 * This program started again with /@p letter alone in its command tail (self.c): its exit code, or
 * FFh when it did not start.
 */
BYTE dos_run_self(char letter);

/* The BIOS's data: its segment, 0040h, or in protected mode the selector pm.c puts here. */
extern WORD dos_bios;
/* The BIOS's tick count, 0040:006C. */
DWORD dos_ticks(void);
/* Waits @p ticks BIOS ticks, giving the slice back; ends early when no clock runs. */
void dos_wait(WORD ticks);

/*
 * Waits for a key through INT 16h 01h/00h, at most @p ticks BIOS ticks;
 * 0xFFFF when none came. Never INT 16h 00h alone, so a lost key never hangs a
 * probe.
 */
WORD dos_key(WORD ticks);
/* The BIOS keyboard buffer emptied, then "D1 READY name set" on row 0, and the .RDY file. */
void dos_ready(const char *set);

/*
 * Vector hooks the kit restores at the end: @p handler is a handler's offset
 * in the code segment (DOS_HANDLER), the answer the vector's old far address.
 */
DWORD dos_hook(BYTE vector, WORD handler);
void dos_unhook_all(void);

/* The kit's handlers (ints.asm): each counts in dos_counts and chains. */
extern void dos_h08(void);
extern void dos_h09(void);
extern void dos_h15(void);
extern void dos_h1b(void);
extern void dos_h1c(void);
extern void dos_hmouse(void);
extern void dos_h74(void);
extern void dos_h21(void);
/* ^C's handlers that return far, the FLAGS left to DOS: the carry clear, or set. */
extern void dos_h23_clear(void);
extern void dos_h23_carry(void);
extern void dos_h23_found(void);
extern void dos_h23_asks(void);
#pragma aux dos_h08 "dos_h08_"
#pragma aux dos_h09 "dos_h09_"
#pragma aux dos_h15 "dos_h15_"
#pragma aux dos_h1b "dos_h1b_"
#pragma aux dos_h1c "dos_h1c_"
#pragma aux dos_hmouse "dos_hmouse_"
#pragma aux dos_h74 "dos_h74_"
#pragma aux dos_h21 "dos_h21_"
#pragma aux dos_h23_clear "dos_h23_clear_"
#pragma aux dos_h23_carry "dos_h23_carry_"
#pragma aux dos_h23_found "dos_h23_found_"
#pragma aux dos_h23_asks "dos_h23_asks_"
#define DOS_HANDLER(handler) ((WORD) (handler))

/* INT 8, 9, 15h 4Fh, 1Bh, 1Ch, 23h, 24h, the mouse handler's calls and INT 74h. */
#define DOS_COUNT_08 0
#define DOS_COUNT_09 1
#define DOS_COUNT_15 2
#define DOS_COUNT_1B 3
#define DOS_COUNT_1C 4
#define DOS_COUNT_23 5
#define DOS_COUNT_24 6
#define DOS_COUNT_MOUSE 7
#define DOS_COUNT_74 8
extern volatile WORD dos_counts[9];
#pragma aux dos_counts "dos_counts_"

/*
 * The ring of the last DOS_RING events, eight words each: the vector, six
 * words of what it saw, and the tick count's low word. INT 9 keeps port 60h's
 * byte in word 1. INT 15h 4Fh keeps AX going in (vector 15h) or as answered
 * (vector F5h) in word 1 and the carry in word 2 (FFFFh set). The mouse
 * handler keeps AX BX CX DX SI DI in words 1 to 6.
 */
#define DOS_RING 64
extern volatile WORD dos_ring[DOS_RING * 8];
extern volatile WORD dos_ring_next;
#pragma aux dos_ring "dos_ring_"
#pragma aux dos_ring_next "dos_ring_next_"
/* The events since @p from, each a line tagged @p tag. Answers the count now. */
WORD dos_show_ring(const char *tag, WORD from);

#endif
