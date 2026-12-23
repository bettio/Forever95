/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3REAL: a DPMI client's ways into real mode and back. 0300h, 0301h and
 * 0302h: the registers, flags, stack and copied words the other side sees,
 * and what comes back; a stack of the client's own; callbacks, and how many;
 * the state's save routine; and the raw switch.
 *
 *   /B:16 or /B:32   the client's width
 */
#include "pm.h"

const char dos_name[] = "D3REAL";

#define CALLBACKS 64
#define STATE_SIZE 512

/* The flags going in: OF, IF, SF, ZF, AF, PF and CF. */
#define FLAGS_IN 0x0AD7U

typedef struct
{
    DWORD eflags, ebp, esp;
    WORD fs, gs, ss, dos;
} RawSeen;

extern void r_iret(void);
extern void r_far(void);
extern void r_callback(void);
extern void rm_id(void);
extern void cb_at(void);
extern void cb_16(void);
extern void cb_32(void);
void real_words(PmReal *regs, WORD function, WORD vector, WORD *answers);
void state_call(WORD al, BYTE *buffer);
void raw_trip(void);
extern WORD raw_out[3];
extern WORD raw_in[2];
extern RawSeen raw_seen;
extern RawSeen raw_after;
extern DWORD raw_sp;
extern WORD state_at[3];
#pragma aux raw_out "raw_out_"
#pragma aux raw_in "raw_in_"
#pragma aux raw_seen "raw_seen_"
#pragma aux raw_after "raw_after_"
#pragma aux raw_sp "raw_sp_"
#pragma aux state_at "state_at_"

static PmReal block;
static BYTE state_buffer[STATE_SIZE];
static WORD callback_segments[CALLBACKS];
static WORD callback_offsets[CALLBACKS];

static int failed(const PmRegs *regs)
{
    return (regs->flags & DOS_CARRY) != 0;
}

static void fill(PmReal *regs)
{
    pm_real_regs(regs);
    regs->eax = 0x11121314UL;
    regs->ebx = 0x21222324UL;
    regs->ecx = 0x31323334UL;
    regs->edx = 0x41424344UL;
    regs->esi = 0x51525354UL;
    regs->edi = 0x61626364UL;
    regs->ebp = 0x71727374UL;
    regs->reserved = 0x91929394UL;
    regs->flags = FLAGS_IN;
    regs->ds = 0x5555;
    regs->es = 0x6666;
    regs->fs = 0x7777;
    regs->gs = 0x8888;
}

static void show_block(const char *what, const PmReal *regs)
{
    dos_line("block");
    dos_text("of", what);
    dos_hex("eax", regs->eax, 8);
    dos_hex("ebx", regs->ebx, 8);
    dos_hex("ecx", regs->ecx, 8);
    dos_hex("edx", regs->edx, 8);
    dos_flush();
    dos_line("block_2");
    dos_text("of", what);
    dos_hex("esi", regs->esi, 8);
    dos_hex("edi", regs->edi, 8);
    dos_hex("ebp", regs->ebp, 8);
    dos_hex("reserved", regs->reserved, 8);
    dos_flush();
    dos_line("block_3");
    dos_text("of", what);
    dos_hex("flags", regs->flags, 4);
    dos_hex("ds", regs->ds, 4);
    dos_hex("es", regs->es, 4);
    dos_hex("fs", regs->fs, 4);
    dos_hex("gs", regs->gs, 4);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_block");
        dos_text("of", what);
        dos_hex("cs", regs->cs, 4);
        dos_hex("ip", regs->ip, 4);
        dos_hex("ss", regs->ss, 4);
        dos_hex("sp", regs->sp, 4);
        dos_flush();
    }
}

/* What the procedure on the other side was entered with. */
static void show_seen(const char *what, const PmFrame *frame, int words_at, WORD words)
{
    dos_line("seen");
    dos_text("of", what);
    dos_hex("eax", frame->eax, 8);
    dos_hex("ebx", frame->ebx, 8);
    dos_hex("ecx", frame->ecx, 8);
    dos_hex("edx", frame->edx, 8);
    dos_flush();
    dos_line("seen_2");
    dos_text("of", what);
    dos_hex("esi", frame->esi, 8);
    dos_hex("edi", frame->edi, 8);
    dos_hex("ebp", frame->ebp, 8);
    dos_hex("flags", (WORD) frame->eflags, 4);
    dos_flush();
    dos_line("seen_3");
    dos_text("of", what);
    dos_hex("ds", frame->ds, 4);
    dos_hex("es", frame->es, 4);
    dos_hex("fs", frame->fs, 4);
    dos_hex("gs", frame->gs, 4);
    dos_bytes("words", dos_ds(), (WORD) &frame->stack[words_at], (WORD) (words * 2));
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_seen");
        dos_text("of", what);
        dos_hex("ss", frame->ss, 4);
        dos_hex("esp", frame->esp, 8);
        dos_bytes("stack", dos_ds(), (WORD) frame->stack, 16);
        dos_flush();
    }
}

/* One of the three calls, with four words copied from this stack to the other. */
static void call_real(const char *what, WORD function, WORD procedure, WORD id, WORD ss, WORD sp)
{
    WORD from = pm_frame_next;
    const PmFrame *frame = &pm_frames[from & (PM_FRAMES - 1)];
    WORD answers[2];

    fill(&block);
    block.cs = pm_real_cs;
    block.ip = procedure;
    block.ss = ss;
    block.sp = sp;
    pm_code_word(PM_CODE(rm_id), id);
    dos_line("calling");
    dos_text("of", what);
    dos_flush();
    dos_commit();
    real_words(&block, function, 0x0062, answers);
    dos_line("called");
    dos_text("of", what);
    dos_dec("cf", answers[1]);
    dos_hex("ax", answers[0], 4);
    dos_dec("handled", (WORD) (pm_frame_next - from));
    if (ss != 0 && pm_frame_next != from) {
        dos_dec("ss_ours", frame->ss == ss);
        dos_dec("sp_used", (WORD) (sp - (WORD) frame->esp));
    }
    dos_flush();
    if (pm_frame_next == from) {
        return;
    }
    show_seen(what, frame, function == 0x0301 ? 2 : 3, 4);
    show_block(what, &block);
}

static void calls(void)
{
    PmRegs regs;
    WORD segment;
    WORD offset;

    pm_regs(&regs, 0);
    regs.ebx = 0x62;
    pm_dpmi(0x0200, &regs);
    segment = (WORD) regs.ecx;
    offset = (WORD) regs.edx;
    pm_regs(&regs, 0);
    regs.ebx = 0x62;
    regs.ecx = pm_real_cs;
    regs.edx = PM_CODE(r_iret);
    pm_dpmi(0x0201, &regs);
    call_real("0300", 0x0300, 0, 0x300, 0, 0);
    call_real("0301", 0x0301, PM_CODE(r_far), 0x301, 0, 0);
    call_real("0302", 0x0302, PM_CODE(r_iret), 0x302, 0, 0);
    pm_regs(&regs, 0);
    regs.ebx = 0x20;
    if (!pm_dpmi(0x0100, &regs)) {
        WORD stack = (WORD) regs.eax;
        WORD selector = (WORD) regs.edx;

        call_real("0300_own_stack", 0x0300, 0, 0x300, stack, 0x200);
        call_real("0301_own_stack", 0x0301, PM_CODE(r_far), 0x301, stack, 0x200);
        pm_regs(&regs, 0);
        regs.edx = selector;
        pm_dpmi(0x0101, &regs);
    }
    pm_regs(&regs, 0);
    regs.ebx = 0x62;
    regs.ecx = segment;
    regs.edx = offset;
    pm_dpmi(0x0201, &regs);
}

/* 0303h for this program's procedure; answers whether there was one to be had. */
static int callback(WORD *segment, WORD *offset, WORD *error)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ds = dos_cs();
    regs.esi = pm_bits == 32 ? PM_CODE(cb_32) : PM_CODE(cb_16);
    regs.edi = (WORD) &block;
    pm_dpmi(0x0303, &regs);
    *segment = (WORD) regs.ecx;
    *offset = (WORD) regs.edx;
    *error = (WORD) regs.eax;

    return !failed(&regs);
}

static WORD free_callback(WORD segment, WORD offset)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ecx = segment;
    regs.edx = offset;

    return pm_dpmi(0x0304, &regs) ? (WORD) regs.eax : 0;
}

static void callbacks(void)
{
    PmReal call;
    WORD segment;
    WORD offset;
    WORD error;
    WORD from;
    WORD count = 0;
    const PmFrame *frame;
    int bad;
    WORD i;

    if (!callback(&segment, &offset, &error)) {
        dos_line("callback");
        dos_dec("cf", 1);
        dos_hex("ax", error, 4);
        dos_flush();
        return;
    }
    if (pm_raw()) {
        dos_line("raw_callback");
        dos_hex("segment", segment, 4);
        dos_hex("offset", offset, 4);
        dos_flush();
    }
    pm_code_word(PM_CODE(cb_at), offset);
    pm_code_word((WORD) (PM_CODE(cb_at) + 2), segment);
    pm_real_regs(&block);
    pm_real_regs(&call);
    call.cs = pm_real_cs;
    call.ip = PM_CODE(r_callback);
    dos_line("callback_starts");
    dos_flush();
    dos_commit();
    from = pm_frame_next;
    bad = pm_call_real(0x0301, 0, &call, &error);
    dos_line("callback");
    dos_dec("cf", bad);
    dos_dec("frames", (WORD) (pm_frame_next - from));
    dos_flush();
    if (pm_frame_next != from) {
        /* The procedure's own view: its two pointers, its stack, its flags. */
        frame = &pm_frames[from & (PM_FRAMES - 1)];
        dos_line("callback_entered");
        dos_dec("own_ss", frame->ss == pm_ss());
        dos_hex("vif", frame->interrupts, 4);
        dos_dec("if", (frame->eflags & DOS_INTERRUPT) != 0);
        dos_dec("es_ours", frame->es == dos_ds());
        dos_hex("edi_less_block", frame->edi - (WORD) &block, 8);
        dos_flush();
        pm_show_selector("callback_ds", "real_stack", frame->ds, (DWORD) block.ss << 4);
        dos_line("callback_stack");
        dos_dec("esi_is_sp", frame->esi == (DWORD) (WORD) (block.sp - 4));
        dos_flush();
        if (pm_raw()) {
            dos_line("raw_callback_entered");
            dos_hex("ss", frame->ss, 4);
            dos_hex("esp", frame->esp, 8);
            dos_hex("ds", frame->ds, 4);
            dos_hex("esi", frame->esi, 8);
            dos_bytes("stack", dos_ds(), (WORD) frame->stack, 12);
            dos_flush();
        }
        show_block("callback", &block);
    }
    if ((WORD) (pm_frame_next - from) > 1) {
        show_seen("after_callback", &pm_frames[(from + 1) & (PM_FRAMES - 1)], 0, 2);
    }
    dos_line("callback_free");
    dos_hex("ax", free_callback(segment, offset), 4);
    dos_hex("again", free_callback(segment, offset), 4);
    dos_hex("nobodys", free_callback(0x1234, 0x5678), 4);
    dos_flush();
    while (count < CALLBACKS
           && callback(&callback_segments[count], &callback_offsets[count], &error)) {
        count++;
    }
    dos_line("callbacks");
    dos_dec("sixteen", count >= 16);
    dos_dec("ended", count < CALLBACKS);
    if (count < CALLBACKS) {
        dos_hex("ax", error, 4);
    }
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_callbacks");
        dos_dec("count", count);
        dos_flush();
    }
    for (i = 0; i < count; i++) {
        free_callback(callback_segments[i], callback_offsets[i]);
    }
    {
        PmRegs regs;

        pm_regs(&regs, 0);
        regs.ds = 0;
        regs.edi = (WORD) &block;
        pm_dpmi(0x0303, &regs);
        dos_line("callback_null");
        dos_dec("cf", failed(&regs));
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_flush();
        if (!failed(&regs)) {
            free_callback((WORD) regs.ecx, (WORD) regs.edx);
        }
    }
}

static void state(void)
{
    PmRegs regs;
    WORD size;
    WORD written = 0;
    WORD i;

    pm_regs(&regs, 0);
    pm_dpmi(0x0305, &regs);
    size = (WORD) regs.eax;
    dos_line("state");
    dos_dec("cf", failed(&regs));
    dos_dec("fits", size <= STATE_SIZE);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_state");
        dos_hex("size", size, 4);
        dos_hex("real_segment", (WORD) regs.ebx, 4);
        dos_hex("real_offset", (WORD) regs.ecx, 4);
        dos_hex("selector", (WORD) regs.esi, 4);
        dos_hex("offset", regs.edi, 8);
        dos_flush();
    }
    if (failed(&regs) || size > STATE_SIZE) {
        return;
    }
    if (pm_bits == 32) {
        state_at[0] = (WORD) regs.edi;
        state_at[1] = (WORD) (regs.edi >> 16);
        state_at[2] = (WORD) regs.esi;
    } else {
        state_at[0] = (WORD) regs.edi;
        state_at[1] = (WORD) regs.esi;
    }
    for (i = 0; i < STATE_SIZE; i++) {
        state_buffer[i] = 0xEE;
    }
    dos_commit();
    state_call(0, state_buffer);
    for (i = 0; i < STATE_SIZE; i++) {
        if (state_buffer[i] != 0xEE) {
            written = (WORD) (i + 1);
        }
    }
    state_call(1, state_buffer);
    dos_line("state_saved");
    dos_dec("within", written <= size);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_state_saved");
        dos_dec("written", written);
        dos_flush();
    }
}

static WORD virtual_flag(WORD function)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    pm_dpmi(function, &regs);

    return (WORD) regs.eax;
}

/* There and back by the raw switch, with the virtual interrupt flag on, then off. */
static void raw(void)
{
    PmRegs regs;
    int off;

    pm_regs(&regs, 0);
    pm_dpmi(0x0306, &regs);
    dos_line("raw_switch");
    dos_dec("cf", failed(&regs));
    dos_flush();
    if (failed(&regs)) {
        return;
    }
    if (pm_raw()) {
        dos_line("raw_addresses");
        dos_hex("bx", (WORD) regs.ebx, 4);
        dos_hex("cx", (WORD) regs.ecx, 4);
        dos_hex("si", (WORD) regs.esi, 4);
        dos_hex("edi", regs.edi, 8);
        dos_flush();
    }
    raw_in[0] = (WORD) regs.ecx;
    raw_in[1] = (WORD) regs.ebx;
    if (pm_bits == 32) {
        raw_out[0] = (WORD) regs.edi;
        raw_out[1] = (WORD) (regs.edi >> 16);
        raw_out[2] = (WORD) regs.esi;
    } else {
        raw_out[0] = (WORD) regs.edi;
        raw_out[1] = (WORD) regs.esi;
    }
    for (off = 0; off < 2; off++) {
        WORD after;

        dos_line("trip_starts");
        dos_dec("off", off);
        dos_flush();
        dos_commit();
        virtual_flag(off ? 0x0900 : 0x0901);
        raw_trip();
        after = virtual_flag(0x0902);
        virtual_flag(0x0901);
        dos_line("trip_real");
        dos_dec("off", off);
        dos_dec("if", (raw_seen.eflags & DOS_INTERRUPT) != 0);
        dos_hex("ebp", raw_seen.ebp, 8);
        dos_dec("sp_same", (WORD) raw_seen.esp == (WORD) raw_sp);
        dos_dec("ss_ours", raw_seen.ss == pm_real_ds);
        dos_hex("fs", raw_seen.fs, 4);
        dos_hex("gs", raw_seen.gs, 4);
        dos_hex("dos", raw_seen.dos, 4);
        dos_flush();
        dos_line("trip_back");
        dos_dec("off", off);
        dos_hex("vif", after, 4);
        dos_hex("ebp", raw_after.ebp, 8);
        dos_dec("esp_same", raw_after.esp == raw_sp);
        dos_hex("fs", raw_after.fs, 4);
        dos_hex("gs", raw_after.gs, 4);
        dos_flush();
    }
}

int dos_main(void)
{
    if (!pm_enter()) {
        dos_end(0);
        return 1;
    }
    calls();
    callbacks();
    state();
    raw();
    dos_end(0);
    pm_exit(0);

    return 0;
}
