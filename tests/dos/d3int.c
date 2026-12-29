/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3INT: a DPMI client's interrupts. The vectors it starts with; which
 * handler gets a software interrupt, one reflected to real mode, and the
 * timer's, on which stack and with which flags; the virtual interrupt flag
 * under INT 31h 0900h to 0902h, CLI, STI, POPF and IRET; ticks held back
 * while it is off; and a tick that comes in over another.
 *
 *   /B:16 or /B:32   the client's width
 */
#include "pm.h"

const char dos_name[] = "D3INT";

#define TIMER_PM_08 1
#define TIMER_PM_1C 2
#define TIMER_RM_08 4
#define TIMER_RM_1C 8
#define TIMER_IN_REAL_MODE 16

typedef struct
{
    DWORD offset;
    WORD selector;
} Vector;

extern void h08_old(void);
extern void h08_16(void);
extern void h08_32(void);
extern void h1c_old(void);
extern void h1c_16(void);
extern void h1c_32(void);
extern void nest_16(void);
extern void nest_32(void);
extern void r08_old(void);
extern void r08(void);
extern void r1c_old(void);
extern void r1c(void);
extern void r62(void);
extern void rwait(void);
extern volatile WORD nest_state;
#pragma aux nest_state "nest_state_"

void if_iret(WORD flags);
void if_popf(WORD flags);
#pragma aux if_popf = "push ax" "popf" parm[ax];

static int failed(const PmRegs *regs)
{
    return (regs->flags & DOS_CARRY) != 0;
}

static void pm_get(BYTE vector, Vector *at)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ebx = vector;
    pm_dpmi(0x0204, &regs);
    at->offset = pm_bits == 32 ? regs.edx : (WORD) regs.edx;
    at->selector = (WORD) regs.ecx;
}

/* Answers INT 31h's AX when it fails, 0 when it does not. */
static WORD pm_set(WORD function, WORD vector, WORD selector, DWORD offset)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ebx = vector;
    regs.ecx = selector;
    regs.edx = offset;

    return pm_dpmi(function, &regs) ? (WORD) regs.eax : 0;
}

static void rm_get(BYTE vector, WORD *segment, WORD *offset)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ebx = vector;
    pm_dpmi(0x0200, &regs);
    *segment = (WORD) regs.ecx;
    *offset = (WORD) regs.edx;
}

static void rm_put(BYTE vector, WORD segment, WORD offset)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ebx = vector;
    regs.ecx = segment;
    regs.edx = offset;
    pm_dpmi(0x0201, &regs);
}

/* A protected-mode handler put before the one that is there, whose address goes beside it. */
static void pm_hook(BYTE vector, WORD narrow, WORD wide, WORD old_words, Vector *kept)
{
    pm_get(vector, kept);
    pm_code_word(old_words, (WORD) kept->offset);
    if (pm_bits == 32) {
        pm_code_word((WORD) (old_words + 2), (WORD) (kept->offset >> 16));
        pm_code_word((WORD) (old_words + 4), kept->selector);
    } else {
        pm_code_word((WORD) (old_words + 2), kept->selector);
    }
    pm_set(0x0205, vector, dos_cs(), pm_bits == 32 ? wide : narrow);
}

static void rm_hook(BYTE vector, WORD handler, WORD old_words, WORD *segment, WORD *offset)
{
    rm_get(vector, segment, offset);
    pm_code_word(old_words, *offset);
    pm_code_word((WORD) (old_words + 2), *segment);
    rm_put(vector, pm_real_cs, handler);
}

/* Where a handler ran, with which flags, and the interrupt's own frame on its stack. */
static void show_frame(const char *what, WORD index, DWORD esp)
{
    const PmFrame *frame = &pm_frames[index & (PM_FRAMES - 1)];
    int real = frame->interrupts == 0xFFFFU;
    int wide = pm_bits == 32 && !real;
    WORD cs = frame->stack[wide ? 2 : 1];
    WORD flags = frame->stack[wide ? 4 : 2];

    dos_line("frame");
    dos_text("of", what);
    dos_hex("id", frame->id, 3);
    if (!real) {
        dos_dec("own_ss", frame->ss == pm_ss());
        if (frame->ss == pm_ss()) {
            /* SP alone: a 16-bit client's ESP has the host's leavings above it. */
            dos_dec("depth", (WORD) ((WORD) esp - (WORD) frame->esp));
        }
        dos_hex("vif", frame->interrupts, 4);
    }
    dos_dec("if", (frame->eflags & DOS_INTERRUPT) != 0);
    dos_dec("from_us", cs == (real ? pm_real_cs : dos_cs()));
    dos_dec("ret_if", (flags & DOS_INTERRUPT) != 0);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_frame");
        dos_hex("id", frame->id, 3);
        dos_hex("ss", frame->ss, 4);
        dos_hex("esp", frame->esp, 8);
        dos_hex("eflags", frame->eflags, 8);
        dos_hex("room", frame->stack_bytes, 4);
        dos_bytes("stack", dos_ds(), (WORD) frame->stack, wide ? 12 : 6);
        dos_flush();
    }
}

/* The vectors a client starts with, by 0204h and by DOS's 35h, and 0200h beside the table itself. */
static void defaults(void)
{
    static const BYTE shown[] = {0x00, 0x01, 0x03, 0x08, 0x09, 0x10, 0x1C, 0x21, 0x23,
                                 0x24, 0x2F, 0x31, 0x33, 0x60, 0x70, 0xFF};
    Vector first;
    Vector second;
    Vector now;
    PmRegs regs;
    WORD one_selector = 0;
    WORD even = 0;
    WORD same_35 = 0;
    WORD same_table = 0;
    DWORD expected;
    WORD zero;
    WORD i;

    pm_get(0, &first);
    pm_get(1, &second);
    expected = first.offset;
    pm_regs(&regs, 0);
    pm_dpmi(0x0002, &regs);
    zero = (WORD) regs.eax;
    for (i = 0; i < 256; i++) {
        WORD segment;
        WORD offset;

        pm_get((BYTE) i, &now);
        if (now.selector == first.selector) {
            one_selector++;
        }
        if (now.offset == expected) {
            even++;
        }
        expected += second.offset - first.offset;
        pm_regs(&regs, 0x3500 | i);
        pm_int(0x21, &regs);
        if (regs.es == now.selector
            && (pm_bits == 32 ? regs.ebx : (WORD) regs.ebx) == now.offset) {
            same_35++;
        }
        rm_get((BYTE) i, &segment, &offset);
        if (dos_peekw(zero, (WORD) (i * 4)) == offset
            && dos_peekw(zero, (WORD) (i * 4 + 2)) == segment) {
            same_table++;
        }
    }
    dos_line("defaults");
    dos_dec("same_by_35", same_35);
    dos_dec("0200_is_table", same_table);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_defaults");
        dos_dec("one_selector", one_selector);
        dos_dec("evenly_apart", even);
        dos_signed("apart", second.offset - first.offset);
        dos_flush();
        for (i = 0; i < sizeof(shown); i++) {
            pm_get(shown[i], &now);
            dos_line("raw_default");
            dos_hex("of", shown[i], 2);
            dos_hex("selector", now.selector, 4);
            dos_hex("offset", now.offset, 8);
            dos_flush();
        }
        for (i = 0; i < 32; i += 8) {
            pm_regs(&regs, 0);
            regs.ebx = i;
            pm_dpmi(0x0202, &regs);
            dos_line("raw_default_exception");
            dos_hex("of", i, 2);
            dos_hex("selector", (WORD) regs.ecx, 4);
            dos_hex("offset", regs.edx, 8);
            dos_flush();
        }
    }
}

static void refusal(const char *what, WORD function, WORD vector, WORD selector)
{
    WORD error = pm_set(function, vector, selector, 0x10);

    dos_line("set");
    dos_text("of", what);
    dos_hex("fn", function, 4);
    dos_hex("ax", error, 4);
    dos_flush();
}

/* Handlers with selectors that are no code of the client's; each vector is put back. */
static void refusals(void)
{
    Vector kept;
    PmRegs regs;

    pm_get(0x61, &kept);
    refusal("0000", 0x0205, 0x61, 0x0000);
    refusal("0008", 0x0205, 0x61, 0x0008);
    refusal("fff7", 0x0205, 0x61, 0xFFF7);
    refusal("own_ds", 0x0205, 0x61, dos_ds());
    pm_set(0x0205, 0x61, kept.selector, kept.offset);
    pm_regs(&regs, 0);
    regs.ebx = 0x1F;
    pm_dpmi(0x0202, &regs);
    dos_line("exception_1f");
    dos_dec("cf", failed(&regs));
    dos_flush();
    refusal("0000", 0x0203, 0x1F, 0x0000);
    refusal("fff7", 0x0203, 0x1F, 0xFFF7);
    refusal("own_ds", 0x0203, 0x1F, dos_ds());
    if (!failed(&regs)) {
        pm_set(0x0203, 0x1F, (WORD) regs.ecx, regs.edx);
    }
    refusal("vector_20", 0x0203, 0x20, dos_cs());
    pm_regs(&regs, 0);
    regs.ebx = 0x20;
    pm_dpmi(0x0202, &regs);
    dos_line("exception_20");
    dos_dec("cf", failed(&regs));
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
}

static WORD dpmi_if(WORD function)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    pm_dpmi(function, &regs);

    return (WORD) regs.eax;
}

/* Both flags read before the line goes out: INT 21h may change them. */
static void state(const char *what)
{
    WORD flags = dos_flags();
    WORD ax = dpmi_if(0x0902);

    dos_line("state");
    dos_text("of", what);
    dos_hex("ax", ax, 4);
    dos_dec("if", (flags & DOS_INTERRUPT) != 0);
    dos_flush();
}

/* A wait that never leaves protected mode: the BIOS's count read through its selector. */
static void spin(WORD ticks)
{
    DWORD from = dos_ticks();
    DWORD bound = 20000000UL;

    while (dos_ticks() - from < ticks && --bound != 0) {
    }
}

/* A software interrupt to a protected-mode handler, with the virtual flag on and off. */
static void software(void)
{
    static const BYTE vectors[] = {0x60, 0x1C, 0x23, 0x24, 0x05, 0x03, 0x01, 0x70};
    Vector kept;
    PmRegs regs;
    DWORD esp;
    WORD from;
    int i;
    int off;

    for (i = 0; i < (int) sizeof(vectors); i++) {
        pm_get(vectors[i], &kept);
        pm_code_word(PM_CODE(pm_h_id), vectors[i]);
        pm_set(0x0205, vectors[i], dos_cs(), PM_CODE(pm_h_iret));
        for (off = 0; off < 2; off++) {
            WORD after;

            pm_regs(&regs, 0x1234);
            regs.flags_in = DOS_CARRY;
            /* The timer calls this one too: right behind a tick there is time until the next. */
            if (vectors[i] == 0x1C) {
                spin(1);
            }
            from = pm_frame_next;
            esp = pm_esp();
            dpmi_if(off ? 0x0900 : 0x0901);
            pm_int(vectors[i], &regs);
            after = dpmi_if(0x0902);
            dpmi_if(0x0901);
            dos_line("software");
            dos_hex("of", vectors[i], 2);
            dos_dec("off", off);
            dos_dec("handled", (WORD) (pm_frame_next - from));
            dos_dec("cf", failed(&regs));
            dos_hex("vif_after", after, 4);
            dos_flush();
            if (pm_frame_next != from) {
                show_frame("software", from, esp);
            }
        }
        pm_set(0x0205, vectors[i], kept.selector, kept.offset);
    }
}

/* INT 62h, which only real mode handles: the registers going there and coming back. */
static void reflected(void)
{
    WORD segment;
    WORD offset;
    int off;

    rm_get(0x62, &segment, &offset);
    rm_put(0x62, pm_real_cs, PM_CODE(r62));
    for (off = 0; off < 2; off++) {
        WORD from = pm_frame_next;
        const PmFrame *frame = &pm_frames[from & (PM_FRAMES - 1)];
        WORD after;
        PmRegs regs;

        pm_regs(&regs, 0);
        regs.eax = 0x11121314UL;
        regs.ebx = 0x21222324UL;
        regs.ecx = 0x31323334UL;
        regs.edx = 0x41424344UL;
        regs.esi = 0x51525354UL;
        regs.edi = 0x61626364UL;
        regs.ebp = 0x71727374UL;
        dpmi_if(off ? 0x0900 : 0x0901);
        pm_int(0x62, &regs);
        after = dpmi_if(0x0902);
        dpmi_if(0x0901);
        dos_line("reflected");
        dos_dec("off", off);
        dos_dec("handled", (WORD) (pm_frame_next - from));
        dos_hex("vif_after", after, 4);
        dos_dec("es_kept", regs.es == dos_ds());
        dos_flush();
        if (pm_frame_next == from) {
            continue;
        }
        dos_line("real_saw");
        dos_hex("eax", frame->eax, 8);
        dos_hex("ebx", frame->ebx, 8);
        dos_hex("ecx", frame->ecx, 8);
        dos_hex("edx", frame->edx, 8);
        dos_hex("esi", frame->esi, 8);
        dos_hex("edi", frame->edi, 8);
        dos_hex("ebp", frame->ebp, 8);
        dos_flush();
        show_frame("reflected", from, 0);
        if (pm_raw()) {
            dos_line("raw_real_segments");
            dos_hex("ds", frame->ds, 4);
            dos_hex("es", frame->es, 4);
            dos_hex("fs", frame->fs, 4);
            dos_hex("gs", frame->gs, 4);
            dos_flush();
        }
        pm_show("came_back", &regs);
    }
    rm_put(0x62, segment, offset);
}

static void flags(void)
{
    static const WORD calls[] = {0x0900, 0x0900, 0x0901, 0x0901, 0x0900, 0x0901};
    PmRegs regs;
    int i;

    state("start");
    dpmi_if(0x0901);
    for (i = 0; i < 6; i++) {
        WORD ax = dpmi_if(calls[i]);
        WORD now = dpmi_if(0x0902);

        dos_line("call");
        dos_hex("fn", calls[i], 4);
        dos_hex("ax", ax, 4);
        dos_hex("then", now, 4);
        dos_flush();
        /* The line went out through DOS: the state it follows is set again. */
        dpmi_if(calls[i]);
    }
    dpmi_if(0x0901);
    dos_cli();
    state("cli");
    dos_cli();
    dos_sti();
    state("cli_sti");
    dos_cli();
    if_popf((WORD) (dos_flags() | DOS_INTERRUPT));
    state("cli_popf_on");
    dos_cli();
    if_iret((WORD) (dos_flags() | DOS_INTERRUPT));
    state("cli_iret_on");
    dos_sti();
    if_popf((WORD) (dos_flags() & ~DOS_INTERRUPT));
    state("sti_popf_off");
    dos_sti();
    if_iret((WORD) (dos_flags() & ~DOS_INTERRUPT));
    state("sti_iret_off");
    dos_cli();
    pm_regs(&regs, 0x3000);
    pm_int(0x21, &regs);
    state("cli_int_21");
    dos_sti();
    state("end");
}

/* How many handlers of a tick @p with names. */
static WORD handlers(int with)
{
    WORD count = 0;
    int one;

    for (one = TIMER_PM_08; one < TIMER_IN_REAL_MODE; one <<= 1) {
        count += (with & one) != 0;
    }

    return count;
}

/* Two ticks with handlers on INT 8 and 1Ch, in protected mode, real mode or both. */
static void timer(const char *what, int with)
{
    Vector kept_08;
    Vector kept_1c;
    WORD segment_08;
    WORD offset_08;
    WORD segment_1c;
    WORD offset_1c;
    DWORD esp;
    WORD from;
    WORD count;
    WORD i;

    if (with & TIMER_RM_08) {
        rm_hook(0x08, PM_CODE(r08), PM_CODE(r08_old), &segment_08, &offset_08);
    }
    if (with & TIMER_RM_1C) {
        rm_hook(0x1C, PM_CODE(r1c), PM_CODE(r1c_old), &segment_1c, &offset_1c);
    }
    if (with & TIMER_PM_1C) {
        pm_hook(0x1C, PM_CODE(h1c_16), PM_CODE(h1c_32), PM_CODE(h1c_old), &kept_1c);
    }
    if (with & TIMER_PM_08) {
        pm_hook(0x08, PM_CODE(h08_16), PM_CODE(h08_32), PM_CODE(h08_old), &kept_08);
    }
    from = pm_frame_next;
    esp = pm_esp();
    if (with & TIMER_IN_REAL_MODE) {
        PmReal regs;
        WORD error;

        pm_real_regs(&regs);
        regs.ecx = 2;
        regs.cs = pm_real_cs;
        regs.ip = PM_CODE(rwait);
        pm_call_real(0x0301, 0, &regs, &error);
    } else {
        spin(2);
    }
    count = pm_frame_next - from;
    if (with & TIMER_PM_08) {
        pm_set(0x0205, 0x08, kept_08.selector, kept_08.offset);
    }
    if (with & TIMER_PM_1C) {
        pm_set(0x0205, 0x1C, kept_1c.selector, kept_1c.offset);
    }
    if (with & TIMER_RM_1C) {
        rm_put(0x1C, segment_1c, offset_1c);
    }
    if (with & TIMER_RM_08) {
        rm_put(0x08, segment_08, offset_08);
    }
    dos_line("timer");
    dos_text("of", what);
    dos_dec("came", count != 0);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_timer");
        dos_text("of", what);
        dos_dec("count", count);
        dos_flush();
    }
    /*
     * A tick is as many frames as there are handlers: the two ticks', at most
     * four. A busy host may bring another tick right behind them.
     */
    for (i = 0; i < count && i < 2 * handlers(with) && i < 4; i++) {
        show_frame(what, (WORD) (from + i), esp);
    }
}

static BYTE rtc_second(void)
{
    dos_out(0x70, 0);

    return dos_in(0x71);
}

/* Until the clock chip's second has changed @p times times; 0 when it does not. */
static int seconds(int times)
{
    DWORD bound = 20000UL;
    BYTE now = rtc_second();

    while (times > 0) {
        if (--bound == 0) {
            return 0;
        }
        if (rtc_second() != now) {
            now = rtc_second();
            times--;
        }
    }

    return 1;
}

/* Ticks while the virtual flag is off for a second: held, lost, or let through after all. */
static void held(void)
{
    Vector kept;
    DWORD ticks[4];
    WORD calls[4];
    int changed;

    pm_hook(0x08, PM_CODE(h08_16), PM_CODE(h08_32), PM_CODE(h08_old), &kept);
    spin(1);
    dpmi_if(0x0900);
    ticks[0] = dos_ticks();
    calls[0] = pm_frame_next;
    changed = seconds(2);
    ticks[1] = dos_ticks();
    calls[1] = pm_frame_next;
    dpmi_if(0x0901);
    ticks[2] = dos_ticks();
    calls[2] = pm_frame_next;
    spin(4);
    ticks[3] = dos_ticks();
    calls[3] = pm_frame_next;
    pm_set(0x0205, 0x08, kept.selector, kept.offset);
    dos_line("held");
    dos_dec("clock", changed);
    dos_dec("ticks_came", ticks[1] != ticks[0]);
    dos_dec("handler_ran", calls[1] != calls[0]);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_held");
        dos_dec("ticks_off", (long) (ticks[1] - ticks[0]));
        dos_dec("calls_off", (WORD) (calls[1] - calls[0]));
        dos_dec("ticks_at_on", (long) (ticks[2] - ticks[1]));
        dos_dec("calls_at_on", (WORD) (calls[2] - calls[1]));
        dos_dec("ticks_later", (long) (ticks[3] - ticks[2]));
        dos_dec("calls_later", (WORD) (calls[3] - calls[2]));
        dos_flush();
    }
}

/* A tick over a tick, with a software interrupt in between: whose stack each runs on. */
static void nested(void)
{
    Vector kept_08;
    Vector kept_60;
    DWORD esp;
    WORD from;
    WORD count;
    WORD i;

    pm_get(0x60, &kept_60);
    pm_code_word(PM_CODE(pm_h_id), 0x60);
    pm_set(0x0205, 0x60, dos_cs(), PM_CODE(pm_h_iret));
    nest_state = 0;
    from = pm_frame_next;
    esp = pm_esp();
    pm_hook(0x08, PM_CODE(nest_16), PM_CODE(nest_32), PM_CODE(h08_old), &kept_08);
    spin(3);
    pm_set(0x0205, 0x08, kept_08.selector, kept_08.offset);
    pm_set(0x0205, 0x60, kept_60.selector, kept_60.offset);
    count = pm_frame_next - from;
    dos_line("nested");
    dos_dec("came_in", nest_state >= 2);
    dos_flush();
    for (i = 0; i < count && i < 3; i++) {
        show_frame("nested", (WORD) (from + i), esp);
    }
}

int dos_main(void)
{
    if (!pm_enter()) {
        dos_end(0);
        return 1;
    }
    defaults();
    refusals();
    software();
    reflected();
    flags();
    dos_commit();
    timer("pm_08", TIMER_PM_08);
    timer("pm_1c", TIMER_PM_1C);
    timer("rm_08", TIMER_RM_08);
    timer("rm_1c", TIMER_RM_1C);
    timer("all", TIMER_PM_08 | TIMER_PM_1C | TIMER_RM_08 | TIMER_RM_1C);
    timer("pm_08_from_real", TIMER_PM_08 | TIMER_IN_REAL_MODE);
    timer("pm_1c_from_real", TIMER_PM_1C | TIMER_IN_REAL_MODE);
    dos_commit();
    held();
    dos_commit();
    nested();
    dos_end(0);
    pm_exit(0);

    return 0;
}
