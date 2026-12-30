/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3PRICE: what a flat 32-bit program pays where an engine runs its code
 * (ADR-967), in instructions of the PC's for one of its own: one that goes to
 * memory, adds, counts or jumps, and one of the x87's in such a loop. On a
 * guest's own time (GUEST_TIME) each of the PC's takes a nanosecond, so the
 * BIOS's ticks count them.
 *
 *   /I:n   the most that the first may be
 *   /F:n   the most that the second may be
 *
 * A bit of the exit code says that one is more.
 */
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;

typedef struct
{
    DWORD eax, ebx, ecx, edx, esi, edi, ebp;
    WORD ds, es;
    DWORD flags;
} LeRegs;

typedef struct
{
    DWORD eax, ebx, ecx, edx, esi, edi, ebp, esp, eflags;
    WORD cs, ds, es, fs, gs, ss;
} LeEntry;

extern LeEntry le_entry;
#pragma aux le_entry "le_entry_"
void le_int(int vector, LeRegs *regs);
BYTE le_peek(DWORD selector, DWORD offset);

/* The BIOS's count of ticks, 65536 of the timer's 1,193,182 a second each. */
#define TICKS (*(volatile DWORD *) 0x46C)
#define TICK_NANOSECONDS 54925416UL
#define TICKS_MEASURED 4UL

#define ROUNDS 10000UL
#define ROUND_INSTRUCTIONS 5UL

static DWORD words[2];
static double numbers[3] = {1.5, 0.25, 0.0};
static char line[64];
static int used;

void plain_rounds(DWORD rounds, void *memory);
#pragma aux plain_rounds = \
    "again: mov eax, [edx]" \
    "       add eax, 3" \
    "       mov [edx+4], eax" \
    "       dec ecx" \
    "       jnz again" \
    parm [ecx] [edx] modify [eax ecx];

void real_rounds(DWORD rounds, void *memory);
#pragma aux real_rounds = \
    "again: fld qword ptr [edx]" \
    "       fadd qword ptr [edx+8]" \
    "       fstp qword ptr [edx+16]" \
    "       dec ecx" \
    "       jnz again" \
    parm [ecx] [edx] modify [ecx 8087];

static void text(const char *s)
{
    while (*s != '\0') {
        line[used++] = *s++;
    }
}

static void number(DWORD value)
{
    char digits[12];
    int count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count > 0) {
        line[used++] = digits[--count];
    }
}

/* What follows /LETTER: in the command tail, which the PSP's selector reaches; 0 without it. */
static DWORD limit(char letter)
{
    DWORD psp = le_entry.es;
    int length = le_peek(psp, 0x80);
    DWORD value = 0;
    int i;

    for (i = 0; i + 2 < length; i++) {
        if (le_peek(psp, 0x81 + i) == '/' && (le_peek(psp, 0x82 + i) & 0x5F) == letter) {
            for (i += 3; i < length && le_peek(psp, 0x81 + i) >= '0'; i++) {
                value = value * 10 + le_peek(psp, 0x81 + i) - '0';
            }
        }
    }

    return value;
}

/* The nanoseconds of an instruction, over whole ticks. */
static DWORD price(int is_real)
{
    DWORD done = 0;
    DWORD began = TICKS;

    while (TICKS == began) {
    }
    began = TICKS;
    do {
        if (is_real) {
            real_rounds(ROUNDS, numbers);
        } else {
            plain_rounds(ROUNDS, words);
        }
        done += ROUNDS * ROUND_INSTRUCTIONS;
    } while (TICKS - began < TICKS_MEASURED);

    return TICKS_MEASURED * TICK_NANOSECONDS / done;
}

void le_main(void)
{
    DWORD plain = price(0);
    DWORD real = price(1);
    LeRegs regs;

    text("PRICE:instruction=");
    number(plain);
    text("|x87=");
    number(real);
    text("\r\n");
    regs.eax = 0x4000;
    regs.ebx = 1;
    regs.ecx = (DWORD) used;
    regs.edx = (DWORD) line;
    regs.ds = le_entry.ds;
    regs.es = le_entry.ds;
    le_int(0x21, &regs);
    regs.eax = 0x4C00 | (plain > limit('I') ? 1 : 0) | (real > limit('F') ? 2 : 0);
    le_int(0x21, &regs);
}
