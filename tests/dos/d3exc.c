/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3EXC: a DPMI client's processor exceptions. Each fault with a handler set
 * by 0203h: the vector it comes as, its error code, the frame, the stack and
 * the flags; the first ones again with an interrupt handler alone; and the
 * instructions only a system may run, which a host may carry out instead.
 *
 *   /B:16 or /B:32   the client's width
 *   /U:nn            piece nn (two decimal digits) with no handler, and nothing
 *                    else: what the user is shown, and what the program ends with
 */
#include "pm.h"

const char dos_name[] = "D3EXC";

#define PIECES 23
#define PIECE_STEP 1
#define PIECE_ABSENT 6
#define PIECE_LIMIT 8
#define PIECE_PAGE 12
#define PIECE_IN 14
#define PIECE_CR0 15
#define PIECE_CR0_WRITE 16
#define PIECE_DR7 18
#define PIECE_X87 21
#define PIECE_WATCH 22
#define STUB_SIZE 5
#define VECTORS 32

/* An address no DOS program is given: inside the first 2 GB, far above its memory. */
#define NOWHERE 0x7F000000UL

static const char *names[PIECES] = {
    "divide", "step", "int3", "into", "bound", "ud2", "absent", "stack",
    "limit", "null", "selector", "code", "page", "hlt", "in", "cr0",
    "cr0_write", "cr3", "dr7", "clts", "wbinvd", "x87", "watch"};

extern void x16_stubs(void);
extern void x32_stubs(void);
extern void i16_stubs(void);
extern void i32_stubs(void);
extern void x_table(void);
extern WORD x_sel;
extern DWORD x_value;
extern DWORD x_sp;
extern DWORD x_watched;
#pragma aux x_sel "x_sel_"
#pragma aux x_value "x_value_"
#pragma aux x_sp "x_sp_"
#pragma aux x_watched "x_watched_"
WORD x_try(WORD piece);
void x_fninit(void);

static DWORD kept_offsets[VECTORS];
static WORD kept_selectors[VECTORS];
static BYTE set[VECTORS];

static int failed(const PmRegs *regs)
{
    return (regs->flags & DOS_CARRY) != 0;
}

/* The first @p count vectors' handlers kept, then ours: 0202h and 0203h, or 0204h and 0205h. */
static void install(WORD get, WORD count, WORD stubs)
{
    PmRegs regs;
    WORD i;

    for (i = 0; i < count; i++) {
        pm_regs(&regs, 0);
        regs.ebx = i;
        pm_dpmi(get, &regs);
        set[i] = (BYTE) !failed(&regs);
        kept_selectors[i] = (WORD) regs.ecx;
        kept_offsets[i] = regs.edx;
        pm_regs(&regs, 0);
        regs.ebx = i;
        regs.ecx = dos_cs();
        regs.edx = (WORD) (stubs + i * STUB_SIZE);
        if (pm_dpmi((WORD) (get + 1), &regs)) {
            set[i] = 0;
        }
    }
}

static void put_back(WORD get, WORD count)
{
    PmRegs regs;
    WORD i;

    for (i = 0; i < count; i++) {
        if (!set[i]) {
            continue;
        }
        pm_regs(&regs, 0);
        regs.ebx = i;
        regs.ecx = kept_selectors[i];
        regs.edx = kept_offsets[i];
        pm_dpmi((WORD) (get + 1), &regs);
    }
}

/* The selector a piece loads: absent, a byte long, or over memory nobody has. */
static void prepare(WORD piece)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ebx = x_sel;
    regs.ecx = piece == PIECE_ABSENT ? 0x0072 : 0x00F2;
    pm_dpmi(0x0009, &regs);
    pm_regs(&regs, 0);
    regs.ebx = x_sel;
    regs.edx = piece == PIECE_LIMIT ? 0 : 0xFFFF;
    pm_dpmi(0x0008, &regs);
    pm_regs(&regs, 0);
    regs.ebx = x_sel;
    regs.ecx = piece == PIECE_PAGE ? (WORD) (NOWHERE >> 16) : 0;
    pm_dpmi(0x0007, &regs);
}

/* The host's frame: the error code, then where the fault was and with which stack. */
static void show_exception(WORD piece, const PmFrame *frame)
{
    WORD start = dos_peekw(dos_cs(), (WORD) (PM_CODE(x_table) + piece * 2));
    const WORD *s = frame->stack;
    const DWORD *d = (const DWORD *) frame->stack;
    int wide = pm_bits == 32;
    DWORD error = wide ? d[2] : s[2];
    DWORD ip = wide ? d[3] : s[3];
    WORD cs = wide ? (WORD) d[4] : s[4];
    DWORD flags = wide ? d[5] : s[5];
    DWORD sp = wide ? d[6] : s[6];
    WORD ss = wide ? (WORD) d[7] : s[7];

    dos_line("exception");
    dos_text("of", names[piece]);
    dos_hex("vector", frame->id, 2);
    dos_hex("error", (WORD) error, 4);
    dos_signed("at", ip - start);
    dos_dec("cs_ours", cs == dos_cs());
    dos_dec("ss_ours", ss == pm_ss());
    dos_dec("sp_below", (long) (WORD) ((WORD) x_sp - (WORD) sp));
    dos_flush();
    dos_line("exception_2");
    dos_text("of", names[piece]);
    dos_dec("own_ss", frame->ss == pm_ss());
    dos_hex("vif", frame->interrupts, 4);
    dos_dec("ret_if", (flags & DOS_INTERRUPT) != 0);
    dos_dec("ret_tf", (flags & 0x100) != 0);
    dos_dec("ds_ours", frame->ds == dos_ds());
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_exception");
        dos_text("of", names[piece]);
        dos_hex("ss", frame->ss, 4);
        dos_hex("esp", frame->esp, 8);
        dos_hex("eflags", frame->eflags, 8);
        dos_flush();
        dos_line("raw_exception_stack");
        dos_text("of", names[piece]);
        dos_bytes("stack", dos_ds(), (WORD) frame->stack, wide ? 32 : 16);
        dos_flush();
        /* What lies above the frame: DPMI 1.0 puts a second, longer one there. */
        dos_line("raw_exception_above");
        dos_text("of", names[piece]);
        dos_dec("bytes", frame->stack_bytes);
        dos_bytes("stack", dos_ds(), (WORD) frame->stack + (wide ? 32 : 16), 32);
        dos_flush();
    }
}

static void show_interrupt(WORD piece, const PmFrame *frame)
{
    WORD start = dos_peekw(dos_cs(), (WORD) (PM_CODE(x_table) + piece * 2));
    const DWORD *d = (const DWORD *) frame->stack;
    DWORD ip = pm_bits == 32 ? d[0] : frame->stack[0];

    dos_line("interrupt");
    dos_text("of", names[piece]);
    dos_hex("vector", frame->id, 2);
    dos_signed("at", ip - start);
    dos_dec("own_ss", frame->ss == pm_ss());
    dos_hex("vif", frame->interrupts, 4);
    dos_flush();
}

static void run(WORD piece, int as_interrupt)
{
    WORD from = pm_frame_next;
    WORD came;

    dos_line("trying");
    dos_text("of", names[piece]);
    dos_flush();
    dos_commit();
    came = x_try(piece);
    dos_line("tried");
    dos_text("of", names[piece]);
    dos_dec("came", came);
    dos_dec("handled", (WORD) (pm_frame_next - from));
    dos_flush();
    if (pm_frame_next != from) {
        if (as_interrupt) {
            show_interrupt(piece, &pm_frames[from & (PM_FRAMES - 1)]);
        } else {
            show_exception(piece, &pm_frames[from & (PM_FRAMES - 1)]);
        }
    }
    if (!came && pm_raw() && piece >= PIECE_IN && piece <= PIECE_DR7) {
        dos_line("raw_value");
        dos_text("of", names[piece]);
        dos_hex("value", x_value, 8);
        dos_flush();
    }
    if (piece == PIECE_X87) {
        x_fninit();
    }
}

/* A write watched by 0B00h: the exception it raises, and 0B02h's word on it. */
static void watch(void)
{
    DWORD at = ((DWORD) pm_real_ds << 4) + (WORD) &x_watched;
    PmRegs regs;
    WORD handle;

    pm_regs(&regs, 0);
    regs.ebx = (WORD) (at >> 16);
    regs.ecx = (WORD) at;
    regs.edx = 0x0104;
    pm_dpmi(0x0B00, &regs);
    handle = (WORD) regs.ebx;
    dos_line("watching");
    dos_dec("aligned", (at & 3) == 0);
    dos_dec("cf", failed(&regs));
    dos_flush();
    if (failed(&regs)) {
        return;
    }
    run(PIECE_WATCH, 0);
    pm_regs(&regs, 0);
    regs.ebx = handle;
    pm_dpmi(0x0B02, &regs);
    dos_line("watched");
    dos_dec("cf", failed(&regs));
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
    pm_regs(&regs, 0);
    regs.ebx = handle;
    pm_dpmi(0x0B01, &regs);
}

int dos_main(void)
{
    const char *unhandled = dos_option('U');
    WORD alone = PIECES;
    PmRegs regs;
    WORD i;

    if (unhandled != 0) {
        alone = (WORD) ((unhandled[0] - '0') * 10 + (unhandled[1] - '0'));
    }
    if (!pm_enter()) {
        dos_end(0);
        return 1;
    }
    pm_regs(&regs, 0);
    regs.ecx = 1;
    pm_dpmi(0x0000, &regs);
    x_sel = (WORD) regs.eax;
    if (unhandled != 0) {
        if (alone < PIECE_WATCH) {
            prepare(alone);
            run(alone, 0);
        }
        dos_end(0);
        pm_exit(9);
    }
    install(0x0202, VECTORS, pm_bits == 32 ? PM_CODE(x32_stubs) : PM_CODE(x16_stubs));
    for (i = 0; i < PIECE_WATCH; i++) {
        /* CR0 goes back only as it was read. */
        if (i == PIECE_CR0_WRITE && x_value == 0) {
            continue;
        }
        if (i == PIECE_CR0) {
            x_value = 0;
        }
        prepare(i);
        run(i, 0);
    }
    watch();
    put_back(0x0202, VECTORS);
    dos_commit();
    /*
     * The ones an interrupt handler may get instead, with none for the exception. Not the single
     * step: Windows 95 as a whole stands still for good at it.
     */
    install(0x0204, 6, pm_bits == 32 ? PM_CODE(i32_stubs) : PM_CODE(i16_stubs));
    for (i = 0; i < 5; i++) {
        if (i != PIECE_STEP) {
            run(i, 1);
        }
    }
    put_back(0x0204, 6);
    dos_end(0);
    pm_exit(0);

    return 0;
}
