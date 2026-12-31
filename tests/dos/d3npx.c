/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3NPX: a division by zero that a DOS program does not mask, in real mode
 * and then as a DPMI client. Which handlers come for it, INT 75h's and INT
 * 2's, in which order, the status word each finds, and the one the program
 * goes on with.
 *
 *   /B:16 or /B:32   the client's width
 *   /C:nn            case nn (two decimal digits) alone, and nothing else
 *   /R or /P         real mode alone, or the client alone
 *   /S               the cases with a second error after the first, not the others
 *
 * A machine of QEMU's tells of the first such error alone. So on Windows 95
 * each case had a machine of its own, and those of /S could not be asked: they
 * are held to a PC's way, where each error that was cleared is followed by
 * its own interrupt.
 */
#include "pm.h"

const char dos_name[] = "D3NPX";

/* The handlers that are the program's own, and what they do (d3npx_a.asm has the same numbers). */
#define OWN_75 0x0001U
#define OWN_2 0x0002U
#define CLEARS 0x0004U
#define ON_TO_2 0x0008U
#define WAITS 0x0010U
#define TWICE 0x0020U
#define WITH_CLI 0x0040U
#define SHUT 0x0080U
#define JUMPS 0x0100U
/* A client's handlers are real mode's. */
#define REAL 0x0200U
#define WORDS 10

static const char *const words[WORDS] = {"75h",  "2",   "clears", "on_to_2", "waits",
                                         "twice", "cli", "shut",   "jumps",   "real"};

static const WORD cases[] = {
    0,
    OWN_2,
    OWN_75,
    OWN_75 | OWN_2,
    OWN_75 | OWN_2 | ON_TO_2,
    OWN_75 | CLEARS,
    OWN_2 | CLEARS,
    OWN_75 | WAITS,
    OWN_75 | CLEARS | TWICE,
    OWN_2 | CLEARS | TWICE,
    OWN_75 | CLEARS | WITH_CLI,
    OWN_75 | CLEARS | SHUT,
    /* These are not for every mode. */
    OWN_75 | CLEARS | TWICE | JUMPS,
    OWN_75 | REAL,
    OWN_2 | REAL,
    OWN_75 | OWN_2 | ON_TO_2 | REAL,
    OWN_75 | CLEARS | TWICE | REAL,
};

#define CASES (sizeof(cases) / sizeof(cases[0]))

extern volatile WORD n_count;
extern volatile WORD n_during;
extern volatile char n_order[16];
extern volatile WORD n_found[2];
extern volatile WORD n_waited;
extern volatile WORD n_last;
#pragma aux n_count "n_count_"
#pragma aux n_during "n_during_"
#pragma aux n_order "n_order_"
#pragma aux n_found "n_found_"
#pragma aux n_waited "n_waited_"
#pragma aux n_last "n_last_"
extern void n_75_real(void);
extern void n_02_real(void);
extern void n_75_16(void);
extern void n_02_16(void);
extern void n_75_32(void);
extern void n_02_32(void);
void n_try(WORD how);
#pragma aux n_try parm[ax];

typedef struct
{
    DWORD offset;
    WORD segment;
} Vector;

/* A vector read and written, real mode's own or the client's. */
static void get(BYTE vector, int real, Vector *kept)
{
    PmRegs regs;
    DosRegs asked;

    if (pm_bits == 0) {
        dos_regs(&asked, (WORD) (0x3500U | vector));
        dos_int(0x21, &asked);
        kept->segment = asked.es;
        kept->offset = asked.bx;
        return;
    }
    pm_regs(&regs, 0);
    regs.ebx = vector;
    pm_dpmi((WORD) (real ? 0x0200 : 0x0204), &regs);
    kept->segment = (WORD) regs.ecx;
    kept->offset = pm_bits == 32 && !real ? regs.edx : (WORD) regs.edx;
}

static void put(BYTE vector, int real, const Vector *at)
{
    PmRegs regs;
    DosRegs asked;

    if (pm_bits == 0) {
        dos_regs(&asked, (WORD) (0x2500U | vector));
        asked.ds = at->segment;
        asked.dx = (WORD) at->offset;
        dos_int(0x21, &asked);
        return;
    }
    pm_regs(&regs, 0);
    regs.ebx = vector;
    regs.ecx = at->segment;
    regs.edx = at->offset;
    pm_dpmi((WORD) (real ? 0x0201 : 0x0205), &regs);
}

static void hook(BYTE vector, int real, WORD handler, Vector *kept)
{
    Vector ours;

    get(vector, real, kept);
    ours.segment = real ? pm_real_cs : dos_cs();
    ours.offset = handler;
    put(vector, real, &ours);
}

static WORD handler_75(int real)
{
    if (real) {
        return PM_CODE(n_75_real);
    }

    return pm_bits == 32 ? PM_CODE(n_75_32) : PM_CODE(n_75_16);
}

static WORD handler_2(int real)
{
    if (real) {
        return PM_CODE(n_02_real);
    }

    return pm_bits == 32 ? PM_CODE(n_02_32) : PM_CODE(n_02_16);
}

static void show(WORD how)
{
    static char text[64];
    WORD length = 0;
    int i;

    for (i = 0; i < WORDS; i++) {
        const char *word = words[i];

        if ((how & (1U << i)) == 0) {
            continue;
        }
        if (length != 0) {
            text[length++] = ' ';
        }
        while (*word != '\0') {
            text[length++] = *word++;
        }
    }
    text[length] = '\0';
    dos_line(pm_bits == 0 ? "real" : pm_bits == 32 ? "client32" : "client16");
    dos_text("own", text);
    dos_text("came", (const char *) n_order);
    dos_dec("during", n_during);
    dos_hex("75h", n_found[0], 4);
    dos_hex("2", n_found[1], 4);
    dos_hex("waited", n_waited, 4);
    dos_hex("last", n_last, 4);
    dos_flush();
}

static void one(WORD how)
{
    int real = pm_bits == 0 || (how & REAL) != 0;
    Vector kept_75;
    Vector kept_2;
    int i;

    if ((how & OWN_75) != 0) {
        hook(0x75, real, handler_75(real), &kept_75);
    }
    if ((how & OWN_2) != 0) {
        hook(0x02, real, handler_2(real), &kept_2);
    }
    n_count = 0;
    for (i = 0; i < 16; i++) {
        n_order[i] = '\0';
    }
    n_found[0] = 0xFFFFU;
    n_found[1] = 0xFFFFU;
    n_waited = 0xFFFFU;
    n_try(how);
    if ((how & OWN_75) != 0) {
        put(0x75, real, &kept_75);
    }
    if ((how & OWN_2) != 0) {
        put(0x02, real, &kept_2);
    }
    show(how);
}

/* The case /C: names, or every one. */
static void all(int asked)
{
    WORD i;

    for (i = 0; i < CASES; i++) {
        WORD not_here = pm_bits == 0 ? REAL : JUMPS;
        int wanted = asked < 0 ? ((cases[i] & TWICE) != 0) == (dos_flag('S') != 0) : asked == (int) i;

        if (wanted && (cases[i] & not_here) == 0) {
            one(cases[i]);
        }
    }
}

int dos_main(void)
{
    const char *option = dos_option('C');
    int asked = -1;

    if (option != 0 && option[0] >= '0' && option[1] >= '0') {
        asked = (option[0] - '0') * 10 + option[1] - '0';
    }
    pm_real_cs = dos_cs();
    pm_code_word(PM_CODE(rm_ds), dos_ds());
    if (!dos_flag('P')) {
        all(asked);
    }
    if (dos_flag('R') || !pm_enter()) {
        dos_end(0);
        return 0;
    }
    all(asked);
    dos_end(0);
    pm_exit(0);

    return 0;
}
