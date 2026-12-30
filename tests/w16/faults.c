/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Faults in a 16-bit program's own code, and what each leaves (ADR-293,
 * ADR-959). The command line names them, a character each, one after the other
 * for as long as the program goes on:
 *   1 a byte written at DGROUP's limit plus one, 2 a divide by zero, 3 an
 *   invalid opcode, 4 a write through a null ES, 5 a bad selector loaded into
 *   ES, 6 HLT, 7 a read at the limit plus one, 8 a write far past the limit, 9 a
 *   write through CS, read back through CS and through an alias;
 *   A a word whose second byte is past the limit, B a read through a null ES, C
 *   a string store that runs over the limit, D a read past the stack's limit, E
 *   a push with SP at 0, F a call through a null far pointer, G one to no
 *   segment, H a write where a selector reaches and no memory is, K an addition
 *   to memory past the limit, with the flags it leaves, O a bad selector popped,
 *   T a near call past the code's end, U a read of CR0, Y a write past the limit
 *   by code that lies in no module.
 * The bytes past the limit are read through a selector of a larger limit. A
 * processor that checks segments raises a fault for each; QEMU's own lets most
 * of them pass, but for those that run.w16_flt_ignored goes through.
 */
#include "kit.h"

const char w16_name[] = "W16FLT";

UINT WINAPI AllocSelector(UINT sel);
UINT WINAPI AllocCStoDSAlias(UINT sel);
UINT WINAPI AllocDStoCSAlias(UINT sel);
UINT WINAPI SetSelectorLimit(UINT sel, DWORD limit);

/* limits.asm's: a selector's limit, FFFFh for none. */
WORD gmem_limit(WORD selector);
WORD flt_cs(void);
#pragma aux flt_cs = "mov ax, cs" value[ax];
WORD flt_divide(WORD dividend, WORD divisor);
#pragma aux flt_divide = "xor dx, dx" "div bx" parm[ax][bx] value[ax] modify[dx];
void flt_invalid(void);
#pragma aux flt_invalid = 0x0F 0x0B;
void flt_null_write(void);
#pragma aux flt_null_write = "push es" "xor ax, ax" "mov es, ax" "mov byte ptr es:[0], 55h" "pop es" \
    modify[ax];
void flt_bad_load(void);
#pragma aux flt_bad_load = "push es" "mov ax, 0FFF7h" "mov es, ax" "pop es" modify[ax];
void flt_halt(void);
#pragma aux flt_halt = "hlt";
void flt_cs_write(WORD value);
#pragma aux flt_cs_write = "mov word ptr cs:[0], ax" parm[ax];
WORD flt_cs_read(void);
#pragma aux flt_cs_read = "mov ax, word ptr cs:[0]" value[ax];

/* One access each, through ES; a read's register holds 99h before it. */
void flt_write(WORD segment, WORD offset);
#pragma aux flt_write = "push es" "mov es, dx" "mov byte ptr es:[bx], 55h" "pop es" parm[dx][bx];
void flt_write_word(WORD segment, WORD offset);
#pragma aux flt_write_word = "push es" "mov es, dx" "mov word ptr es:[bx], 5566h" "pop es" \
    parm[dx][bx];
BYTE flt_read(WORD segment, WORD offset);
#pragma aux flt_read = "push es" "mov es, dx" "mov al, 99h" "mov al, byte ptr es:[bx]" "pop es" \
    parm[dx][bx] value[al];
/* The flags behind an addition that never came, with the carry set before it. */
WORD flt_add(WORD segment, WORD offset);
#pragma aux flt_add = "push es" "mov es, dx" "xor ax, ax" "stc" "add byte ptr es:[bx], 55h" \
    "pushf" "pop ax" "pop es" parm[dx][bx] value[ax];
/* 77h stored @p count times from @p offset on: what is left of the count, and where it stands. */
DWORD flt_fill(WORD segment, WORD offset, WORD count);
#pragma aux flt_fill = "push es" "mov es, dx" "mov al, 77h" "cld" "rep stosb" "mov ax, di" \
    "mov dx, cx" "pop es" parm[dx][di][cx] value[dx ax] modify[di cx];
BYTE flt_stack_read(WORD offset);
#pragma aux flt_stack_read = "mov al, 99h" "mov al, byte ptr ss:[bx]" parm[bx] value[al];
/* A push with SP at 0, which goes to FFFEh; SP as it is after it. */
WORD flt_stack_push(void);
#pragma aux flt_stack_push = "mov bx, sp" "xor sp, sp" "push ax" "mov ax, sp" "mov sp, bx" \
    value[ax] modify[bx];
/* How far a POP ES of no segment's selector moved SP. */
WORD flt_pop_bad(void);
#pragma aux flt_pop_bad = "push es" "mov ax, 0FFF7h" "push ax" "mov bx, sp" "pop es" "mov ax, sp" \
    "sub ax, bx" "mov sp, bx" "add sp, 2" "pop es" value[ax] modify[bx];
void flt_call(const DWORD near *target);
#pragma aux flt_call = "call dword ptr [bx]" parm[bx];
void flt_near(WORD target);
#pragma aux flt_near = "call bx" parm[bx];
/* EAX holds 9999h before it. */
WORD flt_cr0(void);
#pragma aux flt_cr0 = 0x66 0xB8 0x99 0x99 0x00 0x00 0x0F 0x20 0xC0 value[ax];
/* A far call with ES:BX at the byte that it is to write. */
void flt_call_with(const DWORD near *target, WORD segment, WORD offset);
#pragma aux flt_call_with = "push es" "mov es, dx" "call dword ptr [si]" "pop es" parm[si][dx][bx];

static const DWORD nowhere = 0;
static const DWORD no_segment = 0xFFF70000UL;
/* MOV BYTE PTR ES:[BX], 55h and RETF. */
static BYTE in_no_module[] = {0x26, 0xC6, 0x07, 0x55, 0xCB};

/* A case's bytes past the limit and what it got, as the probe printed them. */
static void after_line(LPCSTR which, WORD dsel, WORD lim, WORD big, BYTE readback, WORD quotient)
{
    w16_line("after");
    w16_text("case", which);
    w16_hex("limit_now", gmem_limit(dsel), 4);
    w16_hex("limit_same", gmem_limit(dsel) == lim, 1);
    w16_hex("byte", big ? *(BYTE FAR *) MAKELP(big, lim + 1) : 0, 2);
    w16_hex("read", readback, 2);
    w16_hex("quotient", quotient, 4);
    w16_flush();
}

/* Q102CSW: a word written through CS, read back through CS and through a data alias. */
static void cs_case(void)
{
    WORD csel = flt_cs();
    WORD alias = AllocCStoDSAlias(csel);
    WORD before = *(WORD FAR *) MAKELP(alias, 0);

    flt_cs_write(0x1234);
    w16_line("cs");
    w16_dec("changed", before != flt_cs_read());
    w16_dec("alias_same", *(WORD FAR *) MAKELP(alias, 0) == flt_cs_read());
    w16_flush();
    FreeSelector(alias);
}

/* The limit's own byte, then a word over it. */
static void word_case(WORD dsel, WORD lim)
{
    BYTE FAR *last = (BYTE FAR *) MAKELP(dsel, lim);
    BYTE kept = *last;

    *last = 0x11;
    flt_write_word(dsel, lim);
    w16_line("word");
    w16_hex("last", *last, 2);
    w16_flush();
    *last = kept;
}

static void far_case(char which, WORD dsel, WORD lim)
{
    DWORD target;

    if (which == 'Y') {
        target = (DWORD) MAKELP(AllocDStoCSAlias(dsel), (WORD) in_no_module);
        flt_call_with(&target, dsel, lim + 1);
    } else {
        flt_call(which == 'F' ? &nowhere : &no_segment);
    }
}

/* A write that its selector allows and no memory is behind, as far past DGROUP as 8's. */
static void page_case(WORD big, WORD lim)
{
    SetSelectorLimit(big, 0xFFFF);
    flt_write_word(big, 0xFFF0);
    SetSelectorLimit(big, (DWORD) lim + 0x200);
}

static void run_case(char which, WORD dsel, WORD big)
{
    WORD lim = gmem_limit(dsel);
    WORD quotient = 0;
    BYTE readback = 0x99;
    char name[2];

    name[0] = which;
    name[1] = '\0';
    w16_line("before");
    w16_text("case", name);
    w16_hex("byte", big ? *(BYTE FAR *) MAKELP(big, lim + 1) : 0, 2);
    w16_flush();
    switch (which) {
    case '1':
        flt_write(dsel, lim + 1);
        break;
    case '2':
        quotient = flt_divide(5, 0);
        break;
    case '3':
        flt_invalid();
        break;
    case '4':
        flt_null_write();
        break;
    case '5':
        flt_bad_load();
        break;
    case '6':
        flt_halt();
        break;
    case '7':
        readback = flt_read(dsel, lim + 1);
        break;
    case '8':
        flt_write_word(dsel, 0xFFF0);
        break;
    case '9':
        cs_case();
        break;
    case 'A':
        word_case(dsel, lim);
        break;
    case 'B':
        readback = flt_read(0, 0);
        break;
    case 'C':
        quotient = HIWORD(flt_fill(dsel, lim - 3, 8));
        break;
    case 'D':
        readback = flt_stack_read(lim + 1);
        break;
    case 'E':
        quotient = flt_stack_push();
        break;
    case 'F':
    case 'G':
    case 'Y':
        far_case(which, dsel, lim);
        break;
    case 'H':
        page_case(big, lim);
        break;
    case 'K':
        quotient = flt_add(dsel, lim + 1);
        break;
    case 'O':
        quotient = flt_pop_bad();
        break;
    case 'T':
        flt_near(0xFFF0);
        break;
    case 'U':
        quotient = flt_cr0();
        break;
    default:
        break;
    }
    after_line(name, dsel, lim, big, readback, quotient);
}

int w16_main(void)
{
    const char FAR *tail = (const char FAR *) MAKELP(w16_init[6], w16_init[1]);
    WORD dsel = w16_ds();
    WORD big = AllocSelector(dsel);
    char which = '0';

    if (big) {
        SetSelectorLimit(big, (DWORD) gmem_limit(dsel) + 0x200);
    }
    while (*tail == ' ') {
        tail++;
    }
    while (*tail > ' ') {
        which = *tail++;
        run_case(which, dsel, big);
    }
    if (big) {
        FreeSelector(big);
    }
    return 20 + (which <= '9' ? which - '0' : which - 'A' + 10);
}
