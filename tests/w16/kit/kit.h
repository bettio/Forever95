/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The 16-bit test programs' kit. A program defines w16_name and w16_main;
 * the startup keeps the registers it began with, and the program prints what
 * it finds as lines "NAME:tag|key=value|..." on DOS's standard output, which
 * the test holds line by line. A program prints data, never a verdict.
 */
#ifndef W16_KIT_H
#define W16_KIT_H

#include <windows.h>

typedef struct
{
    WORD ax, bx, cx, dx, si, di, ds, es, flags;
} W16Regs;

/* How w16_dos makes its call. */
#define W16_DOS3CALL 0
#define W16_INT21 1
#define W16_INT2F 2

/* The startup's records: ax bx cx dx si di bp sp ds es ss cs flags at entry. */
extern WORD w16_entry[13];
/* ax bx cx dx si di es ds as InitTask answered. */
extern WORD w16_init[8];
extern WORD w16_wait;
extern WORD w16_app;
#pragma aux w16_entry "w16_entry_"
#pragma aux w16_init "w16_init_"
#pragma aux w16_wait "w16_wait_"
#pragma aux w16_app "w16_app_"

extern const char w16_name[];

/* Each program's; its answer is the task's exit code. */
int w16_main(void);

void w16_dos(W16Regs *block, int how);

/* DGROUP's selector, for a DOS call's DS. */
WORD w16_ds(void);
#pragma aux w16_ds = "mov ax, ds" value[ax];

void w16_line(const char *tag);
void w16_hex(const char *key, DWORD value, int digits);
void w16_dec(const char *key, long value);
void w16_text(const char *key, LPCSTR text);
void w16_flush(void);

#endif
