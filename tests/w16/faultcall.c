/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TOOLHELP's InterruptRegister: a program told of its own faults. What the
 * routine finds on the stack for a division by zero, a bad selector and an
 * instruction there is not; what comes of it going on past the instruction,
 * or leaving by Throw; and that after InterruptUnRegister it hears no more.
 */
#include "kit.h"
#include <toolhelp.h>

const char w16_name[] = "W16FTOLD";

/* What the routine found, a word a place, from its return address on. */
WORD found[14];
WORD found_ds;
WORD found_ss;
/* How far to move the IP it goes back to, or 0 to leave by Throw. */
WORD skip;
int calls;

static CATCHBUF back;

void FAR PASCAL go_away(void)
{
    Throw(back, 7);
}

void FAR PASCAL __export W16FaultRoutine(void);

WORD divide(WORD by);
#pragma aux divide = "xor dx, dx" "mov ax, 100" "div bx" parm[bx] value[ax] modify[dx];
void load_bad(void);
#pragma aux load_bad = "mov ax, 1234h" "mov es, ax" modify[ax es];
void undefined(void);
#pragma aux undefined = "db 0Fh, 0FFh";
WORD own_cs(void);
#pragma aux own_cs = "mov ax, cs" value[ax];

static void show(const char *tag, int came)
{
    int at;

    w16_line(tag);
    w16_dec("came", came);
    w16_dec("calls", calls);
    w16_dec("number", found[3]);
    w16_dec("cs", found[6] == own_cs());
    w16_hex("ax", found[2], 4);
    w16_dec("flags", (found[7] & 0x0200) != 0);
    w16_dec("ds", found_ds == w16_ds());
    w16_dec("ss", found_ss == w16_ds());
    w16_dec("return", found[1] != 0 && found[1] != own_cs());
    w16_flush();
    for (at = 0; at < 14; at++) {
        found[at] = 0;
    }
    calls = 0;
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    FARPROC routine = MakeProcInstance((FARPROC) W16FaultRoutine, instance);

    w16_line("register");
    w16_dec("done", InterruptRegister(NULL, routine));
    w16_dec("again", InterruptRegister(NULL, routine));
    w16_flush();

    skip = 2;
    (void) divide(0);
    show("divide", 0);
    skip = 2;
    load_bad();
    show("selector", 0);
    skip = 2;
    undefined();
    show("undefined", 0);
    skip = 0;
    if (Catch(back) == 0) {
        (void) divide(0);
        show("never", 0);
    } else {
        show("thrown", 1);
    }
    skip = 2;
    (void) divide(0);
    show("divide2", 0);

    w16_line("unregister");
    w16_dec("done", InterruptUnRegister(NULL));
    w16_dec("again", InterruptUnRegister(NULL));
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
