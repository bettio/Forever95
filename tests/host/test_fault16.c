/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The fault table for 16-bit tasks (ADR-959), held to what Windows 95 did on a
 * processor that looks at every access (Q127): each of these instructions at
 * the end of a segment, or with a selector that is none, in a program's own
 * code. And what the fault is called, code that is no module's, and what is
 * left once an instruction is passed over.
 */

#include "host_test.h"

#include <string.h>

#include "fault16.h"

#define LEFT_FLAGS 0x0247U

typedef struct
{
    const char *name;
    uint8_t count;
    uint8_t bytes[7];
} Form;

/* What Windows 95 asks for, and passes over with Ignore. */
static const Form asked[] = {
    {"add [bx],al", 2, {0x00, 0x07}},
    {"add al,[bx]", 2, {0x02, 0x07}},
    {"cmp [bx],al", 2, {0x38, 0x07}},
    {"cmp al,[bx]", 2, {0x3A, 0x07}},
    {"add word [bx],1", 3, {0x83, 0x07, 0x01}},
    {"test [bx],al", 2, {0x84, 0x07}},
    {"xchg [bx],ax", 2, {0x87, 0x07}},
    {"mov [bx],al", 2, {0x88, 0x07}},
    {"mov ax,[bx]", 2, {0x8B, 0x07}},
    {"mov [bx],ds", 2, {0x8C, 0x1F}},
    {"pop [bx]", 2, {0x8F, 0x07}},
    {"mov al,[moffs]", 3, {0xA0, 0x00, 0x52}},
    {"mov [moffs],ax", 3, {0xA3, 0x00, 0x52}},
    {"shl byte [bx],1", 2, {0xD0, 0x27}},
    {"shr word [bx],cl", 2, {0xD3, 0x2F}},
    {"rol byte [bx],2", 3, {0xC0, 0x07, 0x02}},
    {"mov byte [bx],imm", 3, {0xC6, 0x07, 0xAA}},
    {"lds ax,[bx]", 2, {0xC5, 0x07}},
    {"les ax,[bx]", 2, {0xC4, 0x07}},
    {"xlat", 1, {0xD7}},
    {"call bx", 2, {0xFF, 0xD3}},
    {"call [bx]", 2, {0xFF, 0x17}},
    {"inc word [bx]", 2, {0xFF, 0x07}},
    {"dec byte [bx]", 2, {0xFE, 0x0F}},
    {"neg byte [bx]", 2, {0xF6, 0x1F}},
    {"not word [bx]", 2, {0xF7, 0x17}},
    {"div byte [bx]", 2, {0xF6, 0x37}},
    {"test byte [bx],1", 3, {0xF6, 0x07, 0x01}},
    {"pop es", 1, {0x07}},
    {"bts word [bx],1", 4, {0x0F, 0xBA, 0x2F, 0x01}},
    {"shld [bx],ax,2", 4, {0x0F, 0xA4, 0x07, 0x02}},
    {"imul ax,[bx]", 3, {0x0F, 0xAF, 0x07}},
    {"movzx ax,[bx]", 3, {0x0F, 0xB6, 0x07}},
    {"xadd [bx],al", 3, {0x0F, 0xC0, 0x07}},
    {"sete [bx]", 3, {0x0F, 0x94, 0x07}},
    {"mov es:[bx],al", 3, {0x26, 0x88, 0x07}},
    {"mov cs:[bx],al", 3, {0x2E, 0x88, 0x07}},
    {"mov al,es:[bx]", 3, {0x26, 0x8A, 0x07}},
    {"mov gs,ax", 2, {0x8E, 0xE8}},
    {"lfs ax,[bx]", 3, {0x0F, 0xB4, 0x07}},
    {"lgs ax,[bx]", 3, {0x0F, 0xB5, 0x07}},
    {"mov es,[bx]", 2, {0x8E, 0x07}},
    {"mov fs,[bx]", 2, {0x8E, 0x27}},
    {"mov es,ax", 2, {0x8E, 0xC0}},
    {"mov ds,ax", 2, {0x8E, 0xD8}},
    {"mov fs,ax", 2, {0x8E, 0xE0}},
    {"pop ds", 1, {0x1F}},
    {"pop fs", 2, {0x0F, 0xA1}},
    {"pop gs", 2, {0x0F, 0xA9}},
    {"add byte [bx],1 by its other opcode", 3, {0x82, 0x07, 0x01}},
    {"mov [bx],ax", 2, {0x89, 0x07}},
    {"movzx eax,word [bx]", 3, {0x0F, 0xB7, 0x07}},
    {"movsx ax,byte [bx]", 3, {0x0F, 0xBE, 0x07}},
    {"bsf ax,[bx]", 3, {0x0F, 0xBC, 0x07}},
    {"bsr ax,[bx]", 3, {0x0F, 0xBD, 0x07}},
    {"xadd [bx],ax", 3, {0x0F, 0xC1, 0x07}},
    {"shrd [bx],ax,2", 4, {0x0F, 0xAC, 0x07, 0x02}},
    {"shld [bx],ax,cl", 3, {0x0F, 0xA5, 0x07}},
    {"div cl", 2, {0xF6, 0xF1}},
    {"idiv cx", 2, {0xF7, 0xF9}},
    {"div word [bx]", 2, {0xF7, 0x37}},
    {"rep mov [bx],al", 3, {0xF3, 0x88, 0x07}},
    {"mov [bx],al with 66h", 3, {0x66, 0x88, 0x07}},
    {"mov dword [bx],imm", 7, {0x66, 0xC7, 0x07, 0xAA, 0xAA, 0xAA, 0xAA}},
    {"mov es:[ebx],al", 4, {0x67, 0x26, 0x88, 0x03}},
    {"add [bx],ax", 2, {0x01, 0x07}},
    {"add ax,[bx]", 2, {0x03, 0x07}},
    {"adc [bx],al", 2, {0x10, 0x07}},
    {"sub ax,[bx]", 2, {0x2B, 0x07}},
    {"xor [bx],ax", 2, {0x31, 0x07}},
    {"add word [bx],1 with a word", 4, {0x81, 0x07, 0x01, 0x00}},
    {"test [bx],ax", 2, {0x85, 0x07}},
    {"xchg [bx],al", 2, {0x86, 0x07}},
    {"mov al,[bx]", 2, {0x8A, 0x07}},
    {"mov ax,[moffs]", 3, {0xA1, 0x00, 0x52}},
    {"mov [moffs],al", 3, {0xA2, 0x00, 0x52}},
    {"rol word [bx],2", 3, {0xC1, 0x07, 0x02}},
    {"mov word [bx],imm", 4, {0xC7, 0x07, 0xAA, 0xAA}},
    {"rol word [bx],1", 2, {0xD1, 0x07}},
    {"rol byte [bx],cl", 2, {0xD2, 0x07}},
    {"imul word [bx]", 2, {0xF7, 0x2F}},
    {"idiv word [bx]", 2, {0xF7, 0x3F}},
    {"dec word [bx]", 2, {0xFF, 0x0F}},
    {"inc byte [bx]", 2, {0xFE, 0x07}},
    {"bt [bx],ax", 3, {0x0F, 0xA3, 0x07}},
    {"bts [bx],ax", 3, {0x0F, 0xAB, 0x07}},
    {"btr [bx],ax", 3, {0x0F, 0xB3, 0x07}},
    {"btc [bx],ax", 3, {0x0F, 0xBB, 0x07}},
    {"shrd [bx],ax,cl", 3, {0x0F, 0xAD, 0x07}},
    {"movsx eax,word [bx]", 3, {0x0F, 0xBF, 0x07}},
    {"seto [bx]", 3, {0x0F, 0x90, 0x07}},
    {"setg [bx]", 3, {0x0F, 0x9F, 0x07}},
    {"bt word [bx],1", 4, {0x0F, 0xBA, 0x27, 0x01}},
    {"pop es:[bx]", 3, {0x26, 0x8F, 0x07}},
    {"call [bx+0]", 3, {0xFF, 0x57, 0x00}},
    {"call [bx+f000h]", 4, {0xFF, 0x97, 0x00, 0xF0}},
};

/* What it ends the task for at once. */
static const Form ended[] = {
    {"bound ax,[bx]", 2, {0x62, 0x07}},
    {"arpl [bx],ax", 2, {0x63, 0x07}},
    {"imul ax,[bx],imm", 4, {0x69, 0x07, 0x12, 0x34}},
    {"movsb", 1, {0xA4}},
    {"cmpsb", 1, {0xA6}},
    {"stosb", 1, {0xAA}},
    {"lodsb", 1, {0xAC}},
    {"scasb", 1, {0xAE}},
    {"rep stosb", 2, {0xF3, 0xAA}},
    {"leave", 1, {0xC9}},
    {"ret near past the code's end", 1, {0xC3}},
    {"retf to no segment", 1, {0xCB}},
    {"iret", 1, {0xCF}},
    {"fld dword [bx]", 2, {0xD9, 0x07}},
    {"fstp qword [bx]", 2, {0xDD, 0x1F}},
    {"fild word [bx]", 2, {0xDF, 0x07}},
    {"call near past the end", 3, {0xE8, 0x00, 0xF0}},
    {"jmp near past the end", 3, {0xE9, 0x00, 0xF0}},
    {"jmp bx", 2, {0xFF, 0xE3}},
    {"jmp [bx]", 2, {0xFF, 0x27}},
    {"call far [bx]", 2, {0xFF, 0x1F}},
    {"jmp far [bx]", 2, {0xFF, 0x2F}},
    {"push [bx]", 2, {0xFF, 0x37}},
    {"push ax", 1, {0x50}},
    {"pop ax", 1, {0x58}},
    {"pusha", 1, {0x60}},
    {"popa", 1, {0x61}},
    {"push es", 1, {0x06}},
    {"push imm", 3, {0x68, 0x12, 0xAA}},
    {"pushf", 1, {0x9C}},
    {"popf", 1, {0x9D}},
    {"enter 4,0", 4, {0xC8, 0x04, 0x00, 0x00}},
    {"lar ax,[bx]", 3, {0x0F, 0x02, 0x07}},
    {"verr [bx]", 3, {0x0F, 0x00, 0x27}},
    {"sgdt [bx]", 3, {0x0F, 0x01, 0x07}},
    {"smsw [bx]", 3, {0x0F, 0x01, 0x27}},
    {"cmpxchg [bx],al", 3, {0x0F, 0xB0, 0x07}},
    {"lss ax,[bx]", 3, {0x0F, 0xB2, 0x07}},
    {"lock add [bx],al", 3, {0xF0, 0x00, 0x07}},
    {"lgdt [bx]", 3, {0x0F, 0x01, 0x17}},
    {"invd", 2, {0x0F, 0x08}},
    {"call far to no segment", 5, {0x9A, 0x00, 0x00, 0xF7, 0xFF}},
    {"jmp far to no segment", 5, {0xEA, 0x00, 0x00, 0xF7, 0xFF}},
    {"mov ss,ax", 2, {0x8E, 0xD0}},
    {"pop ss", 1, {0x17}},
    {"imul ax,[bx],5", 3, {0x6B, 0x07, 0x05}},
    {"lsl ax,[bx]", 3, {0x0F, 0x03, 0x07}},
    {"sldt [bx]", 3, {0x0F, 0x00, 0x07}},
    {"jz near past the end", 4, {0x0F, 0x84, 0x00, 0xF0}},
    {"cmpxchg [bx],ax", 3, {0x0F, 0xB1, 0x07}},
    {"wbinvd", 2, {0x0F, 0x09}},
    {"movsw", 1, {0xA5}},
    {"stosw", 1, {0xAB}},
    {"fadd dword [bx]", 2, {0xD8, 0x07}},
    {"fld tbyte [bx]", 2, {0xDB, 0x2F}},
    {"fadd qword [bx]", 2, {0xDC, 0x07}},
    {"retf 4 to no segment", 3, {0xCA, 0x04, 0x00}},
    {"ret 4 past the end", 3, {0xC2, 0x04, 0x00}},
    {"lss cx,[bx]", 3, {0x0F, 0xB2, 0x0F}},
    {"lock add word [bx],1", 4, {0xF0, 0x83, 0x07, 0x01}},
    {"repne movsb", 2, {0xF2, 0xA4}},
    {"repe cmpsb", 2, {0xF3, 0xA6}},
    {"lock add es:[bx],al", 4, {0x26, 0xF0, 0x00, 0x07}},
};

/* What it passes over unasked. */
static const Form silent[] = {
    {"mov eax,cr0", 3, {0x0F, 0x20, 0xC0}}, {"clts", 2, {0x0F, 0x06}},
    {"mov cr0,eax", 3, {0x0F, 0x22, 0xC0}}, {"mov eax,dr7", 3, {0x0F, 0x21, 0xF8}},
    {"mov dr7,eax", 3, {0x0F, 0x23, 0xF8}},
};

/* A task's registers, none of its selectors null. */
static GuestRegs task_regs(void)
{
    return (GuestRegs) {.eax = 0x9999,
                        .ebx = 0x5220,
                        .ecx = 1,
                        .esi = 0x5220,
                        .edi = 0x5220,
                        .esp = 0x41E6,
                        .eip = 0xFFFE,
                        .eflags = LEFT_FLAGS,
                        .cs = 0x018F,
                        .ss = 0x0197,
                        .ds = 0x0197,
                        .es = 0x019F,
                        .fs = 0x01A7,
                        .gs = 0x01AF};
}

static Fault16Event event_of(uint32_t vector, const uint8_t *bytes, uint32_t count)
{
    GuestRegs regs = task_regs();
    Fault16Event event = {
        .vector = vector,
        .in_module = true,
        .selectors = {regs.es, regs.cs, regs.ss, regs.ds, regs.fs, regs.gs},
    };

    for (uint32_t at = 0; at < count; at++) {
        event.bytes[at] = bytes[at];
    }
    event.decoded = decode16(event.bytes, count, &regs, &event.instruction);

    return event;
}

static bool is(const Fault16Event *event, fault16_action_t action, fault16_kind_t kind)
{
    Fault16Answer got = fault16_answer(event);

    return got.action == action && got.kind == kind;
}

/* Each of @p forms stopped by a fault of either kind that an access raises. */
static void test_forms(const Form *forms, uint32_t count, fault16_action_t action)
{
    for (uint32_t at = 0; at < count; at++) {
        Fault16Event event = event_of(FAULT16_GENERAL_PROTECTION, forms[at].bytes, forms[at].count);

        host_expect(forms[at].name, is(&event, action, Fault16GeneralProtection));
        event.vector = FAULT16_PAGE;
        host_expect(forms[at].name, is(&event, action, Fault16PageFault));
    }
}

static void test_silent(void)
{
    for (uint32_t at = 0; at < sizeof(silent) / sizeof(silent[0]); at++) {
        Fault16Event event =
            event_of(FAULT16_GENERAL_PROTECTION, silent[at].bytes, silent[at].count);

        host_expect(silent[at].name, is(&event, Fault16Skip, Fault16GeneralProtection));
        event.in_module = false;
        host_expect("wherever the code is", is(&event, Fault16Skip, Fault16GeneralProtection));
    }
}

/* An instruction may be fifteen bytes long: here fourteen prefixes, and one byte that says what it
 * is. */
static void test_longest(void)
{
    uint8_t bytes[DECODE16_INSTRUCTION_MAX];
    Fault16Event event;

    memset(bytes, 0x26, sizeof(bytes));
    bytes[sizeof(bytes) - 1U] = 0x1F;
    event = event_of(FAULT16_GENERAL_PROTECTION, bytes, sizeof(bytes));
    host_expect("behind fourteen prefixes POP DS is asked about",
                event.decoded && fault16_answer(&event).action == Fault16Ask);
    bytes[sizeof(bytes) - 1U] = 0xA4;
    event = event_of(FAULT16_GENERAL_PROTECTION, bytes, sizeof(bytes));
    host_expect("and MOVSB ends the task",
                event.decoded && fault16_answer(&event).action == Fault16Fatal);
}

/* What the fault is called, and that the instruction decides whatever it was. */
static void test_faults(void)
{
    static const uint8_t move[] = {0x88, 0x07};
    static const uint8_t move_null[] = {0x26, 0x88, 0x07};
    static const uint8_t push[] = {0xFF, 0x37};
    static const uint8_t divide[] = {0xF7, 0xF3};
    static const uint8_t adjust[] = {0xD4, 0x00};
    static const uint8_t none[] = {0x0F, 0x0B};
    static const uint8_t control[] = {0x0F, 0x20, 0xC0};
    Fault16Event event;

    event = event_of(FAULT16_STACK, move, sizeof(move));
    host_expect("a stack fault at a MOV is asked for", is(&event, Fault16Ask, Fault16StackFault));
    event = event_of(FAULT16_STACK, push, sizeof(push));
    host_expect("but no push", is(&event, Fault16Fatal, Fault16StackFault));
    event = event_of(FAULT16_DIVIDE, divide, sizeof(divide));
    host_expect("a divide by zero is", is(&event, Fault16Ask, Fault16DivideError));
    event = event_of(FAULT16_DIVIDE, adjust, sizeof(adjust));
    host_expect("but no AAM's", is(&event, Fault16Fatal, Fault16DivideError));
    event = event_of(FAULT16_INVALID_OPCODE, none, sizeof(none));
    host_expect("nor what is no instruction",
                !event.decoded && is(&event, Fault16Fatal, Fault16InvalidInstruction));
    event = event_of(FAULT16_INVALID_OPCODE, control, sizeof(control));
    host_expect("nor a control move that the processor takes for none",
                is(&event, Fault16Fatal, Fault16InvalidInstruction));

    /* On QEMU's own processor a null selector's access is a page fault at 0. */
    event = event_of(FAULT16_PAGE, move_null, sizeof(move_null));
    event.selectors[Decode16Es] = 0;
    host_expect("a null selector's page fault has a 386's name",
                is(&event, Fault16Ask, Fault16GeneralProtection));

    event = event_of(FAULT16_GENERAL_PROTECTION, move, sizeof(move));
    event.in_module = false;
    host_expect("code that is no module's ends the task (Q127's, run from data)",
                is(&event, Fault16Fatal, Fault16GeneralProtection));
    event = event_of(FAULT16_GENERAL_PROTECTION, move, 1);
    host_expect("so does an instruction that the segment ends in",
                !event.decoded && is(&event, Fault16Fatal, Fault16GeneralProtection));
}

/* The registers once @p bytes are passed over. */
static GuestRegs passed(const uint8_t *bytes, uint32_t count)
{
    Fault16Event event = event_of(FAULT16_GENERAL_PROTECTION, bytes, count);
    GuestRegs regs = task_regs();

    fault16_pass_over(&event, &regs);

    return regs;
}

static bool are_same(GuestRegs a, GuestRegs b)
{
    const uint8_t *left = (const uint8_t *) &a;
    const uint8_t *right = (const uint8_t *) &b;

    for (uint32_t at = 0; at < sizeof(a); at++) {
        if (left[at] != right[at]) {
            return false;
        }
    }

    return true;
}

static void test_passing(void)
{
    static const uint8_t add[] = {0x83, 0x07, 0x01};
    static const uint8_t les[] = {0xC4, 0x07};
    static const uint8_t pop_ds[] = {0x1F};
    static const uint8_t load_gs[] = {0x8E, 0xE8};
    static const uint8_t pop_fs[] = {0x0F, 0xA1};
    static const uint8_t lfs[] = {0x0F, 0xB4, 0x07};
    static const uint8_t lgs[] = {0x26, 0x0F, 0xB5, 0x07};
    GuestRegs expected = task_regs();

    expected.eip = 1;
    host_expect("nothing is done, and IP wraps at 64 KB",
                are_same(passed(add, sizeof(add)), expected));
    expected.eip = 0;
    expected.es = 0;
    host_expect("LES leaves ES null and its register alone",
                are_same(passed(les, sizeof(les)), expected));
    expected = task_regs();
    expected.eip = 0xFFFF;
    expected.ds = 0;
    host_expect("POP DS leaves DS null, and SP",
                are_same(passed(pop_ds, sizeof(pop_ds)), expected));
    expected = task_regs();
    expected.eip = 0;
    expected.gs = 0;
    host_expect("so does MOV GS", are_same(passed(load_gs, sizeof(load_gs)), expected));
    expected = task_regs();
    expected.eip = 0;
    expected.fs = 0;
    host_expect("and POP FS", are_same(passed(pop_fs, sizeof(pop_fs)), expected));
    expected = task_regs();
    expected.eip = 1;
    host_expect("LFS leaves FS as it was", are_same(passed(lfs, sizeof(lfs)), expected));
    expected.eip = 2;
    host_expect("and LGS GS, behind a prefix too", are_same(passed(lgs, sizeof(lgs)), expected));
}

void test_fault16(void)
{
    test_forms(asked, sizeof(asked) / sizeof(asked[0]), Fault16Ask);
    test_forms(ended, sizeof(ended) / sizeof(ended[0]), Fault16Fatal);
    test_silent();
    test_longest();
    test_faults();
    test_passing();
}
