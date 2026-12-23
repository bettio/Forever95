/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The kit's protected mode (pm_a.asm, pm.c): a program calls pm_enter, and goes
 * on as a DPMI client, 16-bit or 32-bit as /B:16 or /B:32 in its command tail
 * says. Its code stays 16-bit and its data where it was, so the kit's lines
 * work on, through INT 21h from protected mode. It ends with pm_exit alone:
 * a DPMI client ends by 4Ch, in protected mode, and the kit's way back would
 * give DOS vectors with real-mode segments in DS.
 *
 * A line whose tag begins "raw_" holds what differs by nature from one DPMI
 * host to another (selectors, addresses, amounts); /T leaves those out.
 */
#ifndef DOS_PM_H
#define DOS_PM_H

#include "kit.h"

/* A call's registers, as in DosRegs, 32 bits wide. */
typedef struct
{
    DWORD eax, ebx, ecx, edx, esi, edi, ebp;
    WORD ds, es, fs, gs;
    WORD flags_in;
    WORD flags;
} PmRegs;

/* The registers before the switch's call and after it. */
typedef struct
{
    DWORD eax, ebx, ecx, edx, esi, edi, ebp, esp;
    DWORD eflags;
    WORD cs, ds, es, fs, gs, ss;
} PmSnapshot;

/* What a handler was entered with: its registers, its own number, its stack and what lay on it. */
typedef struct
{
    DWORD eflags;
    WORD gs, fs, es, ds;
    DWORD edi, esi, ebp, unused, ebx, edx, ecx, eax;
    WORD id;
    WORD ss;
    DWORD esp;
    /* 0902h's AL: the virtual interrupt flag, FFFFh for a real-mode handler. */
    WORD interrupts;
    WORD stack_bytes;
    WORD stack[32];
    WORD cs;
    WORD ticks;
    WORD spare[2];
} PmFrame;

#define PM_FRAMES 16
#define PM_REFUSED 0xFFFFFFFFUL
/* LAR's bits worth reading: the access byte and the G and D bits. */
#define PM_RIGHTS(lar) ((WORD) (((lar) >> 8) & 0xC0FFU))

extern PmSnapshot pm_before;
extern PmSnapshot pm_after;
extern DWORD pm_entry;
extern WORD pm_host;
extern WORD pm_failed;
extern PmFrame pm_frames[PM_FRAMES];
extern volatile WORD pm_frame_next;
#pragma aux pm_before "pm_before_"
#pragma aux pm_after "pm_after_"
#pragma aux pm_entry "pm_entry_"
#pragma aux pm_host "pm_host_"
#pragma aux pm_failed "pm_failed_"
#pragma aux pm_frames "pm_frames_"
#pragma aux pm_frame_next "pm_frame_next_"

/* 0 in real mode, then 16 or 32, the client's width. */
extern WORD pm_bits;
/* This program's code and data segments as real mode addresses them. */
extern WORD pm_real_cs;
extern WORD pm_real_ds;
/* A data selector over the code segment, the BIOS's data, and the first megabyte's start. */
extern WORD pm_code;
extern WORD pm_bios_data;
/* The PSP's segment, and its selector as the switch left it in ES. */
extern WORD pm_real_psp;
extern WORD pm_psp;

/* The switch alone: AX = @p flags. pm_failed says whether it came back in real mode. */
void pm_switch(WORD flags);
/* INT @p vector with @p regs, in the mode the program is in. */
void pm_int(BYTE vector, PmRegs *regs);
/* A block zeroed but for AX and DS = ES = the program's data. */
void pm_regs(PmRegs *regs, WORD ax);
/* INT 31h with @p regs, AX = @p function; answers the carry. */
int pm_dpmi(WORD function, PmRegs *regs);

/* What the processor says of a selector; PM_REFUSED when it refuses it. */
DWORD pm_lar(WORD selector);
DWORD pm_lsl(WORD selector);
WORD pm_verr(WORD selector);
WORD pm_verw(WORD selector);
/* 0006h's base, PM_REFUSED when the call fails. */
DWORD pm_base(WORD selector);

WORD pm_es(void);
WORD pm_fs(void);
WORD pm_gs(void);
WORD pm_ss(void);
void pm_set_fs(WORD selector);
void pm_set_gs(WORD selector);
DWORD pm_eflags(void);
DWORD pm_esp(void);
WORD pm_msw(void);
/* SGDT's six bytes, SIDT's six, SLDT's word and STR's: protected mode alone. */
void pm_tables(BYTE *into);

/* Memory by selector and 32-bit offset. */
BYTE pm_peek(WORD selector, DWORD offset);
DWORD pm_peekd(WORD selector, DWORD offset);
void pm_poke(WORD selector, DWORD offset, BYTE value);
void pm_poked(WORD selector, DWORD offset, DWORD value);
#pragma aux pm_peek parm[ax][cx bx] value[al];
#pragma aux pm_peekd parm[ax][cx bx] value[dx ax];
/* DX and not DL: a byte asked in DL is pushed on the stack instead. */
#pragma aux pm_poke parm[ax][cx bx][dx];
#pragma aux pm_poked parm[ax][cx bx][di si];

/* The code segment's words a handler reads; PM_CODE gives a name's offset there. */
extern void rm_ds(void);
extern void pm_ds(void);
extern void pm_bios(void);
extern void pm_wide(void);
extern void pm_h_id(void);
/* The recorders, for a program's own handlers, and one that records and returns. */
extern void pm_record(void);
extern void rm_record(void);
extern void pm_h_iret(void);
#define PM_CODE(name) ((WORD) (name))
/* A word of the code segment written, in either mode. */
void pm_code_word(WORD offset, WORD value);

/* 2Fh 1687h: 1 and its answer in @p found when there is a DPMI host. */
int pm_find(DosRegs *found);
/* DOS memory for the host's private data; 0 when there is none left. */
int pm_host_area(WORD paragraphs);
/* After a good switch: pm_bits, pm_code, pm_bios_data and the handlers' words. */
void pm_started(WORD bits);
/* /B's width, 16 when it is not there. */
WORD pm_wanted(void);
/* All of that, the usual way; a line says why not. Answers 1 in protected mode. */
int pm_enter(void);
/* 4Ch in the mode the program is in, with no way back: the lines must be out already. */
void pm_exit(BYTE code);

/* Lines whose values are the host's own go out only without /T. */
int pm_raw(void);
/* eax to edi and the carry, whole. */
void pm_show(const char *tag, const PmRegs *regs);
/*
 * A selector: whether it is null, its table and privilege, its rights, its
 * limit, and its base less @p origin.
 */
void pm_show_selector(const char *tag, const char *which, WORD selector, DWORD origin);

/* The real-mode call structure of 0300h to 0304h, 50 bytes. */
typedef struct
{
    DWORD edi, esi, ebp, reserved, ebx, edx, ecx, eax;
    WORD flags, es, ds, fs, gs, ip, cs, sp, ss;
} PmReal;

/* All zero, so that the host gives the call its stack. */
void pm_real_regs(PmReal *regs);
/* 0300h (INT @p vector), 0301h or 0302h over @p regs, no words copied; answers the carry. */
int pm_call_real(WORD function, BYTE vector, PmReal *regs, WORD *error);

#endif
